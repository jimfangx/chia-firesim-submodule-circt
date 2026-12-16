#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare native host-crossbar RTL with frozen Scala-generated reference RTL.

Stress vectors compare every output, including invalid payload, with protocol
assertions disabled. Legal traffic also enables assertions, checks request/ID
accounting, forces LoadMem's cap7 backpressure, and drains all transactions.
"""
from pathlib import Path
import argparse, hashlib, json, os, re, subprocess


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def module(sv,name):
    found=re.search(r'^module '+re.escape(name)+r'\b(.*?)^endmodule',sv,re.M|re.S)
    if not found:raise RuntimeError('missing module '+name)
    return found.group(0)


def ports(body):
    header=body[:body.index(');')];result={}
    for m in re.finditer(r'\b(input|output|inout)\s+(?:\[(\d+):0\]\s*)?(.*?)(?=\b(?:input|output|inout)\b|$)',header,re.S):
        width=int(m[2])+1 if m[2] else 1
        for name in m[3].split(','):
            name=name.strip()
            if name:
                if not re.fullmatch(r'\w+',name):raise RuntimeError('unsupported port '+name)
                result[name]=(m[1],width)
    return result


def stress_testbench(fields,channels,flight):
    declarations=['module tb;','logic clock=0,reset=1;'];nb=[];rb=[];drive=[];checks=[]
    for n,(direction,width) in fields.items():
     wt=f'[{width-1}:0] ' if width>1 else ''
     if n in ['clock','reset']:nb.append(f'.{n}({n})');rb.append(f'.{n}({n})');continue
     if direction=='input':
      declarations.append('logic '+wt+n+'=0;');nb.append(f'.{n}({n})');rb.append(f'.{n}({n})');drive.append(f'{n}=random64();')
     else:
      declarations.append('logic '+wt+'n_'+n+',r_'+n+';');nb.append(f'.{n}(n_{n})');rb.append(f'.{n}(r_{n})');checks.append(f'if(n_{n}!==r_{n})$fatal(1,"cycle=%0d {n}: native=%h ref=%h",cycle,n_{n},r_{n});')
    declarations+=['GGHostMemoryCrossbar dut('+','.join(nb)+');','Ref_HostMemoryXbarReference refDUT('+','.join(rb)+');',r'''
    longint unsigned seed=64'h6813af26b879d401;
    function automatic longint unsigned random64();
      seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;
    endfunction
    initial begin
      #1;clock=1;#1;clock=0;#1;
      for(int cycle=0;cycle<12000;cycle++)begin
        reset=(cycle%127)==0;
    ''']+drive+['#1;']+checks+['#1;clock=1;#1;clock=0;#1;','end',f'$display("PASS differential channels={channels} flight={flight} cycles=12000 outputs={len(checks)}");','$finish;end','endmodule']
    return "\n".join(declarations)

def legal_testbench(fields,channels,flight):
    lines=['module tb;','logic clock=0,reset=1;'];nb=[];rb=[];checks=[]
    for n,(direction,width) in fields.items():
     wt=f'[{width-1}:0] ' if width>1 else ''
     if n in ['clock','reset']:nb.append(f'.{n}({n})');rb.append(f'.{n}({n})');continue
     if direction=='input':lines.append('logic '+wt+n+'=0;');nb.append(f'.{n}({n})');rb.append(f'.{n}({n})')
     else:lines.append('logic '+wt+'n_'+n+',r_'+n+';');nb.append(f'.{n}(n_{n})');rb.append(f'.{n}(r_{n})');checks.append(f'if(n_{n}!==r_{n})$fatal(1,"cycle=%0d {n}: native=%h ref=%h",cycle,n_{n},r_{n});')
    lines+=['GGHostMemoryCrossbar dut('+','.join(nb)+');','Ref_HostMemoryXbarReference refDUT('+','.join(rb)+');',f'localparam CH={channels},FLIGHT={flight},AGG={fields["loadmem_aw_bits_addr"][1]},CB={fields["mem_0_aw_bits_addr"][1]};',r'''
    longint unsigned seed=64'h7681734021bba398;
    function automatic longint unsigned rnd();seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;endfunction
    bit ap[2],rp[2];int aid[2],rid[2],alen[2],rlen[2];logic[AGG-1:0] aa[2],ra[2];
    int reads[2][16],writes[2][16];
    int widq[2][64],wlenq[2][64],wh[2],wt[2],wc[2],wb[2];
    int marid[CH][64],marlen[CH][64],mrh[CH],mrt[CH],mrc[CH],mrb[CH];
    int mawid[CH][64],mwh[CH],mwt[CH],mwc[CH],wdone[CH];
    int arsent[2],awsent[2],rdone[2],bdone[2],outar[CH],outaw[CH];
    int stalls=0,full_read_stalls=0,full_write_stalls=0,candidate,limit,destination;
    initial begin
    #1;clock=1;#1;clock=0;#1;
    for(int cycle=0;cycle<8000;cycle++)begin
      reset=0;
      for(int i=0;i<2;i++)begin
        limit=i==0?10:FLIGHT;
        if(!ap[i] && cycle<6000 && (cycle<96 || (rnd()&1)))begin
          candidate=(i==0 || cycle<96)?0:(rnd()&15);
          if(writes[i][candidate]<limit && wc[i]<48)begin
            ap[i]=1;aid[i]=candidate;alen[i]=rnd()%4;
            destination=cycle<96?i%CH:rnd()%CH;aa[i]=(rnd()&((64'h1<<CB)-1)&~64'hff)|(64'(destination)<<CB);
          end
        end
        if(!rp[i] && cycle<6000 && (cycle<96 || (rnd()&1)))begin
          candidate=(i==0 || cycle<96)?0:(rnd()&15);
          if(reads[i][candidate]<limit)begin
            rp[i]=1;rid[i]=candidate;rlen[i]=rnd()%4;
            destination=cycle<96?i%CH:rnd()%CH;ra[i]=(rnd()&((64'h1<<CB)-1)&~64'hff)|(64'(destination)<<CB);
          end
        end
      end
    ''']
    for i,name in enumerate(['loadmem','target']):
     for kind,pending,ident,addr,length in [('aw','ap','aid','aa','alen'),('ar','rp','rid','ra','rlen')]:
      lines +=[f'{name}_{kind}_valid={pending}[{i}];',f'{name}_{kind}_bits_id={ident}[{i}];',f'{name}_{kind}_bits_addr={addr}[{i}];',f'{name}_{kind}_bits_len={length}[{i}];',f'{name}_{kind}_bits_size=3;{name}_{kind}_bits_burst=1;']
     lines +=[f'{name}_w_valid=wc[{i}]>0;',f'{name}_w_bits_data=(64\'({i})<<56)|(64\'(widq[{i}][wh[{i}]])<<32)|64\'(wb[{i}]);',f'{name}_w_bits_strb=255;{name}_w_bits_last=wb[{i}]==wlenq[{i}][wh[{i}]];',f'{name}_r_ready=(cycle>=96 || {i}!=0) && (rnd()%4!=0);{name}_b_ready=(cycle>=96 || {i}!=0) && (rnd()%4!=0);']
    for ch in range(channels):
     lines +=[f'mem_{ch}_ar_ready=rnd()%4!=0;mem_{ch}_aw_ready=rnd()%4!=0;mem_{ch}_w_ready=rnd()%4!=0;',f'mem_{ch}_r_valid=mrc[{ch}]>0;mem_{ch}_r_bits_id=marid[{ch}][mrh[{ch}]];',f'mem_{ch}_r_bits_data=(64\'({ch})<<56)|(64\'(marid[{ch}][mrh[{ch}]])<<32)|64\'(mrb[{ch}]);',f'mem_{ch}_r_bits_last=mrb[{ch}]==marlen[{ch}][mrh[{ch}]];',f'mem_{ch}_b_valid=(mwc[{ch}]>0)&&(wdone[{ch}]>0);mem_{ch}_b_bits_id=mawid[{ch}][mwh[{ch}]];']
    lines+=['#1;']+checks
    for i,name in enumerate(['loadmem','target']):
     lines +=[f'if({name}_ar_valid && !r_{name}_ar_ready)stalls++;',f'if({i}==0 && {name}_ar_valid && !r_{name}_ar_ready && reads[0][0]>=7)full_read_stalls++;',f'if({i}==0 && {name}_aw_valid && !r_{name}_aw_ready && writes[0][0]>=7)full_write_stalls++;',
      f'if({name}_ar_valid && r_{name}_ar_ready)begin reads[{i}][rid[{i}]]++;arsent[{i}]++;rp[{i}]=0;end',
      f'if({name}_aw_valid && r_{name}_aw_ready)begin writes[{i}][aid[{i}]]++;awsent[{i}]++;widq[{i}][wt[{i}]]=aid[{i}];wlenq[{i}][wt[{i}]]=alen[{i}];wt[{i}]=(wt[{i}]+1)%64;wc[{i}]++;ap[{i}]=0;end',
      f'if({name}_w_valid && r_{name}_w_ready)begin if({name}_w_bits_last)begin wh[{i}]=(wh[{i}]+1)%64;wc[{i}]--;wb[{i}]=0;end else wb[{i}]++;end',
      f'if(r_{name}_r_valid && {name}_r_ready && r_{name}_r_bits_last)begin if(reads[{i}][r_{name}_r_bits_id]<=0)$fatal(1,"read without request");reads[{i}][r_{name}_r_bits_id]--;rdone[{i}]++;end',
      f'if(r_{name}_b_valid && {name}_b_ready)begin if(writes[{i}][r_{name}_b_bits_id]<=0)$fatal(1,"write response without request");writes[{i}][r_{name}_b_bits_id]--;bdone[{i}]++;end']
    for ch in range(channels):
     lines +=[f'if(r_mem_{ch}_ar_valid && mem_{ch}_ar_ready)begin marid[{ch}][mrt[{ch}]]=r_mem_{ch}_ar_bits_id;marlen[{ch}][mrt[{ch}]]=r_mem_{ch}_ar_bits_len;mrt[{ch}]=(mrt[{ch}]+1)%64;mrc[{ch}]++;outar[{ch}]++;end',
      f'if(mem_{ch}_r_valid && r_mem_{ch}_r_ready)begin if(mem_{ch}_r_bits_last)begin mrh[{ch}]=(mrh[{ch}]+1)%64;mrc[{ch}]--;mrb[{ch}]=0;end else mrb[{ch}]++;end',
      f'if(r_mem_{ch}_aw_valid && mem_{ch}_aw_ready)begin mawid[{ch}][mwt[{ch}]]=r_mem_{ch}_aw_bits_id;mwt[{ch}]=(mwt[{ch}]+1)%64;mwc[{ch}]++;outaw[{ch}]++;end',
      f'if(r_mem_{ch}_w_valid && mem_{ch}_w_ready && r_mem_{ch}_w_bits_last)wdone[{ch}]++;',
      f'if(mem_{ch}_b_valid && r_mem_{ch}_b_ready)begin mwh[{ch}]=(mwh[{ch}]+1)%64;mwc[{ch}]--;wdone[{ch}]--;end']
    lines +=['#1;clock=1;#1;clock=0;#1;', 'end',r'''
    for(int i=0;i<2;i++)begin
      if(arsent[i]!=rdone[i] || awsent[i]!=bdone[i] || ap[i] || rp[i] || wc[i])$fatal(1,"undrained source %0d read=%0d/%0d write=%0d/%0d",i,rdone[i],arsent[i],bdone[i],awsent[i]);
      for(int j=0;j<16;j++)if(reads[i][j] || writes[i][j])$fatal(1,"outstanding ID");
      if(arsent[i]<200 || awsent[i]<200)$fatal(1,"insufficient source traffic");
      $display("source=%0d reads=%0d writes=%0d",i,arsent[i],awsent[i]);
    end
    for(int ch=0;ch<CH;ch++)begin
      if(mrc[ch] || mwc[ch] || wdone[ch])$fatal(1,"undrained memory");
      if(outar[ch]<200 || outaw[ch]<200)$fatal(1,"insufficient channel traffic");
      $display("channel=%0d reads=%0d writes=%0d",ch,outar[ch],outaw[ch]);
    end
    if(CH>1 && (full_read_stalls<10 || full_write_stalls<10))$fatal(1,"loadmem cap7 not exercised %0d %0d",full_read_stalls,full_write_stalls);
    $display("PASS legal channels=%0d flight=%0d cycles=8000 stalls=%0d cap7_read_stalls=%0d cap7_write_stalls=%0d",CH,FLIGHT,stalls,full_read_stalls,full_write_stalls);
    $finish;
    end
    endmodule
    ''']
    return "\n".join(lines)

def run(command,log,env,timeout=180):
    process=subprocess.run(list(map(str,command)),stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,env=env,timeout=timeout)
    log.write_text(process.stdout)
    if process.returncode:raise RuntimeError(str(log)+":\n"+process.stdout[-4000:])
    return process.stdout


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--native-test',type=Path)
    parser.add_argument('--firtool',type=Path)
    parser.add_argument('--production-sv',type=Path,
                        help='Replay the crossbar and queues extracted from final production RTL')
    parser.add_argument('--channels',type=int,choices=[1,2,3,4])
    parser.add_argument('--flight',type=int,choices=[1,2,7,8,32,64,65536])
    parser.add_argument('--flight-set',type=int,nargs='+',choices=[1,2,7,8,32,64,65536],default=[1,2])
    parser.add_argument('--channel-set',type=int,nargs='+',choices=[1,2,3,4],default=[1,2])
    parser.add_argument('--f1-geometry',action='store_true')
    parser.add_argument('--verilator',type=Path,required=True)
    parser.add_argument('--output-dir',type=Path,required=True)
    parser.add_argument('--reference-dir',type=Path,default=Path(__file__).parent/'Inputs/HostMemoryCrossbar')
    args=parser.parse_args();work=args.output_dir.resolve();work.mkdir(parents=True,exist_ok=True)
    if args.production_sv:
        if args.channels is None or args.flight is None or args.native_test or args.firtool:
            parser.error('--production-sv requires --channels/--flight and replaces --native-test/--firtool')
        production=args.production_sv.read_text()
        definitions={m[1]:m[0] for m in re.finditer(r'^module\s+(\w+)\b.*?^endmodule',production,re.M|re.S)}
        if 'GGHostMemoryCrossbar' not in definitions:raise RuntimeError('production crossbar module missing')
        # Production lowering may share RAM definitions across host helpers.
        # Follow actual instantiated module types instead of assuming a prefix.
        selected=set();pending=['GGHostMemoryCrossbar']
        while pending:
            name=pending.pop()
            if name in selected:continue
            selected.add(name)
            dependencies=re.findall(r'^\s*(\w+)\s+(?:#\s*\([^;]*?\)\s*)?\w+\s*\(',definitions[name],re.M)
            pending.extend(d for d in dependencies if d in definitions and d not in selected)
        production='\n\n'.join(definitions[n] for n in sorted(selected))+'\n'
        cases=[(args.channels,args.flight)]
    else:
        if not args.native_test or not args.firtool or args.channels or args.flight:
            parser.error('standalone replay requires --native-test/--firtool')
        cases=[(channels,flight) for channels in args.channel_set for flight in args.flight_set]
    metadata=json.loads((args.reference_dir/'provenance.json').read_text())
    for name,sha in metadata['fixtures'].items():
        if digest(args.reference_dir/name)!=sha:raise RuntimeError('modified reference fixture '+name)
    firesim=Path(__file__).resolve().parents[4]
    for name,sha in metadata['source_files'].items():
        if digest(firesim/name)!=sha:raise RuntimeError('Scala source changed; regenerate crossbar references: '+name)
    env=dict(os.environ);env['PATH']=str(args.verilator.resolve().parent)+':'+env['PATH']
    if not args.production_sv:run([args.native_test,work]+(['f1'] if args.f1_geometry else []),work/'unit.log',env)
    results=[]
    for channels,flight in cases:
        stem=work/f'native-{channels}ch-flight{flight}'
        native=stem.with_suffix('.sv');fir=stem.with_suffix('.mlir')
        if args.production_sv:native.write_text(production)
        else:run([args.firtool,'--format=mlir',fir,'--disable-all-randomization','--strip-debug-info','-o',native],stem.with_suffix('.lower.log'),env)
        fixture='one-channel.sv' if channels==1 else f'{["zero","one","two","three","four"][channels]}-channel-flight{flight}.sv'
        reference=args.reference_dir/fixture;text=reference.read_text()
        names=re.findall(r'^module\s+(\w+)',text,re.M);lookup={n:'Ref_'+n for n in names}
        text=re.sub(r'\b(?:'+'|'.join(map(re.escape,names))+r')\b',lambda m:lookup[m[0]],text)
        renamed=stem.with_suffix('.ref.sv');renamed.write_text(text)
        fields=ports(module(native.read_text(),'GGHostMemoryCrossbar'))
        if fields!=ports(module(text,'Ref_HostMemoryXbarReference')):raise RuntimeError('native/reference port mismatch')
        for mode,generator,cycles in [('stress',stress_testbench,12000),('legal',legal_testbench,8000)]:
            tb=stem.with_suffix('.'+mode+'.tb.sv');tb.write_text(generator(fields,channels,flight))
            obj=work/f'{mode}-obj-{channels}ch-flight{flight}'
            command=[args.verilator,'--binary','--timing','-Wno-fatal','-j','2','--top-module','tb','--Mdir',obj,native,renamed,tb]
            command.insert(3,'-DSYNTHESIS' if mode=='stress' else '--assert')
            run(command,stem.with_suffix('.'+mode+'.build.log'),env)
            output=run([obj/'Vtb'],stem.with_suffix('.'+mode+'.run.log'),env,90)
            if 'PASS' not in output:raise RuntimeError('missing replay completion')
            results.append({'channels':channels,'fased_flight':flight,'mode':mode,'cycles':cycles,
                'stdout':output,'compared_outputs':sum(d=='output' for d,_ in fields.values()),
                'sources':{str(p):digest(p) for p in [args.production_sv if args.production_sv else fir,native,reference,tb]}})
            print(output.strip(),flush=True)
    source=args.production_sv if args.production_sv else args.native_test
    (work/'verification.json').write_text(json.dumps({'passed':True,'cycles':sum(r['cycles'] for r in results),'rows':results,
        'sources':{str(Path(__file__).resolve()):digest(Path(__file__)),str(source.resolve()):digest(source)}},indent=2)+'\n')
    return 0


if __name__=='__main__':
    raise SystemExit(main())

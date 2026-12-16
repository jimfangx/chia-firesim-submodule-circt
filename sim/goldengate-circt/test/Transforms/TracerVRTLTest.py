#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare native TracerV token/trigger RTL with the real source bridge over MMIO."""
from pathlib import Path
import argparse, hashlib, json, os, re, subprocess
from HostMemoryCrossbarRTLTest import module, ports


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def bench(ref, engine, bank, retire):
    fields=ports(module(ref,'TracerVBridgeModule'))
    ef=ports(module(engine,'GGTracerVTokenEngine'))
    bf=ports(module(bank,'GGTracerVTriggerConfig'))
    lines=['module tb;','logic clock=0,reset=1;'];rb=[];eb=[];bb=[];checks=[]
    for n,(d,width) in fields.items():
        rb.append(f'.{n}({n})')
        if n not in ['clock','reset']:
            lines.append('logic '+(f'[{width-1}:0] ' if width>1 else '')+n+('=0;' if d=='input' else ';'))
    controls={'control_initDone':'refDUT.initDone','control_traceEnable':'refDUT.traceEnable',
              'control_trigger':'refDUT.trigger','control_tCycle':'refDUT.trace_cycle_counter'}
    for n,(d,width) in ef.items():
        if n in ['clock','reset']:v=n
        elif n=='stream_ready':v='streamToHostCPU_ready'
        elif n.startswith('control_') or d=='output':
            v='n_'+n
            lines.append('logic '+(f'[{width-1}:0] ' if width>1 else '')+v+';')
            expected=controls.get(n,n.replace('stream_','streamToHostCPU_'))
            checks.append(f'if({v}!=={expected})$fatal(1,"cycle=%0d {n} native=%h source=%h",cycles,{v},{expected});')
        else:
            assert n in fields,n
            assert fields[n]==(d,width),(n,fields[n],(d,width))
            v=n
        eb.append(f'.{n}({v})')
    for n,(d,width) in bf.items():
        if n in ['clock','reset']:v=n
        elif n.startswith('control_'):v='n_'+n
        elif n.startswith('trace_'):
            m=re.fullmatch(r'trace_(valid|iaddr|insn)(?:_(\d+))?',n);assert m,n
            lane=int(m[2] or 0);v=f'hPort_hBits_tiletrace_trace_retiredinsns_{lane}_{m[1]}'
            if m[1]=='valid':v=f'({v}&&!hPort_hBits_tiletrace_reset)'
        elif d=='output':v=''
        elif n=='mcr_wstrb':v='io_ctrl_w_bits_strb'
        else:
            m=re.fullmatch(r'mcr_(read|write)_(\d+)_(ready|valid|bits)',n);assert m,n
            signal=f'_crFile_io_mcr_write_{m[2]}_{m[3]}'
            v='refDUT.'+signal if m[1]=='write' and signal in ref else "32'b0" if width==32 else "1'b0"
        bb.append(f'.{n}({v})')
    for lane in range(retire):
        for kind in ['PC','Inst']:
            n=f'trigger{kind}ValVec_{lane}'
            checks.append(f'if(bank.{n}!==refDUT.{n})$fatal(1,"cycle=%0d {n} history",cycles);')
    lines+=['TracerVBridgeModule refDUT('+','.join(rb)+');',
            'GGTracerVTokenEngine dut('+','.join(eb)+');',
            'GGTracerVTriggerConfig bank('+','.join(bb)+');',
            f'localparam RETIRE={retire};',r'''
    longint unsigned seed=64'h5387a48d921ef468;
    function automatic longint unsigned rnd();seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;endfunction
    int cycles=0,packets=0,tokens=0,stalls=0,partial=0,zero_strobes=0;
    bit pending=0,consume,patterned=0,old_pc=0,old_insn=0;
    int pc_events=0,insn_events=0;
    task automatic tick();
      hPort_fromHost_hReady=(rnd()&3)!=0;
      streamToHostCPU_ready=(rnd()&3)!=0;
      if(!pending && (rnd()&3)!=0)begin
        pending=1;hPort_toHost_hValid=1;
        hPort_hBits_tiletrace_reset=(rnd()&31)==0;
    ''']
    for n,(d,width) in fields.items():
        if d=='input' and '_retiredinsns_' in n:
            value='patterned?((rnd()%3)==0?17:(rnd()&1)?23:39):rnd()' if n.endswith(('_iaddr','_insn')) else 'rnd()'
            lines.append(f'{n}={value};')
    lines += [r'''
      end
      #1;
    ''']+checks+[r'''
      consume=hPort_toHost_hValid&&hPort_toHost_hReady;
      packets+=!reset&&streamToHostCPU_valid&&streamToHostCPU_ready;
      tokens+=!reset&&consume;
      stalls+=!reset&&hPort_toHost_hValid&&!hPort_toHost_hReady;
      partial+=!reset&&streamToHostCPU_valid&&streamToHostCPU_ready&&!consume;
      pc_events+=(old_pc!=bank.triggerPCValVec_0);old_pc=bank.triggerPCValVec_0;
      insn_events+=(old_insn!=bank.triggerInstValVec_0);old_insn=bank.triggerInstValVec_0;
      #1;clock=1;#1;clock=0;#1;cycles++;
      if(consume || reset)begin pending=0;hPort_toHost_hValid=0;end
    endtask
    task automatic writeword(input int word,input logic[31:0] value);
      bit aw=0,wd=0,b=0,ca,cw,cb;int limit=0;
      io_ctrl_aw_bits_addr=word*4;io_ctrl_w_bits_data=value;io_ctrl_w_bits_strb=rnd()&15;
      zero_strobes+=(io_ctrl_w_bits_strb==0);
      while(!b)begin
        limit=limit+1;if(limit>64)$fatal(1,"MMIO stalled");
        io_ctrl_aw_valid=!aw;io_ctrl_w_valid=!wd;
        #1;ca=io_ctrl_aw_valid&&io_ctrl_aw_ready;cw=io_ctrl_w_valid&&io_ctrl_w_ready;cb=io_ctrl_b_valid&&io_ctrl_b_ready;
        tick();aw|=ca;wd|=cw;b|=cb;
      end
      io_ctrl_aw_valid=0;io_ctrl_w_valid=0;
    endtask
    int disabled_accepted=0;
    task automatic disabled_progress();
      writeword(0,1);writeword(1,0);writeword(14,0);
      hPort_toHost_hValid=1;hPort_fromHost_hReady=1;streamToHostCPU_ready=1;
      hPort_hBits_tiletrace_reset=0;
    ''']
    for lane in range(retire):
        lines.append(f'hPort_hBits_tiletrace_trace_retiredinsns_{lane}_valid=1;')
    lines += [r'''
      for(int sample=0;sample<24;sample++)begin
        #1;
    ''']+checks+[r'''
        if(sample>=4)disabled_accepted+=hPort_toHost_hReady;
        if(streamToHostCPU_valid)$fatal(1,"disabled tracing emitted a packet");
        #1;clock=1;#1;clock=0;#1;cycles++;
      end
      if(disabled_accepted!=20)$fatal(1,"disabled tracing stalled target tokens");
      pending=0;hPort_toHost_hValid=0;
    endtask
    initial begin
      io_ctrl_b_ready=1;io_ctrl_w_bits_last=1;
      // The first edge initializes synchronous state before checking outputs.
      #1;clock=1;#1;clock=0;#1;reset=0;
      disabled_progress();
      writeword(0,1);writeword(1,1);writeword(14,0);
      repeat(2400)tick();
      // Exercise every trigger register and selector while legal target tokens
      // remain held across partial arms, host stalls and MMIO updates.
      for(int round=0;round<180;round++)begin
        patterned=(round%3)==0;
        for(int word=2;word<14;word++)writeword(word,rnd());
        writeword(0,(round%5)!=0);writeword(1,(round%3)!=0);
        writeword(14,round%5);
        if(patterned)begin
          writeword(2,0);writeword(3,17);writeword(4,0);writeword(5,23);
          writeword(6,0);writeword(7,0);writeword(8,0);writeword(9,32'hffffffff);
          writeword(10,17);writeword(11,32'hffffffff);
          writeword(12,23);writeword(13,32'hffffffff);
          writeword(0,1);writeword(1,1);writeword(14,2+(round&1));
        end
        repeat(8)tick();
        if(round%17==0)begin reset=1;tick();reset=0;end
      end
      writeword(0,1);writeword(1,1);writeword(14,0);
      repeat(2400)tick();
      if(tokens<100 || packets<100 || stalls<100 || zero_strobes<100 || pc_events<10 || insn_events<10 || (RETIRE>7 && partial<100))$fatal(1,"missing coverage");
      $display("PASS TracerV retire=%0d cycles=%0d tokens=%0d packets=%0d stalls=%0d partial=%0d zero_strobes=%0d pc_events=%0d insn_events=%0d disabled_accepted=%0d",RETIRE,cycles,tokens,packets,stalls,partial,zero_strobes,pc_events,insn_events,disabled_accepted);
      $finish;
    end
endmodule
    ''']
    return '\n'.join(lines)


def main():
    p=argparse.ArgumentParser()
    p.add_argument('--native-test')
    p.add_argument('--firtool')
    p.add_argument('--production-sv',type=Path)
    p.add_argument('--engine-ordinal',type=int,default=0)
    p.add_argument('--verilator',required=True)
    p.add_argument('--reference-dir',type=Path,required=True)
    p.add_argument('--output-dir',type=Path,required=True)
    p.add_argument('--case',action='append')
    args=p.parse_args();w=args.output_dir.resolve();w.mkdir(parents=True,exist_ok=True)
    if args.production_sv:
        if not args.case or len(args.case)!=1 or args.native_test or args.firtool:
            p.error('Production replay requires one --case and replaces native-test/firtool')
    elif not args.native_test or not args.firtool:
        p.error('Standalone replay requires native-test/firtool')
    manifest=json.loads((args.reference_dir/'provenance.json').read_text());repo=Path(__file__).resolve().parents[6]
    for name,h in manifest['source_files'].items():
        if digest(repo/name)!=h:raise RuntimeError('Regenerate TracerV references: '+name)
    for name,h in manifest['fixtures'].items():
        if digest(args.reference_dir/name)!=h:raise RuntimeError('Changed reference '+name)
    env=dict(os.environ);env['PATH']=str(Path(args.verilator).resolve().parent)+os.pathsep+env.get('PATH','')
    rows=[]
    for case in manifest['cases']:
        name=Path(case['file']).stem
        if args.case and name not in args.case:continue
        out=w/name;out.mkdir(exist_ok=True);commands=[]
        def run(cmd,log):
            result=subprocess.run(list(map(str,cmd)),stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,env=env,timeout=240)
            (out/log).write_text(result.stdout);commands.append({'command':list(map(str,cmd)),'returncode':result.returncode})
            if result.returncode:raise RuntimeError(result.stdout[-6000:])
            return result.stdout
        if args.production_sv:
            production=args.production_sv.read_text()
            suffix='_'+str(args.engine_ordinal) if args.engine_ordinal else ''
            for m in ['GGTracerVTokenEngine','GGTracerVTriggerConfig']:
                body=module(production,m+suffix)
                (out/(m+'.sv')).write_text(re.sub(r'\b'+m+suffix+r'\b',m,body)+'\n')
        else:
            run([args.native_test,out,*case['parameters']],'native.log')
            for m in ['GGTracerVTokenEngine','GGTracerVTriggerConfig']:
                run([args.firtool,out/(m+'.mlir'),'--format=mlir','--disable-all-randomization','--strip-debug-info','-o',out/(m+'.sv')],m+'.log')
        ref=out/case['file'];ref.write_bytes((args.reference_dir/case['file']).read_bytes())
        engine=out/'GGTracerVTokenEngine.sv';bank=out/'GGTracerVTriggerConfig.sv';tb=out/'tb.sv'
        tb.write_text(bench(ref.read_text(),engine.read_text(),bank.read_text(),case['parameters'][0]))
        run([args.verilator,'--binary','--timing','--assert','-Wno-fatal','-j','2','--top-module','tb','--Mdir',out/'obj',ref,engine,bank,tb],'build.log')
        stdout=run([out/'obj/Vtb'],'replay.log');print(stdout,flush=True)
        cycles=int(re.search(r'cycles=(\d+)',stdout)[1])
        paths=[ref,engine,bank,tb]+([args.production_sv] if args.production_sv else [])
        rows.append({'case':case,'cycles':cycles,'stdout':stdout,'commands':commands,'sources':{str(f):digest(f) for f in paths}})
    if not rows:raise RuntimeError('no cases selected')
    (w/'verification.json').write_text(json.dumps({'passed':True,'cycles':sum(r['cycles'] for r in rows),'rows':rows},indent=2)+'\n')

if __name__=='__main__':main()

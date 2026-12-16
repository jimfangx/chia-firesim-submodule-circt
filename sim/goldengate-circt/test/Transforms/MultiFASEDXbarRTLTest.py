#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare all-source host crossbar RTL with the original AXI4Xbar source.

Legal traffic enables assertions and independent causal scoreboards. Randomized
stress checks every output on possibly illegal traffic with assertions disabled.
"""
from pathlib import Path
import argparse,gzip,hashlib,json,os,re
import HostMemoryCrossbarRTLTest as legacy

def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()

def ranges(count):
 sizes=[1]+[1<<[4,7,1,3][i%4] for i in range(count)]
 return sizes,[sum(s for j,s in enumerate(sizes) if s>size or (s==size and j>i)) for i,size in enumerate(sizes)]
def legal(fields,count,channels,*,target_id_bits=None,target_flights=None):
 names=['loadmem']+[f'target_{i}' for i in range(count)];ns=len(names)
 if target_id_bits is None:sizes,starts=ranges(count)
 else:
  assert len(target_id_bits)==count
  sizes=[1]+[1<<bits for bits in target_id_bits]
  starts=[sum(s for j,s in enumerate(sizes) if s>size or(s==size and j>i))for i,size in enumerate(sizes)]
 if target_flights is not None:assert len(target_flights)==count
 flights=[10]+(list(target_flights)if target_flights is not None else[[1,2,7,8][i%4] for i in range(count)])
 lines=['module tb;','logic clock=0,reset=1;'];nb=[];rb=[];checks=[]
 for n,(direction,width) in fields.items():
  wt=f'[{width-1}:0] ' if width>1 else ''
  if n in ['clock','reset']:nb.append(f'.{n}({n})');rb.append(f'.{n}({n})');continue
  if direction=='input':lines.append('logic '+wt+n+'=0;');nb.append(f'.{n}({n})');rb.append(f'.{n}({n})')
  else:lines.append('logic '+wt+'n_'+n+',r_'+n+';');nb.append(f'.{n}(n_{n})');rb.append(f'.{n}(r_{n})');checks.append(f'if(!reset && n_{n}!==r_{n})$fatal(1,"cycle=%0d {n}: native=%h ref=%h",cycle,n_{n},r_{n});')
 lines+=['GGHostMemoryCrossbar dut('+','.join(nb)+');','Ref_MultiFASEDXbarReference refDUT('+','.join(rb)+');',f'localparam NS={ns},CH={channels},Q=512,IQ=16;',"int sizes[NS]='{"+','.join(map(str,sizes))+"};", "int bases[NS]='{"+','.join(map(str,starts))+"};", "int flights[NS]='{"+','.join(map(str,flights))+"};",r'''
 longint unsigned seed=64'ha83176fcd9658230;
 function automatic longint unsigned rnd();seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;endfunction
 function automatic int source(int id);
  for(int i=0;i<NS;i++)if(id>=bases[i] && id<bases[i]+sizes[i])return i;
  $fatal(1,"unallocated host response ID %0d",id);return -1;
 endfunction
 function automatic longint unsigned readword(int gid,longint unsigned addr,int beat);
  return 64'hd800000000000000 ^ (64'(gid)<<40) ^ addr ^ (64'(beat)<<3);
 endfunction
 function automatic longint unsigned writeword(int src,int id,int seq,int beat);
  return 64'ha400000000000000 ^ (64'(src)<<48) ^ (64'(id)<<32) ^ (64'(seq)<<8) ^ 64'(beat);
 endfunction
 bit ap[NS],rp[NS];int aid[NS],rid[NS],alen[NS],rlen[NS],aseq[NS],rseq[NS];longint unsigned aa[NS],ra[NS];
 int reads[NS][128],writes[NS][128];
 int wh[NS],wt[NS],wc[NS],wb[NS],widq[NS][Q],wseq[NS][Q],wlen[NS][Q];
 // Independently accepted source requests, awaiting observation at host ports.
 longint unsigned ea[NS][128][IQ],er[NS][128][IQ],respaddr[NS][128][IQ];
 int eal[NS][128][IQ],erl[NS][128][IQ],resplen[NS][128][IQ];
 int eah[NS][128],eat[NS][128],eac[NS][128],erh[NS][128],ert[NS][128],erc[NS][128];
 int resph[NS][128],respt[NS][128],respb[NS][128];
 int mawid[CH][Q],mawlen[CH][Q],mawseq[CH][Q],mwh[CH],mwt[CH],mwc[CH],mww[CH],mwb[CH],wdone[CH];
 int marid[CH][Q],marlen[CH][Q],mrh[CH],mrt[CH],mrc[CH],mrb[CH];longint unsigned maraddr[CH][Q];
 int arsent[NS],awsent[NS],rdone[NS],bdone[NS],outar[CH],outaw[CH];
 int candidate,destination,src,lid,head,stalls,capread,capwrite,comparisons,reset_pending;
 initial begin
 #1;clock=1;#1;clock=0;#1;
 for(int cycle=0;cycle<64000;cycle++)begin
  reset=cycle==7000 || cycle==16000;
  if(reset)begin
   for(int i=0;i<NS;i++)begin
    if(wc[i] || ap[i] || rp[i])reset_pending++;
    ap[i]=0;rp[i]=0;wh[i]=0;wt[i]=0;wc[i]=0;wb[i]=0;aseq[i]=0;rseq[i]=0;
    arsent[i]=0;awsent[i]=0;rdone[i]=0;bdone[i]=0;
    for(int id=0;id<128;id++)begin
     reads[i][id]=0;writes[i][id]=0;eah[i][id]=0;eat[i][id]=0;eac[i][id]=0;
     erh[i][id]=0;ert[i][id]=0;erc[i][id]=0;resph[i][id]=0;respt[i][id]=0;respb[i][id]=0;
    end
   end
   for(int ch=0;ch<CH;ch++)begin
    mwh[ch]=0;mwt[ch]=0;mwc[ch]=0;mww[ch]=0;mwb[ch]=0;wdone[ch]=0;
    mrh[ch]=0;mrt[ch]=0;mrc[ch]=0;mrb[ch]=0;outar[ch]=0;outaw[ch]=0;
   end
  end
  for(int i=0;i<NS;i++)begin
   if(!ap[i] && !reset && cycle<62000 && (cycle<96 || (rnd()&1)))begin
    candidate=(i==0 || cycle<96)?0:((rnd()&1)?sizes[i]-1:0);
    if(writes[i][candidate]<flights[i] && wc[i]<Q-2)begin
     ap[i]=1;aid[i]=candidate;alen[i]=rnd()%4;aseq[i]++;
     destination=cycle<96?i%CH:rnd()%CH;aa[i]=(64'(destination)<<34)|(64'(aseq[i])<<6);
    end
   end
   if(!rp[i] && !reset && cycle<62000 && (cycle<96 || (rnd()&1)))begin
    candidate=(i==0 || cycle<96)?0:((rnd()&1)?sizes[i]-1:0);
    if(reads[i][candidate]<flights[i])begin
     rp[i]=1;rid[i]=candidate;rlen[i]=rnd()%4;rseq[i]++;
     destination=cycle<96?i%CH:rnd()%CH;ra[i]=(64'(destination)<<34)|(64'(rseq[i])<<6);
    end
   end
  end
 ''']
 for i,name in enumerate(names):
  for ch,pending,ident,addr,length in [('aw','ap','aid','aa','alen'),('ar','rp','rid','ra','rlen')]:
   lines +=[f'{name}_{ch}_valid={pending}[{i}];{name}_{ch}_bits_id={ident}[{i}];{name}_{ch}_bits_addr={addr}[{i}];{name}_{ch}_bits_len={length}[{i}];{name}_{ch}_bits_size=3;{name}_{ch}_bits_burst=1;',f'{name}_{ch}_bits_qos=4\'({i});{name}_{ch}_bits_prot=3\'({i});{name}_{ch}_bits_cache=4\'({i}+1);{name}_{ch}_bits_lock={i%2};']
  lines +=[f'{name}_w_valid=wc[{i}]>0;{name}_w_bits_data=writeword({i},widq[{i}][wh[{i}]],wseq[{i}][wh[{i}]],wb[{i}]);{name}_w_bits_strb=8\'(255 ^ wb[{i}]);{name}_w_bits_last=wb[{i}]==wlen[{i}][wh[{i}]];',f'{name}_r_ready=(cycle>=96 || {i}!=0) && rnd()%4!=0;{name}_b_ready=(cycle>=96 || {i}!=0) && rnd()%4!=0;']
 for ch in range(channels):
  lines +=[f'mem_{ch}_ar_ready=mrc[{ch}]<Q-2 && rnd()%4!=0;mem_{ch}_aw_ready=mwc[{ch}]<Q-2 && rnd()%4!=0;mem_{ch}_w_ready=mwc[{ch}]>wdone[{ch}] && rnd()%4!=0;',f'mem_{ch}_r_valid=mrc[{ch}]>0;mem_{ch}_r_bits_id=marid[{ch}][mrh[{ch}]];mem_{ch}_r_bits_data=readword(marid[{ch}][mrh[{ch}]],maraddr[{ch}][mrh[{ch}]],mrb[{ch}]);mem_{ch}_r_bits_resp=2\'(marid[{ch}][mrh[{ch}]]);mem_{ch}_r_bits_last=mrb[{ch}]==marlen[{ch}][mrh[{ch}]];',f'mem_{ch}_b_valid=wdone[{ch}]>0;mem_{ch}_b_bits_id=mawid[{ch}][mwh[{ch}]];mem_{ch}_b_bits_resp=2\'(mawid[{ch}][mwh[{ch}]]);']
 lines+=['#1;']+checks+['if(!reset)begin comparisons++;']
 for i,name in enumerate(names):
  lines +=[f'if({name}_ar_valid && !r_{name}_ar_ready)stalls++;',f'if({i}==0 && {name}_ar_valid && !r_{name}_ar_ready && reads[0][0]>=7)capread++;',f'if({i}==0 && {name}_aw_valid && !r_{name}_aw_ready && writes[0][0]>=7)capwrite++;',f'''if({name}_ar_valid && r_{name}_ar_ready)begin
   lid=rid[{i}];head=ert[{i}][lid];if(erc[{i}][lid]>=IQ-1)$fatal(1,"AR ledger overflow");
   er[{i}][lid][head]=ra[{i}];erl[{i}][lid][head]=rlen[{i}];ert[{i}][lid]=(head+1)%IQ;erc[{i}][lid]++;
   head=respt[{i}][lid];respaddr[{i}][lid][head]=ra[{i}];resplen[{i}][lid][head]=rlen[{i}];respt[{i}][lid]=(head+1)%IQ;
   reads[{i}][lid]++;arsent[{i}]++;rp[{i}]=0;end''',f'''if({name}_aw_valid && r_{name}_aw_ready)begin
   lid=aid[{i}];head=eat[{i}][lid];if(eac[{i}][lid]>=IQ-1)$fatal(1,"AW ledger overflow");
   ea[{i}][lid][head]=aa[{i}];eal[{i}][lid][head]=alen[{i}];eat[{i}][lid]=(head+1)%IQ;eac[{i}][lid]++;
   writes[{i}][lid]++;awsent[{i}]++;widq[{i}][wt[{i}]]=lid;wseq[{i}][wt[{i}]]=aseq[{i}];wlen[{i}][wt[{i}]]=alen[{i}];wt[{i}]=(wt[{i}]+1)%Q;wc[{i}]++;ap[{i}]=0;end''',f'''if({name}_w_valid && r_{name}_w_ready)begin
   if({name}_w_bits_last)begin wh[{i}]=(wh[{i}]+1)%Q;wc[{i}]--;wb[{i}]=0;end else wb[{i}]++;end''',f'''if(r_{name}_r_valid && {name}_r_ready)begin
   lid=r_{name}_r_bits_id;head=resph[{i}][lid];
   if(reads[{i}][lid]<=0 || r_{name}_r_bits_data!=readword(bases[{i}]|lid,respaddr[{i}][lid][head],respb[{i}][lid]) ||
      r_{name}_r_bits_last!=(respb[{i}][lid]==resplen[{i}][lid][head]) || r_{name}_r_bits_resp!=2'(bases[{i}]|lid))$fatal(1,"source {i} wrong read ID/data/last/resp");
   if(r_{name}_r_bits_last)begin reads[{i}][lid]--;rdone[{i}]++;resph[{i}][lid]=(head+1)%IQ;respb[{i}][lid]=0;end else respb[{i}][lid]++;
   end''',f'''if(r_{name}_b_valid && {name}_b_ready)begin
   lid=r_{name}_b_bits_id;if(writes[{i}][lid]<=0 || r_{name}_b_bits_resp!=2'(bases[{i}]|lid))$fatal(1,"source {i} wrong B ID/resp");writes[{i}][lid]--;bdone[{i}]++;end''']
 for ch in range(channels):
  lines +=[f'''if(r_mem_{ch}_ar_valid && mem_{ch}_ar_ready)begin
   src=source(r_mem_{ch}_ar_bits_id);lid=r_mem_{ch}_ar_bits_id-bases[src];head=erh[src][lid];
   if(erc[src][lid]<=0 || (er[src][lid][head]>>34)!={ch} || r_mem_{ch}_ar_bits_addr!=34'(er[src][lid][head]) || r_mem_{ch}_ar_bits_len!=erl[src][lid][head] || r_mem_{ch}_ar_bits_size!=3 || r_mem_{ch}_ar_bits_burst!=1 || r_mem_{ch}_ar_bits_qos!=4'(src) || r_mem_{ch}_ar_bits_cache!=4'(src+1) || r_mem_{ch}_ar_bits_prot!=3'(src) || r_mem_{ch}_ar_bits_lock!=1'(src))$fatal(1,"host {ch} wrong AR");
   erh[src][lid]=(head+1)%IQ;erc[src][lid]--;
   marid[{ch}][mrt[{ch}]]=r_mem_{ch}_ar_bits_id;marlen[{ch}][mrt[{ch}]]=r_mem_{ch}_ar_bits_len;maraddr[{ch}][mrt[{ch}]]=(64'({ch})<<34)|64'(r_mem_{ch}_ar_bits_addr);mrt[{ch}]=(mrt[{ch}]+1)%Q;mrc[{ch}]++;outar[{ch}]++;end''',f'''if(mem_{ch}_r_valid && r_mem_{ch}_r_ready)begin
   if(mem_{ch}_r_bits_last)begin mrh[{ch}]=(mrh[{ch}]+1)%Q;mrc[{ch}]--;mrb[{ch}]=0;end else mrb[{ch}]++;end''',f'''if(r_mem_{ch}_aw_valid && mem_{ch}_aw_ready)begin
   src=source(r_mem_{ch}_aw_bits_id);lid=r_mem_{ch}_aw_bits_id-bases[src];head=eah[src][lid];
   if(eac[src][lid]<=0 || (ea[src][lid][head]>>34)!={ch} || r_mem_{ch}_aw_bits_addr!=34'(ea[src][lid][head]) || r_mem_{ch}_aw_bits_len!=eal[src][lid][head] || r_mem_{ch}_aw_bits_size!=3 || r_mem_{ch}_aw_bits_burst!=1 || r_mem_{ch}_aw_bits_qos!=4'(src) || r_mem_{ch}_aw_bits_cache!=4'(src+1) || r_mem_{ch}_aw_bits_prot!=3'(src) || r_mem_{ch}_aw_bits_lock!=1'(src))$fatal(1,"host {ch} wrong AW");
   eah[src][lid]=(head+1)%IQ;eac[src][lid]--;
   mawid[{ch}][mwt[{ch}]]=r_mem_{ch}_aw_bits_id;mawlen[{ch}][mwt[{ch}]]=r_mem_{ch}_aw_bits_len;mawseq[{ch}][mwt[{ch}]]=int'(ea[src][lid][head] & ((64'h1<<34)-1))>>6;mwt[{ch}]=(mwt[{ch}]+1)%Q;mwc[{ch}]++;outaw[{ch}]++;end''',f'''if(r_mem_{ch}_w_valid && mem_{ch}_w_ready)begin
   head=mww[{ch}];src=source(mawid[{ch}][head]);lid=mawid[{ch}][head]-bases[src];
   if(r_mem_{ch}_w_bits_data!=writeword(src,lid,mawseq[{ch}][head],mwb[{ch}]) || r_mem_{ch}_w_bits_strb!=8'(255 ^ mwb[{ch}]) || r_mem_{ch}_w_bits_last!=(mwb[{ch}]==mawlen[{ch}][head]))$fatal(1,"host {ch} wrong W data/strobe/last or AW/W pairing");
   if(r_mem_{ch}_w_bits_last)begin wdone[{ch}]++;mww[{ch}]=(head+1)%Q;mwb[{ch}]=0;end else mwb[{ch}]++;end''',f'''if(mem_{ch}_b_valid && r_mem_{ch}_b_ready)begin
   mwh[{ch}]=(mwh[{ch}]+1)%Q;mwc[{ch}]--;wdone[{ch}]--;end''']
 lines+=['end','#1;clock=1;#1;clock=0;#1;','end',r'''
 for(int i=0;i<NS;i++)begin
  if(arsent[i]!=rdone[i] || awsent[i]!=bdone[i] || ap[i] || rp[i] || wc[i])$fatal(1,"undrained source %0d",i);
  for(int id=0;id<128;id++)if(reads[i][id] || writes[i][id] || erc[i][id] || eac[i][id])$fatal(1,"outstanding ID ledger");
  if(arsent[i]<100 || awsent[i]<100)$fatal(1,"insufficient source traffic");
  $display("source=%0d reads=%0d writes=%0d",i,arsent[i],awsent[i]);
 end
 for(int ch=0;ch<CH;ch++)begin
  if(mrc[ch] || mwc[ch] || wdone[ch])$fatal(1,"undrained host");
  if(outar[ch]<100 || outaw[ch]<100)$fatal(1,"insufficient host traffic");
 end
 if(CH>1 && (capread<10 || capwrite<10))$fatal(1,"LoadMem cap7 unexercised");
 if(reset_pending<2)$fatal(1,"resets with pending traffic unexercised");
 $display("PASS legal models=%0d channels=%0d comparisons=%0d simulation=64000 stalls=%0d capread=%0d capwrite=%0d reset_pending=%0d",NS-1,CH,comparisons,stalls,capread,capwrite,reset_pending);
 $finish;end
 endmodule
 '''];return '\n'.join(lines)

def main():
 parser=argparse.ArgumentParser(description=__doc__)
 for name in ['native-test','firtool','verilator','output-dir']:parser.add_argument('--'+name,type=Path,required=True)
 parser.add_argument('--reference-dir',type=Path,default=Path(__file__).parent/'Inputs/MultiFASEDXbar')
 parser.add_argument('--case',nargs=2,type=int,action='append',metavar=('MODELS','CHANNELS'))
 args=parser.parse_args();work=args.output_dir.resolve();work.mkdir(parents=True,exist_ok=True)
 cases=args.case or [(1,1),(2,1),(4,1),(8,1),(2,2),(4,2),(4,3),(8,4)]
 metadata=json.loads((args.reference_dir/'provenance.json').read_text())
 references={(r['models'],r['channels']):r for r in metadata['oracles']}
 root=Path(__file__).resolve().parents[6]
 for name,h in metadata['source_sha256'].items():
  if sha(root/name)!=h:raise RuntimeError('original source changed; regenerate references: '+name)
 native_hash=sha(args.native_test);results=[];env=dict(os.environ)
 for count,channels in cases:
  ref=references[count,channels];out=work/f'count{count}-{channels}ch';out.mkdir(parents=True,exist_ok=True)
  native=out/'native.sv';ir=out/'native.mlir';reference=args.reference_dir/ref['file'];renamed=out/'reference.sv'
  if sha(reference)!=ref['sha256']:raise RuntimeError('modified original reference '+str(reference))
  raw=gzip.decompress(reference.read_bytes())
  if hashlib.sha256(raw).hexdigest()!=ref['uncompressed_sha256']:raise RuntimeError('reference decompression hash differs')
  export=[args.native_test,'--multi',ir,count,channels]
  legacy.run(export,out/'export.log',env,300)
  lowering=[args.firtool,'--format=mlir',ir,'--disable-all-randomization','--strip-debug-info','-o',native]
  legacy.run(lowering,out/'lower.log',env,300)
  text=raw.decode();names=re.findall(r'^module\s+(\w+)',text,re.M)
  text=re.sub(r'\b(?:'+'|'.join(map(re.escape,names))+r')\b',lambda m:'Ref_'+m[0],text);renamed.write_text(text)
  fields=legacy.ports(legacy.module(native.read_text(),'GGHostMemoryCrossbar'))
  if fields!=legacy.ports(legacy.module(text,'Ref_MultiFASEDXbarReference')):raise RuntimeError('native/reference port contract differs')
  for mode in ['stress','legal']:
   tb=out/(mode+'.tb.sv')
   tb.write_text(legacy.stress_testbench(fields,channels,0).replace('Ref_HostMemoryXbarReference','Ref_MultiFASEDXbarReference') if mode=='stress' else legal(fields,count,channels))
   obj=out/(mode+'-obj');command=[args.verilator,'--binary','--timing','-DSYNTHESIS' if mode=='stress' else '--assert','-Wno-fatal','-j','2','--top-module','tb','--Mdir',obj,native,renamed,tb]
   legacy.run(command,out/(mode+'.build.log'),env,600)
   stdout=legacy.run([obj/'Vtb'],out/(mode+'.run.log'),env,180)
   if 'PASS' not in stdout:raise RuntimeError('missing replay completion')
   row={'models':count,'channels':channels,'mode':mode,'simulation_cycles':12000 if mode=='stress' else 64000,'comparison_cycles':12000 if mode=='stress' else 63998,'stdout':stdout,'native_builder_sha256':native_hash,'commands':[list(map(str,c)) for c in [export,lowering,command,[obj/'Vtb']]],'sha256':{str(p):sha(p) for p in [ir,native,reference,renamed,tb,out/(mode+'.run.log')]}}
   results.append(row);(out/(mode+'-verification.json')).write_text(json.dumps({'passed':True,**row},indent=2)+'\n');print(count,channels,mode,stdout.strip(),flush=True)
 record={'passed':True,'cases':results,'source_case_count':len(cases),'comparison_contract':'Legal traffic compares every output continuously outside the two synchronous reset cycles, including invalid payloads and stalls; assertions enabled. Causal ledgers independently check full-width ID allocation, channel/address/control routing, AW/W data and strobes, and read/B payloads with complete drain. Stress compares every output, including reset, on randomized possibly illegal traffic with assertions disabled.','source_scope':metadata['source_scope'],'simulation_cycles':sum(r['simulation_cycles'] for r in results),'comparison_cycles':sum(r['comparison_cycles'] for r in results),'evidence_sha256':{str(p):sha(p) for p in [Path(__file__),Path(legacy.__file__),args.native_test,args.reference_dir/'provenance.json']}}
 (work/'verification.json').write_text(json.dumps(record,indent=2)+'\n')
 return 0

if __name__=='__main__':raise SystemExit(main())

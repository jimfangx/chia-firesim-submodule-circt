#!/usr/bin/env python3
"""Compare native banked LLCs with unchanged upstream RTL.

Traffic and delayed memory completions are generated independently of internal
cache state. Compare every public output before and after edges, including
stalls and invalid payloads. Reset cancels external ledgers; RAM persists.
Verilator initializes unreset state/RAM to zero.
"""
from pathlib import Path
import argparse, hashlib, json, os, re
import HostMemoryCrossbarRTLTest as common

def sha(path):
    h=hashlib.sha256()
    with Path(path).open('rb') as stream:
        for data in iter(lambda:stream.read(1024*1024),b''):h.update(data)
    return h.hexdigest()

def bench(fields,banks,addr,ids,sets):
    lines=['module tb;','logic clock=0,reset=1;'];native=[];reference=[];checks=[]
    for name,(direction,width) in fields.items():
        signal=name if direction=='input' else 'n_'+name
        if name not in ['clock','reset']:
            ty=f'[{width-1}:0] ' if width>1 else ''
            lines.append('logic '+ty+signal+('=0;' if direction=='input' else ';'))
            if direction=='output':
                lines.append('logic '+ty+'r_'+name+';')
                checks.append(f'if(n_{name}!==r_{name})$fatal(1,"cycle=%0d {name} native=%h source=%h",cycle,n_{name},r_{name});')
        native.append(f'.{name}({signal})')
        reference.append(f'.{name if name in ["clock","reset"] else "io_"+name}({name if direction=="input" else "r_"+name})')
    lines+=['GGFASEDLLCModel dut('+','.join(native)+');',
            'Ref_BankedLLCReference oracle('+','.join(reference)+');',
            f'localparam IDS={1<<ids},BANKS={banks},MIDS={banks*8},BB={banks.bit_length()-1},ADDR={addr},MAXSET={sets.bit_length()-1},Q=256;',
            '''longint unsigned seed=64'hadc92431b86f0103;
function automatic longint unsigned rnd();seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;endfunction
int cycle,phase,pos,kind[IDS],expectedLen[IDS];bit accepted[IDS];
bit ap,wp,dp,mp,bp;int aid,wid,alen,wlen,mbid,brid;longint unsigned aa,wa;
int wh,wt,wc,wbeat,wids[Q],wlens[Q];
int mh,mt,mc,mbeat,mids[Q],mlens[Q];
bit mr[MIDS],mw[MIDS],bc[MIDS];int dueR[MIDS],dueB[MIDS];
int issuedR,issuedW,doneR,doneW,cancelled,memReads,memWrites,drains;
int stalledTargetR,stalledTargetB,stalledAR,stalledAW,stalledW,hostStalls,resetsPending;
int otherBankReadsBeforeW,maxOutstanding;
function automatic int freeID();
  int start;start=int'(rnd()%IDS);
  for(int j=0;j<IDS;j++)if(kind[(start+j)%IDS]==0)return (start+j)%IDS;
  return -1;
endfunction
function automatic longint unsigned address(int bank);
  longint unsigned tag,idx;
  tag=rnd()%12;idx=rnd()%((64'(1)<<setBits));
  if(rnd()%5==0)idx=(64'(1)<<setBits)-1;
  return (((tag<<(int'(setBits)+BB))|(idx<<BB)|64'(bank))<<blockBits)|
         (rnd()%3==0?(64'(1)<<(ADDR-1)):0);
endfunction
function automatic int outstanding();
  int total;total=0;for(int i=0;i<IDS;i++)if(kind[i]!=0)total++;
  for(int i=0;i<MIDS;i++)if(mr[i]||mw[i]||bc[i])total++;
  return total+wc+mc;
endfunction
task automatic clearLedger();
  if(outstanding()>0)resetsPending++;
  for(int i=0;i<IDS;i++)begin if(kind[i]!=0)cancelled++;kind[i]=0;accepted[i]=0;end
  for(int i=0;i<MIDS;i++)begin mr[i]=0;mw[i]=0;bc[i]=0;end
  wh=0;wt=0;wc=0;wbeat=0;mh=0;mt=0;mc=0;mbeat=0;
  ap=0;wp=0;dp=0;mp=0;bp=0;
endtask
task automatic compareOutputs();
'''+'\n'.join(checks)+'''
endtask
task automatic stimulate();
  int id,bank;
  reset=pos<4||(pos>=4000&&pos<4003);
  targetFire=reset?(pos!=4000):((cycle%113)<7?0:rnd()%5!=0);
  wayBits=phase==0?0:phase==1?3:2;
  setBits=phase==0?0:phase==1?3:MAXSET;
  blockBits=phase==0?4:phase==1?5:7;
  activeMSHRs=phase==0?1:phase==1?8:4;
  arValid=0;awValid=0;wValid=0;memRValid=0;memBValid=0;
  rRespReady=(pos<200||pos>=12000)?1:rnd()%4!=0;
  wRespReady=pos>=12000?1:rnd()%4!=0;
  memArReady=pos>=12000?1:rnd()%4!=0;
  memAwReady=pos>=12000?1:rnd()%4!=0;
  memWReady=pos>=12000?1:rnd()%4!=0;
  if(!reset)begin
    if(pos<12000&&!ap&&rnd()%3!=0)begin
      id=freeID();if(id>=0)begin
        kind[id]=1;accepted[id]=0;aid=id;alen=int'(rnd()%2);expectedLen[id]=alen;
        bank=(pos<100)?1:int'(rnd()%BANKS);aa=address(bank);ap=1;
      end
    end
    if(pos<12000&&!wp&&rnd()%3==0)begin
      id=freeID();if(id>=0)begin
        kind[id]=2;accepted[id]=0;wid=id;wlen=rnd()%2==0?0:(1<<(int'(blockBits)-3))-1;
        bank=(pos<100)?0:int'(rnd()%BANKS);wa=address(bank);wp=1;
      end
    end
    if(wc>0&&!dp&&pos>=160&&rnd()%4!=0)dp=1;
    arValid=ap;arId=aid;arLen=alen;arAddr=aa;
    awValid=wp;awId=wid;awLen=wlen;awAddr=wa;
    wValid=dp;wLast=wc>0&&wbeat==wlens[wh];
    if(!mp)for(int i=0;i<MIDS;i++)if(!mp&&mr[i]&&cycle>=dueR[i])begin mp=1;brid=i;end
    if(!bp)for(int i=0;i<MIDS;i++)if(!bp&&bc[i]&&cycle>=dueB[i])begin bp=1;mbid=i;end
    memRValid=mp;memRId=brid;memBValid=bp;memBId=mbid;
  end
endtask
task automatic observe();
  int id;
  if(!targetFire)hostStalls++;
  if(reset)begin if(targetFire)clearLedger();end
  else if(targetFire)begin
    if(arValid&&!n_arReady)stalledAR++;
    if(awValid&&!n_awReady)stalledAW++;
    if(wValid&&!n_wReady)stalledW++;
    if(n_rRespValid&&!rRespReady)stalledTargetR++;
    if(n_wRespValid&&!wRespReady)stalledTargetB++;
    if(arValid&&n_arReady)begin
      if(kind[aid]!=1||accepted[aid])$fatal(1,"duplicate target AR");
      accepted[aid]=1;ap=0;issuedR++;
    end
    if(awValid&&n_awReady)begin
      if(kind[wid]!=2||accepted[wid]||wc>=Q-1)$fatal(1,"duplicate target AW or W ledger full");
      accepted[wid]=1;wp=0;wids[wt]=wid;wlens[wt]=wlen;wt=(wt+1)%Q;wc++;issuedW++;
    end
    if(wValid&&n_wReady)begin
      if(wc==0)$fatal(1,"target W without AW");
      if(wLast)begin wh=(wh+1)%Q;wc--;wbeat=0;end else wbeat++;
      dp=0;
    end
    if(n_rRespValid&&rRespReady)begin
      id=int'(n_rRespId);
      if(id>=IDS||kind[id]!=1||!accepted[id]||int'(n_rRespLen)!=expectedLen[id])$fatal(1,"lost/corrupted target read response");
      kind[id]=0;accepted[id]=0;doneR++;
      if(pos<160)otherBankReadsBeforeW++;
    end
    if(n_wRespValid&&wRespReady)begin
      id=int'(n_wRespId);if(id>=IDS||kind[id]!=2||!accepted[id])$fatal(1,"lost/corrupted target write response");
      kind[id]=0;accepted[id]=0;doneW++;
    end
    if(memRValid&&n_memRReady)begin
      if(!mr[brid])$fatal(1,"unsolicited backing read completion");mr[brid]=0;mp=0;
    end
    if(memBValid&&n_memBReady)begin
      if(!bc[mbid])$fatal(1,"unsolicited backing write completion");bc[mbid]=0;mw[mbid]=0;bp=0;
    end
    if(n_memArValid&&memArReady)begin
      id=int'(n_memArId);if(id>=MIDS||mr[id])$fatal(1,"backing AR ID overlap/out of range");
      if((64'(n_memArAddr)&((64'(1)<<blockBits)-1))!=0)$fatal(1,"unaligned physical refill address");
      mr[id]=1;dueR[id]=cycle+3+int'(rnd()%17);memReads++;
    end
    if(n_memAwValid&&memAwReady)begin
      id=int'(n_memAwId);if(id>=MIDS||mw[id]||mc>=Q-1)$fatal(1,"backing AW ID overlap/out of range");
      if((64'(n_memAwAddr)&((64'(1)<<blockBits)-1))!=0)$fatal(1,"unaligned physical writeback address");
      mw[id]=1;mids[mt]=id;mlens[mt]=int'(n_memAwLen);mt=(mt+1)%Q;mc++;memWrites++;
    end
    if(n_memWValid&&memWReady)begin
      if(mc==0||n_memWLast!=(mbeat==mlens[mh]))$fatal(1,"backing W lost AW grant order/length");
      if(n_memWLast)begin id=mids[mh];bc[id]=1;dueB[id]=cycle+2+int'(rnd()%11);mh=(mh+1)%Q;mc--;mbeat=0;end
      else mbeat++;
    end
    if(outstanding()>maxOutstanding)maxOutstanding=outstanding();
  end
endtask
initial begin
  clearLedger();
  for(phase=0;phase<3;phase++)begin
    for(pos=0;pos<15000;pos++)begin
      clock=0;stimulate();#1;compareOutputs();observe();clock=1;#1;compareOutputs();clock=0;#1;cycle++;
    end
    if(outstanding()!=0||ap||wp||dp||mp||bp)$fatal(1,"phase%0d failed to drain outstanding=%0d",phase,outstanding());
    drains++;
  end
  if(doneR<100||doneW<100||memReads<100||memWrites<10||otherBankReadsBeforeW==0||
     stalledTargetR==0||stalledTargetB==0||stalledAR==0||stalledAW==0||hostStalls==0||resetsPending==0)
    $fatal(1,"insufficient traffic, contention, reset or cross-bank forward progress coverage");
  $display("PASS banked LLC banks=%0d cycles=%0d comparisons=%0d reads=%0d writes=%0d memAR=%0d memAW=%0d drains=%0d earlyOtherBank=%0d outstanding=%0d hostStalls=%0d resetPending=%0d",BANKS,cycle,cycle*2,doneR,doneW,memReads,memWrites,drains,otherBankReadsBeforeW,maxOutstanding,hostStalls,resetsPending);
  $finish;
end
endmodule
''']
    return '\n'.join(lines)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ['native-test','firtool','verilator','reference','output']:parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--banks',type=int,required=True);parser.add_argument('--sets',type=int,required=True)
    parser.add_argument('--addr-bits',type=int,default=35);parser.add_argument('--id-bits',type=int,default=4)
    args=parser.parse_args();out=args.output.resolve();out.mkdir(parents=True,exist_ok=True);env=dict(os.environ)
    inputs={str(p):sha(p)for p in [args.native_test,args.firtool,args.verilator,args.reference,Path(__file__)]}
    ir=out/'native.mlir';native=out/'native.sv';ref=out/'reference.sv';tb=out/'tb.sv'
    export=list(map(str,[args.native_test,'--export',ir,args.banks,args.sets,args.addr_bits,args.id_bits]))
    common.run(export,out/'export.log',env,300)
    lowering=list(map(str,[args.firtool,'--format=mlir',ir,'--disable-all-randomization','--strip-debug-info','-o',native]))
    common.run(lowering,out/'lower.log',env,300)
    text=args.reference.read_text();names=re.findall(r'^module\s+(\w+)',text,re.M)
    text=re.sub(r'\b(?:'+'|'.join(map(re.escape,names))+r')\b',lambda m:'Ref_'+m[0],text);ref.write_text(text)
    source=common.ports(re.sub(r'//[^\n]*','',common.module(text,'Ref_BankedLLCReference')))
    fields={name if name in ['clock','reset'] else name.removeprefix('io_'):shape for name,shape in source.items()}
    actual=common.ports(common.module(native.read_text(),'GGFASEDLLCModel'))
    for name,shape in fields.items():
        if actual.get(name)!=shape:raise RuntimeError('native/reference public port differs: '+name)
    tb.write_text(bench(fields,args.banks,args.addr_bits,args.id_bits,args.sets))
    obj=out/'obj';build=list(map(str,[args.verilator,'--binary','--timing','--assert','-Wno-fatal','-j','2','--top-module','tb','--Mdir',obj,native,ref,tb]))
    common.run(build,out/'build.log',env,900)
    binary_hash=sha(obj/'Vtb')
    result=common.run([str(obj/'Vtb')],out/'run.log',env,240)
    if sha(obj/'Vtb')!=binary_hash:raise RuntimeError('simulation executable changed')
    if 'PASS banked LLC' not in result:raise RuntimeError('missing complete comparison')
    for p,h in inputs.items():
        if sha(p)!=h:raise RuntimeError('test input changed: '+p)
    proof={'passed':True,'banks':args.banks,'sets':args.sets,'addr_bits':args.addr_bits,'id_bits':args.id_bits,
        'commands':[export,lowering,build,[str(obj/'Vtb')]],'input_sha256':inputs,
        'artifacts':{str(p):sha(p)for p in [ir,native,ref,tb,obj/'Vtb',out/'run.log']},
        'simulation_executable_before_sha256':binary_hash,'simulation_cycles':45000,'comparison_samples':90000,'stdout':result,
        'assumptions':'Two-state initial zero state/RAM; reset cancels pending external traffic; runtime settings change at drained phase boundaries. Full original banked source; public outputs checked even while invalid/stalled.'}
    (out/'verification.json').write_text(json.dumps(proof,indent=2)+'\n');print(result,flush=True)
if __name__=='__main__':main()


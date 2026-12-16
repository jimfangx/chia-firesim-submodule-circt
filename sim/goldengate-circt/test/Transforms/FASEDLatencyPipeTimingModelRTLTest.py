#!/usr/bin/env python3
# See LICENSE for license details.
"""Stateful original/native LatencyPipe comparison, with optional real LLC.

Only public inputs drive either model. Internal original signals are sampled
as observations; no oracle state drives native inputs. Functional egress data
comes from an independent accepted-request scoreboard. Full bridge/MMIO and
platform attachment require additional validation.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
from FASEDRankStateTrackerDifferential import closure


def digest(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()


def testbench(source, capacity, addr, llc, max_beats=8, address_base=None):
    header = re.search(r"(?ms)^module LatencyPipe\(.*?^\);", source).group()
    ports = re.findall(r"\b(input|output)\s+(?:\[(\d+):0\]\s*)?(\w+)\s*[,)]?", header)
    inputs = {n: int(w)+1 if w else 1 for d,w,n in ports if d == 'input'}
    outputs = {n: int(w)+1 if w else 1 for d,w,n in ports if d == 'output'}
    prefix = 'tNasti_io_'
    assert all(n == 'clock' or n == 'reset' or n.startswith(prefix) for n in inputs)
    sv = ['module tb;', 'logic clock=0,targetFire=1;wire sfcClock=clock && targetFire;']
    sv += [f'logic [{w-1}:0] {n}=0;' for n,w in inputs.items() if n != 'clock']
    # The bare pipe does not consume addresses; SFC removes those inputs.
    # Keep the independent traffic generator and native inputs fully typed.
    for ch in ['ar','aw']:
        if prefix+'tNasti_'+ch+'_bits_addr' not in inputs:
            sv += [f'logic [{addr-1}:0] {prefix}tNasti_{ch}_bits_addr=0;']
    sv += [f'wire [{w-1}:0] {n};' for n,w in outputs.items()]
    sv += ['LatencyPipe sfc('+','.join(f'.{n}({"sfcClock" if n=="clock" else n})' for _,_,n in ports)+');']
    ni = dict(clock='clock', reset='reset', targetFire='targetFire',
              wValid=prefix+'tNasti_w_valid', wLast=prefix+'tNasti_w_bits_last',
              rReady=prefix+'tNasti_r_ready', bReady=prefix+'tNasti_b_ready',
              egressRId=prefix+'egressResp_rBits_id', egressRLast=prefix+'egressResp_rBits_last',
              egressRData=prefix+'egressResp_rBits_data', egressRResp=prefix+'egressResp_rBits_resp', egressRUser=prefix+'egressResp_rBits_user',
              egressBId=prefix+'egressResp_bBits_id', egressBResp=prefix+'egressResp_bBits_resp', egressBUser=prefix+'egressResp_bBits_user')
    for ch in ['ar','aw']:
        for suffix, field in [('Valid','valid'),('Id','bits_id'),('Len','bits_len'),('Addr','bits_addr'),('Burst','bits_burst')]:
            ni[ch+suffix]=prefix+'tNasti_'+ch+'_'+field
    for n in ['readMaxReqs','writeMaxReqs','readLatency','writeLatency']:
        ni[n]=prefix+'mmReg_'+n
    if llc:
        for n in ['wayBits','setBits','blockBits','activeMSHRs']:
            ni[n]=prefix+'mmReg_llc_'+n
    widths=dict(arReady=1,awReady=1,wReady=1,rValid=1,rId=4,rLast=1,rData=64,rResp=2,rUser=1,
                bValid=1,bId=4,bResp=2,bUser=1,egressReadValid=1,egressReadId=4,
                egressWriteValid=1,egressWriteId=4,egressRReady=1,egressBReady=1,
                targetCycle=64,
                totalReads=32,totalWrites=32,totalReadBeats=32,totalWriteBeats=32)
    count_bits=capacity.bit_length()
    for n in ['pendingReads','pendingAWReq','pendingWReq','awQueueCount','memWReqs']:widths[n]=count_bits
    for ch in ['read','write']:
        for i in range(5):widths[f'{ch}OutstandingHistogram_{i}']=32
    if llc:
        for n,w in dict(misses=32,writebacks=32,refills=32,peakMSHRs=4,state=3,allocated=4,hitValid=1,evictDirty=1,readStart=1,writeStart=1,refillStart=1).items():
            widths['llc_'+n]=w
    sv += [f'wire [{w-1}:0] native_{n};' for n,w in widths.items()]
    sv += [f'GGFASEDLatencyPipeTimingModel{capacity}'+('LLC' if llc else '')+' nativeDUT('+','.join(
        [f'.{n}({v})' for n,v in ni.items()]+[f'.{n}(native_{n})' for n in widths])+');']
    sv += ['integer cycles=0,checks=0,stalls=0,hits=0,misses=0,dirty=0,rStalls=0,bStalls=0,rReplace=0,bReplace=0;',
           'integer acceptedAR=0,acceptedAW=0,respondedR=0,respondedB=0,rBeats=0,wBeats=0,multiR=0,multiW=0;',
           'integer stateMask=0,phaseMask=0;task compare;begin']
    def check(n,ref,guard="1'b1"):
        sv.append(f'if({guard})begin checks++;if(native_{n} !== {ref})$fatal(1,"cycle=%0d field={n} native=%0h source=%0h",cycles,native_{n},{ref});end')
    for ch in ['ar','aw','w']:check(ch+'Ready',prefix+'tNasti_'+ch+'_ready')
    for ch,fields in [('r',['Id','Last','Data']),('b',['Id'])]:
        check(ch+'Valid',prefix+'tNasti_'+ch+'_valid')
        for n in fields:check(ch+n,prefix+'tNasti_'+ch+'_bits_'+n.lower(),'native_'+ch+'Valid')
    for ch,fields in [('r',['Resp','User']),('b',['Resp','User'])]:
        for n in fields:check(ch+n,prefix+'tNasti_'+ch+'_bits_'+n.lower(),'native_'+ch+'Valid')
    for n,ref in dict(egressReadValid='r_valid',egressReadId='r_bits',egressWriteValid='b_valid',egressWriteId='b_bits').items():
        check(n,prefix+'egressReq_'+ref,'native_egress'+('Read' if 'Read' in n else 'Write')+'Valid' if n.endswith('Id') else "1'b1")
    check('egressRReady',prefix+'egressResp_rReady');check('egressBReady',prefix+'egressResp_bReady')
    for n,ref in dict(targetCycle='tCycle',pendingReads='SatUpDownCounter_io_value',pendingAWReq='SatUpDownCounter_1_io_value',pendingWReq='SatUpDownCounter_2_io_value').items():
        check(n,'sfc.'+ref)
    if llc:check('awQueueCount','sfc.awQueue_io_count')
    check('memWReqs','sfc.SatUpDownCounter_3_io_value' if llc else f"{count_bits}'d0")
    for n in ['totalReads','totalWrites','totalReadBeats','totalWriteBeats']:check(n,prefix+'mmReg_'+n)
    for ch in ['read','write']:
        for i in range(4):check(f'{ch}OutstandingHistogram_{i}',prefix+f'mmReg_{ch}OutstandingHistogram_{i}')
        check(f'{ch}OutstandingHistogram_4',"32'd0")
    if llc:
        for n in ['misses','writebacks','refills']:check('llc_'+n,prefix+'mmReg_llc_'+n)
        check('llc_peakMSHRs',prefix+'mmReg_llc_peakMSHRsUsed')
    sv += ['end endtask', 'task step;begin #2;compare();',
           'if(!targetFire)stalls++;if(targetFire && !reset)begin',
           'rStalls+=native_rValid && !tNasti_io_tNasti_r_ready;bStalls+=native_bValid && !tNasti_io_tNasti_b_ready;',
           'rReplace+=native_rValid && tNasti_io_tNasti_r_ready && native_rLast && native_egressReadValid;',
           'bReplace+=native_bValid && tNasti_io_tNasti_b_ready && native_egressWriteValid;']
    if llc:
        sv += ['stateMask|=1<<native_llc_state;',
               'hits+=sfc.llc_model.s1_valid && sfc.llc_model.hit_valid;',
               'misses+=sfc.llc_model.s1_valid && !sfc.llc_model.hit_valid;',
               'dirty+=sfc.llc_model.s1_valid && sfc.llc_model.evict_dirty_way;']
    sv += ['end clock=1;#2;compare();clock=0;#2;cycles++;end endtask',
           'bit readIDs[0:15],writeIDs[0:15];integer readLens[0:15];integer reads=0,writes=0;',
           'integer targetWLens[0:63],targetWEnq=0,targetWDeq=0;',
           'integer rIDs[0:63],rRemain[0:63],rBeat[0:63],bIDs[0:63],re=0,rd=0,be=0,bd=0;',
           'always_comb begin tNasti_io_egressResp_rBits_id=4\'(rIDs[rd%64]);tNasti_io_egressResp_rBits_last=(rRemain[rd%64]==0);',
           "tNasti_io_egressResp_rBits_data={24'hc1ac73,4'(rIDs[rd%64]),4'(rBeat[rd%64]),32'h5000a00a};tNasti_io_egressResp_bBits_id=4'(bIDs[bd%64]);end",
           'integer i,j,k,phase,freeR,freeW,addrIndex,phaseStart;bit drain=0;bit takeAR,takeAW,takeW,takeR,takeB,reqR,reqB;integer savedRId,savedBId;',
           'task cycle;begin',
           'if(!tNasti_io_tNasti_w_valid && targetWEnq!=targetWDeq && (drain || $urandom_range(0,3)!=0))tNasti_io_tNasti_w_valid=1;',
           'tNasti_io_tNasti_w_bits_last=(targetWEnq!=targetWDeq && targetWLens[targetWDeq%64]==0);#1;',
           'takeAR=targetFire && !reset && tNasti_io_tNasti_ar_valid && tNasti_io_tNasti_ar_ready;',
           'takeAW=targetFire && !reset && tNasti_io_tNasti_aw_valid && tNasti_io_tNasti_aw_ready;',
           'takeW=targetFire && !reset && tNasti_io_tNasti_w_valid && tNasti_io_tNasti_w_ready;',
           'takeR=targetFire && !reset && tNasti_io_tNasti_r_valid && tNasti_io_tNasti_r_ready;',
           'takeB=targetFire && !reset && tNasti_io_tNasti_b_valid && tNasti_io_tNasti_b_ready;',
           'reqR=targetFire && !reset && tNasti_io_egressReq_r_valid;reqB=targetFire && !reset && tNasti_io_egressReq_b_valid;',
           'savedRId=tNasti_io_egressReq_r_bits;savedBId=tNasti_io_egressReq_b_bits;step();',
           'if(takeR)begin if(re==rd)$fatal(1,"read egress underflow");rBeats++;',
           'if(rRemain[rd%64]==0)begin k=rIDs[rd%64];if(!readIDs[k])$fatal(1,"unsolicited R");readIDs[k]=0;reads--;respondedR++;rd++;end',
           'else begin rRemain[rd%64]--;rBeat[rd%64]++;end end',
           'if(takeB)begin if(be==bd)$fatal(1,"write egress underflow");k=bIDs[bd%64];if(!writeIDs[k])$fatal(1,"unsolicited B");writeIDs[k]=0;writes--;respondedB++;bd++;end',
           'if(takeAR)begin k=tNasti_io_tNasti_ar_bits_id;if(readIDs[k])$fatal(1,"read ID reused");readIDs[k]=1;readLens[k]=tNasti_io_tNasti_ar_bits_len;reads++;acceptedAR++;multiR+=(readLens[k]!=0);tNasti_io_tNasti_ar_valid=0;end',
           'if(takeAW)begin k=tNasti_io_tNasti_aw_bits_id;if(writeIDs[k])$fatal(1,"write ID reused");writeIDs[k]=1;writes++;acceptedAW++;multiW+=(tNasti_io_tNasti_aw_bits_len!=0);targetWLens[targetWEnq%64]=tNasti_io_tNasti_aw_bits_len;targetWEnq++;tNasti_io_tNasti_aw_valid=0;end',
           'if(takeW)begin wBeats++;if(targetWLens[targetWDeq%64]==0)targetWDeq++;else targetWLens[targetWDeq%64]--;tNasti_io_tNasti_w_valid=0;end',
           'if(reqR)begin if(re-rd>=2)$fatal(1,"functional read queue overflow");rIDs[re%64]=savedRId;rRemain[re%64]=readLens[savedRId];rBeat[re%64]=0;re++;end',
           'if(reqB)begin if(be-bd>=2)$fatal(1,"functional write queue overflow");bIDs[be%64]=savedBId;be++;end end endtask',
           'task drain_all;integer z;begin drain=1;targetFire=1;tNasti_io_tNasti_r_ready=1;tNasti_io_tNasti_b_ready=1;',
           f'tNasti_io_mmReg_readMaxReqs={capacity};tNasti_io_mmReg_writeMaxReqs={capacity};',
           'for(z=0;z<12000;z++)begin cycle();if(reads==0 && writes==0 && !tNasti_io_tNasti_ar_valid && !tNasti_io_tNasti_aw_valid && targetWEnq==targetWDeq)break;end',
           'if(z==12000)$fatal(1,"incomplete drain R=%0d W=%0d",reads,writes);repeat(10)cycle();drain=0;end endtask',
           "initial begin tNasti_io_tNasti_ar_bits_burst=1;tNasti_io_tNasti_aw_bits_burst=1;tNasti_io_egressResp_rBits_resp=2;tNasti_io_egressResp_bBits_resp=1;tNasti_io_egressResp_rBits_user=1;tNasti_io_egressResp_bBits_user=1;",
           f'tNasti_io_mmReg_readMaxReqs={capacity};tNasti_io_mmReg_writeMaxReqs={capacity};',
           'for(phase=0;phase<12;phase++)begin',
           'if(phase!=0)drain_all();',
           'tNasti_io_mmReg_readLatency=(phase==0)?1200:(1+phase*3);tNasti_io_mmReg_writeLatency=1+phase*5;']
    if llc:
        sv += ["tNasti_io_mmReg_llc_wayBits=2'(phase%4);tNasti_io_mmReg_llc_setBits=4'(phase%3);tNasti_io_mmReg_llc_blockBits=3'(6+phase%2);tNasti_io_mmReg_llc_activeMSHRs=4'(1+phase%8);"]
    sv += ['targetFire=0;reset=1;step();targetFire=1;repeat(2)step();reset=0;',
           'phaseStart=acceptedAR+acceptedAW;',
           'for(i=0;i<3000;i++)begin targetFire=($urandom_range(0,4)!=0);',
           'tNasti_io_tNasti_r_ready=(i%600<500) && ($urandom_range(0,7)!=0);tNasti_io_tNasti_b_ready=(i%500<420) && ($urandom_range(0,7)!=0);',
           'freeR=-1;freeW=-1;for(j=15;j>=0;j--)begin if(!readIDs[j])freeR=j;if(!writeIDs[j])freeW=j;end',
           'if(!tNasti_io_tNasti_ar_valid && reads<8 && freeR>=0 && $urandom_range(0,7)==0)begin tNasti_io_tNasti_ar_valid=1;tNasti_io_tNasti_ar_bits_id=4\'(freeR);tNasti_io_tNasti_ar_bits_len=8\'($urandom_range(0,7));',
           f"addrIndex=$urandom_range(0,23);tNasti_io_tNasti_ar_bits_addr=({addr}'(addrIndex)<<6)|({addr}'(phase%5)<<28);end",
           'if(!tNasti_io_tNasti_aw_valid && writes<8 && freeW>=0 && $urandom_range(0,7)==0)begin tNasti_io_tNasti_aw_valid=1;tNasti_io_tNasti_aw_bits_id=4\'(freeW);tNasti_io_tNasti_aw_bits_len=8\'($urandom_range(0,7));',
           f"addrIndex=$urandom_range(0,23);tNasti_io_tNasti_aw_bits_addr=({addr}'(addrIndex)<<6)|({addr}'(phase%5)<<28);end cycle();end",
           'if(acceptedAR+acceptedAW>phaseStart)phaseMask|=1<<phase;end drain_all();',
           'if(phaseMask!=4095 || multiR<100 || multiW<100 || rStalls<100 || bStalls<100 || rReplace==0)$fatal(1,"insufficient traffic coverage");']
    if llc:sv += ['if(stateMask!=255 || hits<100 || misses<100 || dirty<20)$fatal(1,"insufficient LLC coverage state=%h hit=%0d miss=%0d dirty=%0d",stateMask,hits,misses,dirty);']
    sv += ['$display("PASS cycles=%0d checks=%0d AR=%0d AW=%0d R=%0d B=%0d rBeats=%0d wBeats=%0d multiR=%0d multiW=%0d hits=%0d misses=%0d dirty=%0d stalls=%0d rStalls=%0d bStalls=%0d rReplace=%0d bReplace=%0d phases=%h states=%h",cycles,checks,acceptedAR,acceptedAW,respondedR,respondedB,rBeats,wBeats,multiR,multiW,hits,misses,dirty,stalls,rStalls,bStalls,rReplace,bReplace,phaseMask,stateMask);$finish;end endmodule']
    text='\n'.join(sv)+'\n'
    if max_beats!=8:
        assert text.count("8'($urandom_range(0,7));")==2
        text=text.replace("8'($urandom_range(0,7));",f"8'($urandom_range(0,{max_beats-1}));")
    if address_base is not None:
        old=f"|({addr}'(phase%5)<<28)"
        assert text.count(old)==2
        text=text.replace(old,f"|({addr}'(phase%5)<<24)|{addr}'h{address_base:x}")
    return text


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ['native-test','reference-dir','output-dir','firtool','verilator']:p.add_argument('--'+n,type=Path,required=True)
    p.add_argument('--case',action='append',help='Select recorded case names; omitted selects all.')
    a=p.parse_args();output=a.output_dir.resolve();output.mkdir(exist_ok=False)
    manifest=a.reference_dir.resolve()/'generation.json';record=json.loads(manifest.read_text())
    assert record['complete'] and record['source_unchanged'] and record['compile_returncode']==0
    for k in ['source_sha256','classpath_sha256','class_sha256']:
        assert all(digest(q)==h for q,h in record[k].items())
    binary=output/('native-test-'+digest(a.native_test));shutil.copy2(a.native_test,binary)
    env=dict(os.environ);env['PATH']=str(a.verilator.resolve().parent)+':'+env.get('PATH','')
    results={'passed':False,'runs':[],'reference_receipt_sha256':digest(manifest),'native_test_sha256':digest(binary)}
    for row in record['runs']:
        if row['kind']!='timing':continue
        addr,capacity,llc=row['addr_bits'],row['capacity'],row['llc'];case=f'a{addr}-p{capacity}-llc{int(llc)}'
        if a.case and case not in a.case:continue
        folder=output/case;folder.mkdir();source=Path(row['command'][-4])/row.get('source_filename','LatencyPipeLLCReference.v')
        assert digest(source)==row['products'][str(source)]
        cone,_=closure(source.read_text(),'LatencyPipe');reference=folder/'source.v';reference.write_text(cone)
        native=folder/'native.mlir';sv=folder/'native.sv';tb=folder/'tb.sv';tb.write_text(testbench(cone,capacity,addr,llc,row.get('max_beats',8),row.get('address_base')))
        commands=[[str(binary),str(native),str(addr),str(capacity),str(int(llc))]+([str(row['max_beats'])]if'max_beats'in row else[]),
            [str(a.firtool.resolve()),str(native),'-o',str(sv)],
            [str(a.verilator.resolve()),'--binary','--timing','--assert','-Wno-fatal','--top-module','tb','--Mdir',str(folder/'obj'),'-j','2',str(tb),str(sv),str(reference)]]
        for i,cmd in enumerate(commands):
            with (folder/f'build-{i}.log').open('w') as log:
                run=subprocess.run(cmd,env=env,stdout=log,stderr=subprocess.STDOUT)
            assert run.returncode==0,(folder/f'build-{i}.log').read_text()[-5000:]
        cmd=[str(folder/'obj/Vtb')];commands.append(cmd)
        run=subprocess.run(cmd,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
        (folder/'run.log').write_text(run.stdout)
        result={'case':case,'commands':commands,'returncode':run.returncode,
            'sha256':{str(q):digest(q) for q in [binary,source,reference,native,sv,tb,Path(__file__).resolve()]}}
        results['runs'].append(result);(output/'verification.json').write_text(json.dumps(results,indent=2)+'\n')
        print(case,run.stdout,flush=True);assert run.returncode==0
        result['coverage']={n:int(v,16 if n in ['phases','states'] else 10) for n,v in re.findall(r'(\w+)=([0-9a-f]+)',run.stdout.splitlines()[0])}
        (output/'verification.json').write_text(json.dumps(results,indent=2)+'\n')
    assert results['runs'] and (not a.case or set(a.case)=={r['case'] for r in results['runs']})
    results['passed']=True;(output/'verification.json').write_text(json.dumps(results,indent=2)+'\n')


if __name__=='__main__':main()

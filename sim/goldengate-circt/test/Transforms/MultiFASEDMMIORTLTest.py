#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare complete original Widget MMIO and LatencyPipe with native per-model control/timing."""
import argparse,gzip,hashlib,json,re,subprocess
from pathlib import Path
from HostMemoryCrossbarRTLTest import module,ports

def sha(path):return hashlib.sha256(Path(path).read_bytes()).hexdigest()
def bench(source,native,count,base):
    src=ports(module(re.sub(r'//[^\n]*','',source),'Ref_MultiFASEDMMIOReference'))
    dst=ports(module(re.sub(r'//[^\n]*','',native),'MultiFASEDMMIONative'))
    assert src==dst,(set(src.items())-set(dst.items()),set(dst.items())-set(src.items()))
    lines=['module tb;','logic clock=0,reset=0;']
    for n,(d,w) in src.items():
        if n in ['clock','reset']:continue
        lines.append(('logic ' if d=='input' else 'wire ')+(f'[{w-1}:0] ' if w>1 else '')+'s_'+n+('=0;' if d=='input' else ';'))
        if d=='output':lines.append('wire '+(f'[{w-1}:0] ' if w>1 else '')+'n_'+n+';')
    signal=lambda n:n if n in ['clock','reset'] else 's_'+n
    lines+=['Ref_MultiFASEDMMIOReference sourceDUT('+','.join(f'.{n}({signal(n)})' for n in src)+');','MultiFASEDMMIONative nativeDUT('+','.join(f'.{n}({signal(n) if d=="input" else "n_"+n})' for n,(d,_) in dst.items())+');',r'''
longint unsigned seed=64'h8ad173be405c296f;
function automatic longint unsigned rnd();seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;endfunction
int comparison_cycles=0,independent=0,blocked_reset=0,wide_ids=0,read_retired=0,write_retired=0,aw_ahead=0,w_ahead=0,read_blocked=0,write_blocked=0,zero_limits=0,lowered_limits=0,zero_latencies=0,large_latencies=0,mmio_writes=0,mmio_reads=0,invalid_reads=0,invalid_write_waits=0,paused_writes=0,zero_strobe_writes=0,wide_program_words=0,host_error_captures=0;
''']
    for i in range(count):
        lines += [f'logic [31:0] before_{i}[21];logic [31:0] expected_{i}[21];int maxR_{i},maxW_{i};logic[31:0] latR_{i},latW_{i};bit wa_{i}=0,wd_{i}=0,wc_{i}=0,wactive_{i}=0,rpending_{i}=0,ractive_{i}=0;int wt_{i}=0,rt_{i}=0,ww_{i}=0,rw_{i}=0;logic[31:0] wv_{i}=0;logic[11:0] wi_{i}=0,ri_{i}=0;',f'int hr_{i}=0,hw_{i}=0,nr_{i}=0,rr_{i}=0,na_{i}=0,nw_{i}=0,bw_{i}=0,pair_{i}=0,retw_{i}=0,beat_{i}=0;longint unsigned tc_{i}=0;',f'int idsR_{i}[512],lensR_{i}[512],idsW_{i}[512];longint unsigned dueR_{i}[512],dueW_{i}[512];int phase_{i};bit resetNow_{i},pausedReset_{i};']
    lines+=['initial begin']
    for i in range(count):
        cap=min(base,[1,1,10,17,33,2,8,16][i%8])
        lines += [f'for(int word=0;word<21;word++)expected_{i}[word]=0;expected_{i}[0]=30;expected_{i}[1]=30;expected_{i}[2]={cap};expected_{i}[3]={cap};']
    lines+=['for(int cycle=0;cycle<24000;cycle++)begin','reset=cycle<4||(cycle>=12000&&cycle<12004)||(cycle>=16000&&cycle<16004);']
    for i in range(count):
        bits=4 if i%2==0 else 7;ids=1<<bits;db=64 if i%2==0 else 128;cap=min(base,[1,1,10,17,33,2,8,16][i%8]);rb=[1,8,3,16,8,1,4,2][i%8];wb=[1,3,8,17,4,2,16,5][i%8]
        lines += [f'phase_{i}=cycle-(8000+{i}*19);pausedReset_{i}=phase_{i}>=0&&phase_{i}<3;',f'resetNow_{i}=cycle<4||(phase_{i}>=3&&phase_{i}<6)||(cycle>=16000&&cycle<16004);',f's_modelReset_{i}=resetNow_{i}||pausedReset_{i};s_fire_{i}=resetNow_{i}||(!(cycle>=12000&&cycle<12003)&&!pausedReset_{i}&&rnd()%4!=0&&((cycle+{i}*7)%101>=9));',f'if(resetNow_{i})begin hr_{i}=0;hw_{i}=0;nr_{i}=0;rr_{i}=0;na_{i}=0;nw_{i}=0;bw_{i}=0;pair_{i}=0;retw_{i}=0;beat_{i}=0;end',f'maxR_{i}=expected_{i}[3]&{(1<<cap.bit_length())-1};maxW_{i}=expected_{i}[2]&{(1<<cap.bit_length())-1};latR_{i}=expected_{i}[1];latW_{i}=expected_{i}[0];',f's_requests_{i}_ar_valid=!resetNow_{i}&&rnd()%3!=0;s_requests_{i}_aw_valid=!resetNow_{i}&&rnd()%3!=0;s_requests_{i}_w_valid=!resetNow_{i}&&rnd()%3!=0;',f's_requests_{i}_ar_bits_id=(nr_{i}*13+{ids//2+1})%{ids};s_requests_{i}_ar_bits_len=nr_{i}%{rb};s_requests_{i}_ar_bits_burst=1;',f's_requests_{i}_aw_bits_id=(na_{i}*11+{ids-1})%{ids};s_requests_{i}_aw_bits_len=na_{i}%{wb};s_requests_{i}_aw_bits_burst=1;',f's_requests_{i}_w_bits_last=bw_{i}==nw_{i}%{wb};',f's_targetRead_{i}_ready=(rnd()%5!=0);s_targetWrite_{i}_ready=(rnd()%5!=0);',f's_egressResp_{i}_rBits_id=idsR_{i}[rr_{i}%512];s_egressResp_{i}_rBits_last=beat_{i}==lensR_{i}[rr_{i}%512];s_egressResp_{i}_rBits_data=(64\'h1a8ed351fbc04379*rr_{i})^beat_{i};',f's_egressResp_{i}_bBits_id=idsW_{i}[retw_{i}%512];']
        for n,(d,w) in src.items():
            if d=='input' and (n.startswith(f'requests_{i}_') or n.startswith(f'egressResp_{i}_')):
                if n.endswith(('_valid','_last','_id','_len','_burst','rBits_data')):continue
                lines.append('s_'+n+'='+('{rnd(),rnd()};' if w>64 else 'rnd();'))
        # Ready bits of egress response are driven by the releaser, not inputs.
        lines += mmio_setup(i,cap)
    lines+=['#1;']
    for n,(d,w) in dst.items():
        if d!='output':continue
        m=re.fullmatch(r'egressReq_(\d+)_(r|b)_bits',n)
        guard=f's_egressReq_{m[1]}_{m[2]}_valid&&' if m else ''
        ctrl=re.fullmatch(r'ctrl_(\d+)_(r|b)_bits_.*',n)
        if ctrl:guard=f's_ctrl_{ctrl[1]}_{ctrl[2]}_valid&&'
        lines.append(f'if({guard}n_{n}!==s_{n})$fatal(1,"cycle=%0d {n} native=%h source=%h",cycle,n_{n},s_{n});')
    for i in range(count):
        lines += [f'for(int word=0;word<21;word++)before_{i}[word]=expected_{i}[word];',f'if(s_cycle_{i}!==tc_{i})$fatal(1,"model {i} target-cycle enable/reset differs");',f'if(pausedReset_{i}&&!s_fire_{i})blocked_reset++;',f'if(!resetNow_{i})begin',f'if(s_pendingWrites_{i}_awValue>s_pendingWrites_{i}_wValue)aw_ahead++;if(s_pendingWrites_{i}_wValue>s_pendingWrites_{i}_awValue)w_ahead++;',f'if(!s_requests_{i}_ar_ready)read_blocked++;if(!s_requests_{i}_aw_ready||!s_requests_{i}_w_ready)write_blocked++;',f'if(maxR_{i}==0||maxW_{i}==0)zero_limits++;if(s_pendingReads_{i}_value>maxR_{i}||s_pendingWrites_{i}_awValue>maxW_{i})lowered_limits++;',f'if(latR_{i}==0||latW_{i}==0)zero_latencies++;if(latR_{i}>32\'hffffff00||latW_{i}>32\'hffffff00)large_latencies++;',f'if(s_fire_{i})begin',*mmio_model_sample(i),f'if(s_requests_{i}_ar_valid&&s_requests_{i}_ar_ready)begin if(nr_{i}-rr_{i}>=511)$fatal(1,"read scoreboard overflow");idsR_{i}[nr_{i}%512]=s_requests_{i}_ar_bits_id;lensR_{i}[nr_{i}%512]=s_requests_{i}_ar_bits_len;dueR_{i}[nr_{i}%512]=tc_{i}+latR_{i}-1;nr_{i}++;end',f'if(s_requests_{i}_aw_valid&&s_requests_{i}_aw_ready)begin if(na_{i}-retw_{i}>=511)$fatal(1,"write scoreboard overflow");idsW_{i}[na_{i}%512]=s_requests_{i}_aw_bits_id;na_{i}++;end',f'if(s_requests_{i}_w_valid&&s_requests_{i}_w_ready)begin if(s_requests_{i}_w_bits_last)begin nw_{i}++;bw_{i}=0;end else bw_{i}++;end',f'if(pair_{i}<na_{i}&&pair_{i}<nw_{i})begin dueW_{i}[pair_{i}%512]=tc_{i}+latW_{i}-1;pair_{i}++;end',f'if(s_egressReq_{i}_r_valid)begin if(hr_{i}>=nr_{i}||s_egressReq_{i}_r_bits!=idsR_{i}[hr_{i}%512]||tc_{i}<dueR_{i}[hr_{i}%512])$fatal(1,"model {i} read metadata violates accepted request order/deadline");hr_{i}++;end',f'if(s_egressReq_{i}_b_valid)begin if(hw_{i}>=pair_{i}||s_egressReq_{i}_b_bits!=idsW_{i}[hw_{i}%512]||tc_{i}<dueW_{i}[hw_{i}%512])$fatal(1,"model {i} write metadata violates AW/W pairing order/deadline");hw_{i}++;end',f'if(s_targetRead_{i}_valid&&s_targetRead_{i}_ready)begin if(rr_{i}>=nr_{i}||tc_{i}<=dueR_{i}[rr_{i}%512])$fatal(1,"model {i} premature read release");if(s_targetRead_{i}_bits_last)begin if(s_targetRead_{i}_bits_id>=16)wide_ids++;rr_{i}++;beat_{i}=0;read_retired++;end else beat_{i}++;end',f'if(s_targetWrite_{i}_valid&&s_targetWrite_{i}_ready)begin if(retw_{i}>=pair_{i}||tc_{i}<=dueW_{i}[retw_{i}%512])$fatal(1,"model {i} premature write release");if(s_targetWrite_{i}_bits_id>=16)wide_ids++;retw_{i}++;write_retired++;end',f'end end',f'if(s_fire_{i})tc_{i}=s_modelReset_{i}?0:tc_{i}+1;']
        lines += mmio_host_sample(i,min(base,[1,1,10,17,33,2,8,16][i%8]))
        if i:lines.append(f'if(s_fire_0!=s_fire_{i})independent++;')
    lines+=['comparison_cycles++;#1;clock=1;#1;clock=0;#1;','end','if(mmio_writes==0||mmio_reads==0||invalid_reads==0||invalid_write_waits==0||paused_writes==0||zero_strobe_writes==0||wide_program_words==0||host_error_captures==0)$fatal(1,"missing MMIO coverage");','if(independent==0||blocked_reset==0||wide_ids==0||read_retired==0||write_retired==0||aw_ahead==0||w_ahead==0||read_blocked==0||write_blocked==0||zero_limits==0||lowered_limits==0||zero_latencies==0||large_latencies==0)$fatal(1,"missing timing coverage");','$display("PASS comparison_cycles=%0d independent=%0d blocked_reset=%0d wide_ids=%0d read_retired=%0d write_retired=%0d aw_ahead=%0d w_ahead=%0d read_blocked=%0d write_blocked=%0d zero_limits=%0d lowered_limits=%0d zero_latencies=%0d large_latencies=%0d mmio_writes=%0d mmio_reads=%0d invalid_reads=%0d invalid_write_waits=%0d paused_writes=%0d zero_strobe_writes=%0d wide_program_words=%0d host_error_captures=%0d",comparison_cycles,independent,blocked_reset,wide_ids,read_retired,write_retired,aw_ahead,w_ahead,read_blocked,write_blocked,zero_limits,lowered_limits,zero_latencies,large_latencies,mmio_writes,mmio_reads,invalid_reads,invalid_write_waits,paused_writes,zero_strobe_writes,wide_program_words,host_error_captures);$finish;end','endmodule']
    return '\n'.join(lines)


def mmio_setup(i,cap):
    mask=(1<<cap.bit_length())-1
    return [f'if(reset)begin wa_{i}=0;wd_{i}=0;wc_{i}=0;wactive_{i}=0;ractive_{i}=0;rpending_{i}=0;end',
      f'if(!reset&&!wactive_{i})begin int choice;wactive_{i}=1;choice=wt_{i}%7;ww_{i}=choice<4?choice:choice==4?18:choice==5?32:35;wi_{i}=(wt_{i}*19+{i}+1)&4095;wv_{i}=rnd();if((ww_{i}&31)<2)wv_{i}=(wt_{i}%29==0&&s_cycle_{i}>1)?0:(cycle>=7950&&cycle<7955)?32\'hfffffff0:1+(wt_{i}%37);if((ww_{i}&31)==2||(ww_{i}&31)==3)wv_{i}=(wv_{i}&~32\'d{mask})|((wt_{i}%9==0)?0:(wt_{i}%7==0)?1:{cap});if(cycle>=7900&&cycle<7990)begin ww_{i}=wt_{i}%2;wv_{i}=32\'hfffffff0;end;if(cycle>=7990&&cycle<8060)begin ww_{i}=wt_{i}%2;wv_{i}=1;end;if(cycle>=15950&&cycle<15980)ww_{i}=31;end',
      f's_ctrl_{i}_aw_valid=!reset&&wactive_{i}&&!wa_{i}&&rnd()%4!=0;s_ctrl_{i}_w_valid=!reset&&wactive_{i}&&!wd_{i}&&rnd()%4!=0;s_ctrl_{i}_b_ready=!reset&&rnd()%5!=0;',
      f's_ctrl_{i}_aw_bits_addr=(32\'h4a531480|((ww_{i}&31)<<2));s_ctrl_{i}_aw_bits_id=wi_{i};s_ctrl_{i}_aw_bits_len=0;s_ctrl_{i}_aw_bits_burst=1;s_ctrl_{i}_aw_bits_size=2;s_ctrl_{i}_w_bits_data=wv_{i};s_ctrl_{i}_w_bits_strb=wt_{i}%16;s_ctrl_{i}_w_bits_last=1;',
      f'if(!reset&&!ractive_{i})begin ractive_{i}=1;rw_{i}=rt_{i}%32;ri_{i}=(rt_{i}*23+{i}+1)&4095;end',
      f's_ctrl_{i}_ar_valid=!reset&&ractive_{i}&&!rpending_{i}&&rnd()%4!=0;s_ctrl_{i}_ar_bits_addr=(32\'h3b187100|((rw_{i}&31)<<2));s_ctrl_{i}_ar_bits_id=ri_{i};s_ctrl_{i}_ar_bits_len=0;s_ctrl_{i}_ar_bits_burst=1;s_ctrl_{i}_ar_bits_size=2;s_ctrl_{i}_r_ready=!reset&&rnd()%5!=0;',
      f's_hostRValid_{i}=rnd()%3==0;s_hostRReady_{i}=rnd()%4!=0;s_hostBValid_{i}=rnd()%3==0;s_hostBReady_{i}=rnd()%4!=0;s_hostRResp_{i}=rnd()%4;s_hostBResp_{i}=rnd()%4;']

def mmio_model_sample(i):
    # These are exactly the original histogram ranges and pre-edge outstanding
    # transactions. The fifth allocated bin remains untouched by Scala's zip.
    return [f'begin int count,bin;count=na_{i}-retw_{i};bin=count==0?0:count<=2?1:count<=4?2:count<=8?3:4;if(bin<4)expected_{i}[4+bin]++;count=nr_{i}-rr_{i};bin=count==0?0:count<=2?1:count<=4?2:count<=8?3:4;if(bin<4)expected_{i}[9+bin]++;end',
      f'if(s_requests_{i}_w_valid&&s_requests_{i}_w_ready)expected_{i}[14]++;if(s_targetRead_{i}_valid&&s_targetRead_{i}_ready)expected_{i}[15]++;if(s_requests_{i}_aw_valid&&s_requests_{i}_aw_ready)expected_{i}[16]++;if(s_requests_{i}_ar_valid&&s_requests_{i}_ar_ready)expected_{i}[17]++;']

def mmio_host_sample(i,cap):
    # Timing-state shadow was advanced above; compare old readback using the
    # snapshot taken before those updates, then apply host writes/errors/reset.
    return [f'if(!reset)begin',
      f'if(s_ctrl_{i}_r_valid)begin int word;word=rw_{i}<21?rw_{i}:0;if(!rpending_{i}||s_ctrl_{i}_r_bits_id!=ri_{i}||s_ctrl_{i}_r_bits_data!==before_{i}[word])$fatal(1,"model {i} independent MMIO readback mismatch word=%0d got=%h expected=%h",word,s_ctrl_{i}_r_bits_data,before_{i}[word]);end',
      f'if(s_ctrl_{i}_b_valid&&(!wc_{i}||s_ctrl_{i}_b_bits_id!=wi_{i}))$fatal(1,"model {i} independent write response mismatch");',
      f'if(wa_{i}&&wd_{i}&&!wc_{i})begin int word;word=ww_{i}&31;if(word<21)begin if(word<4||word==18)expected_{i}[word]=wv_{i};else $fatal(1,"test issued read-only write");wc_{i}=1;mmio_writes++;if(!s_fire_{i})paused_writes++;if(s_ctrl_{i}_w_bits_strb==0)zero_strobe_writes++;if(wv_{i}>255)wide_program_words++;end else invalid_write_waits++;end',
      f'if(s_ctrl_{i}_aw_valid&&s_ctrl_{i}_aw_ready)wa_{i}=1;if(s_ctrl_{i}_w_valid&&s_ctrl_{i}_w_ready)wd_{i}=1;',
      f'if(s_ctrl_{i}_b_valid&&s_ctrl_{i}_b_ready)begin wa_{i}=0;wd_{i}=0;wc_{i}=0;wactive_{i}=0;wt_{i}++;end',
      f'if(s_ctrl_{i}_ar_valid&&s_ctrl_{i}_ar_ready)rpending_{i}=1;if(s_ctrl_{i}_r_valid&&s_ctrl_{i}_r_ready)begin mmio_reads++;if(rw_{i}>=21)invalid_reads++;rpending_{i}=0;ractive_{i}=0;rt_{i}++;end',
      f'if(s_hostRValid_{i}&&s_hostRReady_{i}&&s_hostRResp_{i}!=0)begin expected_{i}[19]=s_hostRResp_{i};host_error_captures++;end;if(s_hostBValid_{i}&&s_hostBReady_{i}&&s_hostBResp_{i}!=0)begin expected_{i}[20]=s_hostRResp_{i};host_error_captures++;end;',
      'end',
      f'if(s_fire_{i}&&s_modelReset_{i})begin for(int word=4;word<18;word++)expected_{i}[word]=0;end',
      f'if(reset)begin expected_{i}[0]=30;expected_{i}[1]=30;expected_{i}[2]={cap};expected_{i}[3]={cap};expected_{i}[18]=0;expected_{i}[19]=0;expected_{i}[20]=0;end']

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for n in ['native-test','firtool','verilator','reference-dir','output-dir']:parser.add_argument('--'+n,type=Path,required=True)
    args=parser.parse_args();args.output_dir.mkdir(parents=True,exist_ok=True);provenance=json.loads((args.reference_dir/'provenance.json').read_text());runs=[]
    for case in provenance['oracles']:
        count,base=case['count'],case['base'];out=args.output_dir/f'count{count}-base{base}';out.mkdir(parents=True,exist_ok=True);oracle=args.reference_dir/case['file'];assert sha(oracle)==case['sha256'];data=gzip.decompress(oracle.read_bytes());assert hashlib.sha256(data).hexdigest()==case['uncompressed_sha256'];source=data.decode();modules=set(re.findall(r'^module (\w+)',source,re.M));source=re.sub(r'\b('+'|'.join(map(re.escape,sorted(modules,key=len,reverse=True)))+r')\b',r'Ref_\1',source);(out/'source.sv').write_text(source)
        commands=[[str(args.native_test),str(out/'native.mlir'),str(count),str(base)],[str(args.firtool),str(out/'native.mlir'),'--format=mlir','--disable-all-randomization','--strip-debug-info','-o',str(out/'firtool.sv')]]
        for j,command in enumerate(commands):
            with (out/f'command-{j}.log').open('w') as log:subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,check=True,timeout=300)
        (out/'tb.sv').write_text(bench(source,(out/'native.sv').read_text(),count,base));commands += [[str(args.verilator),'--binary','--timing','--assert','-Wno-fatal','-j','2','--top-module','tb','--Mdir',str(out/'obj'),str(out/'source.sv'),str(out/'native.sv'),str(out/'tb.sv')],[str(out/'obj/Vtb')]]
        for j,command in enumerate(commands[2:],2):
            with (out/f'command-{j}.log').open('w') as log:subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,check=True,timeout=900)
        log=(out/'command-3.log').read_text();assert 'PASS comparison_cycles=24000 ' in log;coverage={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',log)};runs.append({'count':count,'base':base,'passed':True,'comparison_cycles':24000,'coverage':coverage,'commands':commands,'sha256':{str(p):sha(p) for p in [out/'native.mlir',out/'native.sv',out/'native.sv.origins.json',out/'source.sv',out/'tb.sv',out/'command-3.log',out/'firtool.sv']}});print(f'PASS count={count} base={base}',flush=True)
    report={'passed':True,'native_test_sha256':sha(args.native_test),'native_rtl_emitter':True,'independent_request_order_pairing_and_deadline_scoreboard':True,'independent_full_word_MMIO_counter_histogram_and_error_scoreboard':True,'comparison_contract':'All ready/valid/state/cycle signals match continuously. Egress request IDs compare when valid; target response payloads are driven identically and compare continuously. No invalid-value exception applies to timing state or handshakes.','scope':'Complete original Widget.attachIO/MCRFile and TimingModel/SplitTransactionModel/LatencyPipe/AXI4Releaser. Functional host responses and targetFire are explicit cuts. Six native bank helpers and MCRFile are extracted from the production attachment stages; aggregate lane routing, statistics observation and catalog binding are checked independently. Legal programmable words and invalid indices are exercised; read-only writes are excluded from this source comparison.','cases':runs,'comparison_cycles':sum(r['comparison_cycles'] for r in runs)};(args.output_dir/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()

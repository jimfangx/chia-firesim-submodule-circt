#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare complete original Scala IngressModule instances with native ingress."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import re
import subprocess
from HostMemoryCrossbarRTLTest import module, ports


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def bench(source, native, count, base):
    src=ports(module(re.sub(r'//[^\n]*','',source),'Ref_MultiFASEDIngressReference'))
    dst=ports(module(re.sub(r'//[^\n]*','',native),'MultiFASEDIngressNative'))
    assert src == dst, (set(src.items())-set(dst.items()),set(dst.items())-set(src.items()))
    lines=['module tb;', 'logic clock=0,reset=1;']
    for n,(d,w) in src.items():
        if n in ['clock','reset']:continue
        lines.append(('logic ' if d=='input' else 'wire ')+(f'[{w-1}:0] ' if w>1 else '')+'s_'+n+('=0;' if d=='input' else ';'))
        if d=='output':lines.append('wire '+(f'[{w-1}:0] ' if w>1 else '')+'n_'+n+';')
    signal=lambda n:n if n in ['clock','reset'] else 's_'+n
    lines+=['Ref_MultiFASEDIngressReference sourceDUT('+','.join(f'.{n}({signal(n)})' for n in src)+');',
            'MultiFASEDIngressNative nativeDUT('+','.join(f'.{n}({signal(n) if d=="input" else "n_"+n})' for n,(d,_) in dst.items())+');',
            r'''longint unsigned seed=64'h1e73fcd192b6548a;
function automatic longint unsigned rnd();seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;endfunction
int comparison_cycles=0,stalls=0,independent=0,wide_ids=0,reset_busy=0,strict_aw=0,relaxed_aw=0;
''']
    for i in range(count):lines+=[f'int beat_{i}=0,pendingWrites_{i}=0,pendingReads_{i}=0;bit advance_{i}=1,hostWriteBusy_{i}=0;int accepted_{i}=0,reads_{i}=0,writes_{i}=0,writebeats_{i}=0;']
    lines+=['initial begin','#1;clock=1;#1;clock=0;#1;','for(int cycle=0;cycle<24000;cycle++)begin','reset=cycle%8000<3;']
    for i in range(count):
        beats=[1,3,8,17,4,2,16,5][i%8]
        limit=min(base,[1,3,10,17,33,2,8,16][i%8])
        lines += [f's_queueReset_{i}=reset;',f's_relaxed_{i}=((cycle/8000)+{i})%2;',
                  f's_hostMemIdle_{i}=!hostWriteBusy_{i};',f's_hostReadInflight_{i}=0;',
                  f'if(reset)begin beat_{i}=0;pendingWrites_{i}=0;pendingReads_{i}=0;hostWriteBusy_{i}=0;advance_{i}=1;end',f'if(advance_{i})begin']
        for n,(d,w) in src.items():
            if d=='input' and n.startswith(f'ingress_{i}_'):
                lines.append(f's_{n}='+('{rnd(),rnd()};' if w>64 else 'rnd();'))
        lines += [f's_ingress_{i}_hValid=1;',f's_ingress_{i}_hBits_aw_valid=(beat_{i}==0)&&(pendingWrites_{i}<{limit});',f's_ingress_{i}_hBits_aw_bits_len={beats-1};',
                  f's_ingress_{i}_hBits_w_valid=(beat_{i}!=0)||(pendingWrites_{i}<{limit});',f's_ingress_{i}_hBits_w_bits_last=(beat_{i}=={beats-1});',
                  f's_ingress_{i}_hBits_ar_valid=(cycle%8000>=4000)&&(pendingReads_{i}<{limit})&&(rnd()%4==0);','end',f'if(reset)s_ingress_{i}_hValid=0;']
        for ch in ['aw','w','ar']:
            lines.append(f's_requests_{i}_{ch}_ready='+ (f'!hostWriteBusy_{i}&&' if ch=='aw' else f'hostWriteBusy_{i}&&' if ch=='w' else '')+('cycle%8000>=4000&&' if i<2 else '')+'(rnd()%4!=0);')
    lines+=['#1;']
    for n,(d,w) in dst.items():
        if d!='output':continue
        m=re.fullmatch(r'requests_(\d+)_(aw|w|ar)_bits_.*',n)
        condition=f's_requests_{m[1]}_{m[2]}_valid && ' if m else ''
        lines.append(f'if({condition}n_{n}!==s_{n})$fatal(1,"cycle=%0d {n} native=%h source=%h",cycle,n_{n},s_{n});')
    for i in range(count):
        beats=[1,3,8,17,4,2,16,5][i%8]
        limit=min(base,[1,3,10,17,33,2,8,16][i%8])
        lines += [f'advance_{i}=reset||(s_ingress_{i}_hValid&&s_ingress_{i}_hReady);',
                  f'if(!reset&&advance_{i})begin accepted_{i}++;if(s_ingress_{i}_hBits_w_valid)beat_{i}=(beat_{i}+1)%{beats};if(s_ingress_{i}_hBits_aw_valid)pendingWrites_{i}++;if(s_ingress_{i}_hBits_ar_valid)pendingReads_{i}++;end',
                  f'if(!reset&&s_requests_{i}_aw_valid&&s_requests_{i}_aw_ready)hostWriteBusy_{i}=1;',
                  f'if(!reset&&s_requests_{i}_w_valid&&s_requests_{i}_w_ready&&s_requests_{i}_w_bits_last)begin pendingWrites_{i}--;hostWriteBusy_{i}=0;end',
                  f'if(!reset&&s_requests_{i}_ar_valid&&s_requests_{i}_ar_ready)pendingReads_{i}--;',
                  f'if(!reset&&!s_ingress_{i}_hReady)stalls++;',
                  f'if(!reset&&s_requests_{i}_ar_valid&&s_requests_{i}_ar_ready)reads_{i}++;',
                  f'if(!reset&&s_requests_{i}_aw_valid&&s_requests_{i}_aw_ready)begin writes_{i}++;if(s_relaxed_{i})relaxed_aw++;else strict_aw++;end',
                  f'if(!reset&&s_requests_{i}_w_valid&&s_requests_{i}_w_ready)writebeats_{i}++;',
                  f'if(reset&&s_requests_{i}_w_valid)reset_busy++;']
        if i%2:lines.append(f'if(!reset&&s_requests_{i}_aw_valid&&s_requests_{i}_aw_bits_id>=16)wide_ids++;')
        if i:lines.append(f'if(!reset&&s_ingress_0_hReady!=s_ingress_{i}_hReady)independent++;')
    lines+=['comparison_cycles++;#1;clock=1;#1;clock=0;#1;end']
    for i in range(count):lines.append(f'$display("model={i} accepted=%0d reads=%0d writes=%0d beats=%0d",accepted_{i},reads_{i},writes_{i},writebeats_{i});if(accepted_{i}==0||reads_{i}==0||writes_{i}==0||writebeats_{i}==0)$fatal(1,"model {i} lacked traffic");')
    lines+=['if(stalls==0||independent==0||wide_ids==0||reset_busy==0||strict_aw==0||relaxed_aw==0)$fatal(1,"missing ingress coverage");',
            '$display("PASS comparison_cycles=%0d stalls=%0d independent=%0d wide_ids=%0d reset_busy=%0d strict_aw=%0d relaxed_aw=%0d",comparison_cycles,stalls,independent,wide_ids,reset_busy,strict_aw,relaxed_aw);$finish;end','endmodule']
    return '\n'.join(lines)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for n in ['native-test','firtool','verilator','reference-dir','output-dir']:parser.add_argument('--'+n,type=Path,required=True)
    args=parser.parse_args();args.output_dir.mkdir(parents=True,exist_ok=True)
    provenance=json.loads((args.reference_dir/'provenance.json').read_text());runs=[]
    for case in provenance['oracles']:
        count,base=case['count'],case['base'];out=args.output_dir/f'count{count}-base{base}';out.mkdir(parents=True,exist_ok=True)
        oracle=args.reference_dir/case['file'];assert sha(oracle)==case['sha256'];data=gzip.decompress(oracle.read_bytes());assert hashlib.sha256(data).hexdigest()==case['uncompressed_sha256']
        source=data.decode();modules=set(re.findall(r'^module (\w+)',source,re.M));source=re.sub(r'\b('+'|'.join(map(re.escape,sorted(modules,key=len,reverse=True)))+r')\b',r'Ref_\1',source);(out/'source.sv').write_text(source)
        commands=[[str(args.native_test),str(out/'native.mlir'),str(count),str(base)],
                  [str(args.firtool),str(out/'native.mlir'),'--format=mlir','--disable-all-randomization','--strip-debug-info','-o',str(out/'native.sv')]]
        for j,command in enumerate(commands):
            with (out/f'command-{j}.log').open('w') as log:subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,check=True,timeout=300)
        (out/'tb.sv').write_text(bench(source,(out/'native.sv').read_text(),count,base))
        commands += [[str(args.verilator),'--binary','--timing','--assert','-Wno-fatal','-j','2','--top-module','tb','--Mdir',str(out/'obj'),str(out/'source.sv'),str(out/'native.sv'),str(out/'tb.sv')],[str(out/'obj/Vtb')]]
        for j,command in enumerate(commands[2:],2):
            with (out/f'command-{j}.log').open('w') as log:subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,check=True,timeout=900)
        log=(out/'command-3.log').read_text();assert 'PASS comparison_cycles=24000 ' in log
        coverage={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',log)}
        runs.append({'count':count,'base':base,'passed':True,'comparison_cycles':24000,'coverage':coverage,'log':log,'commands':commands,'sha256':{str(p):sha(p) for p in [out/'native.mlir',out/'native.sv',out/'source.sv',out/'tb.sv',out/'command-3.log']}});print(f'PASS count={count} base={base}',flush=True)
    report={'passed':True,'native_test_sha256':sha(args.native_test),'firtool_sha256':sha(args.firtool),'verilator_sha256':sha(args.verilator),'cases':runs,'comparison_cycles':sum(r['comparison_cycles'] for r in runs),'scope':'Complete original IngressModule (including assertions); explicit cuts at the target token, host memory status and request ports. Not complete FASED.'}
    (args.output_dir/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()

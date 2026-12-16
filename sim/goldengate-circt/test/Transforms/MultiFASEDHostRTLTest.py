#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare original per-bridge host transport with production-emitted helpers."""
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


def bench(source, native, count, post_width=False):
    src = ports(module(re.sub(r'//[^\n]*', '', source), 'Ref_MultiFASEDHostReference'))
    dst = ports(module(re.sub(r'//[^\n]*', '', native), 'MultiFASEDHostNative'))
    assert src == dst, (set(src.items()) - set(dst.items()), set(dst.items()) - set(src.items()))
    lines = ['module tb;', 'logic clock=0,reset=0;']
    for name, (direction, width) in src.items():
        if name in ['clock', 'reset']:
            continue
        size = f'[{width-1}:0] ' if width > 1 else ''
        lines.append(('logic ' if direction == 'input' else 'wire ') + size + 's_' + name + ('=0;' if direction == 'input' else ';'))
        if direction == 'output':
            lines.append('wire ' + size + 'n_' + name + ';')
    signal = lambda name: name if name in ['clock', 'reset'] else 's_' + name
    lines += ['Ref_MultiFASEDHostReference sourceDUT(' + ','.join(f'.{n}({signal(n)})' for n in src) + ');',
              'MultiFASEDHostNative nativeDUT(' + ','.join(f'.{n}({signal(n) if d=="input" else "n_"+n})' for n, (d, _) in dst.items()) + ');', r'''
longint unsigned seed=64'ha321bc94d86709ef;
function automatic longint unsigned rnd();seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;endfunction
function automatic [63:0] word(input int model,seq,beat,kind);
 return 64'hd81a734b00000000^(64'(model)<<48)^(64'(kind)<<40)^(64'(seq)<<8)^64'(beat);
endfunction
int comparison_cycles=0,aw_packets=0,ar_packets=0,w_packets=0,b_packets=0,r_packets=0,wide_ids=0,stalls=0,interleaved=0,pending_reset=0,same_id_reuse=0;
''']
    for i in range(count):
        lines += [f'int ai_{i}=0,ao_{i}=0,wi_{i}=0,wo_{i}=0,wib_{i}=0,wob_{i}=0,ari_{i}=0,aro_{i}=0,bi_{i}=0,bo_{i}=0,hs_{i}=0,lastSel_{i}=0;',
                  f'int hrseq_{i}[2],hrbeat_{i}[2],trseq_{i}[2],trbeat_{i}[2];bit aa_{i}=0,wa_{i}=0,ara_{i}=0,ba_{i}=0,ra_{i}=0;']
    lines += ['initial begin', 'for(int cycle=0;cycle<24000;cycle++)begin',
              'reset=cycle<4||(cycle>=7000&&cycle<7004)||(cycle>=16000&&cycle<16004);']
    for i in range(count):
        j = i % 4
        ids = [4, 7, 1, 3][j]
        own = [0x80000000, 0, 0x80002000, 0x400000000][j]
        lo = 0 if j == 1 else 0x400000000 if j == 3 else 0x80000000
        base = (0 if count == 2 else 12288) if j == 1 else 20480 if j == 3 else 8192 if count == 2 else 0
        rmax = [8,4,16,1][j] if post_width else (1 if j == 3 else 8)
        id0, id1 = (0, 1) if ids == 1 else (1 << (ids - 1), (1 << ids) - 1)
        values = {'I': i, 'MASK': (1 << ids) - 1, 'HIGH': 1 << (ids - 1), 'ID0': id0, 'ID1': id1, 'RMAX': rmax, 'FLIGHT': j % 2 + 1,
                  'OWN': own, 'LO': lo, 'BASE': base,'READSIZE':0 if post_width and j==3 else 3}
        text = r'''
if(reset)begin
 if(cycle==7000||cycle==16000)if(ai_@I@!=bo_@I@||ari_@I@!=trseq_@I@[0]+trseq_@I@[1])pending_reset++;
 ai_@I@=0;ao_@I@=0;wi_@I@=0;wo_@I@=0;wib_@I@=0;wob_@I@=0;ari_@I@=0;aro_@I@=0;bi_@I@=0;bo_@I@=0;
 aa_@I@=0;wa_@I@=0;ara_@I@=0;ba_@I@=0;ra_@I@=0;hs_@I@=0;lastSel_@I@=0;
 for(int z=0;z<2;z++)begin hrseq_@I@[z]=0;hrbeat_@I@[z]=0;trseq_@I@[z]=0;trbeat_@I@[z]=0;end
end else begin
 if(!aa_@I@&&((cycle<23000&&ai_@I@-bo_@I@<8)||(cycle>=23000&&ai_@I@<wi_@I@))&&rnd()%4!=0)aa_@I@=1;
 if(!wa_@I@&&((cycle<23000&&wi_@I@-bo_@I@<8&&wi_@I@<=ai_@I@)||(cycle>=23000&&(wi_@I@<ai_@I@||wib_@I@!=0)))&&rnd()%4!=0)wa_@I@=1;
 if(!ara_@I@&&cycle<23000&&ari_@I@/2-trseq_@I@[ari_@I@%2]<@FLIGHT@&&rnd()%4!=0)ara_@I@=1;
 if(!ba_@I@&&bi_@I@<ao_@I@&&bi_@I@<wo_@I@&&rnd()%4!=0)ba_@I@=1;
 if(!ra_@I@)begin
  hs_@I@=rnd()%2;
  if(hrseq_@I@[hs_@I@]>=(aro_@I@+(hs_@I@==0?1:0))/2)hs_@I@=1-hs_@I@;
  if(hrseq_@I@[hs_@I@]<(aro_@I@+(hs_@I@==0?1:0))/2&&rnd()%5!=0)ra_@I@=1;
 end
end
s_target_@I@_aw_valid=aa_@I@;s_target_@I@_aw_bits_id=(ai_@I@*7+@HIGH@)&@MASK@;
s_target_@I@_aw_bits_addr=64'd@OWN@+(ai_@I@*64)%4032;s_target_@I@_aw_bits_len=ai_@I@%4;s_target_@I@_aw_bits_size=3;s_target_@I@_aw_bits_burst=1;
s_target_@I@_aw_bits_lock=ai_@I@%2;s_target_@I@_aw_bits_qos=ai_@I@%16;s_target_@I@_aw_bits_prot=ai_@I@%8;s_target_@I@_aw_bits_cache=ai_@I@%16;
s_target_@I@_w_valid=wa_@I@;s_target_@I@_w_bits_data=word(@I@,wi_@I@,wib_@I@,2);s_target_@I@_w_bits_strb=wi_@I@%5==0?0:(wi_@I@*17+wib_@I@*3)&255;s_target_@I@_w_bits_last=wib_@I@==wi_@I@%4;
s_target_@I@_ar_valid=ara_@I@;s_target_@I@_ar_bits_id=ari_@I@%2?@ID1@:@ID0@;
s_target_@I@_ar_bits_addr=64'd@OWN@+(ari_@I@*64)%4032;s_target_@I@_ar_bits_len=(ari_@I@/2)%@RMAX@;s_target_@I@_ar_bits_size=@READSIZE@;s_target_@I@_ar_bits_burst=1;
s_target_@I@_ar_bits_lock=ari_@I@%2;s_target_@I@_ar_bits_qos=ari_@I@%16;s_target_@I@_ar_bits_prot=ari_@I@%8;s_target_@I@_ar_bits_cache=ari_@I@%16;
s_host_@I@_aw_ready=!reset&&(cycle>=23000||rnd()%4!=0);s_host_@I@_w_ready=!reset&&(cycle>=23000||rnd()%4!=0);s_host_@I@_ar_ready=!reset&&(cycle>=23000||rnd()%4!=0);
s_host_@I@_b_valid=ba_@I@;s_host_@I@_b_bits_id=(bi_@I@*7+@HIGH@)&@MASK@;s_host_@I@_b_bits_resp=bi_@I@%4;
s_host_@I@_r_valid=ra_@I@;s_host_@I@_r_bits_id=hs_@I@?@ID1@:@ID0@;s_host_@I@_r_bits_data=word(@I@,hrseq_@I@[hs_@I@],hrbeat_@I@[hs_@I@],hs_@I@+4);
s_host_@I@_r_bits_resp=(hrseq_@I@[hs_@I@]+hrbeat_@I@[hs_@I@]+hs_@I@)%4;s_host_@I@_r_bits_last=hrbeat_@I@[hs_@I@]==hrseq_@I@[hs_@I@]%@RMAX@;
s_target_@I@_b_ready=!reset&&(cycle>=23000||rnd()%3!=0);s_target_@I@_r_ready=!reset&&(cycle>=23000||(cycle%97>=17&&rnd()%3==0));
'''
        for key, value in values.items():
            text = text.replace('@' + key + '@', str(value))
        lines.append(text)
    lines += ['#1;', 'if(!reset)begin']
    for name, (direction, width) in dst.items():
        if direction != 'output':
            continue
        match = re.fullmatch(r'((?:target|host)_\d+_(?:aw|w|b|ar|r))_bits_\w+', name)
        guard = f's_{match[1]}_valid&&' if match else ''
        lines.append(f'if({guard}n_{name}!==s_{name})$fatal(1,"cycle=%0d {name} native=%h source=%h",cycle,n_{name},s_{name});')
    for i in range(count):
        j = i % 4
        ids = [4, 7, 1, 3][j]
        own = [0x80000000, 0, 0x80002000, 0x400000000][j]
        lo = 0 if j == 1 else 0x400000000 if j == 3 else 0x80000000
        base = (0 if count == 2 else 12288) if j == 1 else 20480 if j == 3 else 8192 if count == 2 else 0
        id0, id1 = (0, 1) if ids == 1 else (1 << (ids - 1), (1 << ids) - 1)
        values = {'I': i, 'MASK': (1 << ids) - 1, 'HIGH': 1 << (ids - 1), 'ID0': id0, 'ID1': id1,
                  'RMAX': [8,4,16,1][j] if post_width else (1 if j == 3 else 8), 'OWN': own, 'LO': lo, 'BASE': base,'READSIZE':0 if post_width and j==3 else 3}
        text = r'''
if(s_host_@I@_aw_valid)begin
 if(ao_@I@>=ai_@I@||s_host_@I@_aw_bits_id!=((ao_@I@*7+@HIGH@)&@MASK@)||s_host_@I@_aw_bits_addr!=((64'd@OWN@+(ao_@I@*64)%4032+64'd@BASE@-64'd@LO@)&64'hffffffff)||s_host_@I@_aw_bits_len!=ao_@I@%4||s_host_@I@_aw_bits_size!=3||s_host_@I@_aw_bits_burst!=1||s_host_@I@_aw_bits_lock!=ao_@I@%2||s_host_@I@_aw_bits_qos!=ao_@I@%16||s_host_@I@_aw_bits_prot!=ao_@I@%8||s_host_@I@_aw_bits_cache!=ao_@I@%16)$fatal(1,"model @I@ independent AW transport mismatch");
end
if(s_host_@I@_ar_valid)begin
 if(aro_@I@>=ari_@I@||s_host_@I@_ar_bits_id!=(aro_@I@%2?@ID1@:@ID0@)||s_host_@I@_ar_bits_addr!=((64'd@OWN@+(aro_@I@*64)%4032+64'd@BASE@-64'd@LO@)&64'hffffffff)||s_host_@I@_ar_bits_len!=(aro_@I@/2)%@RMAX@||s_host_@I@_ar_bits_size!=@READSIZE@||s_host_@I@_ar_bits_burst!=1||s_host_@I@_ar_bits_lock!=aro_@I@%2||s_host_@I@_ar_bits_qos!=aro_@I@%16||s_host_@I@_ar_bits_prot!=aro_@I@%8||s_host_@I@_ar_bits_cache!=aro_@I@%16)$fatal(1,"model @I@ independent AR transport mismatch");
end
if(s_host_@I@_w_valid)if(s_host_@I@_w_bits_data!==word(@I@,wo_@I@,wob_@I@,2)||s_host_@I@_w_bits_strb!==(8'(wo_@I@%5==0?0:(wo_@I@*17+wob_@I@*3)&255))||s_host_@I@_w_bits_last!=(wob_@I@==wo_@I@%4))$fatal(1,"model @I@ independent W transport mismatch");
if(s_target_@I@_b_valid)if(bo_@I@>=bi_@I@||s_target_@I@_b_bits_id!=((bo_@I@*7+@HIGH@)&@MASK@)||s_target_@I@_b_bits_resp!=bo_@I@%4)$fatal(1,"model @I@ independent B transport mismatch");
if(s_target_@I@_r_valid)begin
 int selected;selected=s_target_@I@_r_bits_id==@ID0@?0:1;
 if((s_target_@I@_r_bits_id!=@ID0@&&s_target_@I@_r_bits_id!=@ID1@)||trseq_@I@[selected]>=hrseq_@I@[selected]||s_target_@I@_r_bits_data!==word(@I@,trseq_@I@[selected],trbeat_@I@[selected],selected+4)||s_target_@I@_r_bits_resp!=(trseq_@I@[selected]+trbeat_@I@[selected]+selected)%4||s_target_@I@_r_bits_last!=(trbeat_@I@[selected]==trseq_@I@[selected]%@RMAX@))$fatal(1,"model @I@ independent R per-ID order/data mismatch");
end
if(s_target_@I@_aw_valid&&s_target_@I@_aw_ready)begin ai_@I@++;aa_@I@=0;end
if(s_host_@I@_aw_valid&&s_host_@I@_aw_ready)begin ao_@I@++;aw_packets++;end
if(s_target_@I@_ar_valid&&s_target_@I@_ar_ready)begin if(ari_@I@/2>trseq_@I@[ari_@I@%2])same_id_reuse++;ari_@I@++;ara_@I@=0;end
if(s_host_@I@_ar_valid&&s_host_@I@_ar_ready)begin aro_@I@++;ar_packets++;if(s_host_@I@_ar_bits_id>=16)wide_ids++;end
if(s_target_@I@_w_valid&&s_target_@I@_w_ready)begin if(s_target_@I@_w_bits_last)begin wi_@I@++;wib_@I@=0;end else wib_@I@++;wa_@I@=0;end
if(s_host_@I@_w_valid&&s_host_@I@_w_ready)begin if(s_host_@I@_w_bits_last)begin wo_@I@++;wob_@I@=0;end else wob_@I@++;w_packets++;end
if(s_host_@I@_b_valid&&s_host_@I@_b_ready)begin bi_@I@++;ba_@I@=0;end
if(s_target_@I@_b_valid&&s_target_@I@_b_ready)begin bo_@I@++;b_packets++;end
if(s_host_@I@_r_valid&&s_host_@I@_r_ready)begin
 if(hs_@I@!=lastSel_@I@)interleaved++;lastSel_@I@=hs_@I@;
 if(s_host_@I@_r_bits_last)begin hrseq_@I@[hs_@I@]++;hrbeat_@I@[hs_@I@]=0;end else hrbeat_@I@[hs_@I@]++;
 ra_@I@=0;
end
if(s_target_@I@_r_valid&&s_target_@I@_r_ready)begin
 int selected;selected=s_target_@I@_r_bits_id==@ID0@?0:1;
 if(s_target_@I@_r_bits_last)begin trseq_@I@[selected]++;trbeat_@I@[selected]=0;end else trbeat_@I@[selected]++;
 r_packets++;
end
if((s_target_@I@_r_valid&&!s_target_@I@_r_ready)||(s_host_@I@_r_valid&&!s_host_@I@_r_ready))stalls++;
'''
        for key, value in values.items():
            text = text.replace('@' + key + '@', str(value))
        lines.append(text)
    lines += ['end', 'clock=1;#1;clock=0;#1;comparison_cycles++;', 'end']
    for i in range(count):
        lines.append(f'if(ai_{i}!=ao_{i}||ai_{i}!=wi_{i}||wi_{i}!=wo_{i}||bi_{i}!=bo_{i}||bo_{i}!=ai_{i}||ari_{i}!=aro_{i}||ari_{i}!=trseq_{i}[0]+trseq_{i}[1]||ra_{i}||ba_{i})$fatal(1,"model {i} failed to drain");')
    lines += ['if(aw_packets==0||ar_packets==0||w_packets==0||b_packets==0||r_packets==0||stalls==0||interleaved==0||pending_reset==0)$fatal(1,"missing host coverage");',
              '$display("PASS comparison_cycles=%0d aw_packets=%0d ar_packets=%0d w_packets=%0d b_packets=%0d r_packets=%0d wide_ids=%0d stalls=%0d interleaved=%0d pending_reset=%0d same_id_reuse=%0d",comparison_cycles,aw_packets,ar_packets,w_packets,b_packets,r_packets,wide_ids,stalls,interleaved,pending_reset,same_id_reuse);$finish;end', 'endmodule']
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ['native-test', 'firtool', 'verilator', 'reference-dir', 'output-dir']:
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument("--post-width",action="store_true")
    args = parser.parse_args()
    args.output_dir.mkdir(parents=True, exist_ok=True)
    provenance = json.loads((args.reference_dir / 'provenance.json').read_text())
    runs = []
    for case in provenance['oracles']:
        if bool(case.get('post_width',False))!=args.post_width:
            continue
        count, base = case['count'], case['base']
        out = args.output_dir / f'count{count}-base{base}'
        out.mkdir(parents=True, exist_ok=True)
        oracle = args.reference_dir / case['file']
        assert sha(oracle) == case['sha256']
        data = gzip.decompress(oracle.read_bytes())
        assert hashlib.sha256(data).hexdigest() == case['uncompressed_sha256']
        source = data.decode()
        modules = set(re.findall(r'^module (\w+)', source, re.M))
        source = re.sub(r'\b(' + '|'.join(map(re.escape, sorted(modules, key=len, reverse=True))) + r')\b', r'Ref_\1', source)
        (out / 'source.sv').write_text(source)
        commands = [[str(args.native_test), str(out / 'native.mlir'), str(count), str(base), '2' if args.post_width else '0'],
                    [str(args.firtool), str(out / 'native.mlir'), '--format=mlir', '--disable-all-randomization', '--strip-debug-info', '-o', str(out / 'firtool.sv')]]
        for j, command in enumerate(commands):
            with (out / f'command-{j}.log').open('w') as log:
                subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=300)
        native = out / 'native.mlir.sv'
        (out / 'tb.sv').write_text(bench(source, native.read_text(), count,args.post_width))
        commands += [[str(args.verilator), '--binary', '--timing', '--assert', '-Wno-fatal', '-j', '2', '--top-module', 'tb', '--Mdir', str(out / 'obj'), str(out / 'source.sv'), str(native), str(out / 'tb.sv')], [str(out / 'obj/Vtb')]]
        for j, command in enumerate(commands[2:], 2):
            with (out / f'command-{j}.log').open('w') as log:
                subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=900)
        log = (out / 'command-3.log').read_text()
        assert 'PASS comparison_cycles=24000 ' in log
        coverage = {k: int(v) for k, v in re.findall(r'(\w+)=(\d+)', log)}
        # The historical SV counter counts every host clock. Comparators are
        # disabled for the three four-cycle synchronous-reset pulses.
        coverage['simulation_cycles']=coverage['comparison_cycles']
        coverage['comparison_cycles']-=12
        runs.append({'count': count, 'base': base, 'post_width':args.post_width,'passed': True, 'comparison_cycles': 23988,'simulation_cycles':24000, 'coverage': coverage, 'commands': commands,
                     'sha256': {str(p): sha(p) for p in [out/'native.mlir', native, out/'native.mlir.sv.origins.json', out/'source.sv', out/'tb.sv', out/'command-3.log', out/'firtool.sv']}})
        print(f'PASS count={count} base={base}', flush=True)
    report = {'passed': True, 'native_test_sha256': sha(args.native_test), 'native_rtl_emitter': True,
              'scope': 'Complete original AXI4Deinterleaver, AXI4AddressTranslation and AXI4Buffer at independent per-model 64-bit AXI cuts. Extracted exact native helper bodies. NASTI assembly, wider/narrower data conversion and full wrapper routing are checked separately. Source arbitration, physical ID indexing and complete FASED simulation remain outside these cuts.',
              'comparison_contract': 'All ready/valid signals compare continuously outside reset. All response and request payloads compare whenever their channel valid is asserted, including stalls. Independent causal host-response and request scoreboards check translation, all payload leaves, per-ID order, burst interleaving, reset flushing and complete drain.',
              'cases': runs, 'comparison_cycles': sum(r['comparison_cycles'] for r in runs),'simulation_cycles':sum(r['simulation_cycles'] for r in runs),'raw_counter_note':'The SV log counter named comparison_cycles counts all simulation clocks; the report excludes the twelve reset clocks per case when comparisons are disabled.'}
    (args.output_dir/'verification.json').write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare independently clocked DDR timing/LLC components to original Scala RTL."""
from pathlib import Path
import argparse
import hashlib
import gzip
import json
import os
import re
import subprocess
import sys

root = Path(__file__).resolve().parents[6]
tests = root / 'sims/firesim/sim/goldengate-circt/test/Transforms'
sys.path.insert(0, str(tests))
from HostMemoryCrossbarRTLTest import module, ports

def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()

def testbench(source, native, count, profile, size, extra_native_output_prefixes=()):
    sp = ports(module(re.sub(r'//[^\n]*', '', source), 'MultiFASEDDDRReference'))
    np = ports(module(re.sub(r'//[^\n]*', '', native), 'MultiFASEDDDRNative'))
    lines = ['module tb;', 'logic clock=0;', 'integer cycle=0;integer arCount=0,awCount=0,rCount=0,bCount=0,stalls=0,resets=0,highIds=0;',
        'int unsigned seed=32\'h892bf19d;', 'function automatic int unsigned rnd();seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;endfunction']
    for name, (direction, width) in sp.items():
        if name == 'clock': continue
        lines.append(('logic ' if direction == 'input' else 'wire ') + (f'[{width-1}:0] ' if width > 1 else '') + name + ('=0;' if direction == 'input' else ';'))
    lines.append('MultiFASEDDDRReference sourceDUT(' + ','.join(f'.{n}({n})' for n in sp) + ');')
    mapped = {}
    source_checked = set()
    checks = []
    def mapping(name, i):
        prefix = f'model_{i}_'
        if name == 'reset': return f'modelReset_{i}'
        if name == 'targetFire': return f'fire_{i}'
        for channel in ['ar', 'aw']:
            for suffix, tail in [('Valid', 'valid'), ('Ready', 'ready'), ('Id', 'bits_id'),
                    ('Len', 'bits_len'), ('Addr', 'bits_addr'), ('Burst', 'bits_burst')]:
                if name == channel + suffix: return prefix + f'tNasti_{channel}_{tail}'
        for channel in ['r', 'b', 'w']:
            for suffix, tail in [('Valid', 'valid'), ('Ready', 'ready'), ('Id', 'bits_id'),
                    ('Last', 'bits_last'), ('Data', 'bits_data'), ('Resp', 'bits_resp'), ('User', 'bits_user')]:
                if name == channel + suffix: return prefix + f'tNasti_{channel}_{tail}'
        for stem, channel in [('egressRead', 'r'), ('egressWrite', 'b')]:
            if name == stem + 'Valid': return prefix + f'egressReq_{channel}_valid'
            if name == stem + 'Id': return prefix + f'egressReq_{channel}_bits'
        for stem, channel in [('egressR', 'r'), ('egressB', 'b')]:
            if name == stem + 'Ready': return prefix + f'egressResp_{channel}Ready'
            for suffix in ['Id', 'Last', 'Data', 'Resp', 'User']:
                if name == stem + suffix: return prefix + f'egressResp_{channel}Bits_{suffix.lower()}'
        if name.startswith('timings_'): return prefix + 'mmReg_dramTimings_' + name.removeprefix('timings_')
        for stem in ['bank', 'rank', 'row']:
            for suffix in ['Offset', 'Mask']:
                if name == stem + 'Addr' + suffix: return prefix + f'mmReg_{stem}Addr_{suffix.lower()}'
        if name in ['wayBits', 'setBits', 'blockBits', 'activeMSHRs']: return prefix + 'mmReg_llc_' + name
        if name == 'llc_peakMSHRs': return prefix + 'mmReg_llc_peakMSHRsUsed'
        if name.startswith('llc_'): return prefix + 'mmReg_' + name
        return prefix + 'mmReg_' + name
    for name, (direction, width) in np.items():
        if name == 'clock': mapped[name] = 'clock'; continue
        if direction == 'output' and name.startswith(
                ('dram_', 'llc_mshrEntries_', 'llc_metadata_') + extra_native_output_prefixes):
            wire = 'native_' + name
            lines.append('wire ' + (f'[{width-1}:0] ' if width > 1 else '') + wire + ';')
            mapped[name] = wire
            continue
        aggregate = re.fullmatch(r'(timings|rankPower|readOutstandingHistogram|writeOutstandingHistogram)_(\d+)_(.+)', name)
        if aggregate:
            stem, i = aggregate[1] + '_' + aggregate[3], int(aggregate[2])
        else:
            match = re.fullmatch(r'(.+)_(\d+)', name)
            assert match, name
            stem, i = match[1], int(match[2])
        peer = mapping(stem, i)
        if direction == 'input':
            assert peer in sp and sp[peer] == ('input', width), (name, peer, width, sp.get(peer))
            mapped[name] = peer
        else:
            wire = 'native_' + name
            lines.append('wire ' + (f'[{width-1}:0] ' if width > 1 else '') + wire + ';')
            mapped[name] = wire
            if peer not in sp: continue  # Extra native internal observations have no source IO counterpart.
            assert sp[peer] == ('output', width), (name, peer, width, sp[peer])
            source_checked.add(peer)
            guard = "1'b1"
            if stem in ['rId', 'rLast', 'rData', 'rResp', 'rUser']: guard = f'model_{i}_tNasti_r_valid'
            if stem in ['bId', 'bResp', 'bUser']: guard = f'model_{i}_tNasti_b_valid'
            if stem == 'egressReadId': guard = f'model_{i}_egressReq_r_valid'
            if stem == 'egressWriteId': guard = f'model_{i}_egressReq_b_valid'
            checks.append(f'if(({guard})&&{wire}!=={peer})$fatal(1,"cycle=%0d field={name} native=%h source=%h",cycle,{wire},{peer});')
    omitted = {n for n, (d, _) in sp.items() if d == 'output'} - source_checked
    assert not omitted, ('source outputs not checked', omitted)
    lines.append('MultiFASEDDDRNative nativeDUT(' + ','.join(f'.{n}({v})' for n, v in mapped.items()) + ');')
    for i in range(count):
        prefix = f'model_{i}_'
        ar = prefix + 'tNasti_ar_'; aw = prefix + 'tNasti_aw_'; w = prefix + 'tNasti_w_'
        r = prefix + 'tNasti_r_'; b = prefix + 'tNasti_b_'; er = prefix + 'egressReq_r_'; eb = prefix + 'egressReq_b_'
        lines += [f'bit readBusy_{i}=0,writeBusy_{i}=0;int readRemain_{i}=0,writeRemain_{i}=0;int readBeat_{i}=0;bit issuedR_{i}=0,issuedB_{i}=0;',
            f'bit takeAR_{i},takeAW_{i},takeW_{i},takeR_{i},takeB_{i},reqR_{i},reqB_{i};',
            f'always_comb begin {prefix}egressResp_rBits_id={ar}bits_id;{prefix}egressResp_rBits_last=(readRemain_{i}==0);',
            f'{prefix}egressResp_rBits_data=({ar}bits_id<<16)^readBeat_{i}^32\'h{i+1:08x};',
            f'{prefix}egressResp_rBits_resp=2;{prefix}egressResp_rBits_user=1;{prefix}egressResp_bBits_id={aw}bits_id;{prefix}egressResp_bBits_resp=1;{prefix}egressResp_bBits_user=1;end']
    lines += ['task tick;begin #1;if(cycle>1)begin', ''.join(checks), 'end']
    for i in range(count):
        p = f'model_{i}_'; ar = p+'tNasti_ar_'; aw = p+'tNasti_aw_'; w = p+'tNasti_w_'; r=p+'tNasti_r_'; b=p+'tNasti_b_'
        lines += [f'takeAR_{i}=fire_{i}&&!modelReset_{i}&&{ar}valid&&{ar}ready;takeAW_{i}=fire_{i}&&!modelReset_{i}&&{aw}valid&&{aw}ready;',
            f'takeW_{i}=fire_{i}&&!modelReset_{i}&&{w}valid&&{w}ready;takeR_{i}=fire_{i}&&!modelReset_{i}&&{r}valid&&{r}ready;takeB_{i}=fire_{i}&&!modelReset_{i}&&{b}valid&&{b}ready;',
            f'reqR_{i}=fire_{i}&&!modelReset_{i}&&{p}egressReq_r_valid;reqB_{i}=fire_{i}&&!modelReset_{i}&&{p}egressReq_b_valid;',
            f'stalls+=!fire_{i};resets+=fire_{i}&&modelReset_{i};',
            f'if(reqR_{i})begin if(!readBusy_{i}||issuedR_{i}||{p}egressReq_r_bits!=={ar}bits_id)$fatal(1,"read request scoreboard model{i}");issuedR_{i}=1;end',
            f'if(reqB_{i})begin if(!writeBusy_{i}||issuedB_{i}||{p}egressReq_b_bits!=={aw}bits_id)$fatal(1,"write request scoreboard model{i}");issuedB_{i}=1;end']
    lines += ['#1;clock=1;#1;clock=0;#1;cycle++;']
    for i in range(count):
        p=f'model_{i}_';ar=p+'tNasti_ar_';aw=p+'tNasti_aw_';w=p+'tNasti_w_'
        lines += [f'if(fire_{i}&&modelReset_{i})begin readBusy_{i}=0;writeBusy_{i}=0;readRemain_{i}=0;writeRemain_{i}=0;readBeat_{i}=0;issuedR_{i}=0;issuedB_{i}=0;{ar}valid=0;{aw}valid=0;{w}valid=0;end else begin',
            f'if(takeAR_{i})begin {ar}valid=0;arCount++;highIds+=({ar}bits_id>15);end',
            f'if(takeAW_{i})begin {aw}valid=0;awCount++;highIds+=({aw}bits_id>15);end',
            f'if(takeW_{i})begin writeRemain_{i}--;{w}valid=0;end',
            f'if(takeR_{i})begin if(!readBusy_{i}||!issuedR_{i})$fatal(1,"unsolicited read model{i}");if(readRemain_{i}==0)begin readBusy_{i}=0;issuedR_{i}=0;rCount++;end else begin readRemain_{i}--;readBeat_{i}++;end end',
            f'if(takeB_{i})begin if(!writeBusy_{i}||!issuedB_{i}||writeRemain_{i})$fatal(1,"unsolicited write model{i}");writeBusy_{i}=0;issuedB_{i}=0;bCount++;end end']
    lines += ['end endtask', 'initial begin']
    defaults = {'tAL':0, 'tCAS':14, 'tCMD':1, 'tCWD':10, 'tCCD':4, 'tFAW':25, 'tRAS':33,
        'tREFI':512, 'tRC':47, 'tRCD':14, 'tRFC':32, 'tRRD':8, 'tRP':14, 'tRTP':8, 'tRTRS':2, 'tWR':15, 'tWTR':8}
    for i in range(count):
        p=f'model_{i}_'
        lines += [f'fire_{i}=1;modelReset_{i}=1;', f'{p}tNasti_ar_bits_burst=1;{p}tNasti_aw_bits_burst=1;',
            f'{p}tNasti_ar_bits_size={sp[p+"tNasti_w_bits_data"][1].bit_length()-4};{p}tNasti_aw_bits_size={sp[p+"tNasti_w_bits_data"][1].bit_length()-4};',
            f'{p}tNasti_w_bits_strb=\'1;{p}tNasti_r_ready=1;{p}tNasti_b_ready=1;',
            f'{p}mmReg_bankAddr_offset=13;{p}mmReg_bankAddr_mask=7;{p}mmReg_rankAddr_offset=16;{p}mmReg_rankAddr_mask=3;',
            f'{p}mmReg_rowAddr_offset=18;{p}mmReg_rowAddr_mask=\'1;{p}mmReg_openPagePolicy=1;{p}mmReg_backendLatency=2;']
        for name,value in defaults.items(): lines.append(f'{p}mmReg_dramTimings_{name}={value};')
        if 'frfcfs' in profile:
            lines.append(f'{p}mmReg_schedulerWindowSize=7;{p}mmReg_transactionQueueDepth=7;')
        if profile.endswith('-llc'):
            lines.append(f'{p}mmReg_llc_wayBits=1;{p}mmReg_llc_setBits=2;{p}mmReg_llc_blockBits=6;{p}mmReg_llc_activeMSHRs=8;')
    lines += ['tick();tick();', 'for(int n=0;n<24000;n++)begin']
    for i in range(count):
        p=f'model_{i}_';ar=p+'tNasti_ar_';aw=p+'tNasti_aw_';w=p+'tNasti_w_';r=p+'tNasti_r_';b=p+'tNasti_b_'
        lines += [f'modelReset_{i}=n<22000&&(n%{997+i*42}==0);fire_{i}=n>=22000?1:((rnd()&3)!=0);',
            f'{r}ready=n>=22000?1:((rnd()&3)!=0);{b}ready=n>=22000?1:((rnd()&3)!=0);',
            f'if(!modelReset_{i}&&n<22000)begin',
            f'if(!readBusy_{i}&&(rnd()&7)==0)begin readBusy_{i}=1;{ar}valid=1;{ar}bits_id=rnd();{ar}bits_addr=(rnd()&31)<<6;{ar}bits_len=rnd()&3;readRemain_{i}={ar}bits_len;readBeat_{i}=0;end',
            f'if(!writeBusy_{i}&&(rnd()&7)==0)begin writeBusy_{i}=1;{aw}valid=1;{aw}bits_id=rnd();{aw}bits_addr=(rnd()&31)<<6;{aw}bits_len=rnd()&3;writeRemain_{i}={aw}bits_len+1;end end',
            f'if(writeBusy_{i}&&!{aw}valid&&writeRemain_{i}&&!{w}valid&&(n>=22000||(rnd()&3)!=0)){w}valid=1;{w}bits_last=(writeRemain_{i}==1);']
    lines += ['tick();end']
    for i in range(count):
        lines.append(f'if(readBusy_{i}||writeBusy_{i})$fatal(1,"model{i} did not drain");')
    lines += ['if(arCount<100||awCount<100||rCount<100||bCount<100||stalls<100||resets<10||highIds<100)$fatal(1,"insufficient transaction coverage");',
        '$display("{\\\"cycles\\\":%0d,\\\"reads\\\":%0d,\\\"writes\\\":%0d,\\\"read_responses\\\":%0d,\\\"write_responses\\\":%0d,\\\"stalls\\\":%0d,\\\"resets\\\":%0d,\\\"high_ids\\\":%0d}",cycle,arCount,awCount,rCount,bCount,stalls,resets,highIds);',
        '$finish;end endmodule']
    return '\n'.join(lines)+'\n', len(checks)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ['native-test', 'rtl-emitter', 'verilator', 'reference-dir', 'output-dir']:
        parser.add_argument('--' + name, type=Path, required=True)
    args = parser.parse_args()
    reference = args.reference_dir.resolve()
    out = args.output_dir.resolve(); out.mkdir(parents=True, exist_ok=True)
    provenance = json.loads((reference / 'provenance.json').read_text())
    for path, digest in provenance['sources'].items():
        assert sha(root / path) == digest, 'Regenerate original source fixture: ' + path
    assert len(provenance['cases']) == 4
    environment = dict(os.environ)
    environment['PATH'] = str(args.verilator.resolve().parent) + ':' + environment.get('PATH', '')
    native = args.native_test.resolve(); emitter = args.rtl_emitter.resolve()
    rows = []
    for case in provenance['cases']:
        name = case['label']; directory = out / name; directory.mkdir(exist_ok=True)
        frozen = reference / case['filename']; assert sha(frozen) == case['sha256']
        source = directory / 'source.v'; source.write_bytes(gzip.decompress(frozen.read_bytes()))
        assert sha(source) == case['uncompressed_sha256']
        fixture = directory / 'native.mlir'; sv = directory / 'native.sv'; tb = directory / 'tb.sv'
        commands = []
        def run(command, label):
            command = list(map(str, command)); commands.append(command)
            with (directory / (label + '.log')).open('w') as log:
                subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True, env=environment)
        run([native, '--export', fixture, case['count'], case['profile'], case['size_bits']], 'fixture')
        run([emitter, fixture, sv], 'emission')
        body, checked = testbench(source.read_text(), sv.read_text(), case['count'], case['profile'], case['size_bits'])
        text = sv.read_text(); names = re.findall(r'^module (\w+)', text, re.M)
        text = re.sub(r'\b(' + '|'.join(map(re.escape, names)) + r')\b', lambda m: 'Native_' + m[0], text)
        sv.write_text(text)
        tb.write_text(body.replace('MultiFASEDDDRNative nativeDUT', 'Native_MultiFASEDDDRNative nativeDUT'))
        run([args.verilator.resolve(), '--binary', '--timing', '--assert', '-Wno-fatal', '-j', '2',
            '--top-module', 'tb', '--Mdir', directory / 'obj', source, sv, tb], 'build')
        run([directory / 'obj/Vtb'], 'run')
        coverage = json.loads(re.search(r'^\{.*\}$', (directory / 'run.log').read_text(), re.M)[0])
        row = dict(name=name, models=case['count'], profile=case['profile'], size_bits=case['size_bits'],
            source_outputs_checked=checked, coverage=coverage, commands=commands,
            sha256={str(p): sha(p) for p in [frozen, source, fixture, sv, tb, directory / 'fixture.log',
                directory / 'emission.log', directory / 'build.log', directory / 'run.log']})
        (directory / 'verification.json').write_text(json.dumps(row, indent=2) + '\n')
        rows.append(row); print(name, coverage, flush=True)
    result = dict(passed=True, runs=rows, models=sum(r['models'] for r in rows),
        total_simulation_clocks=sum(r['coverage']['cycles'] for r in rows),
        native_test_sha256=sha(native), rtl_emitter_sha256=sha(emitter),
        test_sha256=sha(__file__), provenance_sha256=sha(reference / 'provenance.json'),
        scope='Production emitSimulatorRTL output versus complete original Scala timing, optional LLC and release components. All original IO outputs compare; response data/metadata and egress IDs are checked while valid. Native extra internal observations have no source IO counterpart. Independent causal scoreboards check IDs, write lengths, reset cancellation and drain. Wrapper attachment and full compiler behavior are separate checks; independent multi-model DDR MMIO and full matrix coverage remain pending.')
    (out / 'verification.json').write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    main()

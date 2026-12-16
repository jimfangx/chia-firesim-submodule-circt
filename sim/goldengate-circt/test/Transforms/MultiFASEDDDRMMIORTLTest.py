#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare joined DDR timing, Widget registers and MCRFile to original Scala RTL."""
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

def mmio_stimulus(count, schema):
    """AXI traffic plus an independent shadow of programmable words/errors.

    Read-only timing statistics are compared against the original model through
    every MCR read; their arithmetic is covered by the DDR component oracle.
    """
    words = len(schema); slots = 1 << (words - 1).bit_length()
    writable = [j for j, row in enumerate(schema) if row['properties']['writeable']]
    errors = {row['name']: j for j, row in enumerate(schema) if row['name'] in ('rrespError', 'brespError')}
    declarations = ['int mmioReads=0,mmioWrites=0,invalidReads=0,invalidWriteWaits=0,pausedWrites=0,zeroStrobes=0,errorCaptures=0;']
    drive, sample, final = [], [], []
    for i in range(count):
        declarations += [f'bit wa_{i}=0,wd_{i}=0,wc_{i}=0,wactive_{i}=0,ractive_{i}=0,rpending_{i}=0,sendA_{i}=0,sendD_{i}=0;',
            f'int ww_{i}=0,rw_{i}=0,wt_{i}=0,rt_{i}=0,wi_{i}=0,ri_{i}=0;',
            f'int unsigned wv_{i}=0,expected_{i}[{words}];bit [{words-1}:0] seenR_{i}=0,seenW_{i}=0;']
        choose = []
        for j in writable:
            row = schema[j]; prop = row['properties']; width = prop['width']; value = int(prop['initial'])
            name = row['name']
            # Keep geometry legal while exercising complete 32-bit stored words
            # and the original truncation at model programming ports.
            if name == 'schedulerWindowSize': value = 7
            if name == 'llc_wayBits': value = 1
            if name == 'llc_setBits': value = 2
            if name == 'llc_blockBits': value = 6
            if name == 'backendLatency': value = 2 + i % 3
            if name == 'relaxFunctionalModel': value = i % 2
            high = ((0x5a3719ad >> width) << width) if width < 32 else 0
            choose.append(f'{writable.index(j)}:begin ww_{i}={j};wv_{i}=32\'h{((value | high)&0xffffffff):08x};end')
        drive += [f'if(reset)begin wa_{i}=0;wd_{i}=0;wc_{i}=0;wactive_{i}=0;ractive_{i}=0;rpending_{i}=0;sendA_{i}=0;sendD_{i}=0;end',
            f'if(!reset&&!wactive_{i})begin wactive_{i}=1;case(wt_{i}%{len(writable)})\n' + '\n'.join(choose) + '\nendcase' +
            f' wi_{i}=(wt_{i}*19+{i}+1)&4095;if(n%6000>5900&&n<22000)ww_{i}={words}+(wt_{i}%{slots-words});end',
            f'if(wactive_{i}&&!wa_{i}&&(rnd()%3!=0))sendA_{i}=1;if(wactive_{i}&&!wd_{i}&&(rnd()%3!=0))sendD_{i}=1;',
            f'ctrl_{i}_aw_valid=!reset&&wactive_{i}&&!wa_{i}&&sendA_{i};ctrl_{i}_w_valid=!reset&&wactive_{i}&&!wd_{i}&&sendD_{i};ctrl_{i}_b_ready=!reset&&rnd()%5!=0;',
            f'ctrl_{i}_aw_bits_addr=32\'h4a530000|(ww_{i}<<2);ctrl_{i}_aw_bits_id=wi_{i};ctrl_{i}_aw_bits_len=0;ctrl_{i}_aw_bits_burst=1;ctrl_{i}_aw_bits_size=2;ctrl_{i}_w_bits_data=wv_{i};ctrl_{i}_w_bits_strb=wt_{i}%16;ctrl_{i}_w_bits_last=1;',
            f'if(!reset&&!ractive_{i})begin ractive_{i}=1;rw_{i}=rt_{i}%{slots};ri_{i}=(rt_{i}*23+{i}+1)&4095;end',
            f'ctrl_{i}_ar_valid=!reset&&ractive_{i}&&!rpending_{i};ctrl_{i}_ar_bits_addr=32\'h3b180000|(rw_{i}<<2);ctrl_{i}_ar_bits_id=ri_{i};ctrl_{i}_ar_bits_len=0;ctrl_{i}_ar_bits_burst=1;ctrl_{i}_ar_bits_size=2;ctrl_{i}_r_ready=!reset&&rnd()%5!=0;',
            f'hostRValid_{i}=rnd()%3==0;hostRReady_{i}=rnd()%4!=0;hostBValid_{i}=rnd()%3==0;hostBReady_{i}=rnd()%4!=0;hostRResp_{i}=rnd()%4;hostBResp_{i}=rnd()%4;']
        checked = '||'.join(f'rw_{i}=={j}' for j in writable + list(errors.values()))
        sample += [f'if(!reset)begin',
            f'if(ctrl_{i}_r_valid)begin if(!rpending_{i}||ctrl_{i}_r_bits_id!=ri_{i})$fatal(1,"MMIO read ID model{i}");if(({checked})&&ctrl_{i}_r_bits_data!==expected_{i}[rw_{i}])$fatal(1,"MMIO readback model{i} word=%0d got=%h expected=%h",rw_{i},ctrl_{i}_r_bits_data,expected_{i}[rw_{i}]);end',
            f'if(ctrl_{i}_b_valid&&(!wc_{i}||ctrl_{i}_b_bits_id!=wi_{i}))$fatal(1,"MMIO write response model{i}");',
            f'if(wa_{i}&&wd_{i}&&!wc_{i})begin if(ww_{i}<{words})begin expected_{i}[ww_{i}]=wv_{i};seenW_{i}[ww_{i}]=1;wc_{i}=1;mmioWrites++;if(!fire_{i})pausedWrites++;if(ctrl_{i}_w_bits_strb==0)zeroStrobes++;end else invalidWriteWaits++;end',
            f'if(ctrl_{i}_aw_valid&&ctrl_{i}_aw_ready)wa_{i}=1;if(ctrl_{i}_w_valid&&ctrl_{i}_w_ready)wd_{i}=1;',
            f'if(ctrl_{i}_b_valid&&ctrl_{i}_b_ready)begin wa_{i}=0;wd_{i}=0;wc_{i}=0;wactive_{i}=0;sendA_{i}=0;sendD_{i}=0;wt_{i}++;end',
            f'if(ctrl_{i}_ar_valid&&ctrl_{i}_ar_ready)rpending_{i}=1;if(ctrl_{i}_r_valid&&ctrl_{i}_r_ready)begin mmioReads++;if(rw_{i}>={words})invalidReads++;else seenR_{i}[rw_{i}]=1;rpending_{i}=0;ractive_{i}=0;rt_{i}++;end',
            f'if(hostRValid_{i}&&hostRReady_{i}&&hostRResp_{i}!=0)begin expected_{i}[{errors["rrespError"]}]=hostRResp_{i};errorCaptures++;end;',
            f'if(hostBValid_{i}&&hostBReady_{i}&&hostBResp_{i}!=0)begin expected_{i}[{errors["brespError"]}]=hostRResp_{i};errorCaptures++;end;', 'end',
            f'if(reset)begin ' + ''.join(f'expected_{i}[{j}]=32\'h{(int(row["properties"]["initial"])&0xffffffff):08x};' for j,row in enumerate(schema)) + 'end']
        final += [f'if(seenR_{i}!=={words}\'h{(1<<words)-1:x})$fatal(1,"MMIO register read coverage model{i}");',
            f'if((seenW_{i}&{words}\'h{sum(1<<j for j in writable):x})!=={words}\'h{sum(1<<j for j in writable):x})$fatal(1,"MMIO register write coverage model{i}");']
    final += ['if(mmioReads<100||mmioWrites<100||invalidReads==0||invalidWriteWaits==0||pausedWrites==0||zeroStrobes==0||errorCaptures==0)$fatal(1,"insufficient MMIO coverage");',
        '$display("{\\\"mmio_reads\\\":%0d,\\\"mmio_writes\\\":%0d,\\\"invalid_reads\\\":%0d,\\\"invalid_write_waits\\\":%0d,\\\"paused_writes\\\":%0d,\\\"zero_strobes\\\":%0d,\\\"error_captures\\\":%0d}",mmioReads,mmioWrites,invalidReads,invalidWriteWaits,pausedWrites,zeroStrobes,errorCaptures);']
    return declarations, drive, sample, final

def testbench(source, native, count, profile, size, schema):
    sp = ports(module(re.sub(r'//[^\n]*', '', source), 'MultiFASEDDDRMMIOReference'))
    np = ports(module(re.sub(r'//[^\n]*', '', native), 'MultiFASEDDDRMMIONative'))
    lines = ['module tb;', 'logic clock=0;', 'integer cycle=0;integer arCount=0,awCount=0,rCount=0,bCount=0,stalls=0,resets=0,highIds=0;',
        'int unsigned seed=32\'h892bf19d;', 'function automatic int unsigned rnd();seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;endfunction']
    for name, (direction, width) in sp.items():
        if name == 'clock': continue
        lines.append(('logic ' if direction == 'input' else 'wire ') + (f'[{width-1}:0] ' if width > 1 else '') + name + ('=0;' if direction == 'input' else ';'))
    lines.append('MultiFASEDDDRMMIOReference sourceDUT(' + ','.join(f'.{n}({n})' for n in sp) + ');')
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
        if name == 'reset' or name.startswith(('ctrl_', 'host', 'relaxed_')):
            assert name in sp and sp[name] == (direction, width), (name, sp.get(name))
            if direction == 'input': mapped[name] = name
            else:
                wire = 'native_' + name; mapped[name] = wire
                lines.append('wire ' + (f'[{width-1}:0] ' if width > 1 else '') + wire + ';')
                source_checked.add(name); guard = "1'b1"
                match = re.fullmatch(r'ctrl_(\d+)_(r|b)_bits_.*', name)
                if match: guard = f'ctrl_{match[1]}_{match[2]}_valid'
                checks.append(f'if(({guard})&&{wire}!=={name})$fatal(1,"cycle=%0d field={name} native=%h source=%h",cycle,{wire},{name});')
            continue
        if name == 'clock': mapped[name] = 'clock'; continue
        if direction == 'output' and name.startswith(('dram_', 'llc_mshrEntries_', 'llc_metadata_')):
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
    lines.append('MultiFASEDDDRMMIONative nativeDUT(' + ','.join(f'.{n}({v})' for n, v in mapped.items()) + ');')
    for i in range(count):
        prefix = f'model_{i}_'
        ar = prefix + 'tNasti_ar_'; aw = prefix + 'tNasti_aw_'; w = prefix + 'tNasti_w_'
        r = prefix + 'tNasti_r_'; b = prefix + 'tNasti_b_'; er = prefix + 'egressReq_r_'; eb = prefix + 'egressReq_b_'
        lines += [f'bit readBusy_{i}=0,writeBusy_{i}=0;int readRemain_{i}=0,writeRemain_{i}=0;int readBeat_{i}=0;bit issuedR_{i}=0,issuedB_{i}=0;',
            f'bit takeAR_{i},takeAW_{i},takeW_{i},takeR_{i},takeB_{i},reqR_{i},reqB_{i};',
            f'always_comb begin {prefix}egressResp_rBits_id={ar}bits_id;{prefix}egressResp_rBits_last=(readRemain_{i}==0);',
            f'{prefix}egressResp_rBits_data=({ar}bits_id<<16)^readBeat_{i}^32\'h{i+1:08x};',
            f'{prefix}egressResp_rBits_resp=2;{prefix}egressResp_rBits_user=1;{prefix}egressResp_bBits_id={aw}bits_id;{prefix}egressResp_bBits_resp=1;{prefix}egressResp_bBits_user=1;end']
    declarations, drive, sample, coverage_checks = mmio_stimulus(count, schema)
    lines += declarations
    lines += ['task tick;begin #1;if(cycle>1)begin', ''.join(checks), 'end']
    lines += sample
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
    lines += ['reset=1;']
    for i in range(count):
        p=f'model_{i}_'
        lines += [f'fire_{i}=1;modelReset_{i}=1;', f'{p}tNasti_ar_bits_burst=1;{p}tNasti_aw_bits_burst=1;',
            f'{p}tNasti_ar_bits_size={sp[p+"tNasti_w_bits_data"][1].bit_length()-4};{p}tNasti_aw_bits_size={sp[p+"tNasti_w_bits_data"][1].bit_length()-4};',
            f'{p}tNasti_w_bits_strb=\'1;{p}tNasti_r_ready=1;{p}tNasti_b_ready=1;']
    lines += ['tick();tick();', 'for(int n=0;n<24000;n++)begin']
    for i in range(count):
        p=f'model_{i}_';ar=p+'tNasti_ar_';aw=p+'tNasti_aw_';w=p+'tNasti_w_';r=p+'tNasti_r_';b=p+'tNasti_b_'
        lines += [f'modelReset_{i}=n<22000&&(n%{997+i*42}==0);fire_{i}=n>=22000?1:((rnd()&3)!=0);',
            f'{r}ready=n>=22000?1:((rnd()&3)!=0);{b}ready=n>=22000?1:((rnd()&3)!=0);',
            f'if(!modelReset_{i}&&n<22000)begin',
            f'if(!readBusy_{i}&&(rnd()&7)==0)begin readBusy_{i}=1;{ar}valid=1;{ar}bits_id=rnd();{ar}bits_addr=(rnd()&31)<<6;{ar}bits_len=rnd()&3;readRemain_{i}={ar}bits_len;readBeat_{i}=0;end',
            f'if(!writeBusy_{i}&&(rnd()&7)==0)begin writeBusy_{i}=1;{aw}valid=1;{aw}bits_id=rnd();{aw}bits_addr=(rnd()&31)<<6;{aw}bits_len=rnd()&3;writeRemain_{i}={aw}bits_len+1;end end',
            f'if(writeBusy_{i}&&!{aw}valid&&writeRemain_{i}&&!{w}valid&&(n>=22000||(rnd()&3)!=0)){w}valid=1;{w}bits_last=(writeRemain_{i}==1);']
    lines += ['reset=n<22000&&(n%6000<3);'] + drive
    lines += ['tick();end']
    for i in range(count):
        lines.append(f'if(readBusy_{i}||writeBusy_{i})$fatal(1,"model{i} did not drain");')
    lines += coverage_checks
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
        assert sha(reference / case['register_schema']) == case['register_schema_sha256']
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
        body, checked = testbench(source.read_text(), sv.read_text(), case['count'], case['profile'], case['size_bits'], json.loads((reference / case['register_schema']).read_text()))
        text = sv.read_text(); names = re.findall(r'^module (\w+)', text, re.M)
        text = re.sub(r'\b(' + '|'.join(map(re.escape, names)) + r')\b', lambda m: 'Native_' + m[0], text)
        sv.write_text(text)
        tb.write_text(body.replace('MultiFASEDDDRMMIONative nativeDUT', 'Native_MultiFASEDDDRMMIONative nativeDUT'))
        run([args.verilator.resolve(), '--binary', '--timing', '--assert', '-Wno-fatal', '-j', '2',
            '--top-module', 'tb', '--Mdir', directory / 'obj', source, sv, tb], 'build')
        run([directory / 'obj/Vtb'], 'run')
        coverage = {}
        for raw in re.findall(r'^\{.*\}$', (directory / 'run.log').read_text(), re.M): coverage.update(json.loads(raw))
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
        scope='Production emitSimulatorRTL output versus complete original Scala timing, optional LLC and release components. All original IO outputs compare; response data/metadata and egress IDs are checked while valid. Native extra internal observations have no source IO counterpart. Independent causal scoreboards check IDs, write lengths, reset cancellation and drain. Wrapper attachment and full compiler behavior are separate checks; all DDR register reads and legal writes, aliases, stalls, error capture, host reset and independently paused target clocks are compared through the original MCRFile. Writable words and error latches also have an independent readback scoreboard. Read-only writes are excluded. Full matrix coverage remains pending.')
    (out / 'verification.json').write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    main()

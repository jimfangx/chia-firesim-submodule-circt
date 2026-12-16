#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare DDR bank state, programming and complete timing models to Scala RTL."""
import argparse
import gzip
import hashlib
import itertools
import json
import os
from pathlib import Path
import re
import subprocess
from HostMemoryCrossbarRTLTest import module, ports
from FCFSLLCProgrammingRTLTest import testbench as programming_testbench


def sha(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()


def bank_testbench(source, native, bits):
    fields = ports(module(re.sub(r'//[^\n]*', '', native), 'GGFASEDBankStateTracker'))
    lines = ['module tb;', 'logic clock=0,reset=1,fire=1;', 'wire ref_clock=clock & fire;']
    bindings = []
    for name, (direction, width) in fields.items():
        value = {'clock': 'clock', 'reset': 'reset', 'targetFire': 'fire'}.get(name, name)
        if name not in ['clock', 'reset', 'targetFire']:
            lines.append(('logic ' if direction == 'input' else 'wire ') +
                         (f'[{width-1}:0] ' if width > 1 else '') + name +
                         ('=0;' if direction == 'input' else ';'))
        bindings.append(f'.{name}({value})')
    lines.append('GGFASEDBankStateTracker dut(' + ','.join(bindings) + ');')
    bindings = []
    checks = []
    source_fields = ports(module(re.sub(r'//[^\n]*', '', source), 'BankStateTracker'))
    for name, (direction, width) in source_fields.items():
        if name == 'clock':
            value = 'ref_clock'
        elif name == 'reset':
            value = 'reset'
        elif name.startswith('io_out_'):
            actual = name.removeprefix('io_out_')
            assert fields[actual] == ('output', width), (actual, fields[actual], width)
            value = 's_' + actual
            lines.append('wire ' + (f'[{width-1}:0] ' if width > 1 else '') + value + ';')
            checks.append(f'if({actual}!=={value})$fatal(1,"bank {actual} cycle=%0d",cycles);')
        else:
            value = name.removeprefix('io_')
            assert fields[value] == ('input', width), (value, fields[value], width)
        bindings.append(f'.{name}({value})')
    lines += ['BankStateTracker sourceDUT(' + ','.join(bindings) + ');',
              'int cycles=0,acts=0,stalls=0,resets=0,high_rows=0;',
              "int unsigned seed=32'h7153a92b;",
              'function automatic int unsigned rnd();seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;endfunction',
              'task tick;begin #1; if(cycles>0)begin ' + ''.join(checks) + ' end',
              f'acts+=fire&&!reset&&cmdUsesThisBank&&selectedCmd==1;high_rows+=fire&&!reset&&cmdUsesThisBank&&selectedCmd==1&&cmdRow[{bits-9}];',
              'stalls+=!fire;resets+=fire&&reset;#1;clock=1;#1;clock=0;#1;cycles++;end endtask',
              'initial begin tick();tick();reset=0;',
              'for(int i=0;i<12000;i++)begin',
              'reset=(i%397)==0;fire=(rnd()&3)!=0;cmdUsesThisBank=(rnd()&3)!=0;autoPRE=rnd()&1;cmdRow=rnd();selectedCmd=rnd()%8;']
    for name, (direction, width) in fields.items():
        if direction == 'input' and name.startswith('timings_'):
            lines.append(f'{name}=rnd();')
    lines += ['#1;',
              'if(cmdUsesThisBank&&!reset)case(selectedCmd)',
              '1:if(!canACT)selectedCmd=0;2:if(!canPRE)selectedCmd=0;',
              '3:if(!canCASW)selectedCmd=0;4:if(!canCASR)selectedCmd=0;endcase',
              'tick();end',
              'if(acts<20||high_rows<10||stalls<100||resets<10)$fatal(1,"bank coverage");',
              r'$display("{\"cycles\":%0d,\"acts\":%0d,\"high_rows\":%0d,\"stalls\":%0d,\"resets\":%0d}",cycles,acts,high_rows,stalls,resets);',
              '$finish;end endmodule']
    return '\n'.join(lines) + '\n'


def timing_testbench(source, native, bits):
    source_fields = ports(module(re.sub(r'//[^\n]*', '', source), 'DRAMOrganizationReference'))
    native_fields = ports(module(re.sub(r'//[^\n]*', '', native), 'GGFASEDFRFCFSTimingModel4'))
    lines = ['module tb;', 'logic clock=0,reset=1,fire=1;', 'wire ref_clock=clock & fire;']
    for name, (direction, width) in source_fields.items():
        if name in ['clock', 'reset']:
            continue
        lines.append(('logic ' if direction == 'input' else 'wire ') +
                     (f'[{width-1}:0] ' if width > 1 else '') + name +
                     ('=0;' if direction == 'input' else ';'))
    lines.append('DRAMOrganizationReference sourceDUT(' + ','.join(
        f'.{n}(' + ('ref_clock' if n == 'clock' else n) + ')' for n in source_fields) + ');')
    mapping = {'clock': 'clock', 'reset': 'reset', 'targetFire': 'fire'}
    for channel in ['ar', 'aw']:
        for native_suffix, source_suffix in [('Valid', 'valid'), ('Ready', 'ready'),
                                              ('Id', 'bits_id'), ('Len', 'bits_len'),
                                              ('Addr', 'bits_addr'), ('Burst', 'bits_burst')]:
            mapping[channel + native_suffix] = f'io_tNasti_{channel}_{source_suffix}'
    for native_name, source_name in [('wValid', 'io_tNasti_w_valid'), ('wReady', 'io_tNasti_w_ready'),
                                     ('wLast', 'io_tNasti_w_bits_last')]:
        mapping[native_name] = source_name
    for channel in ['r', 'b']:
        for suffix in ['Valid', 'Ready', 'Id', 'Resp', 'User'] + (['Last', 'Data'] if channel == 'r' else []):
            mapping[channel + suffix] = 'io_tNasti_' + channel + '_' + (
                suffix.lower() if suffix in ['Valid', 'Ready'] else 'bits_' + suffix.lower())
    for channel, word in [('r', 'Read'), ('b', 'Write')]:
        for suffix in ['Valid', 'Id']:
            mapping['egress' + word + suffix] = f'io_egressReq_{channel}_' + ('valid' if suffix == 'Valid' else 'bits')
        for suffix in ['Id', 'Resp', 'User'] + (['Last', 'Data'] if channel == 'r' else []):
            mapping['egress' + channel.upper() + suffix] = f'io_egressResp_{channel}Bits_{suffix.lower()}'
        mapping['egress' + channel.upper() + 'Ready'] = f'io_egressResp_{channel}Ready'
    for name in native_fields:
        if name.startswith('timings_'):
            mapping[name] = 'io_mmReg_dramTimings_' + name.removeprefix('timings_')
        elif name in ['bankAddrOffset', 'rankAddrOffset', 'rowAddrOffset', 'bankAddrMask', 'rankAddrMask', 'rowAddrMask']:
            mapping[name] = 'io_mmReg_' + name[:-6] + '_offset' if name.endswith('Offset') else 'io_mmReg_' + name[:-4] + '_mask'
        elif 'io_mmReg_' + name in source_fields:
            mapping[name] = 'io_mmReg_' + name
    bindings = []
    checks = []
    compared_outputs = set()
    for name, (direction, width) in native_fields.items():
        if direction == 'input':
            assert name in mapping, ('unmapped native timing input', name)
            value = mapping[name]
            assert value in ['clock', 'reset', 'fire'] or source_fields[value] == ('input', width), (name, value)
        else:
            value = 'n_' + name
            lines.append('wire ' + (f'[{width-1}:0] ' if width > 1 else '') + value + ';')
            if name in mapping:
                ref = mapping[name]
                assert source_fields[ref] == ('output', width), (name, ref, source_fields[ref], width)
                compared_outputs.add(ref)
                guard = '1'
                if name in ['rId', 'rData', 'rResp', 'rLast', 'rUser']:
                    guard = 'io_tNasti_r_valid'
                elif name in ['bId', 'bResp', 'bUser']:
                    guard = 'io_tNasti_b_valid'
                elif name == 'egressReadId':
                    guard = 'io_egressReq_r_valid'
                elif name == 'egressWriteId':
                    guard = 'io_egressReq_b_valid'
                checks.append(f'if({guard}&&{value}!=={ref})$fatal(1,"timing {name} cycle=%0d n=%h source=%h",cycles,{value},{ref});')
        bindings.append(f'.{name}({value})')
    assert compared_outputs == {name for name, (direction, _) in source_fields.items() if direction == 'output'}, 'Source timing output omitted from comparison'
    lines += ['Native_GGFASEDFRFCFSTimingModel4 dut(' + ','.join(bindings) + ');',
              'int cycles=0,reads=0,writes=0,replies=0,stalls=0,resets=0,sequence_id=0;',
              'bit read_busy=0,write_busy=0,ar_pending=0,aw_pending=0,w_pending=0;',
              'bit ar_fire,aw_fire,w_fire,r_fire,b_fire;',
              "int unsigned seed=32'hd723541b;",
              'function automatic int unsigned rnd();seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;endfunction',
              'task tick;begin #1; if(cycles>0)begin ' + ''.join(checks) + 'end',
              'ar_fire=fire&&io_tNasti_ar_valid&&io_tNasti_ar_ready;aw_fire=fire&&io_tNasti_aw_valid&&io_tNasti_aw_ready;',
              'w_fire=fire&&io_tNasti_w_valid&&io_tNasti_w_ready;r_fire=fire&&io_tNasti_r_valid&&io_tNasti_r_ready;',
              'b_fire=fire&&io_tNasti_b_valid&&io_tNasti_b_ready;',
              'stalls+=!fire;resets+=reset&&fire;#1;clock=1;#1;clock=0;#1;cycles++;',
              'if(fire)begin if(reset)begin read_busy=0;write_busy=0;ar_pending=0;aw_pending=0;w_pending=0;end',
              'else begin if(ar_fire)begin ar_pending=0;reads++;end if(aw_fire)begin aw_pending=0;writes++;end',
              'if(w_fire)w_pending=0;if(r_fire)begin read_busy=0;replies++;end if(b_fire)begin write_busy=0;replies++;end end end end endtask',
              'initial begin',
              'io_tNasti_w_bits_last=1;io_tNasti_ar_bits_burst=1;io_tNasti_aw_bits_burst=1;',
              'io_egressResp_rBits_last=1;io_tNasti_r_ready=1;io_tNasti_b_ready=1;',
              'io_mmReg_openPagePolicy=1;io_mmReg_backendLatency=2;',
              'io_mmReg_bankAddr_offset=13;io_mmReg_bankAddr_mask=7;io_mmReg_rankAddr_offset=16;io_mmReg_rankAddr_mask=3;',
              f'io_mmReg_rowAddr_offset=0;io_mmReg_rowAddr_mask={bits-8}\'h{(1 << (bits-8))-1:X};']
    timing_defaults = {'tAL': 0, 'tCAS': 14, 'tCMD': 1, 'tCWD': 10, 'tCCD': 4,
                       'tFAW': 25, 'tRAS': 33, 'tREFI': 512, 'tRC': 47, 'tRCD': 14,
                       'tRFC': 32, 'tRRD': 8, 'tRP': 14, 'tRTP': 8, 'tRTRS': 2, 'tWR': 15, 'tWTR': 8}
    for name, value in timing_defaults.items():
        lines.append(f'io_mmReg_dramTimings_{name}={value};')
    for name in ['io_tNasti_aw_bits_size', 'io_tNasti_ar_bits_size']:
        if name in source_fields:
            lines.append(name + '=3;')
    if 'io_tNasti_w_bits_strb' in source_fields:
        lines.append("io_tNasti_w_bits_strb='1;")
    if 'io_mmReg_schedulerWindowSize' in source_fields:
        lines.append('io_mmReg_schedulerWindowSize=7;io_mmReg_transactionQueueDepth=7;')
    lines += ['tick();tick();reset=0;', 'for(int i=0;i<16512;i++)begin',
              'reset=i<16000&&(i%997)==0;fire=i>=16000?1:((rnd()&3)!=0);',
              'io_tNasti_r_ready=i>=16000?1:((rnd()&3)!=0);io_tNasti_b_ready=i>=16000?1:((rnd()&3)!=0);',
              'if(!reset&&i<16000)begin',
              f'if(!read_busy&&(rnd()&3)==0)begin read_busy=1;ar_pending=1;io_tNasti_ar_bits_addr=37\'h123400|((sequence_id&1)?(37\'h1<<{bits-9}):0);sequence_id++;io_tNasti_ar_bits_id=rnd();end',
              f'if(!write_busy&&(rnd()&3)==0)begin write_busy=1;aw_pending=1;w_pending=1;io_tNasti_aw_bits_addr=37\'h345600|((sequence_id&1)?(37\'h1<<{bits-9}):0);sequence_id++;io_tNasti_aw_bits_id=rnd();end',
              'end', 'io_tNasti_ar_valid=ar_pending;io_tNasti_aw_valid=aw_pending;io_tNasti_w_valid=w_pending;',
              'io_egressResp_rBits_id=io_tNasti_ar_bits_id;io_egressResp_bBits_id=io_tNasti_aw_bits_id;',
              'tick();end',
              'if(read_busy||write_busy||reads<100||writes<100||replies<200||stalls<100||resets<5)$fatal(1,"timing drain/coverage");',
              r'$display("{\"cycles\":%0d,\"reads\":%0d,\"writes\":%0d,\"replies\":%0d,\"stalls\":%0d,\"resets\":%0d}",cycles,reads,writes,replies,stalls,resets);',
              '$finish;end endmodule']
    return '\n'.join(lines) + '\n'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ['bank-test', 'mmio-test', 'timing-test', 'firtool', 'verilator', 'reference-dir', 'output-dir']:
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--kind', choices=['bank', 'programming', 'timing', 'all'], default='all')
    args = parser.parse_args()
    out = args.output_dir.resolve(); out.mkdir(parents=True, exist_ok=True)
    reference = args.reference_dir.resolve()
    manifest = json.loads((reference / 'provenance.json').read_text())
    repo = Path(__file__).resolve().parents[6]
    for name, expected in manifest['sources'].items():
        assert sha(repo / name) == expected, 'Regenerate source oracle: ' + name
    for name, expected in manifest['products'].items():
        assert sha(reference / name) == expected, name
    environment = dict(os.environ)
    environment['PATH'] = str(args.verilator.resolve().parent) + ':' + environment.get('PATH', '')
    rows = []
    cases = [(f'bank-{bits}', 'bank', bits, '') for bits in [33, 34, 36]]
    cases += [(f'programming-{bits}-{profile}', 'programming', bits, profile)
              for bits, profile in itertools.product([33, 34, 36], ['fcfs', 'fcfs-llc', 'frfcfs', 'frfcfs-llc'])]
    cases += [(f'timing-{bits}-{profile}', 'timing', bits, profile)
              for bits, profile in itertools.product([33, 34, 36], ['fcfs', 'frfcfs'])]
    for name, kind, bits, profile in cases:
        if args.kind not in ['all', kind]:
            continue
        directory = out / name; directory.mkdir(exist_ok=True)
        commands = []
        def run(command, label, timeout=300):
            command = list(map(str, command)); commands.append(command)
            with (directory / (label + '.log')).open('w') as log:
                subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True,
                               timeout=timeout, env=environment)
        source = directory / 'source.v'
        source.write_bytes(gzip.decompress((reference / (name + '.v.gz')).read_bytes()))
        native = directory / 'native.sv'; fixture = directory / 'native.mlir'
        if kind == 'bank':
            run([args.bank_test.resolve(), fixture, bits], 'fixture')
        elif kind == 'programming':
            run([args.mmio_test.resolve(), '--fixture', fixture, profile, bits], 'fixture')
        else:
            run([args.timing_test.resolve(), '--organization', fixture, bits, profile, 4], 'fixture')
        run([args.firtool.resolve(), fixture, '--format=mlir', '--disable-all-randomization', '--strip-debug-info', '-o', native], 'lower')
        if kind == 'bank':
            body = bank_testbench(source.read_text(), native.read_text(), bits)
        elif kind == 'programming':
            catalogue = directory / 'catalogue.json'
            run([args.mmio_test.resolve(), '--catalogue', catalogue, profile, bits], 'catalogue')
            registers = json.loads(catalogue.read_text())
            original = json.loads((reference / (name + '.json')).read_text())
            assert len(original) == len(registers)
            for a, b in zip(original, registers):
                assert a['name'] == b['name'] and a['offset'] == b['index'] * 4
                assert a['properties'] == {k: b[k] for k in ['width', 'writeable', 'initial']}, (name, a, b)
            body = programming_testbench(source.read_text(), native.read_text(), registers,
                                        source_name='DRAMOrganizationProgrammingWidget', exact_coverage=True)
        else:
            body = timing_testbench(source.read_text(), native.read_text(), bits)
            text = native.read_text()
            names = re.findall(r'^module (\w+)', text, re.M)
            text = re.sub(r'\b(' + '|'.join(map(re.escape, names)) + r')\b', lambda m: 'Native_' + m[0], text)
            native.write_text(text)
        tb = directory / 'tb.sv'; tb.write_text(body)
        run([args.verilator.resolve(), '--binary', '--timing', '--assert', '-Wno-fatal', '-j', '2',
             '--top-module', 'tb', '--Mdir', directory / 'obj', source, native, tb], 'build')
        run([directory / 'obj/Vtb'], 'run')
        output = (directory / 'run.log').read_text()
        coverage = json.loads(re.search(r'^\{.*\}$', output, re.M)[0])
        row = {'name': name, 'kind': kind, 'size_bits': bits, 'profile': profile,
               'coverage': coverage, 'commands': commands,
               'sha256': {str(p): sha(p) for p in [source, native, tb]}}
        rows.append(row)
        (directory / 'verification.json').write_text(json.dumps(row, indent=2) + '\n')
        print(name, json.dumps(coverage), flush=True)
    result = {'passed': True, 'runs': rows, 'provenance_sha256': sha(reference / 'provenance.json'),
              'total_cycles': sum(row['coverage']['cycles'] for row in rows),
              'scope': 'Original Scala bank state and complete no-LLC timing-model RTL plus the original Widget/MCRFile programming ABI. Programming probes tie observations to zero; timing probes use causal one-beat transactions with independent targetFire stalls.'}
    (out / 'verification.json').write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
# See LICENSE for license details.
"""Replay original FASED token/counter source cones, with explicit stage cuts."""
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
    src = ports(module(re.sub(r'//[^\n]*', '', source), 'Ref_MultiFASEDTokenCounterReference'))
    dst = ports(module(re.sub(r'//[^\n]*', '', native), 'MultiFASEDTokenCounterNative'))
    mapping = {}
    names = {'arReady': 'ar_ready', 'arValid': 'ar_valid', 'rReady': 'r_ready',
             'rValid': 'r_valid', 'rLast': 'r_bits_last', 'awReady': 'aw_ready',
             'awValid': 'aw_valid', 'bReady': 'b_ready', 'bValid': 'b_valid'}
    for name, shape in dst.items():
        match = re.fullmatch(r'transactions_(\d+)_(\w+)', name)
        mapped = f'transactions_{match[1]}_{names[match[2]]}' if match else name
        assert src.get(mapped) == shape, (name, mapped, shape, src.get(mapped))
        mapping[name] = mapped
    extras = set(src) - set(mapping.values())
    resets = {f'writeEgressReset_{i}' for i in range(count)}
    assert {n for n in extras if src[n][0] == 'output'} == resets
    lines = ['module tb;', 'logic clock=0,reset=1;']
    for name, (direction, width) in src.items():
        if name in ['clock', 'reset']:
            continue
        lines.append(('logic ' if direction == 'input' else 'wire ') +
                     (f'[{width-1}:0] ' if width > 1 else '') + 's_' + name +
                     ('=0;' if direction == 'input' else ';'))
    for name, (direction, width) in dst.items():
        if direction == 'output':
            lines.append('wire ' + (f'[{width-1}:0] ' if width > 1 else '') + 'n_' + name + ';')
    def signal(n):
        return n if n in ['clock', 'reset'] else 's_' + n
    lines += ['Ref_MultiFASEDTokenCounterReference sourceDUT(' + ','.join(
        f'.{n}({signal(n)})' for n in src) + ');',
        'MultiFASEDTokenCounterNative nativeDUT(' + ','.join(
        f'.{n}({signal(mapping[n]) if d == "input" else "n_"+n})' for n, (d, _) in dst.items()) + ');',
        r'''longint unsigned seed=64'h14a891649dc9d307;
function automatic longint unsigned rnd();seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;endfunction
int host_cycles=0,comparison_cycles=0,full_samples=0,idle_samples=0,blocked_resets=0,independent_fires=0,cap32_full=0;
initial begin
#1;clock=1;#1;clock=0;#1;host_cycles++;
for(int cycle=0;cycle<24000;cycle++)begin
reset=cycle<3 || (cycle%5000<3);
''']
    for name, (direction, width) in src.items():
        if direction != 'input' or name in ['clock', 'reset']:
            continue
        if name not in mapping.values():
            lines.append(f's_{name}=clock;' if name.endswith('_hBits_clock') else f's_{name}=0;')
        else:
            lines.append(f's_{name}=' + ('{rnd(),rnd()};' if width > 64 else 'rnd();'))
    lines += ['#1;']
    for name, (direction, _) in dst.items():
        if direction == 'output':
            lines.append(f'if(n_{name}!==s_{mapping[name]})$fatal(1,"cycle=%0d {name} native=%h source=%h",cycle,n_{name},s_{mapping[name]});')
    for i in range(count):
        limit = min(base, [1, 3, 10, 17, 33, 2, 8, 16][i % 8])
        lines += [f'if(n_egressReset_{i}!==s_writeEgressReset_{i})$fatal(1,"write reset differs");',
                  f'if(!reset&&(n_readCount_{i}=={limit}||n_writeCount_{i}=={limit}))full_samples++;',
                  f'if(!reset&&n_hostMemIdle_{i})idle_samples++;',
                  f'if(!reset&&s_hPort_{i}_hBits_reset&&!n_hostMemIdle_{i}&&!n_targetFire_{i})blocked_resets++;']
        if limit == 32:
            lines.append(f'if(!reset&&(n_readCount_{i}==32||n_writeCount_{i}==32))cap32_full++;')
        if i:
            lines.append(f'if(!reset&&n_targetFire_0!=n_targetFire_{i})independent_fires++;')
    lines += ['comparison_cycles++;#1;clock=1;#1;clock=0;#1;host_cycles++;end']
    if base == 32 and count > 4:
        lines.append('if(cap32_full==0)$fatal(1,"32-request counter never filled");')
    lines += [
              'if(full_samples==0||idle_samples==0||blocked_resets==0||independent_fires==0)$fatal(1,"missing counter/gate coverage");',
              '$display("PASS host_cycles=%0d comparison_cycles=%0d full=%0d idle=%0d blocked_resets=%0d independent=%0d cap32_full=%0d",host_cycles,comparison_cycles,full_samples,idle_samples,blocked_resets,independent_fires,cap32_full);$finish;end', 'endmodule']
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for n in ['native-test', 'firtool', 'verilator', 'reference-dir', 'output-dir']:
        parser.add_argument('--' + n, type=Path, required=True)
    args = parser.parse_args()
    args.output_dir.mkdir(parents=True, exist_ok=True)
    provenance = json.loads((args.reference_dir / 'provenance.json').read_text())
    runs = []
    for case in provenance['oracles']:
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
        commands = [[str(args.native_test), str(out / 'native.mlir'), str(count), str(base)],
                    [str(args.firtool), str(out / 'native.mlir'), '--format=mlir',
                     '--disable-all-randomization', '--strip-debug-info', '-o', str(out / 'native.sv')]]
        for i, command in enumerate(commands):
            with (out / f'command-{i}.log').open('w') as log:
                subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=300)
        (out / 'tb.sv').write_text(bench(source, (out / 'native.sv').read_text(), count, base))
        commands += [[str(args.verilator), '--binary', '--timing', '--assert', '-Wno-fatal', '-j', '2',
                      '--top-module', 'tb', '--Mdir', str(out / 'obj'), str(out / 'source.sv'), str(out / 'native.sv'), str(out / 'tb.sv')],
                     [str(out / 'obj/Vtb')]]
        for i, command in enumerate(commands[2:], 2):
            with (out / f'command-{i}.log').open('w') as log:
                subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=900)
        log = (out / 'command-3.log').read_text()
        match = re.search(r'PASS host_cycles=(\d+) comparison_cycles=(\d+) full=(\d+) idle=(\d+) blocked_resets=(\d+) independent=(\d+) cap32_full=(\d+)', log)
        assert match, log
        coverage = dict(zip(['host_cycles', 'comparison_cycles', 'full_samples', 'idle_samples', 'blocked_resets', 'independent_fires', 'cap32_full'], map(int, match.groups())))
        assert coverage['host_cycles'] == 24001 and coverage['comparison_cycles'] == 24000
        if base == 32 and count > 4:
            assert coverage['cap32_full'] > 0
        runs.append({'count': count, 'base': base, 'coverage': coverage, 'commands': commands,
                     'sha256': {str(out / n): sha(out / n) for n in ['native.mlir', 'native.sv', 'source.sv', 'tb.sv']}})
        print(count, base, coverage, flush=True)
    record = {'passed': True, 'scope': provenance['scope'], 'native_test_sha256': sha(args.native_test),
              'comparison_cycles': sum(r['coverage']['comparison_cycles'] for r in runs),
              'host_cycles': sum(r['coverage']['host_cycles'] for r in runs), 'runs': runs}
    (args.output_dir / 'verification.json').write_text(json.dumps(record, indent=2) + '\n')


if __name__ == '__main__':
    main()

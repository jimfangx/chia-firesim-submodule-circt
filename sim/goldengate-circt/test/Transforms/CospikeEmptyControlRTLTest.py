#!/usr/bin/env python3
"""Compare every lowered original-source/native empty-control output per cycle."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def ports(path, module):
    match = re.search(r'\bmodule\s+' + re.escape(module) + r'\s*\((.*?)\);', Path(path).read_text(), re.S)
    assert match, module
    result, direction, width = {}, None, ''
    for item in match[1].split(','):
        item = re.sub(r'//[^\n]*', '', item).strip()
        parsed = re.fullmatch(r'(?:(input|output)\s+(?:(?:wire|logic)\s+)?)?(\[[^\]]+\]\s*)?(\w+)', item)
        assert parsed, repr(item)
        if parsed[1]:
            direction, width = parsed[1], parsed[2] or ''
        elif parsed[2]:
            width = parsed[2]
        assert direction
        result[parsed[3]] = (direction, width.strip())
    return result


def run(command, log, cwd):
    with Path(log).open('w') as stream:
        result = subprocess.run(list(map(str, command)), cwd=cwd, stdout=stream, stderr=subprocess.STDOUT)
    if result.returncode:
        raise RuntimeError(str(log))
    return result.returncode


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--native', type=Path, required=True)
    parser.add_argument('--verilator', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--cycles', type=int, default=64000)
    args = parser.parse_args()
    args.source, args.native, args.output = args.source.resolve(), args.native.resolve(), args.output.resolve()
    args.output.mkdir(parents=True, exist_ok=False)
    source = ports(args.source, 'EmptyControlSourceTop')
    native = ports(args.native, 'EmptyCospikeControl')
    normalized = {name.removeprefix('io_'): info for name, info in source.items()}
    assert normalized == native, (normalized, native)
    inputs = {name: info[1] for name, info in normalized.items() if info[0] == 'input'}
    outputs = {name: info[1] for name, info in normalized.items() if info[0] == 'output'}
    declarations = ['input ' + width + ' ' + name for name, width in inputs.items()]
    declarations.append('output mismatch')
    lines = ['module CompareEmptyControl(' + ', '.join(declarations) + ');']
    for name, width in outputs.items():
        lines += [f'wire {width} source_{name};', f'wire {width} native_{name};']
    def connections(items, original):
        result = []
        for name, (direction, _) in items.items():
            normalized_name = name.removeprefix('io_')
            signal = normalized_name if direction == 'input' else original + '_' + normalized_name
            result.append('.' + name + '(' + signal + ')')
        return ', '.join(result)
    lines += ['EmptyControlSourceTop source(' + connections(source, 'source') + ');',
              'EmptyCospikeControl native(' + connections(native, 'native') + ');',
              'assign mismatch = ' + ' | '.join('(source_' + name + ' !== native_' + name + ')' for name in outputs) + ';',
              'endmodule']
    wrapper = args.output / 'compare.sv'
    wrapper.write_text('\n'.join(lines) + '\n')
    assignments = []
    for name, width in inputs.items():
        if name in ['clock', 'reset']:
            continue
        bits = int(re.search(r'\[(\d+):0\]', width)[1]) + 1 if width else 1
        assert bits <= 32
        value = '0' if name.endswith('_len') else 'next()'
        assignments.append(f'dut.{name} = {value} & {hex((1 << bits) - 1)}ULL;')
    cpp = args.output / 'test.cpp'
    cpp.write_text('''#include "VCompareEmptyControl.h"
#include "verilated.h"
#include <cstdint>
#include <iostream>
int main(){VCompareEmptyControl dut;uint64_t state=0x49a51d3c7ULL;
auto next=[&](){state^=state<<13;state^=state>>7;state^=state<<17;return state;};
for(unsigned i=0;i<''' + str(args.cycles) + ''';++i){
dut.clock=0;dut.reset=(i<6)||(i%97==0)||(i%601<4);
''' + '\n'.join(assignments) + '''
dut.eval();if(dut.mismatch){std::cerr<<"empty control mismatch before edge "<<i<<"\\n";return 1;}
dut.clock=1;dut.eval();if(dut.mismatch){std::cerr<<"empty control mismatch after edge "<<i<<"\\n";return 1;}
}dut.final();std::cout<<"PASS every original source/native empty-control output for ''' + str(args.cycles) + ''' cycles\\n";}
''')
    command = [args.verilator, '--cc', '--exe', '--build', '-j', '1', '--top-module', 'CompareEmptyControl',
               '--Mdir', args.output / 'obj', '-Wno-fatal', '--x-initial', '0', '--x-assign', '0',
               args.source, args.native, wrapper, cpp]
    run(command, args.output / 'build.log', args.output)
    binary = args.output / 'obj/VCompareEmptyControl'
    run([binary], args.output / 'run.log', args.output)
    files = [Path(__file__).resolve(), args.source, args.native, wrapper, cpp, args.verilator.resolve(),
             binary, args.output / 'build.log', args.output / 'run.log']
    record = dict(status='passed_every_original_source_native_empty_control_output_cycle', cycles=args.cycles,
                  compared_outputs=len(outputs), source_module='EmptyControlSourceTop', native_module='EmptyCospikeControl',
                  command=list(map(str, command)), input_sha256={str(p): digest(p) for p in files},
                  scope='All lowered empty-MCR outputs including independent AW/W/AR readiness, held IDs, response valid/data/metadata and zero strobes. Original source and native invalids lowered by the same CIRCT flags with deterministic Verilator X policy. Random independent request/response inputs and repeated resets. Does not establish CPU/FPGA region binding, original target cell or runtime/FPGA/fullmatrix support.',
                  full_matrix_complete=False)
    (args.output / 'verification.json').write_text(json.dumps(record, indent=2) + '\n')
    print(record['status'], record['cycles'], 'cycles', flush=True)


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
"""Exercise a private FIRRTL implementation called from opaque source Verilog.

The visible FIRRTL instance has unused outputs and constant inputs. Only the
original DontTouches preserve the implementation's external port contract.
Compare emitted hardware with stock firtool and execute both implementations.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import time


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def quoted(value):
    return '"' + ''.join(c if 32 <= ord(c) < 127 and c not in ['"', '\\']
                         else '\\%02X' % ord(c) for c in value) + '"'


def fixture(aggregate=False, protected=True, invalid=False):
    if aggregate:
        payload = '!firrtl.bundle<data flip: vector<uint<8>, 2>, out: uint<8>>'
        unit_ports = 'out %io: ' + payload
        instance_ports = 'out io: ' + payload
        results = '%dc, %dr, %dio'
        dummy = f'''%di = firrtl.subfield %dio[data] : {payload}
   %da = firrtl.subindex %di[0] : !firrtl.vector<uint<8>, 2>
   %db = firrtl.subindex %di[1] : !firrtl.vector<uint<8>, 2>
   firrtl.connect %da, %zero : !firrtl.uint<8>, !firrtl.uint<8>
   firrtl.connect %db, %zero : !firrtl.uint<8>, !firrtl.uint<8>'''
        operands = f'''%data = firrtl.subfield %io[data] : {payload}
   %a = firrtl.subindex %data[0] : !firrtl.vector<uint<8>, 2>
   %b = firrtl.subindex %data[1] : !firrtl.vector<uint<8>, 2>
   %d = firrtl.subfield %io[out] : {payload}'''
        addition = '%b'
        selectors = ['io.data', 'io.out']
        connections = '.io_data_0(I),.io_data_1(8\'d1),.io_out(O)'
    else:
        unit_ports = 'in %a: !firrtl.uint<8>, out %d: !firrtl.uint<8>'
        instance_ports = 'in a: !firrtl.uint<8>, out d: !firrtl.uint<8>'
        results = '%dc, %dr, %da, %dd'
        dummy = 'firrtl.connect %da, %zero : !firrtl.uint<8>, !firrtl.uint<8>'
        operands = ''
        addition = '%one'
        selectors = ['a', 'd']
        connections = '.a(I),.d(O)'
    annotations = []
    if protected:
        annotations += [{'class': 'firrtl.transforms.DontTouchAnnotation',
                         'target': '~RawDontTouch|ProtectedUnit>' + selector}
                        for selector in selectors]
    if invalid:
        annotations[0]['target'] = '~RawDontTouch|ProtectedUnit>missing'
    annotations += [
        {'class': 'goldengate.BackendArchiveSentinel', 'value': 'Do not replay GG archives'},
        {'class': 'firrtl.transforms.BlackBoxInlineAnno',
         'target': '~RawDontTouch|OpaqueCaller', 'name': 'opaque_caller.sv',
         'text': 'module OpaqueCaller(input clock, input reset, input [7:0] I, '
                 'output [7:0] O); ProtectedUnit dut(.clock(clock),.reset(reset),'
                 + connections + '); endmodule\n'}]
    attributes = '[' + ', '.join('{' + ', '.join(k + ' = ' + quoted(v)
                                                for k, v in a.items()) + '}'
                                 for a in annotations) + ']'
    return f'''module {{
 firrtl.circuit "RawDontTouch" attributes {{rawAnnotations = {attributes}}} {{
  firrtl.module @RawDontTouch(in %clock: !firrtl.clock, in %reset: !firrtl.uint<1>, in %I: !firrtl.uint<8>, out %O: !firrtl.uint<8>) {{
   {results} = firrtl.instance dummy @ProtectedUnit(in clock: !firrtl.clock, in reset: !firrtl.uint<1>, {instance_ports})
   %zero = firrtl.constant 0 : !firrtl.uint<8>
   firrtl.connect %dc, %clock : !firrtl.clock, !firrtl.clock
   firrtl.connect %dr, %reset : !firrtl.uint<1>, !firrtl.uint<1>
   {dummy}
   %oc, %or, %oi, %oo = firrtl.instance caller @OpaqueCaller(in clock: !firrtl.clock, in reset: !firrtl.uint<1>, in I: !firrtl.uint<8>, out O: !firrtl.uint<8>)
   firrtl.connect %oc, %clock : !firrtl.clock, !firrtl.clock
   firrtl.connect %or, %reset : !firrtl.uint<1>, !firrtl.uint<1>
   firrtl.connect %oi, %I : !firrtl.uint<8>, !firrtl.uint<8>
   firrtl.connect %O, %oo : !firrtl.uint<8>, !firrtl.uint<8>
  }}
  firrtl.module @ProtectedUnit(in %clock: !firrtl.clock, in %reset: !firrtl.uint<1>, {unit_ports}) attributes {{sym_visibility = "private"}} {{
   {operands}
   %one = firrtl.constant 1 : !firrtl.uint<8>
   %zero = firrtl.constant 0 : !firrtl.uint<8>
   %state = firrtl.regreset %clock, %reset, %zero : !firrtl.clock, !firrtl.uint<1>, !firrtl.uint<8>, !firrtl.uint<8>
   %sum = firrtl.add %a, {addition} : (!firrtl.uint<8>, !firrtl.uint<8>) -> !firrtl.uint<9>
   %next = firrtl.bits %sum 7 to 0 : (!firrtl.uint<9>) -> !firrtl.uint<8>
   firrtl.connect %state, %next : !firrtl.uint<8>, !firrtl.uint<8>
   firrtl.connect %d, %state : !firrtl.uint<8>, !firrtl.uint<8>
  }}
  firrtl.extmodule @OpaqueCaller(in clock: !firrtl.clock, in reset: !firrtl.uint<1>, in I: !firrtl.uint<8>, out O: !firrtl.uint<8>) attributes {{defname = "OpaqueCaller"}}
 }}
}}
'''


DRIVER = '''#include "VRawDontTouch.h"
#include "verilated.h"
int main() {
  VRawDontTouch model;
  for (unsigned cycle = 0; cycle < 512; ++cycle) {
    model.reset = cycle < 3 || cycle == 128 || cycle == 383;
    model.I = (cycle * 17 + 91) & 255;
    model.clock = 0; model.eval();
    model.clock = 1; model.eval();
    unsigned expected = model.reset ? 0 : ((model.I + 1) & 255);
    if (model.O != expected) return 1;
  }
  model.final();
  return 0;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emitter', type=Path, required=True)
    parser.add_argument('--firtool', type=Path, required=True)
    parser.add_argument('--verilator', type=Path, required=True)
    parser.add_argument('--output-dir', type=Path, required=True)
    args = parser.parse_args()
    output_root = args.output_dir.resolve()
    output_root.mkdir(parents=True, exist_ok=True)
    output = output_root / ('run-' + str(time.time_ns()))
    output.mkdir()
    emitter, firtool, verilator = (p.resolve() for p in
                                    [args.emitter, args.firtool, args.verilator])
    steps = []

    def run(name, command, directory, expect_success=True):
        with (directory / (name + '.log')).open('w') as log:
            result = subprocess.run([str(p) for p in command], stdout=log,
                                    stderr=subprocess.STDOUT, cwd=directory)
        steps.append({'name': name, 'command': [str(p) for p in command],
                      'returncode': result.returncode,
                      'log_sha256': digest(directory / (name + '.log'))})
        if expect_success and result.returncode:
            raise AssertionError((directory / (name + '.log')).read_text(errors='replace')[-4000:])
        return result.returncode

    cases = []
    for aggregate in [False, True]:
        directory = output / ('aggregate' if aggregate else 'ground')
        directory.mkdir()
        mlir = directory / 'fixture.mlir'
        mlir.write_text(fixture(aggregate))
        before = digest(mlir)
        run('native-emission', [emitter, mlir, directory / 'native.sv'], directory)
        assert digest(mlir) == before
        # Stock firtool's unknown-class policy differs from GG's archive policy;
        # remove only that unrelated sentinel for the standard compiler oracle.
        oracle_input = directory / 'oracle.mlir'
        oracle_input.write_text(mlir.read_text().replace(
            '{class = "goldengate.BackendArchiveSentinel", value = "Do not replay GG archives"}, ', ''))
        oracle_dir = directory / 'oracle-export'
        oracle_dir.mkdir()
        run('oracle-emission', [firtool, '--format=mlir', '--split-verilog', oracle_input,
                                '-o', oracle_dir], directory)
        driver = directory / 'driver.cpp'
        driver.write_text(DRIVER)
        for implementation in ['native', 'oracle']:
            if implementation == 'native':
                sources = [directory / 'native.sv', directory / 'opaque_caller.sv']
            else:
                sources = sorted(oracle_dir.glob('*.sv'))
                assert sources
            model = directory / (implementation + '-model')
            run(implementation + '-build', [verilator, '--cc', '--exe', '--build',
                '--build-jobs', '1', '--top-module', 'RawDontTouch', '-Wno-fatal',
                '--Mdir', model, '-o', directory / implementation,
                *sources, driver], directory)
            run(implementation + '-run', [directory / implementation], directory)
        cases.append({'aggregate': aggregate, 'target_cycles_per_implementation': 512,
                      'source_sha256': before})

        good = {n: digest(directory / n) for n in ['native.sv', 'native.sv.memory-origins.json']}
        invalid = directory / 'invalid.mlir'
        invalid.write_text(fixture(aggregate, invalid=True))
        assert run('invalid-target', [emitter, invalid, directory / 'native.sv'],
                   directory, expect_success=False)
        assert all(digest(directory / n) == h for n, h in good.items())

    directory = output / 'unprotected-control'
    directory.mkdir()
    mlir = directory / 'fixture.mlir'
    mlir.write_text(fixture(protected=False))
    run('native-emission', [emitter, mlir, directory / 'native.sv'], directory)
    assert run('missing-protection-lint', [verilator, '--lint-only',
        '--top-module', 'RawDontTouch', '-Wno-fatal', directory / 'native.sv',
        directory / 'opaque_caller.sv'], directory, expect_success=False)
    assert 'ProtectedUnit' in (directory / 'missing-protection-lint.log').read_text()
    record = {'status': 'passed_retained_DontTouch_external_ABI_and_stock_oracle',
              'input_sha256': {str(p): digest(p) for p in
                               [Path(__file__).resolve(), emitter, firtool, verilator]},
              'cases': cases, 'steps': steps,
              'scope': 'Private ground and aggregate/vector port contracts used '
                       'from opaque original Verilog. Native and stock firtool '
                       'execute identical externally driven arithmetic and resets. '
                       'Unprotected interface loss and invalid-selector controls '
                       'must fail; invalid annotation resolution leaves public '
                       'RTL/origin files unchanged. Not a whole Radiance or FPGA test.'}
    (output / 'verification.json').write_text(json.dumps(record, indent=2) + '\n')
    (output_root / 'latest-run.json').write_text(json.dumps({
        'status': record['status'], 'verification': str(output / 'verification.json'),
        'sha256': digest(output / 'verification.json')}, indent=2) + '\n')
    print(record['status'])


if __name__ == '__main__':
    main()

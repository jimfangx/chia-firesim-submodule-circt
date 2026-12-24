#!/usr/bin/env python3
"""Test built-in CVA6 contracts using an elaborated FireSimCVA6Config input."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile


def fixture(inputs):
    # Keep the complete generated interface, using only clock, reset and
    # instruction traces as FAME channels. Skip each trace's padding bit.
    fir = (inputs / 'FireSim.fir').read_text()
    ext = re.search(r'^  extmodule CVA6CoreBlackbox :[^\n]*\n((?:    .+\n)+)', fir, re.M)
    if not ext:
        raise ValueError('Missing CVA6CoreBlackbox declaration')
    declaration = ext.group(1)
    ties = ''.join(f'    cpu.{name} <= UInt<{width}>(0)\n'
                   for name, width in re.findall(r'input (\w+) : UInt<(\d+)>', declaration)
                   if name != 'rst_ni')
    circuit = f"""FIRRTL version 1.2.0
circuit Top :
  extmodule CVA6CoreBlackbox :
{declaration}  module Core :
    input clk_i : Clock
    input rst_ni : UInt<1>
    output trace_o : UInt<366>
    output aliasClock : Clock
    inst cpu of CVA6CoreBlackbox
    aliasClock <= clk_i
    cpu.clk_i <= clk_i
    cpu.rst_ni <= rst_ni
{ties}    trace_o <= cat(bits(cpu.trace_o,367,185),bits(cpu.trace_o,183,1))
  module Top :
    input hostClock : Clock
    input hostReset : UInt<1>
    input clk_i : Clock
    input rst_ni : UInt<1>
    output trace_o : UInt<366>
    output aliasClock : Clock
    inst core of Core
    core.clk_i <= clk_i
    core.rst_ni <= rst_ni
    trace_o <= core.trace_o
    aliasClock <= core.aliasClock
"""
    annos = json.loads((inputs / 'FireSim.anno.json').read_text())
    source, = {a['path'] for a in annos if a['class'].endswith('BlackBoxPathAnno')
               and a['target'].endswith('CVA6CoreBlackbox')}
    source = Path(source)
    if not source.is_absolute():
        source = inputs / source
    return circuit, source.resolve(strict=True)


def annotations(source):
    def fame(kind, **fields):
        return {'class': 'midas.passes.fame.' + kind, **fields}

    result = [
        fame('FAMEHostClock', target='~Top|Top>hostClock'),
        fame('FAMEHostReset', target='~Top|Top>hostReset'),
        fame('FAMETransformAnnotation', target='~Top|Core'),
        {'class': 'firrtl.transforms.BlackBoxPathAnno', 'target': 'Top.CVA6CoreBlackbox',
         'path': str(source)},
        fame('FAMEChannelPortsAnnotation', localName='tick', ports=['~Top|Core>clk_i']),
        fame('FAMEChannelConnectionAnnotation', globalName='tick', sinks=['~Top|Top>clk_i'],
             channelInfo=fame('TargetClockChannel', perClockMFMR=[1],
                              clockInfo=[dict(name='cpu', multiplier=1, divisor=1)])),
    ]
    for port, direction in [('rst_ni', 'sinks'), ('trace_o', 'sources')]:
        result.append(fame('FAMEChannelPortsAnnotation', localName=port,
                           ports=['~Top|Core>' + port], clockPort='~Top|Core>aliasClock'))
        result.append(fame('FAMEChannelConnectionAnnotation', globalName=port,
                           channelInfo=fame('PipeChannel', latency=0), clock='~Top|Top>aliasClock',
                           **{direction: ['~Top|Top>' + port]}))
    return result


def check(compiler, circuit, source, cache, executable, *, stale=False):
    values = {'CACHE_REG_SZ_0': (cache << 30) - 4224, 'EXEC_REG_SZ_0': executable << 30}
    for name, size in values.items():
        circuit, count = re.subn(rf'parameter {name} = \d+', f'parameter {name} = {size}', circuit)
        if count != 1:
            raise ValueError(f'Expected exactly one {name} parameter')
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        if stale:
            changed = work / source.name
            changed.write_bytes(source.read_bytes() + b'\n// changed\n')
            source = changed
        (work / 'test.fir').write_text(circuit)
        (work / 'test.json').write_text(json.dumps(annotations(source)))
        run = subprocess.run([compiler, 'test.fir', '--annotation-file', 'test.json',
                              '--output-dir', '.', '--rewrite-fame-model-graph-boundary'],
                             cwd=work, text=True, capture_output=True, timeout=60)
        rtl = work / 'post-fame-model-graph-boundary.sv'
        if cache == executable and not stale:
            if run.returncode or not rtl.exists():
                raise RuntimeError(run.stderr)
            text = rtl.read_text()
            width = 44 if cache == 16 else 40
            for name, size in values.items():
                if f".{name}({width}'d{size})" not in text:
                    raise RuntimeError(f'Incorrect RTL for {name} at {size}')
        elif (run.returncode != 1 or 'unresolved combinational dependencies' not in run.stderr
              or 'CVA6CoreBlackbox' not in run.stderr or rtl.exists()):
            raise RuntimeError(f'Expected opaque CVA6 for {cache}, {executable}, stale={stale}: {run.stderr}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('inputs', type=Path)
    args = parser.parse_args()
    compiler = args.compiler.resolve(strict=True)
    fir, sv = fixture(args.inputs)
    for cache in (4, 8, 16):
        for executable in (4, 8, 16):
            check(compiler, fir, sv, cache, executable)
        check(compiler, fir, sv, cache, cache, stale=True)
    print('CVA6 passed 3 matched apertures, 6 mismatches and 3 stale sources')

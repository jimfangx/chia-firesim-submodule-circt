#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare native bridge-loopback interfaces/wiring to unmodified FAMETransform."""
from pathlib import Path
import argparse
import gzip
import hashlib
import json
import os
import re
import subprocess
import HostMemoryCrossbarRTLTest as base

SHAPES = ['zero', 'bit', 'signed', 'vector', 'nested', 'multi']


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def bench(fields):
    lines = ['module tb;']; native = []; reference = ['.hostClock(1\'b0)', '.hostReset(1\'b0)']
    drive = []; checks = []
    for name, (direction, width) in fields.items():
        kind = f'[{width-1}:0] ' if width > 1 else ''
        if direction == 'input':
            lines.append(f'logic {kind}{name}=0;')
            native.append(f'.{name}({name})'); reference.append(f'.{name}({name})')
            drive.append(f'{name}=random64();')
        else:
            lines.append(f'wire {kind}n_{name},r_{name};')
            native.append(f'.{name}(n_{name})'); reference.append(f'.{name}(r_{name})')
            checks.append(f'if(n_{name}!==r_{name})$fatal(1,"cycle=%0d {name}",cycle);')
    lines += ['FAMETop nativeDUT('+','.join(native)+');',
              'Reference_FAMETop referenceDUT('+','.join(reference)+');',
              "longint unsigned state=64'h71f31a0b779e8123;",
              'function automatic longint unsigned random64();state^=state<<13;state^=state>>7;state^=state<<17;return state;endfunction',
              'initial begin for(int cycle=0;cycle<16384;cycle++)begin'] + drive + ['#1;'] + checks
    lines += ['end', '$display("PASS original bridge loopback vectors=16384");$finish;end', 'endmodule']
    return '\n'.join(lines)+'\n', len(checks)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ['native-test', 'firtool', 'verilator', 'output-dir']:
        parser.add_argument('--'+name, type=Path, required=True)
    parser.add_argument('--reference-dir', type=Path,
                        default=Path(__file__).with_name('Inputs')/'FAMEBridgeLoopback')
    args = parser.parse_args(); out = args.output_dir.resolve(); out.mkdir(parents=True, exist_ok=True)
    provenance = args.reference_dir/'provenance.json'
    record = json.loads(provenance.read_text()) if provenance.exists() else None
    inputs = [args.native_test, args.firtool, args.verilator, Path(__file__), Path(base.__file__)]
    if record:
        inputs.append(provenance)
        root = Path(__file__).resolve().parents[6]
        for path, expected in record['sources'].items():
            assert sha(root/path) == expected, 'Regenerate original loopback reference: '+path
            inputs.append(root/path)
        for path, expected in record['source_units'].items():
            assert sha(args.reference_dir/path) == expected
            inputs.append(args.reference_dir/path)
    refs = {}
    for shape in SHAPES:
        ref = args.reference_dir/(shape+'.v.gz') if record else args.reference_dir/shape/'reference.v'
        if record:
            case = next(c for c in record['cases'] if c['shape'] == shape)
            assert sha(ref) == case['sha256']
            assert hashlib.sha256(gzip.decompress(ref.read_bytes())).hexdigest() == case['uncompressed_sha256']
        refs[shape] = ref; inputs.append(ref)
    hashes = {str(p.resolve()): sha(p) for p in inputs}; commands = []; env = dict(os.environ)
    env['PATH'] = str(args.verilator.resolve().parent)+':'+env.get('PATH','')

    def run(command, log):
        command = list(map(str,command)); commands.append(command)
        with log.open('w') as stream:
            subprocess.run(command, stdout=stream, stderr=subprocess.STDOUT, check=True, env=env)

    export = out/'export'; export.mkdir(exist_ok=True)
    run([args.native_test.resolve(), export], out/'export.log')
    results = []
    for shape in SHAPES:
        case = out/shape; case.mkdir(exist_ok=True)
        ir = export/('bridge-loopback-'+shape+'.mlir'); native = case/'native.sv'
        reference = case/'reference.sv'; tb = case/'tb.sv'
        run([args.firtool.resolve(), '--format=mlir', ir, '--disable-all-randomization',
             '--strip-debug-info', '-o', native], case/'lowering.log')
        payload = gzip.decompress(refs[shape].read_bytes()) if refs[shape].suffix == '.gz' else refs[shape].read_bytes()
        text = payload.decode(); assert re.findall(r'^module (\w+)',text,re.M)==['FAMETop']
        reference.write_text(re.sub(r'\bFAMETop\b','Reference_FAMETop',text))
        clean = lambda text: re.sub(r'//[^\n]*','',text)
        fields = base.ports(base.module(clean(native.read_text()),'FAMETop'))
        original = base.ports(base.module(clean(reference.read_text()),'Reference_FAMETop'))
        assert {k:v for k,v in original.items() if k not in ['hostClock','hostReset']} == fields
        body, outputs = bench(fields); tb.write_text(body)
        run([args.verilator.resolve(),'--binary','--timing','--assert','-Wno-fatal','-j',2,
             '--top-module','tb','--Mdir',case/'obj',native,reference,tb],case/'build.log')
        executable = case/'obj/Vtb'; binary_hash = sha(executable)
        run([executable],case/'run.log'); stdout=(case/'run.log').read_text()
        assert 'PASS original bridge loopback' in stdout and sha(executable)==binary_hash
        results.append({'shape':shape,'vectors':16384,'outputs_compared':outputs,
                        'comparison_samples':16384*outputs,'stdout':stdout,
                        'simulation_executable_before_sha256':binary_hash,
                        'artifacts':{str(p):sha(p)for p in [ir,native,reference,tb,executable,case/'run.log']}})
        print('Original bridge loopback RTL passed',shape,outputs,flush=True)
        (out/'verification.json').write_text(json.dumps({'passed':len(results)==len(SHAPES),
            'input_sha256':hashes,'commands':commands,'cases':results,
            'scope':'Complete original FAMETransform bridge loopback interfaces and combinational valid/ready/payload behavior. Host clocks/resets are unused in this transform; no additional channel latency or host state is introduced.'},indent=2)+'\n')
    assert all(sha(p)==expected for p,expected in hashes.items())


if __name__ == '__main__':
    main()

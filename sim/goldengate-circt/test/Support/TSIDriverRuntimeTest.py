#!/usr/bin/env python3
"""Run the actual TSI driver/FESVR with mocked MMIO and optional source headers.

Requires a RISC-V SDK containing libfesvr.a and a GMP installation. Source
headers come from automation/config_matrix/reference/TSIMemoryReference.scala.
The mock supplies simif's MMIO interface; bridge, FESVR, LoadMem and widget
registry implementations are compiled from the repository.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--repo', type=Path, required=True)
p.add_argument('--sdk', type=Path, required=True)
p.add_argument('--gmp-root', type=Path, required=True)
p.add_argument('--cxx', default='c++')
p.add_argument('--source-headers', type=Path)
p.add_argument('--output-dir', type=Path, required=True)
args = p.parse_args()
repo, sdk, gmp, out = [x.resolve() for x in
                       (args.repo, args.sdk, args.gmp_root, args.output_dir)]
out.mkdir(parents=True, exist_ok=True)
runtime = repo / 'sims/firesim/sim/midas/src/main/cc'
bridges = repo / 'generators/firechip/bridgestubs/src/main/cc'
testchip = repo / 'generators/testchipip/src/main/resources/testchipip/csrc'
sources = [Path(__file__).with_suffix('.cpp').resolve(),
           bridges / 'bridges/tsibridge.cc', bridges / 'fesvr/firesim_tsi.cc',
           testchip / 'testchip_tsi.cc', testchip / 'testchip_htif.cc',
           runtime / 'core/widget.cc', runtime / 'core/bridge_driver.cc',
           runtime / 'core/widget_registry.cc', runtime / 'core/stream_engine.cc',
           runtime / 'bridges/loadmem.cc']
cmd = [args.cxx, '-std=c++20', '-O1', '-ffunction-sections', '-fdata-sections']
for directory in (runtime, bridges, testchip, sdk / 'include', gmp / 'include'):
    cmd += ['-I', str(directory)]
headers = []
if args.source_headers:
    for mode, macro in [('none', 'NONE'), ('memory', 'SOME')]:
        header = args.source_headers.resolve() / (mode + '.h')
        headers.append(header)
        cmd.append(f'-DTSI_SOURCE_{macro}_HEADER="{header}"')
exe = out / 'tsi-driver-runtime'
cmd += [str(x) for x in sources]
cmd += [str(sdk / 'lib/libfesvr.a'), '-L' + str(gmp / 'lib'),
        '-Wl,-rpath,' + str(gmp / 'lib'), '-lgmp', '-lpthread',
        '-Wl,--gc-sections', '-o', str(exe)]
commands = []
for command, log in [(cmd, 'build.log'), ([str(exe)], 'run.log')]:
    with (out / log).open('w') as stream:
        result = subprocess.run(command, stdout=stream,
                                stderr=subprocess.STDOUT, timeout=180)
    commands.append({'command': command, 'returncode': result.returncode})
    if result.returncode:
        raise RuntimeError((out / log).read_text())
sha = lambda file: hashlib.sha256(file.read_bytes()).hexdigest()
receipt = {'passed': True, 'source_headers_tested': bool(headers),
           'commands': commands,
           'inputs': {str(x): sha(x) for x in sources + headers +
                      [sdk / 'lib/libfesvr.a']},
           'executable_sha256': sha(exe)}
(out / 'verification.json').write_text(json.dumps(receipt, indent=2) + '\n')
print((out / 'run.log').read_text(), end='')

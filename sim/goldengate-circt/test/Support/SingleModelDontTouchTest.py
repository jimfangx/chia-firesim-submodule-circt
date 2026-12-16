#!/usr/bin/env python3
"""Check the production single-model FAME annotation-consumption boundary."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import time


FIRRTL = '''FIRRTL version 1.2.0
circuit Profile:
  module Leaf:
    input data : UInt<8>
    output observed : UInt<8>
    observed <= add(data, UInt<1>(1))
  module Profile:
    input clock : Clock
    input data : UInt<8>
    output observed : UInt<8>
    reg state : UInt<8>, clock
    inst leaf of Leaf
    leaf.data <= data
    state <= leaf.observed
    observed <= state
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', type=Path, required=True)
    parser.add_argument('--output-dir', type=Path, required=True)
    args = parser.parse_args()
    work = args.output_dir.resolve() / ('run-' + str(time.time_ns()))
    work.mkdir(parents=True)
    source = work / 'input.fir'
    source.write_text(FIRRTL)
    connection = 'midas.passes.fame.FAMEChannelConnectionAnnotation'
    annotations = [
        {'class': connection, 'globalName': 'clocks',
         'sinks': ['~Profile|Profile>clock'],
         'channelInfo': {'class': 'midas.passes.fame.TargetClockChannel',
                         'clockInfo': [{'name': 'base', 'multiplier': 1, 'divisor': 1}],
                         'perClockMFMR': [1]}},
        {'class': connection, 'globalName': 'input', 'clock': '~Profile|Profile>clock',
         'sinks': ['~Profile|Profile>data'],
         'channelInfo': {'class': 'midas.passes.fame.PipeChannel', 'latency': 0}},
        {'class': connection, 'globalName': 'output', 'clock': '~Profile|Profile>clock',
         'sources': ['~Profile|Profile>observed'],
         'channelInfo': {'class': 'midas.passes.fame.PipeChannel', 'latency': 0}}]
    annotations += [{'class': 'firrtl.transforms.DontTouchAnnotation', 'target': t}
                    for t in ['~Profile|Profile>data', '~Profile|Profile>observed',
                              '~Profile|Profile>state', '~Profile|Leaf>observed']]
    sidecar = work / 'input.anno.json'
    sidecar.write_text(json.dumps(annotations, indent=2) + '\n')
    results = []
    for profile in ['BaseF2Config', 'BaseVitisConfig']:
        candidate = work / profile
        command = [str(args.compiler.resolve()), str(source), '--annotation-file', str(sidecar),
                   '--output-dir', str(candidate), '--compile-baseline',
                   '--emit-debug-snapshots', '--platform-config', profile]
        with (work / (profile + '.log')).open('w') as log:
            result = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT)
        # No physical bridges are present. This is a stage-boundary test,
        # not a claim that the deliberately incomplete fixture can simulate.
        pattern = r'class = "firrtl.transforms.DontTouchAnnotation", target = "([^"]+)"'
        before = re.findall(pattern, (candidate / 'post-infer-model-ports.mlir').read_text())
        model_before = [t for t in before if t.startswith('~FAMETop|Profile>')]
        assert model_before, 'Fixture did not reach the real selected-model handoff'
        ir = (candidate / 'post-fame-host-control.mlir').read_text()
        retained = re.findall(pattern, ir)
        assert '~FAMETop|Leaf>observed' in retained, 'Untransformed child protection lost'
        assert not any(t.startswith(('~FAMETop|Profile>', '~FAMETop|Profile/'))
                       for t in retained), 'Transformed-model DontTouches were replayed'
        assert 'hostClock' in ir and 'targetCycleFinishing' in ir
        results.append({'profile': profile, 'later_returncode': result.returncode,
                        'consumed_model_DontTouches': len(model_before),
                        'retained_child_protection': True})
    (work / 'verification.json').write_text(json.dumps({
        'status': 'passed_single_model_production_DontTouch_consumption',
        'cases': results,
        'scope': 'Production compile-baseline FAME host-control boundary on F2/Vitis. '
                 'Consume transformed-model protection as SFC does, retain the '
                 'untransformed child, and do not claim complete simulator assembly.'}, indent=2) + '\n')
    print('Production single-model FAME DontTouch consumption passed')


if __name__ == '__main__':
    main()

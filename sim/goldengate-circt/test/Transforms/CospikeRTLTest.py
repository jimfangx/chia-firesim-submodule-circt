#!/usr/bin/env python3
# See LICENSE for license details.
"""Replay native Cospike RTL against the actual Scala bridge's generated RTL."""
from pathlib import Path
import argparse
import hashlib
import json
import re
import subprocess
from HostMemoryCrossbarRTLTest import module, ports


def bench(reference, native):
    reference_ports = ports(module(reference, 'CospikeBridgeModule'))
    native_ports = ports(module(native, 'GGCospikeTokenEngine'))
    lines = ['module tb;', 'logic clock=0,reset=1;']
    ref_bindings, native_bindings, checks = [], [], []
    for name, (direction, width) in reference_ports.items():
        ref_bindings.append(f'.{name}({name})')
        if name not in ['clock', 'reset']:
            lines.append('logic ' + (f'[{width-1}:0] ' if width > 1 else '') + name + ('=0;' if direction == 'input' else ';'))
    for name, (direction, width) in native_ports.items():
        if name in ['clock', 'reset']:
            signal = name
        else:
            reference_name = name.replace('stream_', 'streamToHostCPU_', 1) if name.startswith('stream_') else name
            assert reference_ports[reference_name] == (direction, width), (name, reference_ports.get(reference_name), (direction, width))
            if direction == 'input':
                signal = reference_name
            else:
                signal = 'native_' + name
                lines.append('logic ' + (f'[{width-1}:0] ' if width > 1 else '') + signal + ';')
                checks.append(f'if({signal}!=={reference_name})$fatal(1,"cycle=%0d {name} native=%h source=%h",cycles,{signal},{reference_name});')
        native_bindings.append(f'.{name}({signal})')
    lines += ['CospikeBridgeModule sourceDUT(' + ','.join(ref_bindings) + ');',
              'GGCospikeTokenEngine nativeDUT(' + ','.join(native_bindings) + ');', r'''
longint unsigned seed=64'h3ca2ef03112ba5df;
function automatic longint unsigned rnd();seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;endfunction
int cycles=0,tokens=0,packets=0,partial=0,stalls=0,invalid_packets=0,pattern=0;
bit pending=0,consume=0;
task automatic tick();
  hPort_fromHost_hReady=rnd()&1;
  streamToHostCPU_ready=((rnd()&3)!=0)&&!(cycles%1000>=250&&cycles%1000<280);
  if(!pending&&(rnd()&3)!=0)begin
    pending=1;hPort_toHost_hValid=1;pattern=tokens%8;
    hPort_hBits_tiletrace_reset=(pattern==5||pattern==6);
    hPort_hBits_tiletrace_trace_time=rnd();
''']
    fields = [(name, direction, width) for name, (direction, width) in reference_ports.items()
              if direction == 'input' and '_retiredinsns_' in name]
    lanes = sorted({int(re.search(r'_retiredinsns_(\d+)_', name)[1]) for name, _, _ in fields})
    for name, _, _ in fields:
        lane = int(re.search(r'_retiredinsns_(\d+)_', name)[1])
        if name.endswith('_valid'):
            value = f'(pattern==4||pattern==5||pattern==6)?1:(pattern==3?{int(lane==0)}:(pattern==7?(rnd()&1):0))'
        elif name.endswith('_exception'):
            value = f'(pattern==1?{int(lane==lanes[-1])}:(pattern==6?{int(lane==0)}:(pattern==7?(rnd()&1):0)))'
        elif name.endswith('_cause'):
            value = f'(pattern==2?{int(lane==lanes[-1])}:(pattern==7?((rnd()&1)?rnd():0):0))'
        elif name.endswith('_interrupt'):
            value = '(pattern==0)?1:(rnd()&1)'
        else:
            value = 'rnd()'
        lines.append(f'{name}={value};')
    lines += [r'''
  end
  #1;
'''] + checks + [r'''
  consume=hPort_toHost_hValid&&hPort_toHost_hReady;
  if(!reset)begin
    tokens+=consume;
    packets+=streamToHostCPU_valid&&streamToHostCPU_ready;
    partial+=streamToHostCPU_valid&&streamToHostCPU_ready&&!consume;
    stalls+=hPort_toHost_hValid&&!hPort_toHost_hReady;
    invalid_packets+=pattern==0&&streamToHostCPU_valid;
  end
  #1;clock=1;#1;clock=0;#1;cycles++;
  if(consume||reset)begin pending=0;hPort_toHost_hValid=0;end
endtask
initial begin
  repeat(3)tick();reset=0;
  repeat(16)begin
    repeat(1021)tick();reset=1;tick();reset=0;
  end
  if(tokens<100||packets<100||stalls<100||invalid_packets!=0)$fatal(1,"insufficient coverage or interrupt-only enqueue");
  $display("PASS cycles=%0d tokens=%0d packets=%0d partial=%0d stalls=%0d",cycles,tokens,packets,partial,stalls);
  $finish;
end
endmodule
''']
    return '\n'.join(lines) + '\n'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source-sv', type=Path, required=True)
    parser.add_argument('--native-sv', type=Path, required=True)
    parser.add_argument('--verilator', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(exist_ok=False)
    tb = args.output / 'tb.sv'
    tb.write_text(bench(args.source_sv.read_text(), args.native_sv.read_text()))
    commands = []
    for label, command in [
        ('build', [str(args.verilator), '--binary', '--timing', '--assert', '-Wno-fatal', '-j', '2',
                   '--top-module', 'tb', '--Mdir', str(args.output / 'obj'), str(args.source_sv), str(args.native_sv), str(tb)]),
        ('replay', [str(args.output / 'obj/Vtb')])]:
        with (args.output / (label + '.log')).open('w') as log:
            run = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT)
        commands.append(dict(command=command, returncode=run.returncode))
        if run.returncode:
            raise RuntimeError(label + ' failed: ' + str(args.output / (label + '.log')))
    stdout = (args.output / 'replay.log').read_text()
    assert 'PASS cycles=' in stdout
    paths = [Path(__file__), args.source_sv, args.native_sv, tb, args.output / 'build.log', args.output / 'replay.log']
    record = dict(status='passed_original_source_Cospike_token_engine_RTL_replay', commands=commands, stdout=stdout,
                  input_sha256={str(p.resolve()): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths},
                  scope='Standalone native Cospike HostPort and 512-bit stream compared against the complete real source bridge, with its control interface idle. Boundary attachment, stream queue/allocation, driver and full target/platform/options remain separate.', full_matrix_complete=False)
    (args.output / 'verification.json').write_text(json.dumps(record, indent=2) + '\n')
    print(stdout, end='', flush=True)


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare native read-ID reordering against actual Scala ReadEgress RTL."""
import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import subprocess


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def wrapper(bits):
    return f"""module Compare(
 input clock, reset, hostValid, hostLast, hostUser, fire, reqValid, targetReady,
 input [3:0] hostId, reqId,
 input [1:0] hostResp,
 input [1023:0] hostData,
 output n_enqReady,s_enqReady,n_hValid,s_hValid,n_last,s_last,n_user,s_user,
 output [3:0] n_id,s_id,
 output [1:0] n_resp,s_resp,
 output [1023:0] n_data,s_data);
 wire [{bits-1}:0] nd,sd;
 assign n_data={{{{{1024-bits}{{1'b0}}}},nd}};
 assign s_data={{{{{1024-bits}{{1'b0}}}},sd}};
 GGFASEDReadSchedulerWrapper nativeDUT(
 .hostClock(clock),.reset(reset),.fire(fire),
 .fased_egress_reset(),.fased_tfire(),
 .fased_host_write_responses_bReady(1'b0),.fased_host_write_responses_bValid(1'b0),
 .fased_host_read_response_ready(n_enqReady),.fased_host_read_response_valid(hostValid),
 .fased_host_read_response_bits_user(hostUser),.fased_host_read_response_bits_id(hostId),
 .fased_host_read_response_bits_last(hostLast),.fased_host_read_response_bits_data(hostData[{bits-1}:0]),
 .fased_host_read_response_bits_resp(hostResp),.fased_write_egress_valid(1'b1),
 .fased_read_egress_req_valid(reqValid),.fased_read_egress_req_bits(reqId),
 .fased_read_egress_resp_tReady(targetReady),.fased_read_egress_resp_hValid(n_hValid),
 .fased_read_egress_resp_tBits_user(n_user),.fased_read_egress_resp_tBits_id(n_id),
 .fased_read_egress_resp_tBits_last(n_last),.fased_read_egress_resp_tBits_data(nd),
 .fased_read_egress_resp_tBits_resp(n_resp));
 ReadEgress sourceDUT(
 .clock(clock),.reset(reset),.io_enq_ready(s_enqReady),.io_enq_valid(hostValid),
 .io_enq_bits_resp(hostResp),.io_enq_bits_data(hostData[{bits-1}:0]),
 .io_enq_bits_last(hostLast),.io_enq_bits_id(hostId),.io_enq_bits_user(hostUser),
 .io_req_hValid(fire),.io_req_t_valid(reqValid),.io_req_t_bits(reqId),
 .io_resp_tReady(targetReady),.io_resp_hValid(s_hValid),.io_resp_tBits_resp(s_resp),
 .io_resp_tBits_data(sd),.io_resp_tBits_last(s_last),.io_resp_tBits_id(s_id),
 .io_resp_tBits_user(s_user));
endmodule
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--native-test', required=True, type=Path)
    parser.add_argument('--verilator', required=True, type=Path)
    parser.add_argument('--reference-dir', required=True, type=Path)
    parser.add_argument('--output-dir', required=True, type=Path)
    args = parser.parse_args()
    output = args.output_dir.resolve()
    output.mkdir(parents=True, exist_ok=True)
    reference = args.reference_dir.resolve()
    manifest_path = reference / 'reference-generation.json'
    manifest = json.loads(manifest_path.read_text())
    repo = Path(__file__).resolve().parents[6]
    for name, digest in manifest.get('source_sha256', {}).items():
        assert sha(repo / name) == digest, 'Regenerate Scala read-egress reference: ' + name
    bench = Path(__file__).with_suffix('.cpp').resolve()
    env = dict(os.environ)
    env['PATH'] = str(args.verilator.resolve().parent) + ':' + env.get('PATH', '')
    runs = []
    for row in manifest['rows']:
        capacity, bits, beats = row['capacity'], row['data_bits'], row['read_beats']
        case = f"p{capacity}-b{beats}-r{row['id_reuse']}-d{bits}"
        source = reference / f'source-{case}' / 'ReadEgress.v'
        folder = output / case
        folder.mkdir(exist_ok=True)
        if not source.exists():
            packed = source.with_suffix('.v.gz')
            assert sha(packed) == row['products']['ReadEgress.v.gz'], packed
            source = folder / 'ReadEgress.v'
            source.write_bytes(gzip.decompress(packed.read_bytes()))
        assert sha(source) == row['products']['ReadEgress.v'], source
        native = folder / 'native.mlir'
        commands = [[str(args.native_test.resolve()), str(native), str(capacity), str(bits), str(beats), str(row['id_reuse'])]]
        with (folder / 'native.log').open('w') as log:
            subprocess.run(commands[0], stdout=log, stderr=subprocess.STDOUT, check=True, timeout=180)
        sv = native.with_suffix('.mlir.sv')
        origins = json.loads(native.with_suffix('.mlir.origins.json').read_text())
        assert hashlib.sha256(sv.read_bytes()[:origins['binding']['bytes']]).hexdigest() == origins['binding']['sha256']
        assert len(origins['memories']) == 1
        memory = origins['memories'][0]
        assert memory['origin'] == 'FASEDReadBuffer'
        assert memory['source']['depth'] == capacity * (1 << (beats-1).bit_length())
        assert memory['source']['width'] == bits+1
        top = folder / 'Compare.sv'
        top.write_text(wrapper(bits))
        obj = folder / 'obj'
        command = [str(args.verilator.resolve()), '--cc', '--exe', '--build', '-j', '2',
                   '--assert', '-Wno-fatal', '--top-module', 'Compare', '--Mdir', str(obj),
                   str(top), str(sv), str(source), str(bench)]
        commands.append(command)
        with (folder / 'build.log').open('w') as log:
            subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, env=env, check=True, timeout=300)
        command = [str(obj / 'VCompare'), str(capacity), str(bits), str(beats)]
        commands.append(command)
        result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                text=True, env=env, timeout=60)
        (folder / 'run.log').write_text(result.stdout)
        print(case, result.stdout, flush=True)
        result.check_returncode()
        runs.append({'case': case, 'commands': commands, 'coverage': json.loads(result.stdout),
                     'sha256': {str(p): sha(p) for p in [source, sv, top, bench, args.native_test.resolve()]}})
    (output / 'verification.json').write_text(json.dumps({
        'passed': True, 'reference_receipt_sha256': sha(manifest_path), 'runs': runs}, indent=2)+'\n')


if __name__ == '__main__':
    main()

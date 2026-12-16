#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare native limits with actual Scala LBP config/Widget registers over MMIO."""
import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
from HostMemoryCrossbarRTLTest import module, ports


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def testbench(source, capacity, flight):
    fields = ports(module(re.sub(r'//[^\n]*', '', source), 'LatencyPipeLimitsWidget'))
    width = min(capacity, flight).bit_length()
    lines = ['module tb;', 'logic clock=0,reset=1;']
    bindings = []
    for name, (direction, bits) in fields.items():
        bindings.append(f'.{name}({name})')
        if name in ['clock', 'reset']:
            continue
        lines.append('logic ' + (f'[{bits-1}:0] ' if bits > 1 else '') + name +
                     ('=0;' if direction == 'input' else ';'))
    lines += ['LatencyPipeLimitsWidget sourceDUT(' + ','.join(bindings) + ');',
              f'logic [{width-1}:0] nw,nr;', 'logic [31:0] wb,rb;logic wv,rv,wr,rr;',
              '''GGFASEDRequestLimits nativeDUT(
 .clock(clock),.reset(reset),.limits_write(nw),.limits_read(nr),
 .mcr_read_0_ready(io_ctrl_r_ready),.mcr_read_0_valid(wv),.mcr_read_0_bits(wb),
 .mcr_read_1_ready(io_ctrl_r_ready),.mcr_read_1_valid(rv),.mcr_read_1_bits(rb),
 .mcr_write_0_ready(wr),.mcr_write_1_ready(rr),
 .mcr_write_0_valid(sourceDUT.crFile_io_mcr_write_2_valid),
 .mcr_write_0_bits(sourceDUT.crFile_io_mcr_write_2_bits),
 .mcr_write_1_valid(sourceDUT.crFile_io_mcr_write_3_valid),
 .mcr_write_1_bits(sourceDUT.crFile_io_mcr_write_3_bits),
 .mcr_wstrb(io_ctrl_w_bits_strb));''',
              f'localparam WIDTH={width},INITIAL_LIMIT={min(capacity, flight)};', r'''
 int seed=32'h6813a264,cycles=0,writes=0,zero_strobe_writes=0,reset_writes=0,reads=0;
 logic [31:0] expected[2];
 function automatic int unsigned rnd();seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;endfunction
 task automatic tick();
  #1;
  if(cycles>0)begin
   if(wb!==expected[0] || rb!==expected[1] ||
      wb!==sourceDUT.writeMaxReqs || rb!==sourceDUT.readMaxReqs)
    $fatal(1,"full-word register mismatch cycle=%0d",cycles);
   if(nw!==io_writeLimit || nr!==io_readLimit ||
      nw!==expected[0][WIDTH-1:0] || nr!==expected[1][WIDTH-1:0])
    $fatal(1,"admission limit mismatch cycle=%0d",cycles);
   if(!(wv&&rv&&wr&&rr))$fatal(1,"native MCR handshake mismatch");
  end
  if(sourceDUT.crFile_io_mcr_write_2_valid)begin
   expected[0]=sourceDUT.crFile_io_mcr_write_2_bits;writes++;
   zero_strobe_writes+=io_ctrl_w_bits_strb==0;reset_writes+=reset;
  end
  if(sourceDUT.crFile_io_mcr_write_3_valid)begin
   expected[1]=sourceDUT.crFile_io_mcr_write_3_bits;writes++;
   zero_strobe_writes+=io_ctrl_w_bits_strb==0;reset_writes+=reset;
  end
  if(reset)begin expected[0]=INITIAL_LIMIT;expected[1]=INITIAL_LIMIT;end
  #1;clock=1;#1;clock=0;#1;cycles++;
 endtask
 task automatic writeword(input int word,input logic[31:0] value,input bit reset_during_write);
  bit aw=0,wd=0,b=0,ca,cw,cb;int limit=0;
  io_ctrl_aw_bits_addr=word*4;io_ctrl_w_bits_data=value;io_ctrl_w_bits_strb=rnd()&15;
  while(!b)begin
   limit=limit+1;if(limit>256)$fatal(1,"MMIO write deadlock");
   io_ctrl_aw_valid=!aw&&(rnd()%4!=0);io_ctrl_w_valid=!wd&&(rnd()%4!=0);
   io_ctrl_b_ready=rnd()%4!=0;
   #1;
   if(reset_during_write && (sourceDUT.crFile_io_mcr_write_2_valid || sourceDUT.crFile_io_mcr_write_3_valid))begin
    reset=1;tick();reset=0;io_ctrl_aw_valid=0;io_ctrl_w_valid=0;
    tick();return;
   end
   ca=io_ctrl_aw_valid&&io_ctrl_aw_ready;cw=io_ctrl_w_valid&&io_ctrl_w_ready;cb=io_ctrl_b_valid&&io_ctrl_b_ready;
   tick();aw|=ca;wd|=cw;b|=cb;
  end
  io_ctrl_aw_valid=0;io_ctrl_w_valid=0;
 endtask
 task automatic readword(input int word);
  bit ar=0,done=0,ca,cr;int limit=0;
  io_ctrl_ar_bits_addr=word*4;
  while(!done)begin
   limit=limit+1;if(limit>256)$fatal(1,"MMIO read deadlock");
   io_ctrl_ar_valid=!ar&&(rnd()%4!=0);io_ctrl_r_ready=rnd()%4!=0;
   #1;ca=io_ctrl_ar_valid&&io_ctrl_ar_ready;cr=io_ctrl_r_valid&&io_ctrl_r_ready;
   if(cr)begin
    if(io_ctrl_r_bits_data!==expected[word-2])$fatal(1,"MMIO word-address or readback mismatch");
    reads++;
   end
   tick();ar|=ca;done|=cr;
  end
  io_ctrl_ar_valid=0;
 endtask
 initial begin
  io_ctrl_w_bits_last=1;io_ctrl_b_ready=1;io_ctrl_r_ready=1;
  tick();tick();reset=0;
  for(int round=0;round<400;round++)begin
   writeword(2,rnd(),round%17==0);writeword(3,rnd(),round%19==0);
   // Other programming words must not change either maximum.
   if(round%13==0)writeword(round%2,rnd(),0);
   readword(2);readword(3);
   if(round%23==0)begin reset=1;tick();reset=0;tick();end
  end
  tick();
  if(writes<750 || zero_strobe_writes<20 || reset_writes<20 || reads!=800)$fatal(1,"missing MMIO/reset coverage");
  $display("{\"cycles\":%0d,\"writes\":%0d,\"zero_strobe_writes\":%0d,\"reset_writes\":%0d,\"reads\":%0d}",
   cycles,writes,zero_strobe_writes,reset_writes,reads);
  $finish;
 end
endmodule
''']
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--native-test', required=True, type=Path)
    parser.add_argument('--firtool', required=True, type=Path)
    parser.add_argument('--verilator', required=True, type=Path)
    parser.add_argument('--reference-dir', required=True, type=Path)
    parser.add_argument('--output-dir', required=True, type=Path)
    parser.add_argument('--production-sv', type=Path,
                        help='Replay the actual bank extracted from a complete native simulator')
    parser.add_argument('--max-flight', type=int)
    args = parser.parse_args()
    if bool(args.production_sv) != bool(args.max_flight):
        parser.error('--production-sv requires --max-flight')
    output = args.output_dir.resolve()
    output.mkdir(parents=True, exist_ok=True)
    reference = args.reference_dir.resolve()
    manifest = json.loads((reference / 'provenance.json').read_text())
    repo = Path(__file__).resolve().parents[6]
    for name, digest in manifest['source_sha256'].items():
        assert sha(repo / name) == digest, 'Regenerate Scala limit reference: ' + name
    env = dict(os.environ)
    env['PATH'] = str(args.verilator.resolve().parent) + ':' + env.get('PATH', '')
    runs = []
    for row in manifest['rows']:
        capacity, flight = row['capacity'], row['max_flight']
        if args.production_sv and flight != args.max_flight:
            continue
        case = f'capacity{capacity}-flight{flight}'
        folder = output / case
        folder.mkdir(exist_ok=True)
        packed = reference / f'{case}.v.gz'
        assert sha(packed) == row['gzip_sha256']
        source = folder / 'source.v'
        source.write_bytes(gzip.decompress(packed.read_bytes()))
        assert sha(source) == row['verilog_sha256']
        native = folder / 'native.mlir'
        sv = folder / 'native.sv'
        if args.production_sv:
            sv.write_text(module(args.production_sv.read_text(), 'GGFASEDRequestLimits')+'\n')
            commands = []
        else:
            commands = [[str(args.native_test.resolve()), '--bank', str(native), str(capacity), str(flight)],
                        [str(args.firtool.resolve()), str(native), '--format=mlir', '--disable-all-randomization',
                         '--strip-debug-info', '-o', str(sv)]]
        for index, command in enumerate(commands):
            with (folder / f'native-{index}.log').open('w') as log:
                subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=60)
        tb = folder / 'tb.sv'
        tb.write_text(testbench(source.read_text(), capacity, flight))
        obj = folder / 'obj'
        command = [str(args.verilator.resolve()), '--binary', '--timing', '--assert', '-Wno-fatal',
                   '-j', '2', '--top-module', 'tb', '--Mdir', str(obj), str(source), str(sv), str(tb)]
        commands.append(command)
        with (folder / 'build.log').open('w') as log:
            subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, env=env, check=True, timeout=300)
        result = subprocess.run([str(obj / 'Vtb')], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                text=True, env=env, timeout=60)
        (folder / 'run.log').write_text(result.stdout)
        print(case, result.stdout, flush=True)
        result.check_returncode()
        coverage = json.loads(re.search(r'^\{.*\}$', result.stdout, re.M)[0])
        runs.append({'capacity': capacity, 'max_flight': flight, 'commands': commands, 'coverage': coverage,
                     'production_sv_sha256': sha(args.production_sv) if args.production_sv else None,
                     'sha256': {str(p): sha(p) for p in [source, sv, tb, args.native_test.resolve()]}})
    assert runs, 'No matching source reference case'
    (output / 'verification.json').write_text(json.dumps({
        'passed': True, 'provenance_sha256': sha(reference / 'provenance.json'), 'runs': runs}, indent=2)+'\n')


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare FCFS+LLC programming against the original Scala Widget and MCRFile.

The source probe ties counter observations to zero. This checks the complete
programming ABI and register behavior; separate pipeline tests exercise timing.
"""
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


def testbench(source, native, rows, source_name='FCFSLLCProgrammingWidget', exact_coverage=False):
    source_ports = ports(module(re.sub(r'//[^\n]*', '', source), source_name))
    native_ports = ports(module(re.sub(r'//[^\n]*', '', native), 'GGFASEDFRFCFSMMIO'))
    lines = ['module tb;', 'logic clock=0,reset=1;']
    bindings = []
    for name, (direction, width) in source_ports.items():
        bindings.append(f'.{name}({name})')
        if name in ['clock', 'reset']:
            continue
        lines.append('logic ' + (f'[{width-1}:0] ' if width > 1 else '') + name +
                     ('=0;' if direction == 'input' else ';'))
    lines += [source_name + ' sourceDUT(' + ','.join(bindings) + ');',
              f'logic [31:0] expected[0:{len(rows)-1}];',
              'int cycles=0,writes=0,zero_strobe_writes=0,reset_writes=0,reads=0;',
              "int unsigned seed=32'hfcb68132;",
              'function automatic int unsigned rnd();seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;endfunction']
    bindings = []
    checks, updates, resets = [], [], []
    for name, (direction, width) in native_ports.items():
        if name in ['clock', 'reset']:
            expr = name
        elif direction == 'input':
            found = re.fullmatch(r'mcr_write_(\d+)_(valid|bits)', name)
            if found:
                index, field = int(found[1]), found[2]
                expr = f'sourceDUT.crFile_io_mcr_write_{index}_{field}' if rows[index]['writeable'] else "'0"
            elif name == 'mcr_wstrb':
                expr = 'io_ctrl_w_bits_strb'
            elif re.fullmatch(r'mcr_read_\d+_ready', name):
                expr = 'io_ctrl_r_ready'
            else:
                expr = "'0"
        else:
            expr = 'n_' + name
            lines.append('wire ' + (f'[{width-1}:0] ' if width > 1 else '') + expr + ';')
        bindings.append(f'.{name}({expr})')
    lines.append('GGFASEDFRFCFSMMIO nativeDUT(' + ','.join(bindings) + ');')
    lines.append('wire sourceWrite = ' + ' | '.join(
        f'sourceDUT.crFile_io_mcr_write_{i}_valid' for i, row in enumerate(rows)
        if row['writeable']) + ';')
    for i, row in enumerate(rows):
        resets.append(f"expected[{i}]=32'd{row['initial']};")
        checks += [f'if(n_mcr_read_{i}_bits!==expected[{i}])$fatal(1,"word {i} readback cycle=%0d",cycles);',
                   f'if(!(n_mcr_read_{i}_valid && n_mcr_write_{i}_ready))$fatal(1,"word {i} handshake");']
        if row['writeable']:
            checks.append(f'if(sourceDUT.{row["name"]}!==expected[{i}])$fatal(1,"source word {i} differs");')
            checks.append(f'if(n_{row["native_port"]}!=={row["width"]}\'(expected[{i}]))$fatal(1,"word {i} truncation");')
            updates.append(f'''if(sourceDUT.crFile_io_mcr_write_{i}_valid)begin
 expected[{i}]=sourceDUT.crFile_io_mcr_write_{i}_bits;writes++;
 zero_strobe_writes+=io_ctrl_w_bits_strb==0;reset_writes+=reset;
end''')
    lines += ['task automatic tick(); #1;if(cycles>0)begin', *checks, 'end', *updates,
              'if(reset)begin', *resets, 'end',
              '#1;clock=1;#1;clock=0;#1;cycles++;endtask', r'''
task automatic writeword(input int word,input logic[31:0] value,input bit reset_during_write);
 bit aw=0,wd=0,b=0,ca,cw,cb;int limit=0;
 io_ctrl_aw_bits_addr=word*4;io_ctrl_w_bits_data=value;io_ctrl_w_bits_strb=rnd()&15;
 while(!b)begin
  limit=limit+1;if(limit>256)$fatal(1,"MMIO write deadlock");
  io_ctrl_aw_valid=!aw&&(rnd()%4!=0);io_ctrl_w_valid=!wd&&(rnd()%4!=0);
  io_ctrl_b_ready=rnd()%4!=0;
  #1;
  if(reset_during_write && sourceWrite)begin
   reset=1;tick();reset=0;io_ctrl_aw_valid=0;io_ctrl_w_valid=0;tick();return;
  end
  ca=io_ctrl_aw_valid&&io_ctrl_aw_ready;cw=io_ctrl_w_valid&&io_ctrl_w_ready;
  cb=io_ctrl_b_valid&&io_ctrl_b_ready;tick();aw|=ca;wd|=cw;b|=cb;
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
   if(io_ctrl_r_bits_data!==expected[word])$fatal(1,"MMIO address/readback word=%0d",word);
   reads++;
  end
  tick();ar|=ca;done|=cr;
 end
 io_ctrl_ar_valid=0;
endtask
initial begin
 io_ctrl_w_bits_last=1;io_ctrl_b_ready=1;io_ctrl_r_ready=1;
 tick();tick();reset=0;
''']
    lines.append(f'for(int i=0;i<{len(rows)};i++)readword(i);')
    lines.append('for(int round=0;round<20;round++)begin')
    writable = sum(int(row['writeable']) << i for i, row in enumerate(rows))
    lines.append(f'for(int i=0;i<{len(rows)};i++)if({len(rows)}\'h{writable:x} & ({len(rows)}\'d1<<i))begin')
    lines.append('writeword(i,rnd(),round%13==0);readword(i);end')
    writable_words = sum(row['writeable'] for row in rows)
    coverage_check = 'if(writes<590 || zero_strobe_writes<20 || reset_writes<30 || reads<1900)$fatal(1,"missing coverage");'
    if exact_coverage:
        expected_writes = 20 * writable_words
        expected_reads = len(rows) + 20 * (len(rows) + writable_words)
        coverage_check = (f'if(writes!={expected_writes} || zero_strobe_writes<{max(1, expected_writes // 32)} || '
                          f'reset_writes!={2*writable_words} || reads!={expected_reads})'
                          '$fatal(1,"programming coverage writes=%0d zero_strobe=%0d reset_writes=%0d reads=%0d",writes,zero_strobe_writes,reset_writes,reads);')
    lines += [f'for(int i=0;i<{len(rows)};i++)readword(i);',
              'if(round%7==0)begin reset=1;tick();reset=0;tick();end',
              'end', 'tick();',
              coverage_check,
              r'''$display("{\"cycles\":%0d,\"writes\":%0d,\"zero_strobe_writes\":%0d,\"reset_writes\":%0d,\"reads\":%0d}",
cycles,writes,zero_strobe_writes,reset_writes,reads);''', '$finish;end', 'endmodule']
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ['native-test', 'firtool', 'verilator', 'reference-dir', 'output-dir']:
        parser.add_argument('--'+name, required=True, type=Path)
    parser.add_argument('--production-sv', type=Path)
    args = parser.parse_args()
    out = args.output_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    reference = args.reference_dir.resolve()
    manifest = json.loads((reference/'provenance.json').read_text())
    repo = Path(__file__).resolve().parents[6]
    for name, digest in manifest['source_sha256'].items():
        assert sha(repo/name) == digest, 'Regenerate source reference: ' + name
    packed = reference/'fcfs-llc.v.gz'
    assert sha(packed) == manifest['gzip_sha256']
    assert sha(reference/'catalogue.json') == manifest['catalogue_sha256']
    source = out/'source.v'
    source.write_bytes(gzip.decompress(packed.read_bytes()))
    assert sha(source) == manifest['verilog_sha256']
    commands = []

    def run(command, name, timeout=60, env=None):
        commands.append(list(map(str, command)))
        with (out/(name+'.log')).open('w') as log:
            subprocess.run(commands[-1], stdout=log, stderr=subprocess.STDOUT,
                           check=True, timeout=timeout, env=env)

    catalogue = out/'native-catalogue.json'
    run([args.native_test.resolve(), '--catalogue', catalogue, 'fcfs-llc'], 'catalogue')
    rows = json.loads(catalogue.read_text())
    original = json.loads((reference/'catalogue.json').read_text())
    assert len(rows) == len(original) == 66
    for a, b in zip(original, rows):
        assert a['name'] == b['name'] and a['offset'] == b['index']*4
        assert a['properties'] == {k: b[k] for k in ['width', 'writeable', 'initial']}
    sv = out/'native.sv'
    if args.production_sv:
        # The full simulator defines this macro before another module. Keep
        # the same enabled diagnostics when extracting this standalone bank.
        sv.write_text('`ifndef PRINTF_COND_\n`define PRINTF_COND_ 1\n`endif\n' +
                      module(args.production_sv.read_text(), 'GGFASEDFRFCFSMMIO')+'\n')
    else:
        fixture = out/'native.mlir'
        run([args.native_test.resolve(), '--fixture', fixture, 'fcfs-llc'], 'fixture')
        run([args.firtool.resolve(), fixture, '--format=mlir', '--disable-all-randomization',
             '--strip-debug-info', '-o', sv], 'lower')
    tb = out/'tb.sv'
    tb.write_text(testbench(source.read_text(), sv.read_text(), rows))
    env = dict(os.environ)
    env['PATH'] = str(args.verilator.resolve().parent)+':'+env.get('PATH', '')
    run([args.verilator.resolve(), '--binary', '--timing', '--assert', '-Wno-fatal',
         '-j', '2', '--top-module', 'tb', '--Mdir', out/'obj', source, sv, tb], 'build', 300, env)
    run([out/'obj/Vtb'], 'run', env=env)
    output = (out/'run.log').read_text()
    print(output)
    coverage = json.loads(re.search(r'^\{.*\}$', output, re.M)[0])
    (out/'verification.json').write_text(json.dumps({
        'passed': True, 'words': len(rows), 'coverage': coverage, 'commands': commands,
        'source_observations_zero': True,
        'provenance_sha256': sha(reference/'provenance.json'),
        'production_sv_sha256': sha(args.production_sv) if args.production_sv else None,
        'sha256': {str(p): sha(p) for p in [source, sv, tb, args.native_test.resolve()]}
    }, indent=2)+'\n')


if __name__ == '__main__':
    main()

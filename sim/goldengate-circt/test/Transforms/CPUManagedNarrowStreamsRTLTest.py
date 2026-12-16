#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare native narrow CPU transport with the complete original Scala engine.

Native stream boundaries observe the original source FIFOs. Their handshake
and payloads must match the original adapters. Independent word scoreboards
also check end-to-end source/sink traffic across partial AXI transactions.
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


def testbench(source, read, write, width, read_window=9, write_window=9):
    def fields(text, name):
        return ports(module(re.sub(r'//[^\n]*', '', text), name))
    lines = ['module tb;', 'logic clock=0,reset=1;']
    bindings = []
    for name, (direction, bits) in fields(source, 'CPUManagedNarrowStreamsReference').items():
        bindings.append(f'.{name}({name})')
        if name in ['clock', 'reset']:
            continue
        lines.append('logic ' + (f'[{bits-1}:0] ' if bits > 1 else '') + name +
                     ('=0;' if direction == 'input' else ';'))
    lines.append('CPUManagedNarrowStreamsReference sourceDUT('+','.join(bindings)+');')
    engine = 'sourceDUT.CPUManagedStreamEngine_0'
    checks = []
    for text, kind in [(read, 'Read'), (write, 'Write')]:
        bindings = []
        for name, (direction, bits) in fields(text, 'GGCPUStream'+kind).items():
            if name in ['clock', 'reset']:
                expr = name
            elif name.startswith('stream_'):
                _, index, field = name.split('_')
                adapter = f'{engine}.{"source" if kind == "Read" else "sink"}{index}_ser_des_io_wide_'
                adapter += ('in_' if kind == 'Read' else 'out_')+field
                if direction == 'input':
                    expr = adapter
                else:
                    expr = kind.lower()+'_'+name
                    lines.append('wire '+(f'[{bits-1}:0] ' if bits > 1 else '')+expr+';')
                    guard = '' if field != 'bits' else f'if({kind.lower()}_stream_{index}_valid)'
                    checks.append(f'{guard} if({expr}!=={adapter})$fatal(1,"{kind} stream {name} cycle=%0d",cycles);')
            elif direction == 'input':
                expr = 'axi_'+name
                window = read_window if kind == 'Read' else write_window
                if name in ['ar_bits_addr', 'aw_bits_addr'] and window != 9:
                    # Preserve stream index and byte offset when replaying a
                    # production allocation with a larger FIFO address window.
                    expr = f'(((axi_{name} >> 9) << {window}) | (axi_{name} & 64\'d511))'
            else:
                expr = kind.lower()+'_'+name
                lines.append('wire '+(f'[{bits-1}:0] ' if bits > 1 else '')+expr+';')
                guard = 'if(axi_r_valid)' if name in ['r_bits_data', 'r_bits_last'] else ''
                checks.append(f'{guard} if({expr}!==axi_{name})$fatal(1,"{kind} {name} cycle=%0d",cycles);')
            bindings.append(f'.{name}({expr})')
        lines.append('GGCPUStream'+kind+' native'+kind+'('+','.join(bindings)+');')
    lines += [f'localparam WIDTH={width},SLICES={512//width};', r'''
int unsigned seed=32'h146813f2;
function automatic int unsigned rnd();seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;endfunction
logic [511:0] sourceWords[2][16],sinkWords[2][16],assembled[2];
int sh[2],st[2],sc[2],dh[2],dt[2],dc[2],rslice[2],wslice[2];
int cycles=0,reads=0,writes=0,sourcePops=0,sinkPops=0,partialReads=0,partialWrites=0;
int readStalls=0,writeStalls=0,partialResets=0,longReads=0,longWrites=0,sourceFills[2],sinkDrains[2];
bit readActive=0,writeActive=0;
int readSelect=0,writeSelect=0,readBeat=0,writeBeat=0,readTransactions=0,writeTransactions=0;
bit rfire,wfire,arfire,awfire,se[2],sp[2];
logic [511:0] sourceData[2],sinkData[2];
task automatic tick();
 #1;
 if(!reset)begin
''', *checks, r'''
  rfire=axi_r_valid&&axi_r_ready;wfire=axi_w_valid&&axi_w_ready;
  arfire=axi_ar_valid&&axi_ar_ready;awfire=axi_aw_valid&&axi_aw_ready;
  se[0]=sources_0_valid&&sources_0_ready;se[1]=sources_1_valid&&sources_1_ready;
  sp[0]=sinks_0_valid&&sinks_0_ready;sp[1]=sinks_1_valid&&sinks_1_ready;
  sourceData[0]=sources_0_bits;sourceData[1]=sources_1_bits;
  sinkData[0]=sinks_0_bits;sinkData[1]=sinks_1_bits;
  readStalls+=axi_r_valid&&!axi_r_ready;writeStalls+=axi_w_valid&&!axi_w_ready;
  if(axi_r_valid)begin
   if(!readActive || sc[readSelect]==0)$fatal(1,"unsolicited/empty read");
   if(axi_r_bits_data!==sourceWords[readSelect][sh[readSelect]][rslice[readSelect]*WIDTH+:WIDTH])
    $fatal(1,"read word or slice ordering cycle=%0d stream=%0d slice=%0d",cycles,readSelect,rslice[readSelect]);
   if(axi_r_bits_last!==(readBeat==axi_ar_bits_len))$fatal(1,"read burst length differs");
  end
  for(int i=0;i<2;i++)if(sp[i])begin
   if(dc[i]==0 || sinkData[i]!==sinkWords[i][dh[i]])$fatal(1,"sink word ordering stream=%0d cycle=%0d",i,cycles);
   dc[i]--;dh[i]=(dh[i]+1)%16;sinkPops++;sinkDrains[i]++;
  end
  if(rfire)begin
   reads++;rslice[readSelect]++;
   if(rslice[readSelect]==SLICES)begin
    rslice[readSelect]=0;sc[readSelect]--;sh[readSelect]=(sh[readSelect]+1)%16;sourcePops++;
   end
   readBeat++;
  end
  if(wfire)begin
   writes++;
   assembled[writeSelect][wslice[writeSelect]*WIDTH+:WIDTH]=axi_w_bits_data;
   wslice[writeSelect]++;
   if(wslice[writeSelect]==SLICES)begin
    wslice[writeSelect]=0;sinkWords[writeSelect][dt[writeSelect]]=assembled[writeSelect];
    dt[writeSelect]=(dt[writeSelect]+1)%16;dc[writeSelect]++;
   end
   writeBeat++;
  end
  for(int i=0;i<2;i++)if(se[i])begin
   if(sc[i]>=8)$fatal(1,"source scoreboard overflow");
   sourceWords[i][st[i]]=sourceData[i];st[i]=(st[i]+1)%16;sc[i]++;sourceFills[i]++;
  end
  if(arfire)begin
   if(!rfire || !axi_r_bits_last)$fatal(1,"early AR completion");
   partialReads+=rslice[readSelect]!=0;longReads+=axi_ar_bits_len==255;
   readActive=0;readBeat=0;readTransactions++;
  end
  if(awfire)begin
   if(!wfire || !axi_b_valid)$fatal(1,"early AW completion");
   partialWrites+=wslice[writeSelect]!=0;longWrites+=axi_aw_bits_len==255;
   writeActive=0;writeBeat=0;writeTransactions++;
  end
 end else begin
  for(int i=0;i<2;i++)begin
   partialResets+=(rslice[i]!=0 || wslice[i]!=0);
   sh[i]=0;st[i]=0;sc[i]=0;dh[i]=0;dt[i]=0;dc[i]=0;rslice[i]=0;wslice[i]=0;assembled[i]=0;
  end
  readActive=0;writeActive=0;readBeat=0;writeBeat=0;
 end
 #1;clock=1;#1;clock=0;#1;cycles++;
endtask
initial begin
 axi_ar_bits_size=$clog2(WIDTH/8);axi_aw_bits_size=$clog2(WIDTH/8);
 axi_w_bits_strb='1;axi_ar_bits_burst=1;axi_aw_bits_burst=1;
 tick();tick();reset=0;
 for(int cycle=0;cycle<24000;cycle++)begin
  reset=cycle%997==996;
  if(reset)begin
   axi_ar_valid=0;axi_aw_valid=0;axi_w_valid=0;sources_0_valid=0;sources_1_valid=0;
  end else begin
   if(!readActive && rnd()%4!=0)begin
    readActive=1;readSelect=readTransactions%2;axi_ar_bits_id=4'(rnd());
    axi_ar_bits_addr=64'(readSelect)*512+64'(rnd()%512);
    if(readTransactions<256)axi_ar_bits_len=0;
    else case(rnd()%8)
     0:axi_ar_bits_len=255;1:axi_ar_bits_len=15;2:axi_ar_bits_len=7;
     default:axi_ar_bits_len=8'(rnd()%6);
    endcase
   end
   axi_ar_valid=readActive;
   if(!writeActive && rnd()%4!=0)begin
    writeActive=1;writeSelect=writeTransactions%2;axi_aw_bits_id=4'(rnd());
    axi_aw_bits_addr=64'(writeSelect)*512;
    if(writeTransactions<256)axi_aw_bits_len=0;
    else if(WIDTH==512)axi_aw_bits_len=8'(rnd()%4);
    else case(rnd()%8)
     0:axi_aw_bits_len=255;1:axi_aw_bits_len=15;2:axi_aw_bits_len=7;
     default:axi_aw_bits_len=8'(rnd()%6);
    endcase
   end
   axi_aw_valid=writeActive;
   if(!axi_w_valid || wfire)begin
    axi_w_valid=writeActive&&(rnd()%4!=0);
    for(int lane=0;lane<WIDTH;lane+=8)axi_w_bits_data[lane+:8]=8'(rnd());
   end
   axi_w_bits_last=writeBeat==axi_aw_bits_len;
   if(!sources_0_valid || se[0])begin
    sources_0_valid=rnd()%4!=0;
    for(int lane=0;lane<16;lane++)sources_0_bits[lane*32+:32]=rnd();
   end
   if(!sources_1_valid || se[1])begin
    sources_1_valid=rnd()%4!=0;
    for(int lane=0;lane<16;lane++)sources_1_bits[lane*32+:32]=rnd();
   end
  end
  axi_r_ready=rnd()%4!=0;axi_b_ready=rnd()%4!=0;
  sinks_0_ready=rnd()%4!=0;sinks_1_ready=rnd()%4!=0;
  tick();
 end
 if(reads<1500 || writes<1500 || sourcePops<25 || sinkPops<25 || readStalls<100 || writeStalls<100)
  $fatal(1,"insufficient traffic reads=%0d writes=%0d source=%0d sink=%0d",reads,writes,sourcePops,sinkPops);
 for(int i=0;i<2;i++)if(sourceFills[i]<10 || sinkDrains[i]<10)$fatal(1,"missing stream coverage");
 if(SLICES>1 && (partialReads<100 || partialWrites<100 || partialResets<5 || longReads<2 || longWrites<2))
  $fatal(1,"missing partial/long/reset coverage r=%0d w=%0d reset=%0d long=%0d/%0d",partialReads,partialWrites,partialResets,longReads,longWrites);
 $display("{\"cycles\":%0d,\"reads\":%0d,\"writes\":%0d,\"source_words\":%0d,\"sink_words\":%0d,\"partial_reads\":%0d,\"partial_writes\":%0d,\"partial_resets\":%0d,\"long_reads\":%0d,\"long_writes\":%0d}",
 cycles,reads,writes,sourcePops,sinkPops,partialReads,partialWrites,partialResets,longReads,longWrites);
 $finish;
end
endmodule
''']
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ['read-test', 'write-test', 'firtool', 'verilator', 'reference-dir', 'output-dir']:
        parser.add_argument('--'+name, type=Path, required=True)
    parser.add_argument('--width', type=int, action='append')
    parser.add_argument('--production-read', type=Path)
    parser.add_argument('--production-write', type=Path)
    parser.add_argument('--read-window', type=int, default=9)
    parser.add_argument('--write-window', type=int, default=9)
    args = parser.parse_args()
    if (args.production_read or args.production_write) and (not args.width or len(args.width) != 1):
        parser.error('Production replay requires exactly one --width')
    out = args.output_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    ref = args.reference_dir.resolve()
    manifest = json.loads((ref/'provenance.json').read_text())
    repo = Path(__file__).resolve().parents[6]
    for name, digest in manifest['source_sha256'].items():
        assert sha(repo/name) == digest, 'Regenerate CPU source reference: '+name
    env = dict(os.environ)
    env['PATH'] = str(args.verilator.resolve().parent)+':'+env.get('PATH', '')
    runs = []
    for row in manifest['rows']:
        width = row['width']
        if args.width and width not in args.width:
            continue
        folder = out/str(width)
        folder.mkdir(exist_ok=True)
        packed = ref/f'cpu{width}.v.gz'
        assert sha(packed) == row['gzip_sha256']
        source = folder/'source.v'
        source.write_bytes(gzip.decompress(packed.read_bytes()))
        assert sha(source) == row['verilog_sha256']
        commands = []

        def run(command, name, timeout=60):
            commands.append(list(map(str, command)))
            with (folder/(name+'.log')).open('w') as log:
                subprocess.run(commands[-1], stdout=log, stderr=subprocess.STDOUT,
                               check=True, timeout=timeout, env=env)

        for name, tool in [('read', args.read_test), ('write', args.write_test)]:
            fixture, sv = folder/(name+'.mlir'), folder/(name+'.sv')
            production = args.production_read if name == 'read' else args.production_write
            if production:
                kind = 'Read' if name == 'read' else 'Write'
                sv.write_text('`ifndef PRINTF_COND_\n`define PRINTF_COND_ 1\n`endif\n' +
                              module(production.read_text(), 'GGCPUStream'+kind)+'\n')
            else:
                run([tool.resolve(), '--narrow-fixture', fixture, width], name+'-fixture')
                run([args.firtool.resolve(), fixture, '--format=mlir', '--disable-all-randomization',
                     '--strip-debug-info', '-o', sv], name+'-lower')
        tb = folder/'tb.sv'
        tb.write_text(testbench(source.read_text(), (folder/'read.sv').read_text(),
                                (folder/'write.sv').read_text(), width, args.read_window, args.write_window))
        run([args.verilator.resolve(), '--binary', '--timing', '--assert', '-Wno-fatal',
             '-j', '2', '--top-module', 'tb', '--Mdir', folder/'obj', source,
             folder/'read.sv', folder/'write.sv', tb], 'build', 240)
        run([folder/'obj/Vtb'], 'run')
        output = (folder/'run.log').read_text()
        print(width, output, flush=True)
        coverage = json.loads(re.search(r'^\{.*\}$', output, re.M)[0])
        runs.append({'width': width, 'coverage': coverage, 'commands': commands,
                     'production_read_sha256': sha(args.production_read) if args.production_read else None,
                     'production_write_sha256': sha(args.production_write) if args.production_write else None,
                     'read_window': args.read_window, 'write_window': args.write_window,
                     'sha256': {str(x): sha(x) for x in [source, tb, folder/'read.sv', folder/'write.sv']}})
    assert runs
    (out/'verification.json').write_text(json.dumps({
        'passed': True, 'runs': runs, 'provenance_sha256': sha(ref/'provenance.json'),
        'read_test_sha256': sha(args.read_test.resolve()), 'write_test_sha256': sha(args.write_test.resolve()),
        'scope': 'Read/write transport with original source FIFOs as boundaries, plus independent complete-word scoreboards. Full platform shell and AXI buffers are separate checks.'
    }, indent=2)+'\n')


if __name__ == '__main__':
    main()

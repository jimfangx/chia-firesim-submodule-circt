#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare independent native TSI hosts to complete original Scala widgets."""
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
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def testbench(source, native, count):
    src = ports(module(re.sub(r'//[^\n]*', '', source), 'Ref_MultiTSIReference'))
    dst = ports(module(re.sub(r'//[^\n]*', '', native), 'MultiTSINative'))
    mapping = {}
    for name, shape in dst.items():
        match = re.fullmatch(r'hPort_(\d+)_(.*)', name)
        other = re.fullmatch(r'ctrl_(\d+)_(.*)', name)
        mapped = (f'serial_{match[1]}_{match[2]}' if match else
                  f'control_{other[1]}_ctrl_{other[2]}' if other else name)
        assert src[mapped] == shape, (name, mapped, shape, src.get(mapped))
        mapping[name] = mapped
    extras = set(src) - set(mapping.values())
    assert extras == {f'serial_{i}_hBits_clock' for i in range(count)}, extras
    lines = ['module tb;', 'logic clock=0,reset=1;']
    for name, (direction, width) in src.items():
        if name in ['clock', 'reset'] or name in extras:
            continue
        lines.append(('logic ' if direction == 'input' else 'wire ') +
                     (f'[{width-1}:0] ' if width > 1 else '') + 's_' + name +
                     ('=0;' if direction == 'input' else ';'))
    for name, (direction, width) in dst.items():
        if direction == 'output':
            lines.append('wire ' + (f'[{width-1}:0] ' if width > 1 else '') + 'n_' + name + ';')
    def signal(name):
        return name if name in ['clock', 'reset'] else 'clock' if name in extras else 's_' + name
    lines.append('Ref_MultiTSIReference sourceDUT(' + ','.join(
        f'.{n}({signal(n)})' for n in src) + ');')
    lines.append('MultiTSINative nativeDUT(' + ','.join(
        f'.{n}({signal(mapping[n]) if d == "input" else "n_"+n})' for n, (d, _) in dst.items()) + ');')
    checks = []
    for name, (direction, _) in dst.items():
        if direction != 'output':
            continue
        guard = ''
        if re.search(r'_[br]_bits_', name):
            guard = f'if(n_{name[:name.index("_bits_")]}_valid)'
        if name.endswith('_hBits_tsi_in_bits'):
            guard = f'if(n_{name.removesuffix("_bits")}_valid)'
        checks.append(guard + f'if(n_{name}!==s_{mapping[name]})$fatal(1,"cycle=%0d {name} native=%h source=%h",cycle,n_{name},s_{mapping[name]});')
    children = re.findall(r'\bRef_TSIBridgeModule(?:_\d+)?\s+(\w+)\s*\(',
                          module(source, 'Ref_MultiTSIReference'))
    assert len(children) == count, children
    lines += [f'localparam N={count};', r'''
      bit busy[N],awp[N],wp[N],rbusy[N],arp[N],tv[N],tinready[N],toutvalid[N],treset[N];
      int wd[N],ad[N],ard[N],word[N],rword[N],sequence_no[N],writes[N],reads[N],fires[N];
      logic[31:0] data[N],outdata[N],waddr[N],raddr[N];logic[11:0] wid[N],rid[N];logic[3:0] strb[N];
      int fifo_full=0,independent_fires=0,target_resets=0,stalled_resets=0,zero_strobes=0,host_cycles=0,comparison_cycles=0;
      longint unsigned seed=64'hc2986a7315da492b;
      function automatic longint unsigned rnd();seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;endfunction
      initial begin
        #1;clock=1;#1;clock=0;#1;host_cycles++;
        for(int cycle=0;cycle<24000;cycle++)begin
          reset=cycle<3||(cycle>=18000&&cycle<18003);
    ''']
    for i in range(count):
        s = f's_control_{i}_ctrl'
        t = f's_serial_{i}'
        lines += [f'''
          if(reset)begin busy[{i}]=0;awp[{i}]=0;wp[{i}]=0;rbusy[{i}]=0;arp[{i}]=0;
            tv[{i}]=0;tinready[{i}]=0;toutvalid[{i}]=0;treset[{i}]=0;sequence_no[{i}]=0;end
          if(!reset&&!busy[{i}]&&rnd()%4!=0)begin
            busy[{i}]=1;awp[{i}]=1;wp[{i}]=1;ad[{i}]=rnd()%5;wd[{i}]=rnd()%5;
            if(sequence_no[{i}]<2)word[{i}]=sequence_no[{i}]==0?6:8;
            else if(sequence_no[{i}]<66)word[{i}]=sequence_no[{i}]%2?1:0;
            else word[{i}]=rnd()%9;
            data[{i}]=rnd();wid[{i}]=rnd();strb[{i}]=rnd();
            if(word[{i}]==1||word[{i}]==5||word[{i}]==8)data[{i}]=1;
            if(word[{i}]==6)data[{i}]=sequence_no[{i}]%17?1024:0;
            if(sequence_no[{i}]==0)data[{i}]=1024;
            waddr[{i}]=(rnd()&32'hffffffc0)+word[{i}]*4;
          end
          if(!reset&&!rbusy[{i}]&&rnd()%4!=0)begin
            rbusy[{i}]=1;arp[{i}]=1;ard[{i}]=rnd()%5;rword[{i}]=rnd()%9;
            rid[{i}]=rnd();raddr[{i}]=(rnd()&32'hffffffc0)+rword[{i}]*4;
          end
          {t}_hBits_tsi_in_ready=tinready[{i}];{t}_hBits_tsi_out_valid=toutvalid[{i}];
          {t}_hBits_tsi_out_bits=outdata[{i}];{t}_hBits_reset=treset[{i}];
          {t}_toHost_hValid=tv[{i}];{t}_fromHost_hReady=(rnd()%4)!=0;
          {s}_aw_valid=awp[{i}]&&ad[{i}]==0;{s}_aw_bits_addr=waddr[{i}];{s}_aw_bits_id=wid[{i}];
          {s}_aw_bits_size=2;{s}_aw_bits_len=0;{s}_aw_bits_burst=1;
          {s}_w_valid=wp[{i}]&&wd[{i}]==0;{s}_w_bits_data=data[{i}];{s}_w_bits_id=wid[{i}];
          {s}_w_bits_last=1;{s}_w_bits_strb=strb[{i}];{s}_b_ready=(rnd()%4)!=0;
          {s}_ar_valid=arp[{i}]&&ard[{i}]==0;{s}_ar_bits_addr=raddr[{i}];{s}_ar_bits_id=rid[{i}];
          {s}_ar_bits_size=2;{s}_ar_bits_len=0;{s}_ar_bits_burst=1;{s}_r_ready=(rnd()%4)!=0;
        ''']
    lines += ['#1;'] + checks + ['comparison_cycles++;']
    for i in range(count):
        s = f's_control_{i}_ctrl'
        n = f'n_ctrl_{i}'
        h = f'n_hPort_{i}'
        lines += [f'''
          if(!reset)begin
            if({s}_aw_valid&&{n}_aw_ready)awp[{i}]=0;
            if({s}_w_valid&&{n}_w_ready)begin wp[{i}]=0;zero_strobes+=strb[{i}]==0;end
            if({n}_b_valid&&{s}_b_ready)begin busy[{i}]=0;writes[{i}]++;sequence_no[{i}]++;end
            if({s}_ar_valid&&{n}_ar_ready)arp[{i}]=0;
            if({n}_r_valid&&{s}_r_ready)begin rbusy[{i}]=0;reads[{i}]++;end
            if(ad[{i}]>0)ad[{i}]--;if(wd[{i}]>0)wd[{i}]--;if(ard[{i}]>0)ard[{i}]--;
            fires[{i}]+={h}_toHost_hReady;
            target_resets+=treset[{i}]&&{h}_toHost_hReady;
            stalled_resets+=treset[{i}]&&tv[{i}]&&!{h}_toHost_hReady;
            if({h}_toHost_hReady||!tv[{i}])begin
              if({h}_toHost_hReady&&{h}_hBits_tsi_out_ready)toutvalid[{i}]=0;
              if(!toutvalid[{i}])begin toutvalid[{i}]=rnd()%3!=0;outdata[{i}]=rnd();end
              tinready[{i}]=({i}!=0||cycle>12000)&&(rnd()%4!=0);
              treset[{i}]=({i}!=0||cycle>15000)&&(cycle%(997+{i}*113)==100);
              tv[{i}]=rnd()%4!=0;
            end
          end
        ''']
    lines += [f'''
          if(!reset&&!sourceDUT.{children[0]}.inBuf_io_enq_ready)begin
            fifo_full++;independent_fires+=n_hPort_1_toHost_hReady&&n_hPort_1_hBits_tsi_in_valid&&s_serial_1_hBits_tsi_in_ready;
          end
          #1;clock=1;#1;clock=0;#1;host_cycles++;
        end
        for(int i=0;i<N;i++)if(writes[i]<100||reads[i]<100||fires[i]<1000)$fatal(1,"lane coverage %0d writes=%0d reads=%0d fires=%0d",i,writes[i],reads[i],fires[i]);
        if(fifo_full<10||independent_fires<10||target_resets<2||zero_strobes<10)$fatal(1,"coverage %0d %0d %0d %0d",fifo_full,independent_fires,target_resets,zero_strobes);
        $display("{{\\\"host_cycles\\\":%0d,\\\"comparison_cycles\\\":%0d,\\\"fifo_full\\\":%0d,\\\"independent_fires\\\":%0d,\\\"target_resets\\\":%0d,\\\"stalled_resets\\\":%0d,\\\"zero_strobe_writes\\\":%0d}}",host_cycles,comparison_cycles,fifo_full,independent_fires,target_resets,stalled_resets,zero_strobes);
        $finish;end endmodule
    ''']
    return '\n'.join(lines) + '\n'


def main():
    parser = argparse.ArgumentParser()
    for key in ['native-test', 'firtool', 'verilator', 'reference-dir', 'output-dir']:
        parser.add_argument('--' + key, type=Path, required=True)
    args = parser.parse_args()
    out = args.output_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ)
    env['PATH'] = str(args.verilator.resolve().parent) + ':' + env['PATH']
    provenance = json.loads((args.reference_dir / 'provenance.json').read_text())
    results = []
    for oracle in provenance['oracles']:
        count, bits = oracle['count'], oracle['address_bits']
        directory = out / f'count{count}-addr{bits}'
        directory.mkdir(exist_ok=True)
        frozen = args.reference_dir / oracle['file']
        assert sha(frozen) == oracle['sha256']
        data = gzip.decompress(frozen.read_bytes())
        assert hashlib.sha256(data).hexdigest() == oracle['uncompressed_sha256']
        text = data.decode()
        names = re.findall(r'^module (\w+)', text, re.M)
        renamed = re.sub(r'\b(' + '|'.join(map(re.escape, names)) + r')\b', lambda m: 'Ref_' + m[0], text)
        source = directory / 'source.sv'
        source.write_text(renamed)
        commands = []
        def run(command, label):
            command = list(map(str, command))
            commands.append(command)
            with (directory / (label + '.log')).open('w') as log:
                subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=600, env=env)
        fixture, native, tb = [directory / name for name in ['native.mlir', 'native.sv', 'tb.sv']]
        run([args.native_test.resolve(), fixture, count, bits], 'fixture')
        run([args.firtool.resolve(), fixture, '--format=mlir', '--disable-all-randomization', '--strip-debug-info', '-o', native], 'lower')
        tb.write_text(testbench(renamed, native.read_text(), count))
        run([args.verilator.resolve(), '--binary', '--timing', '--assert', '-Wno-fatal', '-j', '2',
             '--top-module', 'tb', '--Mdir', directory / 'obj', source, native, tb], 'build')
        run([directory / 'obj/Vtb'], 'run')
        coverage = json.loads(re.search(r'^\{.*\}$', (directory / 'run.log').read_text(), re.M)[0])
        results.append({'count': count, 'address_bits': bits, 'coverage': coverage, 'commands': commands,
                        'sha256': {str(p): sha(p) for p in [fixture, source, native, tb]}})
        print(count, bits, coverage, flush=True)
    record = {'passed': True, 'runs': results, 'native_test_sha256': sha(args.native_test),
              'host_cycles': sum(r['coverage']['host_cycles'] for r in results),
              'comparison_cycles': sum(r['coverage']['comparison_cycles'] for r in results)}
    (out / 'verification.json').write_text(json.dumps(record, indent=2) + '\n')


if __name__ == '__main__':
    main()

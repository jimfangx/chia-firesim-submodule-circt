#!/usr/bin/env python3
"""Compare complete native multi-UART paths with original Scala bridge RTL."""
from pathlib import Path
import argparse, gzip, hashlib, json, os, re, subprocess
from HostMemoryCrossbarRTLTest import module, ports

def sha(path): return hashlib.sha256(Path(path).read_bytes()).hexdigest()
def testbench(source, native, count):
    src = ports(module(re.sub(r'//[^\n]*', '', source), 'MultiUARTReference'))
    dst = ports(module(re.sub(r'//[^\n]*', '', native), 'GGUARTBridgeControlWrapper'))
    inputs = {}; outputs = {}; aliases = {}
    def pair(n, r):
        assert n in dst and r in src and dst[n] == src[r], (n, r, dst.get(n), src.get(r))
        if dst[n][0] == 'input': inputs[r] = 'd_' + n
        else: outputs[n] = r
    pair('hostClock', 'clock'); pair('hostReset', 'reset')
    for i in range(count):
        pair(f'drive_reset_{i}_bits', f'serial_{i}_hBits_reset')
        pair(f'drive_tx_{i}_bits', f'serial_{i}_hBits_uart_txd')
        pair(f'observe_rx_{i}_ready', f'serial_{i}_fromHost_hReady')
        for kind in ['reset', 'tx']: pair(f'drive_{kind}_{i}_ready', f'serial_{i}_toHost_hReady')
        pair(f'observe_rx_{i}_bits', f'serial_{i}_hBits_uart_rxd')
        pair(f'observe_rx_{i}_valid', f'serial_{i}_fromHost_hValid')
        inputs[f'serial_{i}_toHost_hValid'] = f'd_drive_reset_{i}_valid && d_drive_tx_{i}_valid'
        inputs[f'serial_{i}_hBits_clock'] = "1'b0"
        for prefix in ['reset', 'tx']: aliases[f'drive_{prefix}_{i}_valid'] = True
        n = 'uartBridge_ctrl' + (f'_{i}' if i else '')
        for r in src:
            if r.startswith(f'control_{i}_ctrl_'): pair(n + r[len(f'control_{i}_ctrl'):], r)
    covered = set(outputs) | {v[2:] for v in inputs.values() if v.startswith('d_') and ' ' not in v} | set(aliases)
    assert covered == set(dst), ('unmapped native ports', set(dst) - covered, covered - set(dst))
    assert set(inputs) | set(outputs.values()) == set(src), 'unmapped source interface'
    lines = ['module tb;']
    for n, (direction, width) in dst.items():
        wt = f'[{width-1}:0] ' if width > 1 else ''
        lines.append(('logic ' + wt + 'd_' + n + '=0;' if direction == 'input' else 'wire ' + wt + 'n_' + n + ';'))
    for r in set(outputs.values()):
        w = src[r][1]; lines.append('wire ' + (f'[{w-1}:0] ' if w > 1 else '') + 'r_' + r + ';')
    lines += ['GGUARTBridgeControlWrapper dut(' + ','.join(f'.{n}({"d_" if d=="input" else "n_"}{n})' for n,(d,_) in dst.items()) + ');',
              'Ref_MultiUARTReference reference(' + ','.join(f'.{r}({inputs[r] if d=="input" else "r_"+r})' for r,(d,_) in src.items()) + ');']
    checks = []
    for n, r in outputs.items():
        guard = ''
        if re.search(r'_[br]_bits_', n): guard = 'if(n_' + n[:n.index('_bits_')] + '_valid)'
        checks.append(guard + f'if(n_{n}!==r_{r})$fatal(1,"cycle=%0d {n} native=%h source=%h",cycle,n_{n},r_{r});')
    lines += [f'localparam N={count};', r'''
    bit busy[N],awp[N],wp[N],rbusy[N],arp[N];
    int word[N],rword[N],writes[N],reads[N],fires[N];
    logic [31:0] data[N];logic [11:0] wid[N],rid[N];
    int fifo_stalls=0,independent_fires=0,reset_cases=0,target_resets=0,host_cycles=0,compared_cycles=0;
    longint unsigned seed=64'hbf283d5637ca9814;
    function automatic longint unsigned rnd();seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;endfunction
    initial begin
      d_hostReset=1;#1;d_hostClock=1;#1;d_hostClock=0;#1;host_cycles++;
      for(int cycle=0;cycle<24000;cycle++)begin
        d_hostReset=cycle<3||(cycle>=18000&&cycle<18003);
        if(d_hostReset)reset_cases++;
    ''']
    for i in range(count):
        p = 'uartBridge_ctrl' + (f'_{i}' if i else '')
        lines += [f'''
        if(d_hostReset)begin busy[{i}]=0;awp[{i}]=0;wp[{i}]=0;rbusy[{i}]=0;arp[{i}]=0;end
        if(!d_hostReset&&!busy[{i}]&&rnd()%3!=0)begin
          busy[{i}]=1;awp[{i}]=1;wp[{i}]=1;word[{i}]=rnd()%6;data[{i}]=rnd();wid[{i}]=rnd();
          if(word[{i}]==2||word[{i}]==4)data[{i}]=rnd()&1;
          if({i}==0&&cycle<12000&&word[{i}]==2)data[{i}]=0;
        end
        if(!d_hostReset&&!rbusy[{i}]&&rnd()%3!=0)begin rbusy[{i}]=1;arp[{i}]=1;rword[{i}]=rnd()%6;rid[{i}]=rnd();end
        d_drive_reset_{i}_valid=(rnd()%4)!=0;d_drive_tx_{i}_valid=(rnd()%4)!=0;
        d_observe_rx_{i}_ready=(rnd()%4)!=0;d_drive_tx_{i}_bits=rnd()&1;
        d_drive_reset_{i}_bits=({i}!=0||cycle>15000)&&(cycle%(5003+{i}*113)==100);
        target_resets+=d_drive_reset_{i}_bits&&d_drive_reset_{i}_valid&&d_drive_tx_{i}_valid;
        d_{p}_aw_valid=awp[{i}];d_{p}_aw_bits_addr=32'hA5170000+word[{i}]*4;
        d_{p}_aw_bits_id=wid[{i}];d_{p}_aw_bits_len=0;d_{p}_aw_bits_size=2;
        d_{p}_w_valid=wp[{i}];d_{p}_w_bits_data=data[{i}];d_{p}_w_bits_last=1;d_{p}_w_bits_strb=rnd();
        d_{p}_ar_valid=arp[{i}];d_{p}_ar_bits_addr=32'hCAD60000+rword[{i}]*4;
        d_{p}_ar_bits_id=rid[{i}];d_{p}_ar_bits_len=0;d_{p}_ar_bits_size=2;
        d_{p}_b_ready=(rnd()%4)!=0;d_{p}_r_ready=(rnd()%4)!=0;
        ''']
    lines += ['#1;'] + checks + ['compared_cycles++;']
    for i in range(count):
        p = 'uartBridge_ctrl' + (f'_{i}' if i else '')
        lines += [f'''
        if(!d_hostReset)begin
          if(d_{p}_aw_valid&&n_{p}_aw_ready)awp[{i}]=0;
          if(d_{p}_w_valid&&n_{p}_w_ready)wp[{i}]=0;
          if(n_{p}_b_valid&&d_{p}_b_ready)begin busy[{i}]=0;writes[{i}]++;end
          if(d_{p}_ar_valid&&n_{p}_ar_ready)arp[{i}]=0;
          if(n_{p}_r_valid&&d_{p}_r_ready)begin rbusy[{i}]=0;reads[{i}]++;end
          fires[{i}]+=n_drive_tx_{i}_ready;
        end
        ''']
    lines += [r'''
        if(!d_hostReset&&d_drive_reset_0_valid&&d_drive_tx_0_valid&&d_observe_rx_0_ready&&!n_drive_tx_0_ready)begin
          fifo_stalls++;independent_fires+=n_drive_tx_1_ready;
        end
        #1;d_hostClock=1;#1;d_hostClock=0;#1;host_cycles++;
      end
      for(int i=0;i<N;i++)if(writes[i]<100||reads[i]<100||fires[i]<1000)$fatal(1,"missing lane traffic %0d",i);
      if(fifo_stalls<10||independent_fires<10||target_resets<2)$fatal(1,"missing backpressure or independent reset coverage %0d %0d %0d",fifo_stalls,independent_fires,target_resets);
      $display("{\"cycles\":%0d,\"comparison_cycles\":%0d,\"fifo_stalls\":%0d,\"independent_fires\":%0d,\"target_resets\":%0d}",host_cycles,compared_cycles,fifo_stalls,independent_fires,target_resets);
      $finish;
    end
    endmodule
    ''']
    return '\n'.join(lines)

def main():
    p = argparse.ArgumentParser()
    for n in ['native-test', 'firtool', 'verilator', 'reference-dir', 'output-dir']: p.add_argument('--' + n, type=Path, required=True)
    args = p.parse_args(); out = args.output_dir.resolve(); out.mkdir(parents=True, exist_ok=True)
    provenance = json.loads((args.reference_dir / 'provenance.json').read_text()); rows = []
    for oracle in provenance['oracles']:
        count = oracle['count']; directory = out / str(count); directory.mkdir(exist_ok=True)
        frozen = args.reference_dir / oracle['file']; assert sha(frozen) == oracle['sha256']
        text = gzip.decompress(frozen.read_bytes()).decode(); assert hashlib.sha256(text.encode()).hexdigest() == oracle['uncompressed_sha256']
        names = re.findall(r'^module (\w+)', text, re.M)
        renamed = re.sub(r'\b(' + '|'.join(map(re.escape, names)) + r')\b', lambda m: 'Ref_' + m[0], text)
        source = directory / 'source.sv'; source.write_text(renamed)
        commands = []
        def run(command, label):
            command = list(map(str, command)); commands.append(command)
            with (directory / (label + '.log')).open('w') as log:
                subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=600)
        fixture = directory / 'native.mlir'; native = directory / 'native.sv'
        run([args.native_test.resolve(), fixture, count], 'fixture')
        run([args.firtool.resolve(), fixture, '--format=mlir', '--disable-all-randomization', '--strip-debug-info', '-o', native], 'lower')
        tb = directory / 'tb.sv'; tb.write_text(testbench(text, native.read_text(), count))
        run([args.verilator.resolve(), '--binary', '--timing', '--assert', '-Wno-fatal', '-j', '2',
             '--top-module', 'tb', '--Mdir', directory / 'obj', source, native, tb], 'build')
        run([directory / 'obj/Vtb'], 'run')
        coverage = json.loads(re.search(r'^\{.*\}$', (directory / 'run.log').read_text(), re.M)[0])
        rows.append({'count': count, 'coverage': coverage, 'commands': commands,
                     'sha256': {str(q): sha(q) for q in [source, native, tb]}})
        print(count, coverage, flush=True)
    record = {'passed': True, 'runs': rows, 'host_cycles': sum(r['coverage']['cycles'] for r in rows),
              'comparison_cycles': sum(r['coverage']['comparison_cycles'] for r in rows),
              'test_script_sha256': sha(Path(__file__)),
              'provenance_sha256': sha(args.reference_dir / 'provenance.json'),
              'native_test_sha256': sha(args.native_test), 'firtool_sha256': sha(args.firtool), 'verilator_sha256': sha(args.verilator),
              'scope': 'Complete independent UART serial engines, byte queues, programming banks and local MCRFile AXI slaves. All public outputs checked; B/R payloads checked when valid. Global address routing and generated production driver headers are separate checks.'}
    (out / 'verification.json').write_text(json.dumps(record, indent=2) + '\n')
if __name__ == '__main__': main()

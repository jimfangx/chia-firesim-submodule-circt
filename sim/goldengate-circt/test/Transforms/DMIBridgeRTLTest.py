#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare complete native DMI widgets/MCRFile with unchanged original Scala RTL."""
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
    src = ports(module(re.sub(r'//[^\n]*', '', source), 'Ref_DMIBridgeReference'))
    dst = ports(module(re.sub(r'//[^\n]*', '', native), 'DMINative'))
    assert all(src.get(n) == shape for n, shape in dst.items()), {
        n: (shape, src.get(n)) for n, shape in dst.items() if src.get(n) != shape}
    extras = set(src) - set(dst)
    assert extras <= {f'debug_{i}_hBits_clock' for i in range(count)}, extras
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

    lines.append('Ref_DMIBridgeReference sourceDUT(' + ','.join(
        f'.{n}({signal(n)})' for n in src) + ');')
    lines.append('DMINative nativeDUT(' + ','.join(
        f'.{n}({signal(n) if d == "input" else "n_"+n})' for n, (d, _) in dst.items()) + ');')
    checks = []
    for name, (direction, _) in dst.items():
        if direction != 'output':
            continue
        guard = ''
        if re.search(r'_[br]_bits_', name):
            guard = f'if(n_{name[:name.index("_bits_")]}_valid)'
        if '_hBits_debug_req_bits_' in name:
            guard = f'if(n_{name[:name.index("_bits_")]}_valid)'
        checks.append(guard + f'if(n_{name}!==s_{name})$fatal(1,"cycle=%0d {name} native=%h source=%h",cycle,n_{name},s_{name});')
    children = re.findall(r'\bRef_DMIBridgeModule(?:_\d+)?\s+(\w+)\s*\(',
                          module(source, 'Ref_DMIBridgeReference'))
    assert len(children) == count, children
    lines += [f'localparam N={count};', r'''
      bit busy[N],awp[N],wp[N],rbusy[N],arp[N],tv[N],reqready[N],respvalid[N],treset[N];
      int wd[N],ad[N],ard[N],word[N],rword[N],sequence_no[N],writes[N],reads[N],fires[N],requests[N],responses[N];
      logic[31:0] data[N],respdata[N],waddr[N],raddr[N];logic[1:0] respcode[N];logic[11:0] wid[N],rid[N];logic[3:0] strb[N];
      int req_full=0,resp_full=0,independent_requests=0,target_resets=0,stalled_resets=0,zero_strobes=0;
      int zero_steps=0,restarts_while_firing=0,status_writes=0,host_cycles=0,comparison_cycles=0;
      longint unsigned seed=64'hd2986a7315da492b;
      function automatic longint unsigned rnd();seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;endfunction
      initial begin
        #1;clock=1;#1;clock=0;#1;host_cycles++;
        for(int cycle=0;cycle<48000;cycle++)begin
          reset=cycle<3||(cycle>=36000&&cycle<36003);
    ''']
    for i in range(count):
        s, t, n = f's_control_{i}_ctrl', f's_debug_{i}', f'n_debug_{i}'
        child = 'sourceDUT.' + children[i]
        lines += [f'''
          if(reset)begin busy[{i}]=0;awp[{i}]=0;wp[{i}]=0;rbusy[{i}]=0;arp[{i}]=0;
            tv[{i}]=0;reqready[{i}]=0;respvalid[{i}]=0;treset[{i}]=0;sequence_no[{i}]=0;end
          if(!reset&&!busy[{i}]&&rnd()%4!=0)begin
            busy[{i}]=1;awp[{i}]=1;wp[{i}]=1;ad[{i}]=rnd()%5;wd[{i}]=rnd()%5;
            if(sequence_no[{i}]<4)word[{i}]=sequence_no[{i}]%2?11:9;
            else if(sequence_no[{i}]<132)word[{i}]=(sequence_no[{i}]-4)%4;
            else word[{i}]=rnd()%12;
            data[{i}]=rnd();wid[{i}]=rnd();strb[{i}]=rnd();
            if(word[{i}]==3||word[{i}]==8||word[{i}]==11)data[{i}]=1;
            if(word[{i}]==9)data[{i}]=sequence_no[{i}]%23?200000:0;
            waddr[{i}]=(rnd()&32'hffffffc0)+word[{i}]*4;
          end
          if(!reset&&!rbusy[{i}]&&rnd()%4!=0)begin
            rbusy[{i}]=1;arp[{i}]=1;ard[{i}]=rnd()%5;rword[{i}]=rnd()%16;
            rid[{i}]=rnd();raddr[{i}]=(rnd()&32'hffffffc0)+rword[{i}]*4;
          end
          {t}_hBits_debug_req_ready=reqready[{i}];{t}_hBits_debug_resp_valid=respvalid[{i}];
          {t}_hBits_debug_resp_bits_data=respdata[{i}];{t}_hBits_debug_resp_bits_resp=respcode[{i}];
          {t}_hBits_reset=treset[{i}];{t}_toHost_hValid=tv[{i}];{t}_fromHost_hReady=(rnd()%4)!=0;
          {s}_aw_valid=awp[{i}]&&ad[{i}]==0;{s}_aw_bits_addr=waddr[{i}];{s}_aw_bits_id=wid[{i}];
          {s}_aw_bits_size=2;{s}_aw_bits_len=0;{s}_aw_bits_burst=1;
          {s}_w_valid=wp[{i}]&&wd[{i}]==0;{s}_w_bits_data=data[{i}];{s}_w_bits_id=wid[{i}];
          {s}_w_bits_last=1;{s}_w_bits_strb=strb[{i}];{s}_b_ready=(rnd()%4)!=0;
          {s}_ar_valid=arp[{i}]&&ard[{i}]==0;{s}_ar_bits_addr=raddr[{i}];{s}_ar_bits_id=rid[{i}];
          {s}_ar_bits_size=2;{s}_ar_bits_len=0;{s}_ar_bits_burst=1;{s}_r_ready=(rnd()%4)!=0;
        ''']
    lines += ['#1;'] + checks + ['comparison_cycles++;']
    for i in range(count):
        s, t, n = f's_control_{i}_ctrl', f's_debug_{i}', f'n_debug_{i}'
        nc, child = f'n_control_{i}_ctrl', 'sourceDUT.' + children[i]
        lines += [f'''
          if(!reset)begin
            if({s}_aw_valid&&{nc}_aw_ready)awp[{i}]=0;
            if({s}_w_valid&&{nc}_w_ready)begin wp[{i}]=0;zero_strobes+=strb[{i}]==0;
              status_writes+=word[{i}]==4||word[{i}]==5||word[{i}]==6||word[{i}]==7||word[{i}]==10;end
            if({nc}_b_valid&&{s}_b_ready)begin busy[{i}]=0;writes[{i}]++;sequence_no[{i}]++;end
            if({s}_ar_valid&&{nc}_ar_ready)arp[{i}]=0;
            if({nc}_r_valid&&{s}_r_ready)begin rbusy[{i}]=0;reads[{i}]++;end
            if(ad[{i}]>0)ad[{i}]--;if(wd[{i}]>0)wd[{i}]--;if(ard[{i}]>0)ard[{i}]--;
            fires[{i}]+={n}_toHost_hReady;
            requests[{i}]+={n}_toHost_hReady&&{n}_hBits_debug_req_valid&&reqready[{i}];
            responses[{i}]+={n}_toHost_hReady&&{n}_hBits_debug_resp_ready&&respvalid[{i}];
            target_resets+=treset[{i}]&&{n}_toHost_hReady;
            stalled_resets+=treset[{i}]&&!{n}_toHost_hReady;
            zero_steps+={child}.tokensToEnqueue==0;
            restarts_while_firing+={child}.start_1&&{n}_toHost_hReady;
            req_full+=!{child}.inBuf_io_enq_ready;resp_full+=!{child}.outBuf_io_enq_ready;
            if({n}_toHost_hReady||!tv[{i}])begin
              if({n}_toHost_hReady&&{n}_hBits_debug_resp_ready)respvalid[{i}]=0;
              if(!respvalid[{i}])begin respvalid[{i}]=rnd()%3!=0;respdata[{i}]=rnd();respcode[{i}]=rnd();end
              reqready[{i}]=({i}!=0||cycle>10000)&&(rnd()%4!=0);
              treset[{i}]=(cycle>15000)&&(cycle%(797+{i}*113)==100);
              tv[{i}]=rnd()%4!=0;
            end
          end
        ''']
    if count > 1:
        lines += [f'''if(!reset&&!sourceDUT.{children[0]}.inBuf_io_enq_ready)
          independent_requests+=n_debug_1_toHost_hReady&&n_debug_1_hBits_debug_req_valid&&s_debug_1_hBits_debug_req_ready;''']
    lines += [f'''
          #1;clock=1;#1;clock=0;#1;host_cycles++;
        end
        for(int i=0;i<N;i++)if(writes[i]<500||reads[i]<500||fires[i]<1000||requests[i]<10||responses[i]<10)
          $fatal(1,"lane coverage %0d writes=%0d reads=%0d fires=%0d req=%0d resp=%0d",i,writes[i],reads[i],fires[i],requests[i],responses[i]);
        if(req_full<100||resp_full<100||target_resets<2||stalled_resets<2||zero_strobes<100||zero_steps<10||restarts_while_firing<10||status_writes<100)
          $fatal(1,"coverage %0d %0d %0d %0d %0d %0d %0d %0d",req_full,resp_full,target_resets,stalled_resets,zero_strobes,zero_steps,restarts_while_firing,status_writes);
        if(N>1&&independent_requests<10)$fatal(1,"independent request coverage %0d",independent_requests);
        $display("{{\\\"host_cycles\\\":%0d,\\\"comparison_cycles\\\":%0d,\\\"req_full\\\":%0d,\\\"resp_full\\\":%0d,\\\"independent_requests\\\":%0d,\\\"target_resets\\\":%0d,\\\"stalled_resets\\\":%0d,\\\"zero_strobe_writes\\\":%0d,\\\"zero_steps\\\":%0d,\\\"restarts_while_firing\\\":%0d,\\\"status_writes\\\":%0d}}",
          host_cycles,comparison_cycles,req_full,resp_full,independent_requests,target_resets,stalled_resets,zero_strobes,zero_steps,restarts_while_firing,status_writes);
        $finish;end endmodule
    ''']
    return '\n'.join(lines) + '\n'


def main():
    parser = argparse.ArgumentParser()
    for key in ['native-test', 'firtool', 'verilator', 'output-dir']:
        parser.add_argument('--' + key, type=Path, required=True)
    parser.add_argument('--reference-dir', type=Path,
                        default=Path(__file__).parent / 'Inputs' / 'DMIBridge')
    args = parser.parse_args()
    out = args.output_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ)
    env['PATH'] = str(args.verilator.resolve().parent) + ':' + env['PATH']
    receipt = args.reference_dir / 'runs.json'
    provenance = json.loads(receipt.read_text())
    assert provenance['all_invocations_finished'] and provenance['inputs_unchanged']
    inputs = {str(p.resolve()): sha(p) for p in [args.native_test, args.firtool,
              args.verilator, Path(__file__), receipt]}
    results = []
    commands = []
    for oracle in provenance['cases']:
        assert oracle['passed']
        if oracle['expected_upstream_rejection']:
            continue
        directory = out / oracle['name']
        directory.mkdir(exist_ok=True)
        if 'compressed_file' in oracle:
            original = args.reference_dir / oracle['compressed_file']
            assert sha(original) == oracle['compressed_sha256']
            data = gzip.decompress(original.read_bytes())
            assert hashlib.sha256(data).hexdigest() == oracle['products']['DMIBridgeReference.v']
            text = data.decode()
        else:
            original = args.reference_dir / oracle['name'] / 'DMIBridgeReference.v'
            assert sha(original) == oracle['products'][original.name]
            text = original.read_text()
        inputs[str(original.resolve())] = sha(original)
        names = re.findall(r'^module (\w+)', text, re.M)
        renamed = re.sub(r'\b(' + '|'.join(map(re.escape, names)) + r')\b', lambda m: 'Ref_' + m[0], text)
        source = directory / 'source.sv'
        source.write_text(renamed)

        def run(command, label):
            command = list(map(str, command))
            commands.append(command)
            with (directory / (label + '.log')).open('w') as log:
                subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True, env=env)

        fixture, native, tb = [directory / name for name in ['native.mlir', 'native.sv', 'tb.sv']]
        widths = ','.join(map(str, oracle['widths']))
        run([args.native_test.resolve(), fixture, widths, oracle['control_address_bits']], 'fixture')
        run([args.firtool.resolve(), fixture, '--format=mlir', '--disable-all-randomization', '--strip-debug-info', '-o', native], 'lower')
        tb.write_text(testbench(renamed, native.read_text(), len(oracle['widths'])))
        run([args.verilator.resolve(), '--binary', '--timing', '--assert', '-Wno-fatal', '-j', '2',
             '--top-module', 'tb', '--Mdir', directory / 'obj', source, native, tb], 'build')
        executable = directory / 'obj/Vtb'
        before = sha(executable)
        run([executable], 'run')
        assert sha(executable) == before
        coverage = json.loads(re.search(r'^\{.*\}$', (directory / 'run.log').read_text(), re.M)[0])
        results.append({'case': oracle['name'], 'widths': oracle['widths'], 'coverage': coverage,
                        'sha256': {str(p): sha(p) for p in [fixture, source, native, tb, executable]}})
        print(oracle['name'], coverage, flush=True)
        (out / 'progress.json').write_text(json.dumps({'runs': results}, indent=2) + '\n')
    assert all(sha(p) == h for p, h in inputs.items())
    record = {'passed': True, 'runs': results, 'input_sha256': inputs, 'commands': commands,
              'host_cycles': sum(r['coverage']['host_cycles'] for r in results),
              'comparison_cycles': sum(r['coverage']['comparison_cycles'] for r in results),
              'scope': 'Complete native DMI widget and shared MCRFile RTL, compared to original Scala. FAME attachment, platform binding and generated driver remain separate pending work.'}
    (out / 'verification.json').write_text(json.dumps(record, indent=2) + '\n')


if __name__ == '__main__':
    main()

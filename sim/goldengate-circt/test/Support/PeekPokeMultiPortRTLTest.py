# See LICENSE for license details.
# Differential replay of an unchanged original PeekPoke widget and a native
# complete widget. Generate references with PeekPokeReference.scala --observe,
# and native widgets with PeekPokeMultiPortBankProbe.cpp.
from pathlib import Path
import argparse, json, re, subprocess, sys

ROOT = Path(__file__).resolve().parents[6]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--keys', type=Path, required=True, help='Root containing source-reference-CASE/key.json')
parser.add_argument('--original', type=Path, required=True, help='Root containing source-CASE/PeekPokeReference.v')
parser.add_argument('--native', type=Path, required=True, help='Root containing widget-CASE.sv')
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--case', action='append', choices=['gpio', 'wide-signed', 'reset-only'])
args = parser.parse_args()
work = args.output.resolve()
work.mkdir(parents=True, exist_ok=True)
sys.path.insert(0, str(ROOT / 'automation/config_matrix'))
import matrix

def ports(path, module):
    header = re.search(r'module ' + module + r'\((.*?)\n\);', path.read_text(), re.S)[1]
    header = re.sub(r'//[^\n]*', '', header)
    result = []
    direction, width = None, None
    for chunk in header.split(','):
        m = re.fullmatch(r'\s*(?:(input|output)\s+(?:\[(\d+):0\]\s*)?)?(\w+)\s*', chunk)
        assert m, chunk
        if m[1]:
            direction, width = m[1], int(m[2]) + 1 if m[2] else 1
        assert direction and width
        result.append((m[3], direction, width))
    return result

def generate(case):
    key = json.loads((args.keys /
                      ('source-reference-' + case) / 'key.json').read_text())
    source = args.original / ('source-' + case) / 'PeekPokeReference.v'
    native = args.native / ('widget-' + case + '.sv')
    sp, np = ports(source, 'PeekPokeReference'), ports(native, 'GGPeekPokeReference')
    st = {name: (direction, width) for name, direction, width in sp}
    assert all(st.get(name) == (direction, width) for name, direction, width in np)
    lines = ['module tb;', 'logic clock=0,reset=1; always #5 clock=~clock;']
    for name, direction, width in sp:
        if name not in ['clock', 'reset']:
            lines.append(f'logic [{width-1}:0] s_{name};')
    for name, direction, width in np:
        if direction == 'output':
            lines.append(f'wire [{width-1}:0] n_{name};')
    # Match the actual widget boundary. HasWidgets adds a control router to
    # PeekPokeReference; that router is outside the native standalone widget.
    # Instantiate the unchanged source widget, with its original MCRFile.
    text = source.read_text()
    instance = re.search(r'PeekPokeBridgeModule PeekPokeBridgeModule_0 \((.*?)\n  \);', text, re.S)[1]
    bindings = dict(re.findall(r'\.(\w+)\((\w+)\)', instance))
    observations = dict(re.findall(r'assign (observe_\w+) = (\w+);', text))
    observation_wires = {wire: name for name, wire in observations.items()}
    connections = []
    for name, direction, width in ports(source, 'PeekPokeBridgeModule'):
        if name in ['clock','reset']: value=name
        elif name.startswith('io_ctrl_'): value='s_'+name[3:]
        elif name.startswith('hPort_'): value='s_'+name
        elif bindings.get(name) in observation_wires: value='s_'+observation_wires[bindings[name]]
        else:
            assert direction=='output',name
            value=''
        connections.append(f'.{name}({value})')
    lines.append('PeekPokeBridgeModule source_widget('+','.join(connections)+');')
    flags=['s_'+name for name in observations if re.fullmatch(r'observe_precise_\d+',name)]
    assert len(flags)==len(key['peeks'])
    lines.append('assign s_observe_precise='+'&'.join(['s_observe_done']+flags)+';')
    # The original compiler removes these constant source MCRFile outputs.
    for name in ['ctrl_b_bits_resp','ctrl_b_bits_user','ctrl_r_bits_resp','ctrl_r_bits_user','ctrl_r_bits_last']:
        assert 'io_'+name not in bindings
        lines.append(f'assign s_{name}={1 if name.endswith("last") else 0};')
    lines.append('GGPeekPokeReference native_widget(' + ','.join(
        f'.{name}({name if name in ["clock","reset"] else ("s_" if direction=="input" else "n_")+name})'
        for name, direction, _ in np) + ');')
    lines += ['integer checks=0,writes=0,reads=0,advances=0,precise_samples=0,zero_strobes=0,r_stalls=0,b_stalls=0;',
              'logic [63:0] last_cycle=0; logic force_stall=0; integer seed=32\'h391de771;']
    drive = ['s_ctrl_b_ready=($urandom%4 != 0); s_ctrl_r_ready=($urandom%3 != 0);']
    for field in key['pokes']:
        drive.append(f's_hPort_{field["name"]}_ready=!force_stall && ($urandom%4 != 0);')
    for field in key['peeks']:
        name, width = field['name'], field['fieldWidth']
        drive += [f's_hPort_{name}_valid=!force_stall && ($urandom%4 != 0);',
                  f's_hPort_{name}_bits=' + '{'+','.join('$urandom' for _ in range((width+31)//32))+'};']
    lines += ['always @(negedge clock) begin'] + drive + ['#2; if(!reset) begin']
    for name, direction, _ in np:
        if direction != 'output': continue
        condition = '1'
        if name.startswith('ctrl_r_bits_'): condition = 's_ctrl_r_valid'
        if name.startswith('ctrl_b_bits_'): condition = 's_ctrl_b_valid'
        lines.append(f'if({condition} && n_{name} !== s_{name}) $fatal(1,"{case} {name} mismatch at cycle=%0d native=%h source=%h",checks,n_{name},s_{name});')
    lines += ['checks++;advances+=(n_observe_tCycle!=last_cycle);last_cycle=n_observe_tCycle;',
              'precise_samples+=n_observe_precise;r_stalls+=(s_ctrl_r_valid&&!s_ctrl_r_ready);b_stalls+=(s_ctrl_b_valid&&!s_ctrl_b_ready);',
              'end end',
              'task automatic write_word(input integer address,input logic [31:0] data,input logic [3:0] strobe);',
              'integer watchdog,aw_delay,w_delay;logic aw_done,w_done;begin',
              '@(negedge clock);s_ctrl_aw_bits_addr=25\'(address);s_ctrl_aw_bits_id=$urandom;',
              's_ctrl_w_bits_data=data;s_ctrl_w_bits_strb=strobe;s_ctrl_w_bits_id=$urandom;',
              'aw_delay=$urandom%4;w_delay=$urandom%4;watchdog=0;aw_done=0;w_done=0;',
              'while(!aw_done || !w_done)begin',
              's_ctrl_aw_valid=!aw_done && watchdog>=aw_delay;s_ctrl_w_valid=!w_done && watchdog>=w_delay;',
              '@(posedge clock);if(s_ctrl_aw_valid&&s_ctrl_aw_ready)aw_done=1;if(s_ctrl_w_valid&&s_ctrl_w_ready)w_done=1;',
              '@(negedge clock);watchdog++;if(watchdog>3000)$fatal(1,"write timeout %0d",address);end',
              's_ctrl_aw_valid=0;s_ctrl_w_valid=0;',
              'do begin @(posedge clock);watchdog++;if(watchdog>4000)$fatal(1,"B timeout");end while(!(s_ctrl_b_valid&&s_ctrl_b_ready));',
              'if(s_ctrl_b_bits_resp!=0)$fatal(1,"bad B response");@(negedge clock);writes++;zero_strobes+=(strobe==0);end endtask',
              'task automatic read_word(input integer address);integer watchdog;begin',
              '@(negedge clock);s_ctrl_ar_bits_addr=25\'(address);s_ctrl_ar_bits_id=$urandom;s_ctrl_ar_valid=1;watchdog=0;',
              'do begin @(posedge clock);watchdog++;if(watchdog>3000)$fatal(1,"AR timeout");end while(!s_ctrl_ar_ready);',
              '@(negedge clock);s_ctrl_ar_valid=0;',
              'do begin @(posedge clock);watchdog++;if(watchdog>4000)$fatal(1,"R timeout");end while(!(s_ctrl_r_valid&&s_ctrl_r_ready));',
              'if(s_ctrl_r_bits_resp!=0 || !s_ctrl_r_bits_last)$fatal(1,"bad R response");@(negedge clock);reads++;end endtask']
    input_words = sum((f['fieldWidth']+31)//32 for f in key['pokes'])
    output_words = sum((f['fieldWidth']+31)//32 for f in key['peeks'])
    words = 6 + input_words + output_words
    addresses = [2, 4] + list(range(5, 5+input_words)) + [words-1]
    readable = [0, 1, 4] + list(range(5, words))
    for label, values in [('write_addresses',addresses),('read_addresses',readable)]:
        lines.append(f'integer {label} [{len(values)}] = \'{{'+','.join(str(v*4) for v in values)+'};')
    lines += ['initial begin', 'seed=$urandom(seed);']
    for name, direction, _ in sp:
        if direction == 'input' and name not in ['clock','reset']: lines.append(f's_{name}=0;')
    lines += ['s_ctrl_aw_bits_size=2;s_ctrl_aw_bits_burst=1;s_ctrl_w_bits_last=1;',
              's_ctrl_ar_bits_size=2;s_ctrl_ar_bits_burst=1;',
              'repeat(5)@(negedge clock);reset=0;']
    for slot in range(5,5+input_words): lines.append(f'write_word({slot*4},$urandom,0);')
    lines += ['write_word(8,0,15);write_word(8,1,0);']
    for slot in readable: lines.append(f'read_word({slot*4});')
    # Fill both queue entries while the first STEP is still running, then
    # release target traffic and force the next queued write to backpressure.
    lines += ['force_stall=1;write_word(12,7,15);repeat(8)@(negedge clock);',
              'write_word(12,5,0);write_word(12,3,5);',
              'fork begin repeat(100)@(negedge clock);force_stall=0;end begin write_word(12,2,15);end join',
              'repeat(100)@(negedge clock);',
              'for(integer transaction=0;transaction<1800;transaction++)begin',
              'if(transaction%11==0)write_word(12,$urandom%12,$urandom);',
              f'else if(transaction%3==0)read_word(read_addresses[$urandom%{len(readable)}]);',
              f'else write_word(write_addresses[$urandom%{len(addresses)}],$urandom,$urandom);',
              'if(transaction%137==0)begin @(negedge clock);reset=1;repeat(3)@(negedge clock);reset=0;end',
              'repeat($urandom%4)@(negedge clock);end',
              'write_word(8,1,15);']
    for slot in readable: lines.append(f'read_word({slot*4});')
    lines += ['repeat(150)@(negedge clock);',
              'if(checks<5000 || writes<1000 || reads<400 || advances<50 || precise_samples<1 || zero_strobes<10 || r_stalls<20 || b_stalls<20)$fatal(1,"insufficient coverage");',
              f'$display("PASS complete widget {case} cycles=%0d writes=%0d reads=%0d advances=%0d precise=%0d zero_strobes=%0d r_stalls=%0d b_stalls=%0d",checks,writes,reads,advances,precise_samples,zero_strobes,r_stalls,b_stalls);',
              '$finish;end initial begin #2000000;$fatal(1,"global watchdog");end endmodule']
    tb=work/('full-diff-'+case+'.sv');tb.write_text('\n'.join(lines)+'\n')
    return tb,source,native

records=[]
for case in args.case or ['gpio','wide-signed','reset-only']:
    tb,source,native=generate(case)
    obj=work/('full-diff-assert-'+case+'-obj')
    cmd=[str(ROOT/'.conda-env/bin/verilator'),'--binary','--assert','--timing','--top-module','tb','--Mdir',str(obj),
         '-Wno-fatal','-j','2',str(source),str(native),str(tb)]
    with(work/('full-diff-'+case+'-build.log')).open('w')as log:result=subprocess.run(cmd,stdout=log,stderr=subprocess.STDOUT)
    print('Full original/native widget build',case,result.returncode,flush=True)
    if result.returncode:print((work/('full-diff-'+case+'-build.log')).read_text()[-4000:]);sys.exit(result.returncode)
    binary=obj/'Vtb';sha=matrix.digest(binary)
    with(work/('full-diff-'+case+'-run.log')).open('w')as log:result=subprocess.run([str(binary)],stdout=log,stderr=subprocess.STDOUT)
    output=(work/('full-diff-'+case+'-run.log')).read_text();print(output,flush=True)
    assert result.returncode==0 and matrix.digest(binary)==sha
    records.append({'case':case,'command':cmd,'binary_sha256':sha,'output':output,'source_rtl_sha256':matrix.digest(source),
                    'native_rtl_sha256':matrix.digest(native),'testbench_sha256':matrix.digest(tb)})
    matrix.write_json(work/'differential.json',{'passed':True,'completed_cases':len(records),'cases':records})

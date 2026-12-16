#!/usr/bin/env python3
# See LICENSE for license details.
"""Exercise full queued MMIO addresses, reset-time writes and AXI stalls."""
from pathlib import Path
import argparse, hashlib, json, os, subprocess
from HostMemoryCrossbarRTLTest import module, ports

parser=argparse.ArgumentParser()
parser.add_argument('--read-test',required=True)
parser.add_argument('--write-test',required=True)
parser.add_argument('--firtool',required=True)
parser.add_argument('--verilator',required=True)
parser.add_argument('--output-dir',type=Path,required=True)
args=parser.parse_args()
w=args.output_dir.resolve();w.mkdir(parents=True,exist_ok=True)
env=dict(os.environ)
env['PATH']=str(Path(args.verilator).resolve().parent)+os.pathsep+env.get('PATH','')
receipts=[]
body=r'''
  localparam logic [63:0] MASK=(64'h1<<BITS)-1;
  int unsigned seed=32'h597461ab;
  function automatic int unsigned random32();
    seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;
  endfunction
  logic [31:0] low=0; logic [63:0] high=0,read_high=0,queue[2],capture; bit initialized[2];
  localparam logic [63:0] HIGH_MASK=MASK>>32;
  int count=0,head=0,tail=0,pushes=0,pops=0,reset_writes=0,unstroked=0;
  bit push,pop;
  initial begin
    reset=1;
    w_mcr_write_1_valid=1;w_mcr_write_1_bits=0;
    w_mcr_write_0_valid=1;w_mcr_write_0_bits=0;r_write_6_valid=1;r_write_6_bits=0;
    #1;clock=1;#1;clock=0;#1;
    for(int cycle=0;cycle<6000;cycle++)begin
      reset=(cycle%19)==0;
      w_write_ready=random32()&1;w_zero_ready=random32()&1;w_zero_finished=random32()&1;
      w_mcr_write_0_valid=random32()&1;w_mcr_write_0_bits=random32();
      w_mcr_write_1_valid=random32()&1;w_mcr_write_1_bits=random32();
      w_mcr_write_2_valid=random32()&1;w_mcr_write_2_bits=random32();
      w_mcr_write_3_valid=random32()&1;w_mcr_write_3_bits=random32();
      w_mcr_wstrb=random32()&15;
      r_write_6_valid=random32()&1;r_write_6_bits=random32();
      r_write_7_valid=random32()&1;r_write_7_bits=random32();r_mem_ar_ready=random32()&1;
      #1;
      if(64'(w_mcr_read_0_bits)!==high || 64'(r_read_6_bits)!==read_high)$fatal(1,"high MMIO readback truncation");
      if(w_mcr_read_1_bits!==low || 64'(w_write_bits_addr)!==((high<<32)|64'(low)))$fatal(1,"low address/readback truncation");
      if(w_write_bits_len!==(64'(w_mcr_write_2_bits)&MASK))$fatal(1,"length truncation");
      if(w_write_valid!==w_mcr_write_2_valid || w_zero_valid!==w_mcr_write_3_valid)$fatal(1,"request valid");
      if(w_mcr_write_2_ready!==w_write_ready || w_mcr_write_3_ready!==w_zero_ready)$fatal(1,"request ready");
      if(w_mcr_read_5_bits!=={31'b0,w_zero_finished})$fatal(1,"zero completion readback");
      if(r_write_7_ready!==(count<2) || r_mem_ar_valid!==(count>0))$fatal(1,"queue backpressure/flow");
      if((count>0 || initialized[head]) && 64'(r_mem_ar_bits_addr)!==queue[head])$fatal(1,"read address ordering/truncation");
      if(r_write_6_ready!==1 || r_read_6_valid!==1 || r_read_7_valid!==0 || r_read_7_bits!==0)$fatal(1,"read permissions");
      push=(count<2)&&r_write_7_valid;pop=(count>0)&&r_mem_ar_ready;
      capture=((read_high<<32)|64'(r_write_7_bits))&MASK;
      #1;clock=1;#1;
      if(w_mcr_write_0_valid)high=64'(w_mcr_write_0_bits)&HIGH_MASK;
      if(r_write_6_valid)read_high=64'(r_write_6_bits)&HIGH_MASK;
      if(w_mcr_write_1_valid)begin
        low=w_mcr_write_1_bits&MASK;
        reset_writes+=reset;unstroked+=(w_mcr_wstrb==0);
      end
      if(push)begin queue[tail]=capture;initialized[tail]=1;tail^=1;pushes++;end
      if(pop)begin head^=1;pops++;end
      count=count+int'(push)-int'(pop);
      if(reset)begin count=0;head=0;tail=0;end
      if(64'(w_mcr_read_0_bits)!==high || 64'(r_read_6_bits)!==read_high || w_mcr_read_1_bits!==low)$fatal(1,"post-edge MMIO update");
      clock=0;#1;
    end
    if(pushes<1000 || pops<1000 || reset_writes<100 || unstroked<100)$fatal(1,"missing coverage");
    $display("PASS bits=%0d cycles=6000 pushes=%0d pops=%0d reset_writes=%0d zero_strobe_writes=%0d",BITS,pushes,pops,reset_writes,unstroked);
    $finish;
  end
endmodule
'''
for bits in [30,31,32,33,34,35,36,62]:
 for direction,fixture in [('write',args.write_test),('read',args.read_test)]:
  mlir=w/f'{direction}-{bits}.mlir';sv=mlir.with_suffix('.sv')
  for cmd in [[fixture,str(mlir),str(bits)],[args.firtool,str(mlir),'--format=mlir','--disable-all-randomization','--strip-debug-info','-o',str(sv)]]:
   p=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,env=env,timeout=120)
   (w/f'{direction}-{bits}-{Path(cmd[0]).name}.log').write_text(p.stdout)
   if p.returncode:raise RuntimeError(p.stdout[-4000:])
 declarations=['module tb;','  logic clock=0,reset=0;'];instances=[]
 for direction,name,prefix in [('write','GGLoadMemWriteMMIOBank','w_'),('read','GGLoadMemReadRequests','r_')]:
  sv=w/f'{direction}-{bits}.sv';fields=ports(module(sv.read_text(),name));bindings=[]
  for n,(d,width) in fields.items():
   var=n if n in ['clock','reset'] else prefix+n;bindings.append(f'.{n}({var})')
   if n not in ['clock','reset']:declarations.append('  logic '+(f'[{width-1}:0] ' if width>1 else '')+var+('=0;' if d=='input' else ';'))
  instances.append(f'  {name} {direction}DUT('+','.join(bindings)+');')
 tb=w/f'tb-{bits}.sv';tb.write_text('\n'.join(declarations+instances)+f'\n  localparam BITS={bits};\n'+body)
 cmd=[args.verilator,'--binary','--timing','--assert','-Wno-fatal','-j','2','--top-module','tb','--Mdir',str(w/f'obj-{bits}'),str(w/f'write-{bits}.sv'),str(w/f'read-{bits}.sv'),str(tb)]
 p=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,env=env,timeout=180);(w/f'verilator-{bits}.log').write_text(p.stdout)
 if p.returncode:print(p.stdout[-2500:]);raise SystemExit(p.returncode)
 run=[str(w/f'obj-{bits}/Vtb')];p=subprocess.run(run,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=60);(w/f'replay-{bits}.log').write_text(p.stdout);print(p.stdout,flush=True);assert p.returncode==0
 receipts.append({'bits':bits,'cycles':6000,'command':cmd,'run':run,'returncode':p.returncode,'stdout':p.stdout,'sources':{str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in [w/f'write-{bits}.mlir',w/f'read-{bits}.mlir',w/f'write-{bits}.sv',w/f'read-{bits}.sv',tb]}})
(w/'verification.json').write_text(json.dumps({'checked':True,'total_cycles':48000,'runs':receipts},indent=2)+'\n')

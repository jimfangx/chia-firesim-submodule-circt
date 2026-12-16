#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare native queued addresses with Scala LoadMemWidget over real MMIO."""
from pathlib import Path
import argparse, hashlib, json, os, re, subprocess
from HostMemoryCrossbarRTLTest import module, ports
parser=argparse.ArgumentParser()
parser.add_argument('--native-test',required=True)
parser.add_argument('--firtool',required=True)
parser.add_argument('--verilator',required=True)
parser.add_argument('--reference-dir',type=Path,required=True)
parser.add_argument('--output-dir',type=Path,required=True)
args=parser.parse_args()
w=args.output_dir.resolve();w.mkdir(parents=True,exist_ok=True)
manifest=json.loads((args.reference_dir/'provenance.json').read_text())
repo=Path(__file__).resolve().parents[6]
for name,sha in manifest['sources'].items():
 assert hashlib.sha256((repo/name).read_bytes()).hexdigest()==sha, 'Regenerate LoadMem source references: '+name
for name,sha in manifest['output_sha256'].items():
 assert hashlib.sha256((args.reference_dir/name).read_bytes()).hexdigest()==sha, name
receipts=[];env=dict(os.environ);env['PATH']=str(Path(args.verilator).resolve().parent)+':'+env.get('PATH','')
for bits in [30,32,34,35,36]:
 source=args.reference_dir/f'loadmem-{bits}.sv';text=re.sub(r'//[^\n]*','',source.read_text());fields=ports(module(text,'LoadMemAddressReference'))
 lines=['module tb;','logic clock=0,reset=1;'];bindings=[]
 for n,(direction,width) in fields.items():
  bindings.append(f'.{n}({n})')
  if n not in ['clock','reset']:lines.append('logic '+(f'[{width-1}:0] ' if width>1 else '')+n+('=0;' if direction=='input' else ';'))
 native=w/f'native-{bits}.sv';mlir=native.with_suffix('.mlir')
 for cmd in [[args.native_test,str(mlir),str(bits)],[args.firtool,str(mlir),'--format=mlir','--disable-all-randomization','--strip-debug-info','-o',str(native)]]:
  p=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True);assert p.returncode==0,p.stdout
 # Rename native RAM modules to avoid source Queue RAM definition collisions.
 nt=native.read_text();mods=re.findall(r'^module (\w+)',nt,re.M)
 for m in mods:nt=re.sub(r'\b'+m+r'\b','Native_'+m,nt)
 native.write_text(nt)
 lines+=['LoadMemAddressReference refDUT('+','.join(bindings)+');',f'logic [{bits-1}:0] naddr;logic nvalid,nready;logic[31:0] nhigh;', '''Native_GGLoadMemReadRequests dut(
 .clock(clock),.reset(reset),
 .write_6_ready(),.write_6_valid(refDUT.LoadMemWidget_0._crFile_io_mcr_write_6_valid),
 .write_6_bits(refDUT.LoadMemWidget_0._crFile_io_mcr_write_6_bits),.read_6_valid(),.read_6_bits(nhigh),
 .write_7_ready(nready),.write_7_valid(refDUT.LoadMemWidget_0._crFile_io_mcr_write_7_valid),
 .write_7_bits(refDUT.LoadMemWidget_0._crFile_io_mcr_write_7_bits),.read_7_valid(),.read_7_bits(),.read_7_ready(1'b0),
 .mem_ar_ready(mem_ar_ready),.mem_ar_valid(nvalid),.mem_ar_bits_addr(naddr));
 int seed=32'h257831ab,cycles=0,pops=0,stalls=0,highwrites=0,lowwrites=0;
 function automatic int unsigned rnd();seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;endfunction
 task automatic tick();
  #1;
  if(cycles>0 && nvalid!==mem_ar_valid)$fatal(1,"valid mismatch cycle=%0d",cycles);
  if(cycles>0 && nready!==refDUT.LoadMemWidget_0._rAddrQ_io_enq_ready)$fatal(1,"ready mismatch");
  if(nvalid && cycles>0 && naddr!==mem_ar_bits_addr)$fatal(1,"address mismatch cycle=%0d n=%h source=%h",cycles,naddr,mem_ar_bits_addr);
  pops+=!reset&&nvalid&&mem_ar_ready;stalls+=!reset&&nvalid&&!mem_ar_ready;
  highwrites+=refDUT.LoadMemWidget_0._crFile_io_mcr_write_6_valid;
  lowwrites+=refDUT.LoadMemWidget_0._crFile_io_mcr_write_7_valid&&nready;
  #1;clock=1;#1;clock=0;#1;cycles++;
 endtask
 task automatic writeword(input int word,input logic[31:0] value,input bit blocked);
  bit aw=0,wd=0,b=0,ca,cw,cb;int limit=0;
  ctrl_aw_bits_addr=word*4;ctrl_w_bits_data=value;ctrl_w_bits_strb=rnd()&15;
  while(!b)begin
   limit=limit+1;if(limit>256)$fatal(1,"MMIO deadlock");
   ctrl_aw_valid=!aw;ctrl_w_valid=!wd;
   mem_ar_ready=blocked?0:((rnd()&3)==0);
   #1;ca=ctrl_aw_valid&&ctrl_aw_ready;cw=ctrl_w_valid&&ctrl_w_ready;cb=ctrl_b_valid&&ctrl_b_ready;
   tick();aw|=ca;wd|=cw;b|=cb;
  end
  ctrl_aw_valid=0;ctrl_w_valid=0;
 endtask
 initial begin
  ctrl_b_ready=1;ctrl_w_bits_last=1;
  tick();tick();reset=0;
  for(int round=0;round<200;round++)begin
   // Fill the queue, then change the high register while both requests stall.
   writeword(6,rnd(),1);writeword(7,rnd(),1);writeword(7,rnd(),1);
   writeword(6,rnd(),1);repeat(4)tick();
   mem_ar_ready=1;repeat(3)tick();
   for(int i=0;i<8;i++)writeword((rnd()&1)?6:7,rnd(),0);
   mem_ar_ready=1;repeat(3)tick();
   if(round%7==0)begin reset=1;tick();reset=0;end
  end
  mem_ar_ready=1;repeat(5)tick();
  if(nvalid || highwrites<1000 || lowwrites<1000 || pops<1000 || stalls<1000)$fatal(1,"missing coverage");
  $display("PASS source/native cycles=%0d reads=%0d stalls=%0d high_writes=%0d low_writes=%0d",cycles,pops,stalls,highwrites,lowwrites);
  $finish;
 end
endmodule
''']
 if bits<=32:
  lines=[s.replace('refDUT.LoadMemWidget_0._crFile_io_mcr_write_6_valid',"1'b0").replace('refDUT.LoadMemWidget_0._crFile_io_mcr_write_6_bits',"32'b0").replace('highwrites<1000 || ','') for s in lines]
 tb=w/f'tb-{bits}.sv';tb.write_text('\n'.join(lines));obj=w/f'obj-{bits}'
 cmd=[args.verilator,'--binary','--timing','--assert','-Wno-fatal','-j','2','--top-module','tb','--Mdir',str(obj),str(source),str(native),str(tb)]
 p=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,env=env);(w/f'build-{bits}.log').write_text(p.stdout)
 if p.returncode:print(p.stdout[-3000:]);raise SystemExit(p.returncode)
 p=subprocess.run([str(obj/'Vtb')],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,env=env);(w/f'run-{bits}.log').write_text(p.stdout);print(bits,p.stdout,flush=True)
 assert p.returncode==0
 receipts.append({'bits':bits,'command':cmd,'stdout':p.stdout,'sources':{str(x):hashlib.sha256(x.read_bytes()).hexdigest() for x in [source,native,tb]},'returncode':p.returncode})
(w/'verification.json').write_text(json.dumps({'checked':True,'runs':receipts},indent=2)+'\n')

from pathlib import Path
import json,hashlib,subprocess,importlib.util,xml.etree.ElementTree as E,argparse
parser=argparse.ArgumentParser();parser.add_argument('--verilator',type=Path,required=True);parser.add_argument('--output-dir',type=Path,required=True);args=parser.parse_args();root=Path(__file__).resolve().parents[2];out=args.output_dir.resolve();out.mkdir(parents=True,exist_ok=True);tool=args.verilator.resolve();modulepath=root/'tools/verilator_dependencies.py';spec=importlib.util.spec_from_file_location('dependency_analysis',modulepath);m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);D=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();cases=[];pins={str(p):D(p) for p in [Path(__file__),modulepath,tool]}
body='''module Probe(input logic clk,input logic rst,input logic[7:0] a,b,input logic en,input logic[1:0] addr,output logic[7:0] registered_y,combin_y,mixed_y,output logic[3:0] indexed);
logic[7:0] state,tmp;
logic[0:2][7:0] mixed;
always_ff @(posedge clk or negedge rst) if(!rst) state<=0; else state<=a;
always_comb begin tmp=0;if(en) tmp=b;end
always_comb begin indexed=0;if(en) indexed[addr]=b[0];end
assign combin_y=tmp;
assign registered_y=state;
assign mixed[0]=a;
always_ff @(posedge clk) for(int i=0;i<2;i++) mixed[i+1]<=b;
assign mixed_y=mixed[2];
endmodule
'''
def run(name,text,reject=None):
 source=out/(name+'.sv');source.write_text(text);xml=out/(name+'.xml');cmd=[str(tool),'--xml-only','--no-timing','--flatten','-Wno-fatal','-Wno-BLKANDNBLK','--top-module','Probe','--Mdir',str(out/name),'--xml-output',str(xml),str(source)];r=subprocess.run(cmd,cwd=root,capture_output=True,text=True);(out/(name+'.log')).write_text(r.stdout+r.stderr);assert r.returncode==0,r.stderr;
 try:raw=m.extract(xml)
 except m.DependencyError as e:
  assert reject and reject in str(e),(reject,str(e));cases.append(dict(name=name,command=cmd,expected_rejection=str(e)));pins[str(source)]=D(source);pins[str(xml)]=D(xml);return xml,None
 assert reject is None,'expected rejection was accepted';result=m.analyze(raw,['clk'],['rst']);pins[str(source)]=D(source);pins[str(xml)]=D(xml);pins[str(out/(name+'.log'))]=D(out/(name+'.log'));cases.append(dict(name=name,command=cmd,result=result));return xml,result
xml,positive=run('state-branches-dynamic-index-and-mixed-writes',body);deps=positive['output_dependencies'];assert positive['all_event_clocks_proven'] and not positive['outputs_with_undriven_roots'];assert deps['registered_y']==[];assert set(deps['combin_y'])=={'b','en'};assert set(deps['indexed'])=={'b','en','addr'};assert 'a' in deps['mixed_y'],deps
_,fault=run('actual-source-direct-input-replaces-registered-output',body.replace('assign registered_y=state;','assign registered_y=a;'));assert fault['output_dependencies']['registered_y']==['a'] and fault['output_dependencies']!=deps
clock_body='''module Probe(input logic clk,input logic rst,input logic a,input logic en,output logic y);
logic enable_q, q;
wire gclk;
always_ff @(posedge clk or negedge rst) if(!rst) enable_q<=0;else enable_q<=en;
assign gclk=clk & enable_q;
always_ff @(posedge gclk or negedge rst) if(!rst) q<=0;else q<=a;
assign y=q;
endmodule
'''
_,gated=run('registered-clock-enable-proven-independently',clock_body);assert gated['all_event_clocks_proven'] and gated['output_dependencies']['y']==[];assert any(i['newly_proven_clock_roots'] for i in gated['clock_provenance_iterations'])
_,badclock=run('current-data-derived-clock-not-cut',clock_body.replace('assign gclk=clk & enable_q;','assign gclk=clk & en;'));assert not badclock['all_event_clocks_proven'] and 'a' in badclock['output_dependencies']['y']
_,circular=run('self-sustaining-clock-feedback-not-cut',clock_body.replace('assign gclk=clk & enable_q;','assign gclk=~gclk;'));assert not circular['all_event_clocks_proven']
_,undriven=run('undriven-data-port-not-inferred-constant',clock_body.replace('assign y=q;','wire undriven;assign y=undriven;'));assert undriven['outputs_with_undriven_roots']
_,unused=run('unused-class-definitions-with-empty-static-package', 'class Dead;bit field=1;endclass\n'+clock_body);assert unused['all_event_clocks_proven'] and unused['output_dependencies']['y']==[]
run('static-class-initializer-not-ignored', 'class Dead;static bit field=1;endclass\n'+clock_body,reject='unhandled XML operation')
used='class Active;bit field=1;endclass\n'+clock_body.replace('logic enable_q, q;','logic enable_q, q;Active object;initial object=new;')
run('actual-class-object-not-ignored',used,reject='unhandled XML operation')
_,unusedqueue=run('unused-class-queue-type-metadata','class Dead;bit queue[$];endclass\n'+clock_body);assert unusedqueue['all_event_clocks_proven'] and unusedqueue['output_dependencies']['y']==[]
run('hardware-queue-type-not-ignored',clock_body.replace('logic enable_q, q;','logic enable_q,q;bit hardware_queue[$];'),reject='nonsynthesizable queue type reaches hardware')
latch_body=clock_body.replace('logic enable_q, q;','logic enable_q,q,enable_latch;').replace('assign gclk=clk & enable_q;',"always_latch if(clk==1'b0) enable_latch<=en;\nassign gclk=clk & enable_latch;")
_,icg=run('original-low-phase-clock-gate-with-current-data-enable',latch_body);assert icg['all_event_clocks_proven'] and icg['output_dependencies']['y']==[];assert any(i['glitch_free_clock_gate_proofs'] for i in icg['clock_provenance_iterations'])
_,wrongphase=run('wrong-phase-enable-latch-not-a-safe-clock-gate',latch_body.replace("if(clk==1'b0)","if(clk==1'b1)"));assert not wrongphase['all_event_clocks_proven']
_,wronggate=run('OR-clock-gate-not-admitted',latch_body.replace('gclk=clk & enable_latch','gclk=clk | enable_latch'));assert not wronggate['all_event_clocks_proven']
_,extra_driver=run('extra-enable-writer-not-admitted',latch_body.replace('assign gclk=clk & enable_latch;','always_comb enable_latch=~en;\nassign gclk=clk & enable_latch;'));assert not extra_driver['all_event_clocks_proven']
values=['0','1','x','z']
def bitand(a,b):return '0' if '0' in [a,b] else '1' if a==b=='1' else 'x'
phase_checks=0
for c in ['0','1']:
 for previous in values:
  for data in values:
   after=data if c=='0' else previous
   assert bitand(c,previous)==bitand(c,after);phase_checks+=1
for before,after in [('0','1'),('1','0')]:
 for previous in values:
  for data in values:
   settled=data if after=='0' else previous
   assert bitand(after,previous)==bitand(after,settled);phase_checks+=1
assert phase_checks==64
tree=E.parse(xml);scope=tree.find('.//topscope/scope');assert scope is not None;scope.append(E.Element('ccall',{'name':'hidden_writer'}));mutated=out/'hidden-writer.xml';tree.write(mutated);pins[str(mutated)]=D(mutated)
try:m.extract(mutated)
except m.DependencyError as e:assert 'unhandled XML operation' in str(e)
else:raise AssertionError('unknown hidden-write operation accepted')
assert all(D(p)==h for p,h in pins.items());record=dict(status='passed_actual_Verilator_AST_dependency_clock_state_and_negative_controls',input_sha256=pins,cases=cases,unknown_hidden_write_operation_rejected=True,clock_gate_four_state_checks=phase_checks,scope='Actual original/generated SV elaborations through installed Verilator. Check clocked state cuts, branch guards, dynamic assignment addresses, mixed packed combinational/clocked writes, a real source dependency mutation, independent derived-clock proof, current-data clocks and circular-clock rejection, undriven output rejection, and unknown hidden-write AST rejection; unused class definitions require empty static packages, while static initializers and actual class objects reject. No Ara source contract or native target pass inferred.',full_matrix_complete=False);(out/'verification.json').write_text(json.dumps(record,indent=2)+'\n');print(record['status'],len(cases),'actual elaborations')

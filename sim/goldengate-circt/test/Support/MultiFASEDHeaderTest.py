#!/usr/bin/env python3
# See LICENSE for license details.
"""Validate all per-model header transactions and execute generated constructors.

Frozen cases retain the complete typed original-target control hierarchy. The
recording registry checks the emitted ABI; it does not simulate an FPGA.
"""
from pathlib import Path
from types import SimpleNamespace
import argparse,gzip,hashlib,json,re,subprocess

def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()

def check_header(header,snapshot,source,out,cxx,schema=None):
 args=SimpleNamespace(header=Path(header),snapshot=Path(snapshot),source=Path(source),output=Path(out))
 out=args.output;out.mkdir(parents=True,exist_ok=True)
 text=args.header.read_text();fragments=re.findall(r'#ifdef GET_BRIDGE_CONSTRUCTOR\s*\nregistry.add_widget\(new FASEDMemoryTimingModel\(.*?#endif // GET_BRIDGE_CONSTRUCTOR',text,re.S)
 source=json.loads(args.source.read_text());keys=[r['widgetConstructorKey'] for r in source if r.get('widgetClass')=='midas.models.FASEDMemoryTimingModel'];assert len(fragments)==len(keys)>0
 ir=args.snapshot.read_text();catalog=re.search(r'goldengate.controlRegions = \[(.*?)\]',ir,re.S);assert catalog
 regions={}
 for row in re.findall(r'\{(.*?)\}',catalog[1],re.S):
  name=re.search(r'name = "([^"]+)"',row);start=re.search(r'start = (\d+) : i\d+',row)
  if name and start:regions[name[1]]=int(start[1])
 header=out/'fased-only.const.h';header.write_text('\n'.join(fragments)+'\n')
 cpp=out/'constructor-test.cpp';cpp.write_text('''#include <cstdint>
 #include <iostream>
 #include <memory>
 #include <string>
 #include <utility>
 #include <vector>
 struct AddressMap { std::vector<std::pair<std::string,uint32_t>> reads,writes; };
 struct FASEDMemoryTimingModel {
  AddressMap addresses;unsigned index;std::string statistics;long memorySize;
  FASEDMemoryTimingModel(int,AddressMap a,unsigned i,std::vector<std::string>&,std::string s,long m):addresses(a),index(i),statistics(s),memorySize(m){}
 };
 struct Registry {
  std::vector<std::unique_ptr<FASEDMemoryTimingModel>> models;
  void add_widget(FASEDMemoryTimingModel *p){models.emplace_back(p);}
 };
 int main(){Registry registry;int simif=0;std::vector<std::string> args;
 #define GET_BRIDGE_CONSTRUCTOR
 #include "fased-only.const.h"
 #undef GET_BRIDGE_CONSTRUCTOR
  for(auto &model:registry.models){
   std::cout<<"MODEL "<<model->index<<" "<<model->statistics<<" "<<model->memorySize<<"\\n";
   for(auto &row:model->addresses.reads)std::cout<<"R "<<row.first<<" "<<row.second<<"\\n";
   for(auto &row:model->addresses.writes)std::cout<<"W "<<row.first<<" "<<row.second<<"\\n";
  }
 }
 ''')
 command=[str(cxx),'-std=c++17','-O2',str(cpp),'-o',str(out/'constructor-test')]
 with (out/'compile.log').open('w') as log:subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,check=True)
 output=subprocess.run([str(out/'constructor-test')],text=True,capture_output=True,check=True).stdout;(out/'run.log').write_text(output)
 # Original LatencyPipe register ABI: 21 readable words and five writable words.
 names=['writeLatency','readLatency','writeMaxReqs','readMaxReqs']+[f'writeOutstandingHistogram_{i}' for i in range(5)]+[f'readOutstandingHistogram_{i}' for i in range(5)]+['totalWriteBeats','totalReadBeats','totalWrites','totalReads','relaxFunctionalModel','rrespError','brespError'];writeable=[0,1,2,3,18]
 if schema:
  rows=json.loads(Path(schema).read_text());assert [r['offset'] for r in rows]==[4*i for i in range(len(rows))]
  names=[r['name'] for r in rows];writeable=[i for i,r in enumerate(rows) if r['properties']['writeable']]
 expected=[]
 for i,key in enumerate(keys):
  expected.append(f'MODEL {i} memory_stats{i}.csv {1<<key["axi4Widths"]["addrBits"]}')
  base=regions[f'FASEDMemoryTimingModel_{i}'];expected +=[f'R {name} {base+4*j}' for j,name in enumerate(names)];expected +=[f'W {names[j]} {base+4*j}' for j in writeable]
 assert output.splitlines()==expected,(output,expected)
 record={'passed':True,'models':len(keys),'read_address_entries':len(names)*len(keys),'write_address_entries':len(writeable)*len(keys),'scope':'Compiled and executed generated constructor fragments using a recording C++ registry with the original argument shape. Checks every emitted readable/writable register address against the live source-validated decoder allocation, and each constructor index/statistics filename/target address size against original BridgeIO constructor order. The recording registry does not simulate the full runtime or FPGA.','compile_command':command,'sha256':{str(p):sha(p) for p in [args.header,args.snapshot,args.source,header,cpp,out/'compile.log',out/'run.log',out/'constructor-test']}}
 if schema:record['sha256'][str(Path(schema))]=sha(schema)
 (out/'verification.json').write_text(json.dumps(record,indent=2)+'\n');return record

def main():
 parser=argparse.ArgumentParser(description=__doc__)
 parser.add_argument('--native-test',type=Path)
 parser.add_argument('--cxx',default='c++')
 parser.add_argument('--output-dir',type=Path,required=True)
 parser.add_argument('--reference-dir',type=Path,default=Path(__file__).parent/'Inputs/MultiFASEDHeader')
 parser.add_argument('--register-schema',type=Path)
 parser.add_argument('--header',type=Path);parser.add_argument('--snapshot',type=Path);parser.add_argument('--source',type=Path)
 args=parser.parse_args();work=args.output_dir.resolve();work.mkdir(parents=True,exist_ok=True)
 if args.header:
  if args.native_test or not args.snapshot or not args.source:parser.error('--header requires --snapshot/--source and replaces --native-test')
  check_header(args.header,args.snapshot,args.source,work,args.cxx,args.register_schema);return 0
 if not args.native_test or args.snapshot or args.source:parser.error('fixture mode requires --native-test')
 provenance=args.reference_dir/'provenance.json';metadata=json.loads(provenance.read_text());results=[]
 for fixture in metadata['fixtures']:
  archive=args.reference_dir/fixture['file'];source=args.reference_dir/fixture['constructors']
  if sha(archive)!=fixture['sha256'] or sha(source)!=fixture['constructors_sha256']:raise RuntimeError('frozen header fixture changed')
  raw=gzip.decompress(archive.read_bytes())
  if hashlib.sha256(raw).hexdigest()!=fixture['uncompressed_sha256']:raise RuntimeError('header fixture decompression differs')
  out=work/fixture['label'];out.mkdir(parents=True,exist_ok=True);snapshot=out/'input.mlir';snapshot.write_bytes(raw);header=out/'fased.const.h'
  command=[str(args.native_test),'--multi',str(snapshot),str(header)]
  process=subprocess.run(command,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=600)
  (out/'native.log').write_text(process.stdout)
  if process.returncode or '5 late-model atomic negatives' not in process.stdout:raise RuntimeError(process.stdout)
  if sha(header)!=fixture['expected_header_sha256']:raise RuntimeError('generated header differs from original full-snapshot result')
  schema=args.reference_dir/fixture['register_schema'] if fixture.get('register_schema') else None
  if schema and sha(schema)!=fixture['register_schema_sha256']:raise RuntimeError('source register schema changed')
  abi=check_header(header,snapshot,source,out/'abi',args.cxx,schema)
  if abi['models']!=fixture['models']:raise RuntimeError('constructor count differs')
  row={'label':fixture['label'],'models':abi['models'],'late_atomic_rejections':5,'repeat_rejection':True,'command':command,'sha256':{str(p):sha(p) for p in [archive,source,snapshot,header,out/'native.log',out/'abi/verification.json']}};results.append(row);print(process.stdout.strip(),flush=True)
 record={'passed':True,'cases':results,'models':sum(r['models'] for r in results),'late_atomic_rejections':5*len(results),'repeat_rejections':len(results),'fixture_scope':metadata['scope'],'tool_sha256':sha(args.native_test),'test_sha256':sha(Path(__file__)),'provenance_sha256':sha(provenance)}
 (work/'verification.json').write_text(json.dumps(record,indent=2)+'\n');return 0

if __name__=='__main__':raise SystemExit(main())

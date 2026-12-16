// See LICENSE for license details.
// Physical pin oracle captured from original Scala sources; see Inputs/VitisShim/provenance.json.
#include "goldengate/VitisShim.h"
#include "goldengate/AnnotationClasses.h"
#include "circt/Dialect/FIRRTL/FIRParser.h"
#include "mlir/Support/Timing.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/MemoryBuffer.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/FormatVariadic.h"
#include "llvm/ADT/APSInt.h"
#include <filesystem>
#include <map>
#include <set>
#include <random>
#include <optional>
#include <stdexcept>
using namespace mlir;using namespace circt::firrtl;
static void check(bool v,const std::string &s){if(!v)throw std::runtime_error(s);}
static std::string dump(Operation *op){std::string s;llvm::raw_string_ostream out(s);op->print(out,OpPrintingFlags().useLocalScope().assumeVerified());return s;}
static void save(StringRef path,StringRef s){std::error_code ec;llvm::raw_fd_ostream out(path,ec);check(!ec,ec.message());out<<s;}
static FModuleOp named(CircuitOp c,StringRef name){for(auto m:c.getOps<FModuleOp>())if(m.getName()==name)return m;return {};}
static FExtModuleOp ext(CircuitOp c,StringRef name){for(auto m:c.getOps<FExtModuleOp>())if(m.getName()==name)return m;return {};}
struct Wiring {
 FModuleOp top;SmallVector<FModuleOp> scopes;llvm::DenseMap<Value,Value> alias;std::map<std::string,Value> drivers,inputs,outputs;std::map<std::string,unsigned> widths;
 std::map<std::string,std::optional<uint64_t>> memo;std::set<std::string> active;std::map<std::string,uint64_t> values;
 std::string key(Value v){
  if(auto f=v.getDefiningOp<SubfieldOp>())return key(f.getInput())+"."+f.getFieldName().str();
  if(auto i=v.getDefiningOp<SubindexOp>())return key(i.getInput())+"["+std::to_string(i.getIndex())+"]";
  if(alias.count(v))return key(alias.lookup(v));
  return std::to_string(reinterpret_cast<uintptr_t>(v.getAsOpaquePointer()));
 }
 Wiring(CircuitOp c):top(named(c,c.getName())){
  OpBuilder b(c.getContext());auto loc=c.getLoc();
  auto field=[&](Value v,StringRef n)->Value{return b.create<SubfieldOp>(loc,v,n);};
  std::function<void(Value,std::string,bool)> leaf=[&](Value v,std::string name,bool input){
   if(auto t=dyn_cast<BundleType>(v.getType())){for(auto f:t.getElements())leaf(field(v,f.name.getValue()),name+"."+f.name.str(),input!=f.isFlip);return;}
   if(auto t=dyn_cast<FVectorType>(v.getType())){for(unsigned i=0;i<t.getNumElements();++i)leaf(b.create<SubindexOp>(loc,v,i),name+"["+std::to_string(i)+"]",input);return;}
   check((input?inputs:outputs).emplace(name,v).second,"duplicate observed pin");if(auto u=dyn_cast<UIntType>(v.getType()))widths[name]=*u.getWidth();else widths[name]=1;
  };
  std::function<void(FModuleOp)> visit=[&](FModuleOp m){
   scopes.push_back(m);SmallVector<InstanceOp> instances(m.getOps<InstanceOp>());
   for(auto i:instances){if(auto child=named(c,i.getModuleName())){for(unsigned p=0;p<child.getNumPorts();++p)alias[child.getArgument(p)]=i.getResult(p);visit(child);}
    else {b.setInsertionPointAfter(i);for(auto [p,port]:llvm::enumerate(i.getPortList()))leaf(i.getResult(p),i.getName().str()+"."+port.name.str(),i.getPortDirection(p)==Direction::Out);}}
  };
  visit(top);b.setInsertionPointToEnd(top.getBodyBlock());for(auto [i,p]:llvm::enumerate(top.getPorts()))leaf(top.getArgument(i),"io."+p.name.str(),p.direction==Direction::In);
  std::function<void(Value,Value)> connect=[&](Value d,Value s){
   if(auto t=dyn_cast<BundleType>(d.getType())){for(auto f:t.getElements()){auto a=field(d,f.name.getValue()),z=field(s,f.name.getValue());connect(f.isFlip?z:a,f.isFlip?a:z);}return;}
   if(auto t=dyn_cast<FVectorType>(d.getType())){for(unsigned i=0;i<t.getNumElements();++i)connect(b.create<SubindexOp>(loc,d,i),b.create<SubindexOp>(loc,s,i));return;}
   drivers[key(d)]=s;
  };
  for(auto m:scopes)for(auto &op:llvm::make_early_inc_range(m.getBodyBlock()->getOperations())){b.setInsertionPoint(&op);if(auto x=dyn_cast<ConnectOp>(op))connect(x.getDest(),x.getSrc());else if(auto x=dyn_cast<StrictConnectOp>(op))connect(x.getDest(),x.getSrc());}
 }
 std::optional<uint64_t> eval(Value v){
  auto k=key(v);if(memo.count(k))return memo[k];check(active.insert(k).second,"combinational loop");
  std::optional<uint64_t> result;auto *op=v.getDefiningOp();
  if(values.count(k))result=values[k];
  else if(drivers.count(k))result=eval(drivers.at(k));
  else if(auto x=dyn_cast_or_null<ConstantOp>(op))result=x.getValue().zextOrTrunc(64).getZExtValue();
  else if(isa_and_nonnull<InvalidValueOp>(op)){}
  else if(isa_and_nonnull<SubfieldOp,SubindexOp>(op)){Value root=op->getOperand(0);while(auto *parent=root.getDefiningOp()){if(!isa<SubfieldOp,SubindexOp>(parent))break;root=parent->getOperand(0);}check(bool(root.getDefiningOp<InvalidValueOp>()),"unknown aggregate projection");}
  else if(isa_and_nonnull<AsUIntPrimOp,AsClockPrimOp,AsAsyncResetPrimOp,PadPrimOp,NodeOp,ConstCastOp,TailPrimOp>(op))result=eval(op->getOperand(0));
  else if(auto x=dyn_cast_or_null<BitsPrimOp>(op)){auto a=eval(x.getInput());if(a)result=*a>>x.getLo();}
  else if(isa_and_nonnull<NotPrimOp>(op)){auto a=eval(op->getOperand(0));if(a)result=~*a;}
  else if(isa_and_nonnull<AndPrimOp,OrPrimOp,AddPrimOp,EQPrimOp>(op)){
   auto a=eval(op->getOperand(0)),b=eval(op->getOperand(1));if(a&&b){if(isa<AndPrimOp>(op))result=*a&*b;else if(isa<OrPrimOp>(op))result=*a|*b;else if(isa<AddPrimOp>(op))result=*a+*b;else result=(*a==*b);}
  }else throw std::runtime_error("unsupported oracle operation: "+(op?op->getName().getStringRef().str():k));
  if(result){unsigned width=1;if(auto t=dyn_cast<UIntType>(v.getType()))width=*t.getWidth();if(width<64)*result&=(uint64_t(1)<<width)-1;}
  active.erase(k);memo[k]=result;return result;
 }
 void drive(const std::map<std::string,uint64_t> &in){memo.clear();active.clear();values.clear();for(auto [name,value]:in){auto it=inputs.find(name);check(it!=inputs.end(),"unknown input "+name);values[key(it->second)]=value;}}
};
static CircuitOp fixture(ModuleOp root,FExtModuleOp boundary,bool memory){
 OpBuilder b(root.getContext());b.setInsertionPointToEnd(root.getBody());auto c=b.create<CircuitOp>(root.getLoc(),b.getStringAttr("FPGATop"));b.setInsertionPointToEnd(c.getBodyBlock());
 auto top=b.create<FModuleOp>(root.getLoc(),b.getStringAttr("FPGATop"),ConventionAttr::get(root.getContext(),Convention::Internal),boundary.getPorts());
 b.setInsertionPointToStart(top.getBodyBlock());
 std::function<void(Value,bool)> init=[&](Value v,bool output){if(auto t=dyn_cast<BundleType>(v.getType())){for(auto f:t.getElements())init(b.create<SubfieldOp>(root.getLoc(),v,f.name.getValue()),output!=f.isFlip);}else if(output)b.create<ConnectOp>(root.getLoc(),v,b.create<InvalidValueOp>(root.getLoc(),v.getType()));};
 for(auto [i,p]:llvm::enumerate(top.getPorts()))init(top.getArgument(i),p.direction==Direction::Out);
 c->setAttr("goldengate.hostMemoryEnabled",b.getBoolAttr(memory));
 c->setAttr("rawAnnotations",b.getArrayAttr({b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr(goldengate::AnnotationClasses::HostClockSource)),b.getNamedAttr("target",b.getStringAttr("~FPGATop|FPGATop>clock"))})}));
 return c;
}
int main(int argc,char **argv){try{
 check(argc==3||argc==4,"oracle-directory, [production-shell,] output-directory");std::string output=argv[argc-1];std::filesystem::create_directories(output);MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();OpBuilder b(&ctx);std::string error;uint64_t comparisons=0;unsigned negatives=0;
 for(unsigned memory=0;memory<2;++memory)for(unsigned stream=0;stream<2;++stream){
  auto label="memory"+std::to_string(memory)+"-stream"+std::to_string(stream);llvm::SourceMgr sm;auto buffer=llvm::MemoryBuffer::getFile(std::string(argv[1])+"/"+label+".fir");check(bool(buffer),"missing source fixture");sm.AddNewSourceBuffer(std::move(*buffer),llvm::SMLoc());mlir::DefaultTimingManager timer;auto timing=timer.getRootScope();FIRParserOptions options{};options.numAnnotationFiles=0;options.scalarizeExtModules=true;auto root=importFIRFile(sm,&ctx,timing,options);check(bool(root),"invalid oracle");auto oracle=*root->getOps<CircuitOp>().begin();
  OwningOpRef<ModuleOp> native=ModuleOp::create(root->getLoc());auto c=fixture(*native,ext(oracle,"FPGATop"),memory);auto original=dump(named(c,"FPGATop"));
  check(succeeded(goldengate::assembleVitisShim(c,error)),error);check(succeeded(verify(*native)),"invalid native shim");check(dump(named(c,"FPGATop"))==original,"changed old boundary");
  auto before=dump(c);error.clear();check(failed(goldengate::assembleVitisShim(c,error))&&!error.empty()&&dump(c)==before,"non-atomic repeated assembly");++negatives;
  for(auto module:c.getOps<FExtModuleOp>()) {
   auto reference=ext(oracle,module.getName());check(bool(reference),"missing source IP");check(module.getDefnameAttr()==reference.getDefnameAttr(),"IP defname differs");check(module.getConventionAttr()==reference.getConventionAttr(),"vendor IP must use the source scalarized pin convention");
   auto a=module.getPorts(),z=reference.getPorts();check(a.size()==z.size(),"IP pin count differs");for(unsigned i=0;i<a.size();++i)check(a[i].name==z[i].name&&a[i].direction==z[i].direction&&a[i].type==z[i].type,"IP pin schema differs");
   check(module.getParametersAttr()==reference.getParametersAttr(),"IP parameters differ");
  }
  auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");for(auto a:raw){auto d=cast<DictionaryAttr>(a);if(d.getAs<StringAttr>("class")==goldengate::AnnotationClasses::OutputFile){auto suffix=d.getAs<StringAttr>("fileSuffix").getValue();auto body=d.getAs<StringAttr>("body").getValue();auto reference=llvm::MemoryBuffer::getFile(std::string(argv[1])+"/"+label+suffix.str());check(bool(reference)&&(*reference)->getBuffer()==body,"source IP/platform collateral differs: "+suffix.str());save(output+"/"+label+suffix.str(),body);}}
  auto old=named(c,"FPGATop");auto ps=old.getPorts();b.setInsertionPoint(old);b.create<FExtModuleOp>(old.getLoc(),b.getStringAttr("FPGATop"),old.getConventionAttr(),ps,"FPGATop");old.erase();
  save(output+"/"+label+".mlir",dump(*native));Wiring expected(oracle),actual(c);check(expected.inputs.size()==actual.inputs.size()&&expected.outputs.size()==actual.outputs.size(),"endpoint set differs");
  for(auto [name,v]:expected.inputs)check(actual.inputs.count(name)&&expected.widths[name]==actual.widths[name],"input schema mismatch "+name);
  for(auto [name,v]:expected.outputs)check(actual.outputs.count(name)&&expected.widths[name]==actual.widths[name],"output schema mismatch "+name);
  std::mt19937_64 random(0x57524150504552ULL);
  for(unsigned trial=0;trial<2048;++trial){std::map<std::string,uint64_t> values;for(auto [name,v]:expected.inputs){uint64_t x=trial==0?0:trial==1?~uint64_t(0):trial<66?(uint64_t(1)<<(trial-2)):random();unsigned width=expected.widths[name];if(width<64)x&=(uint64_t(1)<<width)-1;values[name]=x;}expected.drive(values);actual.drive(values);
   for(auto [name,v]:expected.outputs){auto a=expected.eval(v),z=actual.eval(actual.outputs.at(name));check(a==z,"wiring differs: "+label+" "+name+" trial "+std::to_string(trial)+" expected="+(a?std::to_string(*a):"invalid")+" actual="+(z?std::to_string(*z):"invalid"));++comparisons;}
   SmallVector<AssertOp> a,z;for(auto scope:expected.scopes)scope.walk([&](AssertOp op){a.push_back(op);});for(auto scope:actual.scopes)scope.walk([&](AssertOp op){z.push_back(op);});check(a.size()==1&&z.size()==1,"assertion count differs");
   auto fails=[&](Wiring &w,AssertOp op){auto predicate=w.eval(op->getOperand(1)),enable=w.eval(op->getOperand(2));check(predicate.has_value()&&enable.has_value(),"unknown assertion");bool enabled=*enable;for(Operation *current=op;current->getParentOp()!=w.top;current=current->getParentOp())if(auto when=dyn_cast<WhenOp>(current->getParentOp())){auto guard=w.eval(when->getOperand(0));check(guard.has_value(),"unknown assertion guard");enabled&=bool(*guard)==(current->getParentRegion()->getRegionNumber()==0);}return enabled&&!*predicate;};
   check(expected.eval(a[0]->getOperand(0))==actual.eval(z[0]->getOperand(0))&&fails(expected,a[0])==fails(actual,z[0]),"assertion behavior differs");
  }
  for(unsigned mode=0;mode<34;++mode) {
   OwningOpRef<ModuleOp> bad=ModuleOp::create(root->getLoc());auto target=fixture(*bad,ext(oracle,"FPGATop"),memory);auto top=named(target,"FPGATop");auto rows=target->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> annotations(rows.begin(),rows.end());b.setInsertionPointToEnd(target.getBodyBlock());
   if(mode==0)target.setName("Wrong");
   if(mode==1){b.setInsertionPoint(top);b.create<FExtModuleOp>(top.getLoc(),b.getStringAttr("FPGATop"),top.getConventionAttr(),top.getPorts(),"FPGATop");top.erase();}
   if(mode==2){auto owner=b.create<FModuleOp>(target.getLoc(),b.getStringAttr("Another"),top.getConventionAttr(),ArrayRef<PortInfo>{});b.setInsertionPointToStart(owner.getBodyBlock());b.create<InstanceOp>(target.getLoc(),top,"duplicateTop");}
   if(mode==3)top.insertPorts({{top.getNumPorts(),PortInfo(b.getStringAttr("cpu_managed_axi4"),UIntType::get(&ctx,1),Direction::In)}});
   if(mode==4)target->setAttr("goldengate.hostMemoryChannels",b.getI32IntegerAttr(2));
   if(mode==5)target->setAttr("goldengate.hostMemoryEnabled",b.getBoolAttr(!memory));
   if(mode==6)target->removeAttr("rawAnnotations");
   if(mode==7)annotations.clear();
   if(mode==8)annotations.push_back(annotations.front());
   if(mode==9)annotations={b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr(goldengate::AnnotationClasses::HostClockSource)),b.getNamedAttr("target",b.getStringAttr("~wrong|wrong>clock"))})};
   if(mode==10)annotations.push_back(b.getDictionaryAttr({}));
   if(mode==11)annotations.push_back(b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr(goldengate::AnnotationClasses::XDCPaths))}));
   if(mode>=12&&mode<17) {
    const char *suffix[]={".defines.vh",".env.tcl",".firesim_clocking.ipgen.tcl",".ctrl_cdc.ipgen.tcl",".host_mem_cdc.ipgen.tcl"};
    annotations.push_back(b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr(goldengate::AnnotationClasses::OutputFile)),b.getNamedAttr("fileSuffix",b.getStringAttr(suffix[mode-12])),b.getNamedAttr("body",b.getStringAttr(""))}));
   }
   if(mode>=17&&mode<32) {
    const char *names[]={"VitisShim","firesim_clocking","xpm_cdc_sync_rst","ctrl_cdc","host_mem_cdc"};auto name=names[(mode-17)%5];
    if(mode<22)b.create<FModuleOp>(target.getLoc(),b.getStringAttr(name),top.getConventionAttr(),ArrayRef<PortInfo>{});
    else b.create<FExtModuleOp>(target.getLoc(),b.getStringAttr(mode<27?name:"CollidingDefname"),top.getConventionAttr(),ArrayRef<PortInfo>{},name);
   }
   if(mode==32){auto names=top.getPortNamesAttr();SmallVector<Attribute> xs(names.begin(),names.end());xs[0]=b.getStringAttr("unknownClock");top.setPortNamesAttr(b.getArrayAttr(xs));}
   if(mode==33)target->setAttr("goldengate.hostMemoryEnabled",b.getStringAttr("true"));
   if(mode!=6)target->setAttr("rawAnnotations",b.getArrayAttr(annotations));
   auto prior=dump(target);error.clear();check(failed(goldengate::assembleVitisShim(target,error))&&!error.empty()&&dump(target)==prior,"non-atomic negative "+std::to_string(mode));++negatives;
  }
  llvm::outs()<<"PASS source shim pins "<<label<<"\n";llvm::outs().flush();
 }
 // Exercise the real 1525-module native shell without substituting probe bodies.
 unsigned preserved=0;if(argc==4){auto production=parseSourceFile<ModuleOp>(argv[2],&ctx);check(bool(production),"invalid production");auto c=*production->getOps<CircuitOp>().begin();std::map<std::string,std::string> old;
 for(auto m:c.getOps<FModuleOp>())old[m.getName().str()]=dump(m);
 check(succeeded(goldengate::assembleVitisShim(c,error)),error);check(succeeded(verify(*production)),"invalid production shim");
 for(auto m:c.getOps<FModuleOp>())if(old.count(m.getName().str()))check(old.at(m.getName().str())==dump(m),"changed production body");
 save(output+"/production.mlir",dump(*production));preserved=old.size();}
 save(output+"/run.json",llvm::formatv("{0:2}",llvm::json::Value(llvm::json::Object{{"passed",true},{"sourceCases",4},{"pinComparisons",int64_t(comparisons)},{"atomicNegatives",negatives},{"productionModulesPreserved",int64_t(preserved)},{"wholePlatformComplete",false}})).str());return 0;
}catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}}

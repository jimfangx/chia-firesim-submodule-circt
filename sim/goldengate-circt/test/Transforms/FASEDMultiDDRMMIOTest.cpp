// See LICENSE for license details.
#define GOLDENGATE_MULTI_DDR_FIXTURE_ONLY
#include "FASEDMultiDDRTest.cpp"
#include "goldengate/FASEDControlBanks.h"
#include "goldengate/FASEDFRFCFSBridgeMMIO.h"
#include "goldengate/FASEDFRFCFSMMIO.h"
#include "goldengate/ClockBridgeControl.h"
namespace {
std::vector<std::pair<Operation *,IRState>> saveModules(CircuitOp c) {
  std::vector<std::pair<Operation *,IRState>> saved;
  for(auto &op:*c.getBodyBlock())saved.emplace_back(&op,IRState(&op));
  return saved;
}
void unchanged(const std::vector<std::pair<Operation *,IRState>> &saved) {
  for(auto &[op,state]:saved)require(state==IRState(op),"DDR MMIO changed an original operation/body/handle");
}
void banks(CircuitOp c) {
  SmallVector<goldengate::FASEDControlBanks> result;std::string error;
  auto saved=saveModules(c);pass(goldengate::materializeFASEDControlBanks(c,result,error),error);unchanged(saved);
}
void attachMMIO(CircuitOp c,bool control=true) {
  std::string error;auto saved=saveModules(c);
  pass(goldengate::attachFASEDFRFCFSMMIO(c,named(c,"GGFASEDFRFCFSMMIO"),error),error);unchanged(saved);
  if(control){saved=saveModules(c);pass(goldengate::mapFASEDBridgeControl(c,32,12,error),error);unchanged(saved);}
}
std::string bankCanonical(FModuleOp m,unsigned index) {
  auto copy=cast<FModuleOp>(m->clone());
  copy->removeAttr("goldengate.fasedModelIndex");copy->removeAttr("goldengate.bridgeConstructor");
  // FIRRTL parsing adds an explicit empty parameter list to ordinary modules.
  if(auto parameters=copy->getAttrOfType<ArrayAttr>("parameters");parameters&&parameters.empty())copy->removeAttr("parameters");
  // Parsed original snapshots carry file/port locations; synthetic isolated
  // fixtures use unknown locations. Ignore only source locations in this
  // cloned body comparison. IRState still checks preservation on live objects.
  auto unknown=UnknownLoc::get(m.getContext());OpBuilder b(m.getContext());
  std::function<Attribute(Attribute)> locations=[&](Attribute a)->Attribute {
    if(isa<LocationAttr>(a))return unknown;
    if(auto xs=dyn_cast<ArrayAttr>(a)){SmallVector<Attribute> out;for(auto x:xs)out.push_back(locations(x));return b.getArrayAttr(out);}
    if(auto xs=dyn_cast<DictionaryAttr>(a)){NamedAttrList out;for(auto x:xs)out.set(x.getName(),locations(x.getValue()));return out.getDictionary(m.getContext());}
    return a;
  };
  copy->walk([&](Operation *op){op->setLoc(unknown);NamedAttrList attrs;for(auto a:op->getAttrs())attrs.set(a.getName(),locations(a.getValue()));op->setAttrs(attrs.getDictionary(m.getContext()));for(auto &region:op->getRegions())for(auto &block:region)for(auto arg:block.getArguments())arg.setLoc(unknown);});
  auto text=canonical(copy,index);copy.erase();return text;
}
OwningOpRef<ModuleOp> isolated(CircuitOp original,unsigned index) {
  auto *ctx=original.getContext();OpBuilder b(ctx);
  auto key=named(original,idx("GGFASEDTokenEngine",index))->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor");
  auto g=goldengate::getFASEDGeometryFromConstructor(key);
  auto root=goldengate::test::makeFASEDFRFCFSWriteEgressFixture(*ctx,g.maxFlight,
      original.getName().starts_with("GGSelectedPrint"),0,g.addrBits,g.idBits,g.dataBits);
  auto c=*root->getOps<CircuitOp>().begin();
  goldengate::test::initializeFASEDFRFCFSWriteEgressFixture(named(c,c.getName()));
  named(c,"GGFASEDTokenEngine")->setAttr("goldengate.bridgeConstructor",key);
  c->setAttr("rawAnnotations",b.getArrayAttr({b.getDictionaryAttr({
      b.getNamedAttr("class",b.getStringAttr("firesim.lib.bridgeutils.BridgeIOAnnotation")),
      b.getNamedAttr("widgetClass",b.getStringAttr("midas.models.FASEDMemoryTimingModel")),
      b.getNamedAttr("widgetConstructorKey",key)})}));
  for(StringRef attr:{"goldengate.fasedBaseCapacity","goldengate.fasedDRAMProfile",
      "goldengate.fasedDRAMSizeBits","goldengate.fasedMemoryModel"})
    if(auto value=original->getAttr(attr))c->setAttr(attr,value);
  banks(c);attachPreserving(c);attachMMIO(c);require(succeeded(verify(*root)),"invalid isolated DDR MMIO replay");
  return root;
}
unsigned checkMMIO(CircuitOp c,unsigned count,unsigned &routes) {
  bool selected=c.getName().starts_with("GGSelectedPrint");unsigned helpers=0;
  for(unsigned index=0;index<count;++index) {
    auto one=isolated(c,index);auto single=*one->getOps<CircuitOp>().begin();
    for(StringRef name:{"GGFASEDFRFCFSMMIO","GGFASEDMCRFile"}) {
      auto actual=bankCanonical(named(c,idx(name,index)),index),expected=bankCanonical(named(single,name),0);
      if(actual!=expected) {
        auto at=std::mismatch(actual.begin(),actual.end(),expected.begin(),expected.end()).first-actual.begin();
        llvm::errs()<<"model "<<index<<" helper "<<name<<" first difference "<<at<<"\nactual: "<<StringRef(actual).substr(at,600)<<"\nexpected: "<<StringRef(expected).substr(at,600)<<'\n';
      }
      require(actual==expected,"DDR MMIO helper replay differs: "+name.str());++helpers;
    }
    for(auto [stem,instance]:{std::pair<const char *,const char *>{"FASEDMMIOWrapper","registers"},{"FASEDBridgeControlWrapper","crFile"}}) {
      goldengate::FASEDModelStage stage(index,count,selected,false,"",stem);
      auto actual=named(c,stage.wrapper),expected=named(single,std::string("GG")+(selected?"SelectedPrint":"")+stem);
      auto connections=helperRoutes(actual,index,instance);
      auto referenceConnections=helperRoutes(expected,0,instance);
      if(connections!=referenceConnections) {
        for(auto &s:connections)if(!referenceConnections.count(s))llvm::errs()<<"actual route: "<<s<<'\n';
        for(auto &s:referenceConnections)if(!connections.count(s))llvm::errs()<<"expected route: "<<s<<'\n';
      }
      require(connections==referenceConnections,"DDR MMIO/MCR wrapper routes differ");routes+=connections.size();
      auto raw=actual->getAttr("goldengate.mmioRegisters"),reference=expected->getAttr("goldengate.mmioRegisters");
      require(raw==reference,"DDR wrapper registry differs");
    }
    auto mmio=goldengate::FASEDModelStage(index,count,selected,false,"","FASEDMMIOWrapper").wrapper;
    auto owner=named(c,mmio);unsigned bankUses=0,controlUses=0;
    c.walk([&](InstanceOp child){bankUses+=child.getModuleName()==idx("GGFASEDFRFCFSMMIO",index);controlUses+=child.getModuleName()==idx("GGFASEDMCRFile",index);});
    require(bankUses==1&&controlUses==1,"DDR programming state is disconnected/shared");
    for(auto p:owner.getPorts())
      require(p.getName()!=idx("fased_ingress_relaxed",index),"DDR programming boundary remains open");
  }
  return helpers;
}

// Retain the production timing dependency clusters, DDR banks and MCRFiles.
// Only the request/functional-egress and host-response observation cuts are
// exposed. checkMMIO separately verifies every corresponding wrapper route.
void exportDDRMMIO(CircuitOp c,unsigned count) {
  auto *ctx=c.getContext();OpBuilder b(ctx);auto loc=c.getLoc();
  std::vector<std::pair<FModuleOp,FModuleOp>> banks;
  std::set<std::string> programmed;
  for(unsigned i=0;i<count;++i) {
    auto bank=cast<FModuleOp>(named(c,idx("GGFASEDFRFCFSMMIO",i))->clone());
    auto control=cast<FModuleOp>(named(c,idx("GGFASEDMCRFile",i))->clone());
    require(control.getOps<InstanceOp>().empty(),"DDR export MCRFile has unexpected dependencies");
    banks.emplace_back(bank,control);
    for(auto p:bank.getPorts())if(p.direction==Direction::Out&&p.getName()!="mcr"&&p.getName()!="transactionQueueDepth"&&p.getName()!="relaxFunctionalModel")
      programmed.insert(p.getName().str()+"_"+std::to_string(i));
  }
  exportTiming(c,count);auto inner=named(c,c.getName());
  b.setInsertionPointToEnd(c.getBodyBlock());for(auto [bank,control]:banks){b.insert(bank.getOperation());b.insert(control.getOperation());}
  SmallVector<PortInfo> ports;SmallVector<unsigned> copied;
  for(auto [i,p]:llvm::enumerate(inner.getPorts()))if(!programmed.count(p.getName().str())){copied.push_back(i);ports.push_back(p);}
  require(copied.size()+programmed.size()==inner.getNumPorts(),"DDR export programming input missing");
  auto bit=UIntType::get(ctx,1,false);ports.push_back({b.getStringAttr("reset"),bit,Direction::In});
  for(unsigned i=0;i<count;++i) {
    auto add=[&](StringRef name,Type type,Direction direction){ports.push_back({b.getStringAttr(name.str()+"_"+std::to_string(i)),type,direction});};
    auto ctrl=banks[i].second;require(ctrl.getPortName(2)=="nasti","DDR MCRFile ctrl position differs");
    add("ctrl",ctrl.getPortType(2),Direction::In);
    for(StringRef name:{"hostRValid","hostRReady","hostBValid","hostBReady"})add(name,bit,Direction::In);
    for(StringRef name:{"hostRResp","hostBResp"})add(name,UIntType::get(ctx,2,false),Direction::In);
    add("relaxed",bit,Direction::Out);
  }
  b.setInsertionPointToEnd(c.getBodyBlock());
  auto top=b.create<FModuleOp>(loc,b.getStringAttr("MultiFASEDDDRMMIONative"),ConventionAttr::get(ctx,Convention::Internal),ports);
  b.setInsertionPointToStart(top.getBodyBlock());auto sim=b.create<InstanceOp>(loc,inner,"sim");
  auto port=[&](FModuleOp m,StringRef name)->unsigned{for(auto [i,p]:llvm::enumerate(m.getPorts()))if(p.getName()==name)return i;throw std::runtime_error("DDR export missing port "+name.str());};
  auto outer=[&](StringRef name)->Value{return top.getArgument(port(top,name));};
  auto core=[&](StringRef name)->Value{return sim.getResult(port(inner,name));};
  auto connect=[&](Value dest,Value src){require(dest.getType()==src.getType(),"DDR export connection types differ");b.create<ConnectOp>(loc,dest,src);};
  for(auto [j,i]:llvm::enumerate(copied)){auto arg=top.getArgument(j);bool in=inner.getPortDirection(i)==Direction::In;connect(in?sim.getResult(i):arg,in?arg:sim.getResult(i));}
  for(unsigned i=0;i<count;++i) {
    auto [bank,control]=banks[i];auto regs=b.create<InstanceOp>(loc,bank,"registers_"+std::to_string(i));auto cr=b.create<InstanceOp>(loc,control,"crFile_"+std::to_string(i));
    auto n=[&](StringRef name){return name.str()+"_"+std::to_string(i);};
    for(auto [j,p]:llvm::enumerate(control.getPorts())) {
      auto name=p.getName();
      if(name=="clock"||name=="reset")connect(cr.getResult(j),outer(name));
      else if(name=="nasti")connect(cr.getResult(j),outer(n("ctrl")));
      else require(name=="mcr","DDR MCRFile unexpected port");
    }
    for(auto [j,p]:llvm::enumerate(bank.getPorts())) {
      auto name=p.getName();Value pin=regs.getResult(j);
      if(name=="clock"||name=="reset")connect(pin,outer(name));
      else if(name=="mcr")connect(cr.getResult(port(control,"mcr")),pin);
      else if(name=="transactionQueueDepth")continue; // Original scheduler uses its elaboration-time depth.
      else if(name=="relaxFunctionalModel")connect(outer(n("relaxed")),pin);
      else if(name=="rValid"||name=="rReady"||name=="bValid"||name=="bReady"||name=="rResp"||name=="bResp") {
        auto host=std::string("host")+char(toupper(name.front()))+name.drop_front().str();connect(pin,outer(n(host)));
      } else {
        Value model=core(n(name=="llc_peakMSHRsUsed"?StringRef("llc_peakMSHRs"):name));bool in=p.direction==Direction::In;connect(in?pin:model,in?model:pin);
      }
    }
  }
  c.setName(top.getName());c->setAttr("rawAnnotations",b.getArrayAttr({}));
}
}
int main(int argc,char **argv) {
 try {
  MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();
  if(argc==6&&StringRef(argv[1])=="--export") {
    unsigned count=std::stoul(argv[3]),size=std::stoul(argv[5]);StringRef kind(argv[4]);
    require(count>0&&count<=8&&(size==33||size==34||size==36),"invalid DDR MMIO export geometry");
    require(kind=="fcfs"||kind=="fcfs-llc"||kind=="frfcfs"||kind=="frfcfs-llc","invalid DDR MMIO export profile");
    auto root=fixture(ctx,count,false,kind,size);auto c=*root->getOps<CircuitOp>().begin();banks(c);attachPreserving(c);attachMMIO(c);
    unsigned routes=0;checkMMIO(c,count,routes);exportDDRMMIO(c,count);require(succeeded(verify(*root)),"invalid DDR MMIO export");
    std::error_code ec;llvm::raw_fd_ostream out(argv[2],ec);require(!ec,"DDR MMIO export output");root->print(out);out<<'\n';return 0;
  }
  if(argc==5&&StringRef(argv[1])=="--attach") {
    auto root=parseSourceFile<ModuleOp>(argv[2],&ctx);require(bool(root)&&succeeded(verify(*root)),"invalid original DDR timing snapshot");
    auto c=*root->getOps<CircuitOp>().begin();unsigned count;std::string error;
    pass(goldengate::getFASEDModelCount(c,count,error),error);attachMMIO(c);require(succeeded(verify(*root)),"invalid original MMIO attachment");
    unsigned routes=0,helpers=checkMMIO(c,count,routes);std::error_code ec;
    llvm::raw_fd_ostream out(argv[3],ec);require(!ec,"MMIO snapshot output");root->print(out);out<<'\n';out.close();
    llvm::raw_fd_ostream report(argv[4],ec);require(!ec,"MMIO report output");
    report<<llvm::formatv("{0:2}",llvm::json::Value(llvm::json::Object{{"passed",true},{"models",count},{"helper_body_replays",helpers},{"wrapper_leaf_routes",routes},{"original_operations_preserved",true}}))<<'\n';return 0;
  }
  require(argc==1,"expected no args, --attach input.mlir output.mlir report.json, or --export output.mlir count profile size");
  unsigned cases=0,models=0,helpers=0,routes=0,repeats=0,negatives=0;
  for(StringRef kind:{"fcfs","fcfs-llc","frfcfs","frfcfs-llc","latency-pipe-llc"})
    for(unsigned count:{1u,2u,4u,8u})for(bool selected:{false,true}) {
      auto root=fixture(ctx,count,selected,kind,count==2?33:count==4?36:34);auto c=*root->getOps<CircuitOp>().begin();
      banks(c);attachPreserving(c);attachMMIO(c);require(succeeded(verify(*root)),"invalid multiple DDR MMIO circuit");
      helpers+=checkMMIO(c,count,routes);models+=count;++cases;
      for(bool control:{false,true}) {
        auto saved=IRState(root.get());std::string error;
        auto r=control?goldengate::mapFASEDBridgeControl(c,32,12,error):goldengate::attachFASEDFRFCFSMMIO(c,named(c,"GGFASEDFRFCFSMMIO"),error);
        require(failed(r)&&!error.empty()&&saved==IRState(root.get()),"repeated MMIO/control changed IR");++repeats;
      }
    }
  for(unsigned bad=0;bad<11;++bad) {
    auto root=fixture(ctx,4,false,"frfcfs-llc",36);auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
    banks(c);attachPreserving(c);auto last=named(c,"GGFASEDFRFCFSMMIO_3"),top=named(c,c.getName());
    if(bad==0)last->setAttr("goldengate.fasedModelIndex",b.getI32IntegerAttr(0));
    if(bad==1)last->setAttr("goldengate.bridgeConstructor",named(c,"GGFASEDTokenEngine")->getAttr("goldengate.bridgeConstructor"));
    if(bad==2||bad==3||bad==9) {
      auto names=llvm::to_vector(top.getPortNames());
      auto wanted=bad==2?"fased_host_read_response_3":bad==3?"fased_frfcfs_totalReads_3":"hostReset";
      for(auto &name:names)if(cast<StringAttr>(name).getValue()==wanted)name=b.getStringAttr("missing_boundary");top.setPortNames(names);
    }
    if(bad==4) {b.setInsertionPointToEnd(c.getBodyBlock());b.create<FModuleOp>(c.getLoc(),b.getStringAttr("GGFASEDMMIOWrapper_2"),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});}
    if(bad==5) {
      auto raw=last->getAttrOfType<ArrayAttr>("goldengate.mmioRegisters");SmallVector<Attribute> rows(raw.begin(),raw.end());NamedAttrList first(cast<DictionaryAttr>(rows[0]));first.set("writeable",b.getBoolAttr(false));rows[0]=first.getDictionary(&ctx);last->setAttr("goldengate.mmioRegisters",b.getArrayAttr(rows));
    }
    if(bad==6)last->setAttr("goldengate.fasedModelIndex",b.getBoolAttr(true));
    if(bad==7)c->setAttr("goldengate.fasedBaseCapacity",b.getBoolAttr(true));
    if(bad==10) {
      attachMMIO(c,false);auto lastWrapper=named(c,"GGFASEDMMIOWrapper");lastWrapper->removeAttr("goldengate.mmioRegisters");
    }
    auto saved=IRState(root.get());std::string error;
    auto r=bad==10?goldengate::mapFASEDBridgeControl(c,32,12,error):goldengate::attachFASEDFRFCFSMMIO(c,named(c,bad==8?"GGFASEDFRFCFSMMIO_1":"GGFASEDFRFCFSMMIO"),error);
    require(failed(r)&&!error.empty()&&saved==IRState(root.get()),"late MMIO/control failure changed IR");++negatives;
  }
  llvm::outs()<<"Multi FASED DDR MMIO: "<<cases<<" configurations, "<<models<<" models, "<<helpers<<" helper replays, "<<routes<<" wrapper leaf routes, "<<repeats<<" repeats and "<<negatives<<" atomic negatives passed\n";return 0;
 } catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

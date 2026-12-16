// See LICENSE for license details.
#include "goldengate/FASEDHostMemory.h"
#include "goldengate/HostMemoryCrossbar.h"
#include "goldengate/FASEDAddressTranslation.h"
#include "goldengate/FASEDReadDeinterleaver.h"
#include "goldengate/FASEDHostMemoryBuffer.h"
#include "goldengate/FASEDHostStages.h"
#include "goldengate/HostMemoryGeometry.h"
#include "goldengate/SimulatorRTL.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "circt/Dialect/FIRRTL/CHIRRTLDialect.h"
#include "circt/Dialect/Comb/CombDialect.h"
#include "circt/Dialect/SV/SVDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/SymbolTable.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Support/Signals.h"
#include "llvm/ADT/APSInt.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/FormatVariadic.h"
#include <functional>
#include <map>
#include <set>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
using Stage=LogicalResult(*)(CircuitOp,std::string &);
static Stage stages[]{goldengate::bindFASEDHostMemory,goldengate::addFASEDAddressTranslation,
  goldengate::addFASEDReadDeinterleaver,goldengate::addFASEDHostMemoryBuffer};
static void require(bool v,const std::string &s){if(!v)throw std::runtime_error(s);}
static void pass(LogicalResult r,const std::string &s){require(succeeded(r),s);}
static std::string dump(Operation *op){std::string s;llvm::raw_string_ostream out(s);op->print(out);return s;}
static FModuleOp named(CircuitOp c,StringRef n){for(auto m:c.getOps<FModuleOp>())if(m.getName()==n)return m;throw std::runtime_error("missing module "+n.str());}
static unsigned port(FModuleOp m,StringRef n){for(unsigned i=0;i<m.getNumPorts();++i)if(m.getPortName(i)==n)return i;throw std::runtime_error("missing port "+n.str());}
static std::string idx(StringRef s,unsigned i){return goldengate::indexedFASEDName(s,i);}
static std::string owner(StringRef s,unsigned i,unsigned count){return "GGFASED"+s.str()+"Wrapper"+(i+1==count?"":"_"+std::to_string(i));}
static DictionaryAttr constructor(MLIRContext &ctx,unsigned i,bool narrow=false) {
  OpBuilder b(&ctx);unsigned j=i%4;const unsigned data[]{64,32,128,8},ids[]{4,7,1,3},addr[]{35,32,40,40};
  const uint64_t bases[]{0x80000000ULL,0,0x80002000ULL,0x400000000ULL},masks[]{4095,8191,4095,4095};
  const char *names[]{"shared","zeta","shared","alpha"};
  auto value=[&](StringRef n,uint64_t v){return b.getNamedAttr(n,b.getI64IntegerAttr(v));};
  auto addresses=b.getArrayAttr({b.getDictionaryAttr({value("base",bases[j]),value("mask",masks[j])})});
  auto widths=b.getDictionaryAttr({value("addrBits",addr[j]),value("dataBits",narrow?data[j]:64),value("idBits",ids[j])});
  auto edge=b.getDictionaryAttr({value("maxReadTransfer",j==3?1:8),value("maxWriteTransfer",8),value("idReuse",j%2+1),value("maxFlight",4+i*2),b.getNamedAttr("address",addresses)});
  return b.getDictionaryAttr({b.getNamedAttr("memoryRegionName",b.getStringAttr(names[j])),b.getNamedAttr("axi4Widths",widths),b.getNamedAttr("axi4Edge",edge)});
}
static OwningOpRef<ModuleOp> fixture(MLIRContext &ctx,ArrayRef<DictionaryAttr> keys,unsigned base,unsigned hostBits,bool withLoadMem=false) {
  OpBuilder b(&ctx);auto root=ModuleOp::create(b.getUnknownLoc());b.setInsertionPointToStart(root.getBody());
  auto c=b.create<CircuitOp>(root.getLoc(),b.getStringAttr("GGControlMasterWrapper"));
  c->setAttr("goldengate.fasedBaseCapacity",b.getI64IntegerAttr(base));c->setAttr("goldengate.hostMemoryAddressBits",b.getI32IntegerAttr(hostBits));
  auto u=[&](unsigned n){return UIntType::get(&ctx,n,false);};
  SmallVector<PortInfo> ports{{b.getStringAttr("hostClock"),ClockType::get(&ctx),Direction::In},
    {b.getStringAttr("hostReset"),u(1),Direction::In},{b.getStringAttr("keep"),u(4),Direction::In},
    {b.getStringAttr("diagnostic"),u(4),Direction::Out}};
  if(withLoadMem) {
    struct Leaf {const char *name;unsigned width;Direction direction;};
    const Leaf leaves[]{
      {"aw_ready",1,Direction::In},{"aw_valid",1,Direction::Out},{"aw_bits_addr",hostBits,Direction::Out},{"aw_bits_len",8,Direction::Out},
      {"w_ready",1,Direction::In},{"w_valid",1,Direction::Out},{"w_bits_data",64,Direction::Out},{"w_bits_last",1,Direction::Out},
      {"b_ready",1,Direction::Out},{"b_valid",1,Direction::In},{"ar_ready",1,Direction::In},{"ar_valid",1,Direction::Out},
      {"ar_bits_addr",hostBits,Direction::Out},{"r_ready",1,Direction::Out},{"r_valid",1,Direction::In},{"r_bits_data",64,Direction::In}};
    for(auto l:leaves)ports.push_back({b.getStringAttr("loadmem_mem_"+std::string(l.name)),u(l.width),l.direction});
  }
  SmallVector<Attribute> annotations;
  for(auto [i,key]:llvm::enumerate(keys)) {
    auto g=goldengate::getFASEDGeometryFromConstructor(key);
    auto token=[&](ArrayRef<std::pair<StringRef,unsigned>> fs){SmallVector<BundleType::BundleElement> es;for(auto [n,w]:fs)es.push_back({b.getStringAttr(n),false,u(w)});return BundleType::get(&ctx,{{b.getStringAttr("ready"),true,u(1)},{b.getStringAttr("valid"),false,u(1)},{b.getStringAttr("bits"),false,BundleType::get(&ctx,es)}});};
    auto address=token({{"user",1},{"id",g.idBits},{"region",4},{"qos",4},{"prot",3},{"cache",4},{"lock",1},{"burst",2},{"size",3},{"len",8},{"addr",g.addrBits}});
    auto requests=BundleType::get(&ctx,{{b.getStringAttr("aw"),false,address},{b.getStringAttr("w"),false,token({{"user",1},{"strb",g.dataBits/8},{"id",g.idBits},{"last",1},{"data",g.dataBits}})},{b.getStringAttr("ar"),false,address}});
    ports.push_back({b.getStringAttr(idx("fased_host_requests",i)),requests,Direction::Out});
    ports.push_back({b.getStringAttr(idx("fased_host_read_response",i)),token({{"user",1},{"id",g.idBits},{"last",1},{"data",g.dataBits},{"resp",2}}),Direction::In});
    ports.push_back({b.getStringAttr(idx("fased_host_write_response",i)),token({{"user",1},{"id",g.idBits},{"resp",2}}),Direction::In});
    b.setInsertionPointToEnd(c.getBodyBlock());auto engine=b.create<FModuleOp>(root.getLoc(),b.getStringAttr(idx("GGFASEDTokenEngine",i)),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});
    engine->setAttr("goldengate.bridgeConstructor",key);if(keys.size()>1)engine->setAttr("goldengate.fasedModelIndex",b.getI32IntegerAttr(i));
    annotations.push_back(b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("firesim.lib.bridgeutils.BridgeIOAnnotation")),b.getNamedAttr("widgetClass",b.getStringAttr("midas.models.FASEDMemoryTimingModel")),b.getNamedAttr("widgetConstructorKey",key)}));
  }
  annotations.push_back(b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("test.Target")),b.getNamedAttr("target",b.getStringAttr("~GGControlMasterWrapper|GGControlMasterWrapper>diagnostic"))}));
  c->setAttr("rawAnnotations",b.getArrayAttr(annotations));b.setInsertionPointToEnd(c.getBodyBlock());auto top=b.create<FModuleOp>(root.getLoc(),b.getStringAttr("GGControlMasterWrapper"),ConventionAttr::get(&ctx,Convention::Internal),ports);
  b.setInsertionPointToStart(top.getBodyBlock());b.create<StrictConnectOp>(root.getLoc(),top.getArgument(3),top.getArgument(2));
  return OwningOpRef<ModuleOp>(root);
}
static void construct(CircuitOp c,unsigned through=4){std::string error;for(unsigned i=0;i<through;++i)pass(stages[i](c,error),error);}
static std::string canonical(FModuleOp m,unsigned index) {
  auto copy=cast<FModuleOp>(m->clone());OpBuilder b(m.getContext());
  std::function<Attribute(Attribute)> rewrite=[&](Attribute a)->Attribute {
    auto name=[&](StringRef n){return index&&n.starts_with("GGFASED")&&n.ends_with("_"+std::to_string(index))?n.drop_back(1+std::to_string(index).size()):n;};
    if(auto s=dyn_cast<StringAttr>(a))return b.getStringAttr(name(s.getValue()));
    if(auto s=dyn_cast<FlatSymbolRefAttr>(a))return FlatSymbolRefAttr::get(m.getContext(),name(s.getValue()));
    if(auto xs=dyn_cast<ArrayAttr>(a)){SmallVector<Attribute> out;for(auto x:xs)out.push_back(rewrite(x));return b.getArrayAttr(out);}
    if(auto xs=dyn_cast<DictionaryAttr>(a)){NamedAttrList out;for(auto x:xs)out.set(x.getName(),rewrite(x.getValue()));return out.getDictionary(m.getContext());}return a;
  };
  copy->walk([&](Operation *op){NamedAttrList out;for(auto x:op->getAttrs())out.set(x.getName(),rewrite(x.getValue()));op->setAttrs(out.getDictionary(m.getContext()));});
  // The parser supplies default empty parameters and source locations. Keep
  // every hardware attribute, type, operand and nonempty parameter unchanged.
  auto unknown=UnknownLoc::get(m.getContext());
  copy->setAttr("portLocations",b.getArrayAttr(SmallVector<Attribute>(m.getNumPorts(),unknown)));
  if(!copy->hasAttr("parameters"))copy->setAttr("parameters",b.getArrayAttr({}));
  copy->walk([&](Operation *op){op->setLoc(unknown);for(auto &region:op->getRegions())for(auto &block:region)for(auto arg:block.getArguments())arg.setLoc(unknown);});
  auto text=dump(copy);copy.erase();return text;
}
static std::vector<std::string> helpers(const goldengate::FASEDGeometry &g,unsigned i,bool translation=false) {
  unsigned beats=(uint64_t(g.readBeats)*g.dataBits+63)/64;std::vector<std::string> result{"GGFASEDReadDeinterleaver","GGFASEDDeinterleaveQueue"+std::to_string(beats<=1?2:beats),"GGFASEDHostMemoryBuffer","GGFASEDMemoryAddressQueue2","GGFASEDMemoryWriteQueue2","GGFASEDMemoryAckQueue2","GGFASEDMemoryReadQueue2"};
  if(g.dataBits!=64)result.push_back("GGFASEDHostWidthAdapter");if(translation)result.push_back("GGFASEDAddressTranslation");for(auto &n:result)n=idx(n,i);return result;
}
static uint64_t eval(Value value,FModuleOp m,const std::map<std::string,uint64_t> &in) {
  std::function<std::string(Value)> leaf=[&](Value v)->std::string{if(auto f=v.getDefiningOp<SubfieldOp>())return leaf(f.getInput())+"."+f.getFieldName().str();if(auto a=dyn_cast<BlockArgument>(v))return m.getPortName(a.getArgNumber()).str();return "computed";};
  auto name=leaf(value);if(name!="computed")return in.at(name);auto op=value.getDefiningOp();auto x=[&](unsigned i){return eval(op->getOperand(i),m,in);};uint64_t result;
  if(auto c=dyn_cast<ConstantOp>(op))result=c.getValue().getZExtValue();else if(isa<AddPrimOp>(op))result=x(0)+x(1);else if(auto b=dyn_cast<BitsPrimOp>(op))result=x(0)>>b.getLo();else if(isa<NotPrimOp>(op))result=~x(0);else if(isa<OrPrimOp>(op))result=x(0)|x(1);else if(isa<LEQPrimOp>(op))result=x(0)<=x(1);else if(isa<GEQPrimOp>(op))result=x(0)>=x(1);else throw std::runtime_error("unexpected translation expression");
  unsigned width=*cast<UIntType>(value.getType()).getWidth();return result&((uint64_t(1)<<width)-1);
}
static void checkTranslationValues(FModuleOp m,uint64_t lo,uint64_t hi,uint64_t base,unsigned hostBits) {
  auto inType=cast<BundleType>(m.getPortType(2));
  unsigned guestBits=*cast<UIntType>(cast<BundleType>(cast<BundleType>(inType.getElement("aw")->type).getElement("bits")->type).getElement("addr")->type).getWidth();
  for(uint64_t address:{lo-1,lo,lo+1,hi,hi+1})for(unsigned valid:{0u,1u}) {
    address&=(uint64_t(1)<<guestBits)-1;
    std::map<std::string,uint64_t> in{{"in.aw.bits.addr",address},{"in.ar.bits.addr",address},{"in.aw.valid",valid},{"in.ar.valid",valid},{"reset",0}};unsigned computed=0,assertions=0;
    for(auto x:m.getOps<StrictConnectOp>())if(auto f=x.getDest().getDefiningOp<SubfieldOp>();f&&f.getFieldName()=="addr") {require(eval(x.getSrc(),m,in)==((address+base-lo)&((uint64_t(1)<<hostBits)-1)),"translation address differs");++computed;}
    for(auto x:m.getOps<AssertOp>()){require(eval(x->getOperand(1),m,in)==(!valid||(assertions<2?address<=hi:address>=lo)),"translation assertion differs");++assertions;}
    require(computed==2&&assertions==4,"missing translation addresses or assertions");
  }
}
static void checkTranslation(CircuitOp c,unsigned i,unsigned count,unsigned hostBits) {
  auto m=named(c,idx("GGFASEDAddressTranslation",i));unsigned j=i%4;
  uint64_t lo=j==1?0:j==3?0x400000000ULL:0x80000000ULL;
  uint64_t hi=lo+(j==1?8191:j==3||count<=2?4095:12287);
  uint64_t base=j==1?(count==2?0:12288):j==3?20480:count==2?8192:0;
  if(count==1)base=0;
  auto r=m->getAttrOfType<DictionaryAttr>("goldengate.memoryRegion");require(r.getAs<IntegerAttr>("virtualBase").getInt()==int64_t(lo)&&r.getAs<IntegerAttr>("virtualBound").getInt()==int64_t(hi)&&r.getAs<IntegerAttr>("hostBase").getInt()==int64_t(base),"shared-region allocation differs");
  checkTranslationValues(m,lo,hi,base,hostBits);
}

static void checkAssembly(CircuitOp c,unsigned i,unsigned count,bool widthAdapter,StringRef inputBoundary="GGControlMasterWrapper") {
  auto m=named(c,owner("HostMemory",i,count));
  auto previous=i?owner("HostMemory",i-1,count):inputBoundary.str();
  InstanceOp sim;
  for(auto x:m.getOps<InstanceOp>())if(x.getName()=="sim"&&x.getModuleName()==previous)sim=x;
  require(bool(sim),"host assembly selects another model wrapper");
  std::function<std::string(Value)> leaf=[&](Value v)->std::string {
    if(auto f=v.getDefiningOp<SubfieldOp>())return leaf(f.getInput())+"."+f.getFieldName().str();
    if(auto a=dyn_cast<BlockArgument>(v))return m.getPortName(a.getArgNumber()).str();
    if(auto r=dyn_cast<OpResult>(v))if(auto inst=dyn_cast<InstanceOp>(r.getOwner()))return inst.getName().str()+"."+inst.getPortNameStr(r.getResultNumber()).str();
    if(v.getDefiningOp<InvalidValueOp>())return "invalid";
    throw std::runtime_error("unexpected host assembly driver");
  };
  std::map<std::string,std::string> actual,expected;
  for(auto x:m.getOps<StrictConnectOp>())require(actual.emplace(leaf(x.getDest()),leaf(x.getSrc())).second,"duplicate host assembly driver");
  for(auto ch:{"aw","w","ar","r","b"}) {
    bool request=StringRef(ch)=="aw"||StringRef(ch)=="w"||StringRef(ch)=="ar";
    auto in=request?"sim."+idx("fased_host_requests",i)+"."+ch:"sim."+idx(StringRef(ch)=="r"?"fased_host_read_response":"fased_host_write_response",i);
    auto out=(widthAdapter?std::string("width_adapter.in"):idx("fased_host_mem",i))+"."+ch;
    expected[request?out+".valid":in+".valid"]=request?in+".valid":out+".valid";
    expected[request?in+".ready":out+".ready"]=request?out+".ready":in+".ready";
    std::vector<std::string> fields=StringRef(ch)=="w"?std::vector<std::string>{"strb","last","data"}:StringRef(ch)=="r"?std::vector<std::string>{"id","last","data","resp"}:StringRef(ch)=="b"?std::vector<std::string>{"id","resp"}:std::vector<std::string>{"id","qos","prot","cache","lock","burst","size","len","addr"};
    for(auto &f:fields)expected[(request?out:in)+".bits."+f]=(request?in:out)+".bits."+f;
    if(!request)expected[in+".bits.user"]="invalid";
  }
  if(widthAdapter){expected["width_adapter.clock"]="hostClock";expected["width_adapter.reset"]="hostReset";}
  require(actual==expected,"host NASTI/AXI leaf transport crosses models or fields");
}
static void checkLivePaths(CircuitOp c,unsigned i,const goldengate::FASEDGeometry &g) {
  std::map<std::string,FModuleOp> definitions;for(auto m:c.getOps<FModuleOp>())definitions.emplace(m.getName().str(),m);
  auto names=helpers(g,i,true);unsigned beats=(uint64_t(g.readBeats)*g.dataBits+63)/64;
  for(auto &symbol:names) {
    std::map<std::string,unsigned> memo;std::set<std::string> active;
    std::function<unsigned(std::string)> visit=[&](std::string n) {
      if(!definitions.count(n))return 0u;
      if(memo.count(n))return memo[n];require(active.insert(n).second,"recursive host hierarchy");
      unsigned result=n==symbol;for(auto x:definitions.at(n).getOps<InstanceOp>())result+=visit(x.getModuleName().str());
      active.erase(n);return memo[n]=result;
    };
    unsigned expected=symbol==idx("GGFASEDMemoryAddressQueue2",i)?2:
      symbol==idx("GGFASEDDeinterleaveQueue"+std::to_string(beats<=1?2:beats),i)?(beats<=1?1:1u<<g.idBits):1;
    require(visit(c.getName().str())==expected,"host helper has missing, foreign or shared state paths: "+symbol);
  }
}
static unsigned checkModel(CircuitOp c,unsigned i,unsigned count,StringRef inputBoundary="GGControlMasterWrapper") {
  auto key=named(c,idx("GGFASEDTokenEngine",i))->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor");auto g=goldengate::getFASEDGeometryFromConstructor(key);auto base=c->getAttrOfType<IntegerAttr>("goldengate.fasedBaseCapacity").getInt();auto bits=c->getAttrOfType<IntegerAttr>("goldengate.hostMemoryAddressBits").getInt();
  auto isolated=fixture(*c.getContext(),{key},base,bits);auto single=*isolated->getOps<CircuitOp>().begin();construct(single);require(succeeded(verify(*isolated)),"isolated host pipeline invalid");
  checkAssembly(c,i,count,g.dataBits!=64,inputBoundary);checkLivePaths(c,i,g);
  auto names=helpers(g,i);for(auto &n:names){auto plain=i?StringRef(n).drop_back(1+std::to_string(i).size()).str():n;auto actual=canonical(named(c,n),i),expected=canonical(named(single,plain),0);
    if(actual!=expected){std::error_code ec1,ec2;llvm::raw_fd_ostream left("/tmp/goldengate-host-actual.mlir",ec1),right("/tmp/goldengate-host-expected.mlir",ec2);require(!ec1&&!ec2,"cannot write host mismatch diagnostics");left<<actual;right<<expected;}
    require(actual==expected,"host helper replay differs: "+n);}
  auto top=named(c,owner("AddressTranslation",i,count));auto simModule=i?owner("AddressTranslation",i-1,count):std::string("GGFASEDHostMemoryWrapper");InstanceOp sim,trans,deint,buffer;
  for(auto x:top.getOps<InstanceOp>()){if(x.getName()=="sim"&&x.getModuleName()==simModule)sim=x;if(x.getName()=="translation"&&x.getModuleName()==idx("GGFASEDAddressTranslation",i))trans=x;if(x.getName()=="deinterleaver"&&x.getModuleName()==idx("GGFASEDReadDeinterleaver",i))deint=x;if(x.getName()=="memory_buffer"&&x.getModuleName()==idx("GGFASEDHostMemoryBuffer",i))buffer=x;}
  require(sim&&trans&&deint&&buffer,"host wrapper selects a foreign model");unsigned routes=0;
  for(auto x:top.getOps<ConnectOp>())routes+=(x.getDest()==deint.getResult(2)&&x.getSrc()==sim.getResult(port(named(c,simModule),idx("fased_host_mem",i))))||(x.getDest()==trans.getResult(2)&&x.getSrc()==deint.getResult(3))||(x.getDest()==buffer.getResult(2)&&x.getSrc()==trans.getResult(3))||(x.getDest()==top.getArgument(port(top,idx("fased_host_mem",i)))&&x.getSrc()==buffer.getResult(3));
  require(routes==4,"host pipeline connection crosses model boundaries");
  std::string error;pass(goldengate::checkFASEDHostOwner(c,top.getName(),error),error);
  return names.size();
}
static void exportHost(CircuitOp c,unsigned count,bool afterWidth=false) {
  auto *ctx=c.getContext();OpBuilder b(ctx);auto loc=c.getLoc();SmallVector<PortInfo> ports{{b.getStringAttr("clock"),ClockType::get(ctx),Direction::In},{b.getStringAttr("reset"),UIntType::get(ctx,1,false),Direction::In}};
  unsigned hostBits=c->getAttrOfType<IntegerAttr>("goldengate.hostMemoryAddressBits").getInt();std::set<Operation *> keep;std::vector<goldengate::FASEDGeometry> geometry;
  for(unsigned i=0;i<count;++i){auto g=goldengate::getFASEDGeometryFromConstructor(named(c,idx("GGFASEDTokenEngine",i))->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor"));geometry.push_back(g);for(auto &n:helpers(g,i,true))if(!afterWidth||n!=idx("GGFASEDHostWidthAdapter",i))keep.insert(named(c,n).getOperation());ports.push_back({b.getStringAttr("target_"+std::to_string(i)),goldengate::getFASEDHostMasterType(ctx,g.addrBits,g.idBits,afterWidth?64:g.dataBits),Direction::In});ports.push_back({b.getStringAttr("host_"+std::to_string(i)),goldengate::getFASEDHostMasterType(ctx,hostBits,g.idBits),Direction::Out});}
  b.setInsertionPointToEnd(c.getBodyBlock());auto top=b.create<FModuleOp>(loc,b.getStringAttr("MultiFASEDHostNative"),ConventionAttr::get(ctx,Convention::Internal),ports);keep.insert(top.getOperation());b.setInsertionPointToStart(top.getBodyBlock());
  for(unsigned i=0;i<count;++i){Value previous=top.getArgument(2+2*i);std::vector<std::string> chain;if(geometry[i].dataBits!=64&&!afterWidth)chain.push_back("GGFASEDHostWidthAdapter");chain.insert(chain.end(),{"GGFASEDReadDeinterleaver","GGFASEDAddressTranslation","GGFASEDHostMemoryBuffer"});for(auto &n:chain){auto inst=b.create<InstanceOp>(loc,named(c,idx(n,i)),idx(n,i));b.create<StrictConnectOp>(loc,inst.getResult(0),top.getArgument(0));b.create<StrictConnectOp>(loc,inst.getResult(1),top.getArgument(1));b.create<ConnectOp>(loc,inst.getResult(2),previous);previous=inst.getResult(3);}b.create<ConnectOp>(loc,top.getArgument(3+2*i),previous);}
  for(auto m:llvm::make_early_inc_range(c.getOps<FModuleOp>()))if(!keep.count(m.getOperation()))m.erase();c.setName(top.getName());c->setAttr("rawAnnotations",b.getArrayAttr({}));
}
static void checkProduction(MLIRContext &ctx,const char *input,const char *output) {
  auto root=parseSourceFile<ModuleOp>(input,&ctx);require(bool(root)&&succeeded(verify(*root)),"invalid production host snapshot");auto c=*root->getOps<CircuitOp>().begin();
  unsigned count;std::string error;pass(goldengate::getFASEDModelCount(c,count,error),error);unsigned replays=0;llvm::json::Array rows;
  unsigned bits=c->getAttrOfType<IntegerAttr>("goldengate.hostMemoryAddressBits").getInt();
  for(unsigned i=0;i<count;++i) {
    replays+=checkModel(c,i,count);auto key=named(c,idx("GGFASEDTokenEngine",i))->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor");auto g=goldengate::getFASEDGeometryFromConstructor(key);
    auto m=named(c,idx("GGFASEDAddressTranslation",i));auto region=m->getAttrOfType<DictionaryAttr>("goldengate.memoryRegion");require(bool(region),"missing production memory region");
    auto value=[&](StringRef n){return region.getAs<IntegerAttr>(n).getInt();};
    checkTranslationValues(m,value("virtualBase"),value("virtualBound"),value("hostBase"),bits);
    rows.push_back(llvm::json::Object{{"index",i},{"address_bits",g.addrBits},{"id_bits",g.idBits},{"data_bits",g.dataBits},{"region",region.getAs<StringAttr>("name").getValue().str()},{"virtual_base",value("virtualBase")},{"virtual_bound",value("virtualBound")},{"host_base",value("hostBase")},{"offset",value("offset")}});
  }
  std::error_code ec;llvm::raw_fd_ostream out(output,ec);require(!ec,"cannot write production host report");out<<llvm::formatv("{0:2}",llvm::json::Value(llvm::json::Object{{"passed",true},{"model_count",count},{"exact_helper_body_matches",replays},{"host_pipeline_routes",4*count},{"nasti_axi_leaf_checks",39*count},{"models",std::move(rows)}}))<<'\n';
}
static unsigned checkCrossbarBindings(CircuitOp c,ArrayRef<unsigned> order) {
  auto wrapper=named(c,"GGHostMemoryCrossbarWrapper");
  std::function<std::string(Value)> leaf=[&](Value v)->std::string {
    if(auto f=v.getDefiningOp<SubfieldOp>())return leaf(f.getInput())+"."+f.getFieldName().str();
    if(auto a=dyn_cast<BlockArgument>(v))return wrapper.getPortName(a.getArgNumber()).str();
    if(auto r=dyn_cast<OpResult>(v))if(auto inst=dyn_cast<InstanceOp>(r.getOwner()))return inst.getName().str()+"."+inst.getPortNameStr(r.getResultNumber()).str();
    return "computed";
  };
  std::map<std::string,std::string> actual,expected;
  for(auto x:wrapper.getOps<StrictConnectOp>()) {
    auto dest=leaf(x.getDest()),source=leaf(x.getSrc());
    if(dest.find("memory_crossbar.target_")==0||source.find("memory_crossbar.target_")==0)
      require(actual.emplace(dest,source).second,"duplicate crossbar source leaf driver");
  }
  for(auto [input,index]:llvm::enumerate(order))for(auto ch:{"aw","w","ar","b","r"}) {
    bool request=StringRef(ch)=="aw"||StringRef(ch)=="w"||StringRef(ch)=="ar";
    auto a="memory_crossbar.target_"+std::to_string(input)+"."+ch;
    auto z="sim."+idx("fased_host_mem",index)+"."+ch;
    expected[request?a+".valid":z+".valid"]=request?z+".valid":a+".valid";
    expected[request?z+".ready":a+".ready"]=request?a+".ready":z+".ready";
    std::vector<std::string> fields=StringRef(ch)=="w"?std::vector<std::string>{"data","strb","last"}:StringRef(ch)=="r"?std::vector<std::string>{"id","data","resp","last"}:StringRef(ch)=="b"?std::vector<std::string>{"id","resp"}:std::vector<std::string>{"id","addr","len","size","burst","lock","cache","prot","qos"};
    for(auto &f:fields)expected[(request?a:z)+".bits."+f]=(request?z:a)+".bits."+f;
  }
  require(actual==expected,"crossbar source binding lost a leaf or changed region/source order");
  return actual.size();
}
static unsigned checkCrossbar(CircuitOp c,unsigned count) {
  std::vector<unsigned> order;
  std::vector<unsigned> groups=count==2?std::vector<unsigned>{1,0,3}:std::vector<unsigned>{0,1,3};
  for(unsigned group:groups)for(unsigned i=0;i<count;++i)if((group==0?(i%4==0||i%4==2):i%4==group))order.push_back(i);
  require(order.size()==count,"missing expected crossbar source");
  return checkCrossbarBindings(c,order);
}
static void checkCrossbarProduction(MLIRContext &ctx,const char *input,const char *output) {
  auto root=parseSourceFile<ModuleOp>(input,&ctx);require(bool(root)&&succeeded(verify(*root)),"invalid production crossbar snapshot");auto c=*root->getOps<CircuitOp>().begin();
  unsigned count,bits;std::string error;goldengate::HostMemoryPlatformGeometry physical;goldengate::HostMemoryAllocation allocation;
  pass(goldengate::getFASEDModelCount(c,count,error),error);pass(goldengate::getHostMemoryAddressBits(c,bits,error),error);
  pass(goldengate::getHostMemoryPlatformGeometry(c,physical,error),error);pass(goldengate::getHostMemoryAllocation(c,bits,allocation,error),error);
  SmallVector<unsigned> order;goldengate::HostMemoryCrossbarOptions options;options.channels=physical.connectedChannels;options.channelAddressBits=physical.addressBits;options.channelIDBits=physical.idBits;
  llvm::json::Array sourceRows;
  for(auto &region:allocation.regions)for(unsigned index:region.constructors) {
    auto g=goldengate::getFASEDGeometryFromConstructor(allocation.constructors[index]);order.push_back(index);options.targets.push_back({g.idBits,g.idReuse});
    sourceRows.push_back(llvm::json::Object{{"model",index},{"region",region.name.getValue().str()},{"id_bits",g.idBits},{"max_flight_per_id",g.idReuse}});
  }
  auto isolated=ModuleOp::create(UnknownLoc::get(&ctx));OpBuilder b(&ctx);b.setInsertionPointToStart(isolated.getBody());auto reference=b.create<CircuitOp>(isolated.getLoc(),b.getStringAttr("GGHostMemoryCrossbar"));
  pass(goldengate::buildHostMemoryCrossbar(reference,options,error),error);unsigned replays=0;
  for(auto expected:reference.getOps<FModuleOp>()) {
    require(canonical(named(c,expected.getName()),0)==canonical(expected,0),"production crossbar body differs: "+expected.getName().str());++replays;
  }
  isolated.erase();unsigned leaves=checkCrossbarBindings(c,order);
  auto wrapper=named(c,"GGHostMemoryCrossbarWrapper");unsigned uses=0;InstanceOp cross;
  c.walk([&](InstanceOp i){if(i.getModuleName()=="GGHostMemoryCrossbar"){++uses;cross=i;}});
  require(uses==1&&cross->getParentOfType<FModuleOp>()==wrapper,"crossbar has no unique live attachment");
  pass(goldengate::checkFASEDHostOwner(c,wrapper.getName(),error),error);
  llvm::json::Array idRanges;for(auto attr:named(c,"GGHostMemoryCrossbar")->getAttrOfType<ArrayAttr>("goldengate.hostMemoryInputIDRanges")) {
    auto row=cast<DictionaryAttr>(attr);idRanges.push_back(llvm::json::Object{{"start",row.getAs<IntegerAttr>("start").getInt()},{"size",row.getAs<IntegerAttr>("size").getInt()},{"max_flight_per_id",row.getAs<IntegerAttr>("maxFlightPerID").getInt()}});
  }
  std::error_code ec;llvm::raw_fd_ostream out(output,ec);require(!ec,"cannot write production crossbar audit");
  out<<llvm::formatv("{0:2}",llvm::json::Value(llvm::json::Object{{"passed",true},{"models",count},{"channels",physical.connectedChannels},{"exact_helper_body_matches",replays},{"source_leaf_checks",leaves},{"connection_order",std::move(sourceRows)},{"input_id_ranges",std::move(idRanges)}}))<<'\n';
}
static void crossbarTests(MLIRContext &ctx) {
  unsigned models=0,leaves=0,rejects=0;
  auto setup=[&](unsigned count,unsigned channels) {
    SmallVector<DictionaryAttr> keys;for(unsigned i=0;i<count;++i)keys.push_back(constructor(ctx,i,true));
    auto root=fixture(ctx,keys,32,34+llvm::Log2_64_Ceil(channels),true);auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
    c->setAttr("goldengate.hostMemoryChannels",b.getI32IntegerAttr(channels==3?4:channels));
    c->setAttr("goldengate.hostMemoryConnectedChannels",b.getI32IntegerAttr(channels));
    c->setAttr("goldengate.hostMemoryChannelAddressBits",b.getI32IntegerAttr(34));
    c->setAttr("goldengate.hostMemoryIDBits",b.getI32IntegerAttr(16));construct(c);return root;
  };
  for(unsigned count:{1u,2u,3u,4u,8u})for(unsigned channels:{1u,2u,3u,4u}) {
    auto root=setup(count,channels);auto c=*root->getOps<CircuitOp>().begin();
    std::map<std::string,std::string> original;for(auto m:c.getOps<FModuleOp>())original[m.getName().str()]=dump(m);
    std::string error;pass(goldengate::attachFASEDHostMemoryCrossbar(c,error),error);require(succeeded(verify(*root)),"attached multi-source crossbar IR invalid");
    for(auto [name,body]:original)require(dump(named(c,name))==body,"crossbar mutated an original source module");
    auto validatedBefore=dump(*root);
    pass(goldengate::validateFASEDHostMemoryCrossbar(c,error),error);
    require(dump(*root)==validatedBefore,"crossbar validation mutated the input");
    leaves+=checkCrossbar(c,count);models+=count;
    auto before=dump(*root);require(failed(goldengate::attachFASEDHostMemoryCrossbar(c,error))&&dump(*root)==before,"repeated crossbar attachment mutated IR");
  }
  for(unsigned bad=0;bad<8;++bad) {
    auto root=setup(4,2);auto c=*root->getOps<CircuitOp>().begin();auto top=named(c,c.getName());OpBuilder b(&ctx);
    if(bad==0||bad==1) {
      auto names=llvm::to_vector(top.getPortNames());names[port(top,bad==0?"fased_host_mem_3":"loadmem_mem_r_bits_data")]=b.getStringAttr("missing_late_port");top.setPortNames(names);
    }
    if(bad==2) {b.setInsertionPointToEnd(top.getBodyBlock());b.create<InstanceOp>(c.getLoc(),top,"shared_top");}
    if(bad==3)c->setAttr("goldengate.hostMemoryIDBits",b.getI32IntegerAttr(5));
    if(bad==4) {b.setInsertionPointToEnd(c.getBodyBlock());b.create<FModuleOp>(c.getLoc(),b.getStringAttr("GGHostXbarConflict"),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});}
    if(bad==5) {auto modelOwner=named(c,owner("AddressTranslation",3,4));auto names=llvm::to_vector(modelOwner.getPortNames());names[port(modelOwner,"hostReset")]=b.getStringAttr("missing_owner_reset");modelOwner.setPortNames(names);}
    if(bad==6) {auto modelOwner=named(c,owner("AddressTranslation",2,4));for(auto connect:llvm::make_early_inc_range(modelOwner.getOps<StrictConnectOp>()))if(auto r=dyn_cast<OpResult>(connect.getDest()))if(auto i=dyn_cast<InstanceOp>(r.getOwner());i&&i.getName()=="memory_buffer"&&r.getResultNumber()==1){connect.erase();break;}}
    if(bad==7) {auto engine=named(c,"GGFASEDTokenEngine_3");engine->setAttr("goldengate.fasedModelIndex",b.getI32IntegerAttr(2));}
    std::string error,before=dump(*root);require(failed(goldengate::attachFASEDHostMemoryCrossbar(c,error))&&!error.empty()&&dump(*root)==before,"crossbar negative failed atomic preflight");++rejects;
  }
  for(unsigned bad=0;bad<5;++bad) {
    auto root=setup(3,1);auto c=*root->getOps<CircuitOp>().begin();std::string error;
    pass(goldengate::attachFASEDHostMemoryCrossbar(c,error),error);OpBuilder b(&ctx);
    auto wrapper=named(c,c.getName()),crossbar=named(c,"GGHostMemoryCrossbar");
    if(bad==0)for(auto connect:wrapper.getOps<StrictConnectOp>()) {connect.erase();break;}
    if(bad==1)for(auto constant:crossbar.getOps<ConstantOp>()) {constant.setValueAttr(b.getIntegerAttr(constant.getValueAttr().getType(),constant.getValue()^APInt(constant.getValue().getBitWidth(),1)));break;}
    if(bad==2) {b.setInsertionPointToEnd(c.getBodyBlock());b.create<FModuleOp>(c.getLoc(),b.getStringAttr("GGHostXbarUnreviewed"),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});}
    if(bad==3)c->setAttr("goldengate.hostMemoryIDBits",b.getI32IntegerAttr(5));
    if(bad==4)for(auto m:c.getOps<FModuleOp>())if(m.getName().starts_with("GGHostXbar")&&m->hasAttr("goldengate.queueDepth")){m->setAttr("goldengate.queueDepth",b.getI32IntegerAttr(3));break;}
    auto before=dump(*root);require(failed(goldengate::validateFASEDHostMemoryCrossbar(c,error))&&!error.empty()&&dump(*root)==before,
      "altered crossbar hardware or geometry passed complete read-only validation");
  }
  llvm::outs()<<"Multi FASED crossbar attachment: 20 configurations, "<<models<<" models, "<<leaves<<" source leaf drivers, 20 repeat and "<<rejects<<" atomic negative cases passed\n";
}
int main(int argc,char **argv) {
  llvm::sys::PrintStackTraceOnErrorSignal(argv[0]);
  try {MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect,circt::chirrtl::CHIRRTLDialect,circt::comb::CombDialect,circt::sv::SVDialect>();
    if(argc==2&&StringRef(argv[1])=="--xbar"){crossbarTests(ctx);return 0;}
    if(argc==4&&StringRef(argv[1])=="--check-xbar-production"){checkCrossbarProduction(ctx,argv[2],argv[3]);return 0;}
    if(argc==4&&StringRef(argv[1])=="--check-production"){checkProduction(ctx,argv[2],argv[3]);return 0;}
    if(argc==5){unsigned count=std::stoul(argv[2]),base=std::stoul(argv[3]);unsigned mode=std::stoul(argv[4]);require(count>=1&&count<=8&&(base==16||base==32)&&mode<=2,"invalid host export arguments");bool narrow=mode!=0;SmallVector<DictionaryAttr> keys;for(unsigned i=0;i<count;++i)keys.push_back(constructor(ctx,i,narrow));auto root=fixture(ctx,keys,base,32);auto c=*root->getOps<CircuitOp>().begin();construct(c);exportHost(c,count,mode==2);require(succeeded(verify(*root)),"host export invalid");std::error_code ec;llvm::raw_fd_ostream out(argv[1],ec);require(!ec,"cannot write host fixture");root->print(out);out<<'\n';out.close();std::string error,path=std::string(argv[1])+".sv",before=dump(*root);pass(goldengate::emitSimulatorRTL(*root,argv[1],path,error,path+".origins.json"),error);require(before==dump(*root),"RTL emitter mutated host source");return 0;}
    require(argc==1,"expected no args or output.mlir count base narrow");unsigned models=0,replays=0,rejections=0;
    for(unsigned count:{1u,2u,3u,4u,8u})for(unsigned base:{16u,32u})for(unsigned bits:{30u,34u,40u}) {
      SmallVector<DictionaryAttr> keys;for(unsigned i=0;i<count;++i)keys.push_back(constructor(ctx,i,true));auto root=fixture(ctx,keys,base,bits);auto c=*root->getOps<CircuitOp>().begin();auto body=dump(named(c,c.getName()));construct(c);require(succeeded(verify(*root)),"combined host pipeline invalid");require(body==dump(named(c,"GGControlMasterWrapper")),"host transform changed original target body");for(unsigned i=0;i<count;++i){replays+=checkModel(c,i,count);checkTranslation(c,i,count,bits);++models;}
    }
    for(unsigned count:{2u,4u,8u}) {
      SmallVector<DictionaryAttr> keys;for(unsigned i=0;i<count;++i)keys.push_back(constructor(ctx,i,true));
      auto root=fixture(ctx,keys,32,34);auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
      auto input=named(c,c.getName());std::string selected="SelectedMultiHostMemoryInput";
      input.setName(selected);c.setName(selected);
      auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(raw.begin(),raw.end());
      NamedAttrList last(cast<DictionaryAttr>(rows.back()));last.set("target",b.getStringAttr("~"+selected+"|"+selected+">diagnostic"));rows.back()=last.getDictionary(&ctx);c->setAttr("rawAnnotations",b.getArrayAttr(rows));
      std::string error,before=dump(*root);require(failed(goldengate::bindFASEDHostMemory(c,error))&&dump(*root)==before,"legacy multi-host phase contract changed");
      pass(goldengate::attachFASEDHostMemory(c,selected,error),error);for(unsigned i=1;i<4;++i)pass(stages[i](c,error),error);
      require(succeeded(verify(*root)),"selected multi-host pipeline invalid");
      for(unsigned i=0;i<count;++i){replays+=checkModel(c,i,count,selected);checkTranslation(c,i,count,34);++models;}
      llvm::outs()<<"Selected multi-host boundary "<<count<<" independent models: exact helpers and live state paths passed\n";
    }
    for(unsigned stage=0;stage<4;++stage)for(unsigned bad=0;bad<4;++bad) {
      SmallVector<DictionaryAttr> keys;for(unsigned i=0;i<4;++i)keys.push_back(constructor(ctx,i,true));auto root=fixture(ctx,keys,32,34);auto c=*root->getOps<CircuitOp>().begin();construct(c,stage);OpBuilder b(&ctx);
      if(stage<2){auto top=named(c,c.getName());auto names=llvm::to_vector(top.getPortNames());auto field=stage==0?"fased_host_requests_3":"fased_host_mem_3";if(bad==0){names[port(top,field)]=b.getStringAttr("missing_late_memory");top.setPortNames(names);}}
      if(bad==1){auto top=named(c,c.getName());b.setInsertionPointToEnd(top.getBodyBlock());b.create<InstanceOp>(c.getLoc(),top,"shared_top");}
      if(bad==2){b.setInsertionPointToEnd(c.getBodyBlock());auto name=stage==0?"GGFASEDHostMemoryWrapper":stage==1?"GGFASEDAddressTranslation_3":stage==2?"GGFASEDReadDeinterleaver_3":"GGFASEDHostMemoryBuffer_3";b.create<FModuleOp>(c.getLoc(),b.getStringAttr(name),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});}
      if(stage>=2&&bad==0){auto trans=named(c,"GGFASEDAddressTranslation_3");auto names=llvm::to_vector(trans.getPortNames());names[stage==2?2:3]=b.getStringAttr("missing_memory");trans.setPortNames(names);}
      if(bad==3){auto top=named(c,c.getName());auto names=llvm::to_vector(top.getPortNames());names[port(top,"hostReset")]=b.getStringAttr("missing_host_reset");top.setPortNames(names);}
      std::string error,before=dump(*root);require(failed(stages[stage](c,error))&&!error.empty()&&before==dump(*root),"host negative stage="+std::to_string(stage)+" case="+std::to_string(bad)+" failed to reject atomically");++rejections;
      if(stage==0){error.clear();require(failed(goldengate::attachFASEDHostMemory(c,c.getName(),error))&&!error.empty()&&before==dump(*root),"late selected multi-host preflight changed IR");++rejections;}
    }
    llvm::outs()<<"Multi FASED host: 30 combinations, "<<models<<" models, "<<replays<<" exact helper replays, "<<rejections<<" atomic rejections passed\n";return 0;
  }catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

// See LICENSE for license details.
#include "goldengate/HostMemoryCrossbar.h"
#include "goldengate/HostMemoryGeometry.h"
#include "goldengate/FASEDGeometry.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "circt/Dialect/FIRRTL/CHIRRTLDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/ADT/APSInt.h"
#include <functional>
#include <vector>
#include <map>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool yes,StringRef message){if(!yes)throw std::runtime_error(message.str());}
std::string dump(Operation *op){std::string s;llvm::raw_string_ostream out(s);op->print(out,OpPrintingFlags().useLocalScope());return s;}
FModuleOp moduleByName(CircuitOp c,StringRef name) {
  for(auto m:c.getOps<FModuleOp>())if(m.getName()==name)return m;
  throw std::runtime_error("missing fixture module "+name.str());
}
const StringLiteral base="GGFASEDAddressTranslationWrapper",printed="GGPrintLoadMemWrapper";
struct Leaf {const char *name;unsigned width;bool input;};
std::vector<Leaf> leaves(unsigned bits) {
  return {{"aw_ready",1,true},{"aw_valid",1,false},{"aw_bits_addr",bits,false},{"aw_bits_len",8,false},
    {"w_ready",1,true},{"w_valid",1,false},{"w_bits_data",64,false},{"w_bits_last",1,false},
    {"b_ready",1,false},{"b_valid",1,true},{"ar_ready",1,true},{"ar_valid",1,false},
    {"ar_bits_addr",bits,false},{"r_ready",1,false},{"r_valid",1,true},{"r_bits_data",64,true}};
}
OwningOpRef<ModuleOp> fixture(MLIRContext &ctx,unsigned channels,unsigned flight,bool print) {
  unsigned bits=channels>2?34+llvm::Log2_64_Ceil(channels):31+(channels==2);
  auto token=[](std::string s){return "bundle<ready flip: uint<1>, valid: uint<1>, bits: bundle<"+s+">>";};
  auto addr=token("id: uint<4>, qos: uint<4>, prot: uint<3>, cache: uint<4>, lock: uint<1>, burst: uint<2>, size: uint<3>, len: uint<8>, addr: uint<"+std::to_string(bits)+">");
  auto mem="!firrtl.bundle<aw: "+addr+", w: "+token("strb: uint<8>, last: uint<1>, data: uint<64>")+", b flip: "+token("id: uint<4>, resp: uint<2>")+", ar: "+addr+", r flip: "+token("id: uint<4>, last: uint<1>, data: uint<64>, resp: uint<2>")+">";
  std::string ports="in %hostClock: !firrtl.clock, in %hostReset: !firrtl.uint<1>, out %diagnostic: !firrtl.uint<4>, out %fased_host_mem: "+mem;
  if(print)ports+=", in %loadmem_mcr: !firrtl.uint<1>";
  for(auto leaf:leaves(bits))ports+=", "+std::string(leaf.input?"in":"out")+" %loadmem_mem_"+leaf.name+": !firrtl.uint<"+std::to_string(leaf.width)+">";
  std::string text="module { firrtl.circuit \""+(print?printed:base).str()+"\" { firrtl.module @"+base.str()+"("+ports+") {} firrtl.module @GGFASEDTokenEngine() {} firrtl.module @GGFASEDHostMemoryBuffer(in %clock: !firrtl.clock, in %reset: !firrtl.uint<1>, in %in: "+mem+", out %out: "+mem+") {} firrtl.module @UnusedFixture() {} ";
  if(print)text+="firrtl.module @"+printed.str()+"("+ports+") {}";
  text+="} }";
  auto root=parseSourceString<ModuleOp>(text,&ctx);require(bool(root),"cannot parse attachment fixture");
  auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);auto owner=moduleByName(c,base),buffer=moduleByName(c,"GGFASEDHostMemoryBuffer");auto loc=c.getLoc();
  b.setInsertionPointToStart(owner.getBodyBlock());
  auto buf=b.create<InstanceOp>(loc,buffer,"memory_buffer");
  b.create<ConnectOp>(loc,owner.getArgument(3),buf.getResult(3));
  b.create<StrictConnectOp>(loc,buf.getResult(0),owner.getArgument(0));
  b.create<StrictConnectOp>(loc,buf.getResult(1),owner.getArgument(1));
  for(auto name:{"sim","translation","deinterleaver"})b.create<InstanceOp>(loc,moduleByName(c,"UnusedFixture"),name);
  if(print) {
    SmallVector<PortInfo> ep{{b.getStringAttr("clock"),ClockType::get(&ctx),Direction::In},
      {b.getStringAttr("reset"),UIntType::get(&ctx,1),Direction::In},
      {b.getStringAttr("mcr"),UIntType::get(&ctx,1),Direction::Out}};
    for(auto leaf:leaves(bits))ep.push_back({b.getStringAttr("loadmem_mem_"+std::string(leaf.name)),UIntType::get(&ctx,leaf.width),leaf.input?Direction::In:Direction::Out});
    b.setInsertionPointToEnd(c.getBodyBlock());auto load=b.create<FModuleOp>(loc,b.getStringAttr("GGPrintLoadMemEngine"),ConventionAttr::get(&ctx,Convention::Internal),ep);
    auto inner=moduleByName(c,printed);b.setInsertionPointToStart(inner.getBodyBlock());
    auto sim=b.create<InstanceOp>(loc,owner,"sim"),engine=b.create<InstanceOp>(loc,load,"loadmem");
    for(unsigned i=0;i<4;++i) {
      bool in=i<2;b.create<ConnectOp>(loc,in?sim.getResult(i):inner.getArgument(i),in?inner.getArgument(i):sim.getResult(i));
    }
    b.create<StrictConnectOp>(loc,engine.getResult(0),inner.getArgument(0));
    b.create<StrictConnectOp>(loc,engine.getResult(1),inner.getArgument(1));
    b.create<ConnectOp>(loc,sim.getResult(4),engine.getResult(2));
    for(unsigned i=3;i<19;++i) {
      bool in=load.getPortDirection(i)==Direction::In;
      b.create<StrictConnectOp>(loc,in?engine.getResult(i):inner.getArgument(i+2),in?inner.getArgument(i+2):engine.getResult(i));
    }
  }
  auto widths=b.getDictionaryAttr({b.getNamedAttr("addrBits",b.getI64IntegerAttr(35)),b.getNamedAttr("dataBits",b.getI64IntegerAttr(64)),b.getNamedAttr("idBits",b.getI64IntegerAttr(4))});
  auto edge=b.getDictionaryAttr({b.getNamedAttr("maxReadTransfer",b.getI64IntegerAttr(8)),b.getNamedAttr("idReuse",b.getI64IntegerAttr(flight)),b.getNamedAttr("maxFlight",b.getI64IntegerAttr(10))});
  moduleByName(c,"GGFASEDTokenEngine")->setAttr("goldengate.bridgeConstructor",b.getDictionaryAttr({b.getNamedAttr("axi4Widths",widths),b.getNamedAttr("axi4Edge",edge)}));
  c->setAttr("goldengate.hostMemoryAddressBits",b.getI64IntegerAttr(bits));
  SmallVector<Attribute> annotations;std::string name=(print?printed:base).str();
  for(auto suffix:{"diagnostic","loadmem_mem_ar_bits_addr","fased_host_mem.r.bits.id","fased_host_mem"})
    annotations.push_back(b.getDictionaryAttr({b.getNamedAttr("target",b.getStringAttr("~"+name+"|"+name+">"+suffix))}));
  c->setAttr("rawAnnotations",b.getArrayAttr(annotations));return root;
}
// Trace each generated scalar connection back to its interface root. Checking
// both endpoints and direction catches dropped ready/response flips as well as
// accidental field-order connections between differently ordered bundles.
std::string path(Value v) {
  if(auto f=v.getDefiningOp<SubfieldOp>())return path(f.getInput())+"."+f.getFieldName().str();
  if(auto i=v.getDefiningOp<InstanceOp>())return i.getName().str()+":"+cast<StringAttr>(i.getPortNames()[cast<OpResult>(v).getResultNumber()]).getValue().str();
  if(auto a=dyn_cast<BlockArgument>(v))return "top:"+cast<FModuleOp>(a.getOwner()->getParentOp()).getPortName(a.getArgNumber()).str();
  if(auto k=v.getDefiningOp<ConstantOp>())return "constant:"+std::to_string(k.getValue().getZExtValue());
  return "other";
}
void checkWiring(CircuitOp c,unsigned channels,bool print,bool fixtureAnnotations=true) {
  auto wrapper=moduleByName(c,"GGHostMemoryCrossbarWrapper");std::map<std::string,std::string> drivers;
  for(auto conn:wrapper.getOps<StrictConnectOp>())require(drivers.emplace(path(conn.getDest()),path(conn.getSrc())).second,"duplicate leaf driver");
  require(drivers.at("memory_crossbar:clock")=="top:hostClock"&&drivers.at("memory_crossbar:reset")=="top:hostReset","crossbar host clock/reset");
  for(auto leaf:leaves(31+(channels==2))) {
    std::string n=leaf.name;auto split=n.find('_');std::string channel=n.substr(0,split),suffix=n.substr(split+1);
    if(StringRef(suffix).starts_with("bits_"))suffix="bits."+suffix.substr(5);
    std::string scalar="sim:loadmem_mem_"+n,xbar="memory_crossbar:loadmem."+channel+"."+suffix;
    require(drivers.at(leaf.input?scalar:xbar)==(leaf.input?xbar:scalar),"LoadMem connection or flip mismatch");
  }
  for(std::string ch:{"aw","ar"})for(auto [name,value]:std::vector<std::pair<std::string,unsigned>>{{"id",0},{"size",3},{"burst",1},{"lock",0},{"cache",0},{"prot",0},{"qos",0}})
    require(drivers.at("memory_crossbar:loadmem."+ch+".bits."+name)=="constant:"+std::to_string(value),"LoadMem AXI adaptation constant");
  require(drivers.at("memory_crossbar:loadmem.ar.bits.len")=="constant:0"&&drivers.at("memory_crossbar:loadmem.w.bits.strb")=="constant:255","LoadMem read length/write strobe");
  std::function<void(Type,std::string,bool)> walk=[&](Type type,std::string suffix,bool reverse) {
    if(auto bundle=dyn_cast<BundleType>(type))for(auto e:bundle.getElements())walk(e.type,suffix+"."+e.name.getValue().str(),reverse!=e.isFlip);
    else {
      std::string dest="memory_crossbar:target"+suffix,src="sim:fased_host_mem"+suffix;
      require(drivers.at(reverse?src:dest)==(reverse?dest:src),"FASED channel leaf or flip mismatch");
    }
  };
  walk(moduleByName(c,"GGHostMemoryCrossbar").getPortType(3),"",false);
  unsigned physical=0;for(auto p:wrapper.getPorts())if(p.name.getValue().starts_with("mem_"))++physical;
  require(physical==channels,"missing physical memory port");
  if(!fixtureAnnotations)return;
  auto annotations=c->getAttrOfType<ArrayAttr>("rawAnnotations");require(annotations.size()==4,"lost annotation");
  for(auto [i,a]:llvm::enumerate(annotations)) {
    auto target=cast<DictionaryAttr>(a).getAs<StringAttr>("target").getValue();
    require(target.starts_with("~GGHostMemoryCrossbarWrapper|"),"annotation circuit not retargeted");
    require(target.contains(i==0?"|GGHostMemoryCrossbarWrapper>":print?"|GGPrintLoadMemWrapper>":"|GGFASEDAddressTranslationWrapper>"),"annotation module identity");
  }
}
}
int main(int argc,char **argv) {
  try {
    MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect,circt::chirrtl::CHIRRTLDialect>();
    for(unsigned channels:{1u,2u,3u,4u})for(unsigned flight:{1u,2u,7u,8u,32u,64u,65536u})for(bool print:{false,true}) {
      auto root=fixture(ctx,channels,flight,print);auto c=*root->getOps<CircuitOp>().begin();
      require(succeeded(verify(*root)),"fixture is invalid");std::map<std::string,std::string> saved;
      for(auto m:c.getOps<FModuleOp>())saved[m.getName().str()]=dump(m);
      goldengate::HostMemoryCrossbarOptions options;options.channels=channels;options.fasedMaxFlightPerID=flight;if(channels>2){options.channelAddressBits=34;options.channelIDBits=16;}std::string error;
      require(succeeded(goldengate::attachHostMemoryCrossbar(c,options,error)),error);
      require(succeeded(verify(*root)),"attachment IR is invalid");checkWiring(c,channels,print);
      for(auto [name,text]:saved)require(dump(moduleByName(c,name))==text,"attachment mutated retained module");
      auto before=dump(*root);require(failed(goldengate::attachHostMemoryCrossbar(c,options,error))&&dump(*root)==before,"repeat mutated IR");
    }
    if(argc==2) {
      llvm::outs()<<"Reading real buffered boundary "<<argv[1]<<'\n';llvm::outs().flush();
      auto source=parseSourceFile<ModuleOp>(argv[1],&ctx);require(bool(source),"cannot parse real buffered boundary");
      require(succeeded(verify(*source)),"real source boundary is invalid");
      llvm::outs()<<"Real source parsed and verified\n";llvm::outs().flush();
      for(unsigned channels:{1u,2u}) {
        OwningOpRef<ModuleOp> root(cast<ModuleOp>(source->clone()));auto c=*root->getOps<CircuitOp>().begin();
        unsigned bits;std::string error;require(succeeded(goldengate::getHostMemoryAddressBits(c,bits,error)),error);
        goldengate::HostMemoryCrossbarOptions options;options.channels=channels;
        options.channelAddressBits=bits-(channels==2);options.fasedMaxFlightPerID=goldengate::getFASEDGeometry(c).idReuse;
        std::map<std::string,std::string> saved;for(auto m:c.getOps<FModuleOp>())saved[m.getName().str()]=dump(m);
        auto count=c->getAttrOfType<ArrayAttr>("rawAnnotations").size();bool print=c.getName()==printed;
        llvm::outs()<<"Attaching "<<channels<<" channels to "<<saved.size()<<" retained modules\n";llvm::outs().flush();
        require(succeeded(goldengate::attachHostMemoryCrossbar(c,options,error)),error);
        require(succeeded(verify(*root)),"real attached boundary is invalid");checkWiring(c,channels,print,false);
        require(c->getAttrOfType<ArrayAttr>("rawAnnotations").size()==count,"real boundary lost annotations");
        for(auto [name,text]:saved)require(dump(moduleByName(c,name))==text,"real attachment mutated retained module");
        llvm::outs()<<"Real buffered boundary: "<<channels<<" channels, complete leaf wiring, "<<saved.size()<<" retained modules and "<<count<<" annotations preserved\n";
        llvm::outs().flush();
      }
    }
    for(unsigned mode=0;mode<12;++mode) {
      auto root=fixture(ctx,2,2,mode>=9);auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
      auto owner=moduleByName(c,base);auto inner=moduleByName(c,mode>=9?printed:base);goldengate::HostMemoryCrossbarOptions options;
      if(mode==0)options.channels=5;
      if(mode==1)c->setAttr("goldengate.hostMemoryAddressBits",b.getI64IntegerAttr(31));
      if(mode==2)options.fasedMaxFlightPerID=1;
      if(mode==3)c->removeAttr("rawAnnotations");
      if(mode==4)moduleByName(c,"GGFASEDTokenEngine")->removeAttr("goldengate.bridgeConstructor");
      if(mode==5)(*owner.getOps<ConnectOp>().begin()).erase();
      if(mode==6)(*owner.getOps<StrictConnectOp>().begin())->setOperand(1,owner.getArgument(1));
      if(mode==7){b.setInsertionPointToEnd(owner.getBodyBlock());b.create<InstanceOp>(c.getLoc(),moduleByName(c,"UnusedFixture"),"extra");}
      if(mode==8) {b.setInsertionPointToStart(owner.getBodyBlock());auto conn=*owner.getOps<StrictConnectOp>().begin();b.clone(*conn);}
      if(mode==9)(*inner.getOps<StrictConnectOp>().begin()).erase();
      if(mode==10) {auto conn=*inner.getOps<ConnectOp>().begin();conn.erase();}
      if(mode==11) {auto load=moduleByName(c,"GGPrintLoadMemEngine");load->setAttr("sym_name",b.getStringAttr("WrongEngine"));}
      auto before=dump(*root);std::string error;
      require(failed(goldengate::attachHostMemoryCrossbar(c,options,error))&&!error.empty()&&dump(*root)==before,"malformed boundary accepted or mutated IR");
    }
    llvm::outs()<<"Host crossbar attachment: fifty-six channel/flight/Print cases, complete leaf wiring, retained modules/annotations and sixty-eight atomic rejections passed\n";
    return 0;
  } catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

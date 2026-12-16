// See LICENSE for license details.
#include "goldengate/GroundTestBridge.h"
#include "goldengate/AnnotationClasses.h"
#include "goldengate/TargetUtils.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/APSInt.h"
#include "llvm/Support/raw_ostream.h"
#include <map>
#include <random>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool ok,StringRef why){if(!ok)throw std::runtime_error(why.str());}
std::string print(Operation *op){std::string text;llvm::raw_string_ostream out(text);op->print(out);return text;}
FModuleOp named(CircuitOp c,StringRef name){for(auto m:c.getOps<FModuleOp>())if(m.getName()==name)return m;throw std::runtime_error("missing helper");}
OwningOpRef<ModuleOp> fixture(MLIRContext &ctx) {
  auto root=parseSourceString<ModuleOp>(R"(module { firrtl.circuit "Top" {
    firrtl.module @Top(in %hostClock: !firrtl.clock,in %hostReset: !firrtl.uint<1>,
      out %success: !firrtl.bundle<ready flip: uint<1>,valid: uint<1>,bits: uint<1>>,
      out %other: !firrtl.uint<8>) {} } })",&ctx);
  auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
  auto str=[&](StringRef n,StringRef v){return b.getNamedAttr(n,b.getStringAttr(v));};
  c->setAttr("rawAnnotations",b.getArrayAttr({
    b.getDictionaryAttr({str("class",goldengate::AnnotationClasses::BridgeIO),
      str("widgetClass","firechip.goldengateimplementations.GroundTestBridgeModule"),
      str("target","~FireSim|FireSim>bridge"),b.getNamedAttr("channelMapping",b.getDictionaryAttr({str("success","ground_success")}))}),
    b.getDictionaryAttr({str("class",goldengate::AnnotationClasses::ChannelConnection),str("globalName","ground_success"),
      str("clock","target_clock"),b.getNamedAttr("sources",b.getArrayAttr({b.getStringAttr("~Top|Top>success.bits")})),
      b.getNamedAttr("channelInfo",b.getDictionaryAttr({str("class",goldengate::AnnotationClasses::PipeChannel),
        b.getNamedAttr("latency",b.getI32IntegerAttr(1))}))}),
    b.getDictionaryAttr({str("class","test.Copied"),str("target","~Top|Top>other"),str("name","~Top|Top>literal name"),str("body","~Top|Top>literal body")})}));
  return root;
}
struct Interpreter {
  FModuleOp module;llvm::DenseMap<Value,uint64_t> state,memo;
  std::map<std::string,Value> drivers,regs;std::map<std::string,uint64_t> inputs;
  std::string path(Value v) {
    if(auto a=dyn_cast<BlockArgument>(v))return module.getPortName(a.getArgNumber()).str();
    if(auto s=v.getDefiningOp<SubfieldOp>())return path(s.getInput())+"."+s.getFieldName().str();
    if(auto s=v.getDefiningOp<SubindexOp>())return path(s.getInput())+"."+std::to_string(s.getIndex());
    if(auto r=v.getDefiningOp<RegOp>())return r.getName().str();
    if(auto r=v.getDefiningOp<RegResetOp>())return r.getName().str();return "";
  }
  Interpreter(FModuleOp m):module(m){
    for(auto r:m.getOps<RegOp>())regs[r.getName().str()]=r.getResult();
    for(auto r:m.getOps<RegResetOp>())regs[r.getName().str()]=r.getResult();
    for(auto [name,v]:regs)state[v]=0;
    for(auto c:m.getOps<StrictConnectOp>())require(drivers.emplace(path(c.getDest()),c.getSrc()).second,"multiple drivers");
  }
  uint64_t eval(Value v) {
    if(memo.count(v))return memo.lookup(v);auto *op=v.getDefiningOp();auto key=path(v);uint64_t n;
    if(state.count(v))n=state.lookup(v);
    else if(!key.empty()&&inputs.count(key))n=inputs.at(key);
    else if(!key.empty()&&drivers.count(key))n=eval(drivers.at(key));
    else if(auto c=dyn_cast_or_null<ConstantOp>(op))n=c.getValue().getZExtValue();
    else if(isa_and_nonnull<OrPrimOp>(op))n=eval(op->getOperand(0))|eval(op->getOperand(1));
    else if(isa_and_nonnull<PadPrimOp>(op))n=eval(op->getOperand(0));
    else if(auto bits=dyn_cast_or_null<BitsPrimOp>(op))n=eval(bits.getInput())>>bits.getLo();
    else if(isa_and_nonnull<MuxPrimOp>(op))n=eval(op->getOperand(eval(op->getOperand(0))?1:2));
    else throw std::runtime_error("unexpected GroundTest op: "+key);
    n&=(uint64_t(1)<<*cast<UIntType>(v.getType()).getWidth())-1;memo[v]=n;return n;
  }
  uint64_t get(StringRef name){return eval(drivers.at(name.str()));}
  void edge(){llvm::DenseMap<Value,uint64_t> next;
    for(auto r:module.getOps<RegOp>())next[r.getResult()]=eval(drivers.at(r.getName().str()));
    for(auto r:module.getOps<RegResetOp>())next[r.getResult()]=eval(r.getResetSignal())?eval(r.getResetValue()):eval(drivers.at(r.getName().str()));
    state=std::move(next);memo.clear();
  }
};
void behavior(MLIRContext &ctx,StringRef output) {
  auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();auto original=named(c,"Top");auto before=print(original);
  std::string error;require(succeeded(goldengate::addGroundTestBridge(c,"Top",error)),error);
  require(succeeded(verify(*root)),"GroundTest IR invalid");require(before==print(original),"original top changed");
  auto helper=named(c,"GGGroundTestBridge");
  auto bankBefore=print(helper);
  require(succeeded(goldengate::validateGroundTestBridgeDefinition(c,helper,error))&&print(helper)==bankBefore,
      "canonical GroundTest bank validation failed or changed its input");
  for(unsigned mode=0;mode<4;++mode) {
    OwningOpRef<CircuitOp> copy(cast<CircuitOp>(c->clone()));auto bank=named(*copy,"GGGroundTestBridge");OpBuilder b(&ctx);bool changed=false;
    if(mode==3) {
      auto rows=bank->getAttrOfType<ArrayAttr>("goldengate.mmioRegisters");NamedAttrList row(cast<DictionaryAttr>(rows[0]));row.set("writeable",b.getBoolAttr(false));bank->setAttr("goldengate.mmioRegisters",b.getArrayAttr({row.getDictionary(&ctx)}));changed=true;
    } else for(auto wire:bank.getOps<StrictConnectOp>()) {
      bool selected=mode==0?bool(wire.getDest().getDefiningOp<RegResetOp>()):
          mode==1?bool(wire.getDest().getDefiningOp<RegOp>()):
          bool(wire.getDest().getDefiningOp<SubfieldOp>())&&wire.getDest().getDefiningOp<SubfieldOp>().getFieldName()=="ready";
      if(!selected)continue;b.setInsertionPoint(wire);wire->setOperand(1,b.create<ConstantOp>(wire.getLoc(),UIntType::get(&ctx,1),APInt(1,0)));changed=true;break;
    }
    require(changed,"GroundTest definition mutation not applied");auto before=print(*copy);
    require(failed(goldengate::validateGroundTestBridgeDefinition(*copy,bank,error))&&print(*copy)==before,
        "GroundTest bank semantic/metadata fault accepted or validation changed IR");
  }
  require(std::distance(helper.getOps<RegOp>().begin(),helper.getOps<RegOp>().end())==1&&
          std::distance(helper.getOps<RegResetOp>().begin(),helper.getOps<RegResetOp>().end())==1,"readback/reset geometry differs");
  Interpreter sim(helper);unsigned samples=0;
  // Independently enumerate both retained state bits, reset, invalid payload,
  // every write strobe, read handshake and writable-shadow priority.
  for(unsigned flags=0;flags<512;++flags)for(unsigned strobe=0;strobe<16;++strobe) {
    bool sticky=flags&1,shadow=flags&2,reset=flags&4,payload=flags&8,valid=flags&16,write=flags&32,bit=flags&64,readReady=flags&128;
    sim.state[sim.regs.at("successSticky")]=sticky;sim.state[sim.regs.at("success")]=shadow;
    sim.memo.clear();sim.inputs={{"reset",reset},{"hPort.success.valid",valid},{"hPort.success.bits",payload},
      {"mcr.write.0.valid",write},{"mcr.write.0.bits",uint64_t(bit?0xfffffff1u:0xfffffffeu)},
      {"mcr.read.0.ready",readReady},{"mcr.wstrb",strobe}};
    require(sim.get("hPort.success.ready")==1&&sim.get("mcr.read.0.valid")==1&&sim.get("mcr.write.0.ready")==1,"handshake differs");
    require(sim.get("mcr.read.0.bits")==shadow,"readback is not the separate sampled bit");
    sim.edge();require(sim.state.lookup(sim.regs.at("successSticky"))==unsigned(!reset&&(sticky||payload)),"sticky reset or invalid-payload sampling differs");
    require(sim.state.lookup(sim.regs.at("success"))==unsigned(write?bit:sticky),"unreset shadow capture/write priority differs");++samples;
  }
  auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");require(raw.size()==3,"annotation loss");
  auto channel=cast<DictionaryAttr>(raw[1]);
  for(auto side:{"sources","sinks"})for(auto a:channel.getAs<ArrayAttr>(side))
    require(bool(goldengate::resolveAnnotationTarget(c,cast<StringAttr>(a).getValue(),error)),"transferred channel does not resolve");
  auto literal=cast<DictionaryAttr>(raw[2]);
  require(literal.getAs<StringAttr>("name")=="~Top|Top>literal name"&&literal.getAs<StringAttr>("body")=="~Top|Top>literal body",
      "GroundTest binding changed opaque literal annotation fields");
  auto copied=literal.getAs<StringAttr>("target");
  auto resolved=goldengate::resolveAnnotationTarget(c,copied.getValue(),error);
  require(resolved&&resolved->module.getName()=="GGGroundTestBridgeWrapper","copied target did not transfer");
  auto unchanged=print(root->getOperation());require(failed(goldengate::addGroundTestBridge(c,"GGGroundTestBridgeWrapper",error))&&unchanged==print(root->getOperation()),"repeat mutated IR");
  if(!output.empty()) {
    auto isolated=ModuleOp::create(c.getLoc());OpBuilder b(&ctx);b.setInsertionPointToEnd(isolated.getBody());
    auto exported=b.create<CircuitOp>(c.getLoc(),b.getStringAttr(helper.getName()));b.setInsertionPointToEnd(exported.getBodyBlock());
    auto clone=cast<FModuleOp>(b.insert(helper->clone()));clone.setPublic();
    std::error_code ec;llvm::raw_fd_ostream out(output,ec);require(!ec,"cannot export fixture");isolated.print(out);out<<'\n';isolated.erase();
  }
  llvm::outs()<<"GroundTest: "<<samples<<" state/handshake/write/reset vectors passed\n";
}
void rejection(MLIRContext &ctx) {
  for(unsigned mode=0;mode<9;++mode) {
    auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
    auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(raw.begin(),raw.end());
    if(mode==0)c.setName("Wrong");
    if(mode==1)c->removeAttr("rawAnnotations");
    if(mode==2)rows.push_back(rows[0]);
    if(mode==3){NamedAttrList row(cast<DictionaryAttr>(rows[0]));row.set("widgetConstructorKey",b.getDictionaryAttr({}));rows[0]=row.getDictionary(&ctx);}
    if(mode>=4&&mode<=7) {
      NamedAttrList row(cast<DictionaryAttr>(rows[1]));
      if(mode==4)row.set("sources",b.getArrayAttr({b.getStringAttr("~Top|Top>other")}));
      if(mode==5)row.set("sinks",row.get("sources"));
      if(mode==6){NamedAttrList info(cast<DictionaryAttr>(row.get("channelInfo")));info.set("latency",b.getI32IntegerAttr(0));row.set("channelInfo",info.getDictionary(&ctx));}
      if(mode==7)row.erase("clock");rows[1]=row.getDictionary(&ctx);
    }
    if(mode==8){b.setInsertionPointToEnd(c.getBodyBlock());b.create<FModuleOp>(c.getLoc(),b.getStringAttr("GGGroundTestBridge"),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});}
    if(mode!=1)c->setAttr("rawAnnotations",b.getArrayAttr(rows));
    auto before=print(root->getOperation());std::string error;
    require(failed(goldengate::addGroundTestBridge(c,"Top",error))&&!error.empty()&&before==print(root->getOperation()),"malformed GroundTest boundary accepted or mutated IR");
  }
}
}
int main(int argc,char **argv){try{require(argc<=2,"usage: groundtest-test [helper.mlir]");MLIRContext ctx;
  ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();behavior(ctx,argc==2?argv[1]:"");rejection(ctx);return 0;
}catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}}

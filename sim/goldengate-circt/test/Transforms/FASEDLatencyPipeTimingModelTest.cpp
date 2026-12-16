// See LICENSE for license details.
#include "goldengate/FASEDLatencyPipeTimingModel.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/OwningOpRef.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/ADT/APSInt.h"
#include "llvm/ADT/DenseMap.h"
#include <functional>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
static void require(bool ok,StringRef why){if(!ok)throw std::runtime_error(why.str());}
static std::string print(Operation *op){std::string s;llvm::raw_string_ostream out(s);op->print(out);return s;}
static void checkBurstLengths(FModuleOp model) {
  llvm::DenseMap<Value,uint64_t> values;
  auto set=[&](StringRef name,uint64_t value){for(unsigned i=0;i<model.getNumPorts();++i)if(model.getPortName(i)==name){values[model.getArgument(i)]=value;return;}llvm_unreachable("burst input");};
  std::function<uint64_t(Value)> eval=[&](Value v)->uint64_t {
    if(values.count(v))return values.lookup(v);
    auto *op=v.getDefiningOp();
    if(auto c=dyn_cast_or_null<ConstantOp>(op))return c.getValue().getZExtValue();
    if(isa_and_nonnull<AndPrimOp>(op))return eval(op->getOperand(0))&eval(op->getOperand(1));
    if(isa_and_nonnull<OrPrimOp>(op))return eval(op->getOperand(0))|eval(op->getOperand(1));
    if(isa_and_nonnull<NotPrimOp>(op))return !eval(op->getOperand(0));
    if(isa_and_nonnull<LEQPrimOp>(op))return eval(op->getOperand(0))<=eval(op->getOperand(1));
    throw std::runtime_error("unexpected burst predicate operation");
  };
  for(auto ch:{"ar","aw"}) {
    std::string stem(ch);AssertOp found;
    for(auto assertion:model.getOps<AssertOp>())
      if(auto name=assertion->getAttrOfType<StringAttr>("name");name&&name.getValue()==stem+"BurstLength")found=assertion;
    require(bool(found),"missing original MemoryModelMonitor burst assertion");
    for(unsigned length=0;length<256;++length)for(unsigned flags=0;flags<16;++flags) {
      set(stem+"Len",length);set(stem+"Valid",flags&1);set(stem+"Ready",(flags>>1)&1);
      set("targetFire",(flags>>2)&1);set("reset",(flags>>3)&1);
      require(eval(found.getPredicate())==uint64_t(!(flags&1)||!(flags&2)||length<8),"burst acceptance predicate differs from original source");
      require(eval(found.getEnable())==uint64_t((flags&4)&&!(flags&8)),"burst diagnostic clock-enable/reset differs");
    }
  }
}
static OwningOpRef<ModuleOp> fixture(MLIRContext &ctx,unsigned addr,unsigned beats=8) {
  auto root=parseSourceString<ModuleOp>("module {firrtl.circuit \"Top\" {firrtl.module @Top() {} firrtl.module @GGFASEDTokenEngine() {} }}",&ctx);
  auto circuit=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
  auto key=b.getDictionaryAttr({b.getNamedAttr("axi4Widths",b.getDictionaryAttr({
      b.getNamedAttr("addrBits",b.getI32IntegerAttr(addr)),b.getNamedAttr("dataBits",b.getI32IntegerAttr(64)),
      b.getNamedAttr("idBits",b.getI32IntegerAttr(4))})),
      b.getNamedAttr("axi4Edge",b.getDictionaryAttr({b.getNamedAttr("maxReadTransfer",b.getI32IntegerAttr(beats)),
      b.getNamedAttr("maxWriteTransfer",b.getI32IntegerAttr(beats)),b.getNamedAttr("idReuse",b.getI32IntegerAttr(1)),
      b.getNamedAttr("maxFlight",b.getI32IntegerAttr(32))}))});
  for(auto m:circuit.getOps<FModuleOp>())if(m.getName()=="GGFASEDTokenEngine")m->setAttr("goldengate.bridgeConstructor",key);
  return root;
}
int main(int argc,char **argv) {
  try {
    MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();
    if(argc==5||argc==6) {
      unsigned addr=std::stoul(argv[2]),capacity=std::stoul(argv[3]);bool llc=std::stoul(argv[4]);
      auto root=fixture(ctx,addr,argc==6?std::stoul(argv[5]):8);auto circuit=*root->getOps<CircuitOp>().begin();FModuleOp model;std::string error;
      require(succeeded(goldengate::materializeFASEDLatencyPipeTimingModel(circuit,capacity,llc,model,error)),error);
      circuit.setName(model.getName());require(succeeded(verify(*root)),"invalid emitted timing model");
      std::error_code ec;llvm::raw_fd_ostream out(argv[1],ec);require(!ec,"cannot write timing model");root->print(out);out<<"\n";return 0;
    }
    require(argc==1,"usage: test [output.mlir addrBits capacity useLLC]");
    unsigned variants=0,rejections=0;
    for(unsigned addr:{32,35})for(unsigned capacity:{1,10,32})for(bool llc:{false,true}) {
      auto root=fixture(ctx,addr);auto circuit=*root->getOps<CircuitOp>().begin();auto original=*circuit.getOps<FModuleOp>().begin();
      auto beforeTop=print(original);FModuleOp model;std::string error;
      require(succeeded(goldengate::materializeFASEDLatencyPipeTimingModel(circuit,capacity,llc,model,error)),error);
      require(succeeded(verify(*root)),"invalid native LatencyPipe model");
      checkBurstLengths(model);
      require(beforeTop==print(original)&&circuit.getName()=="Top","materializer changed original top");
      unsigned cacheCount=0,releaseCount=0;
      model.walk([&](InstanceOp i){cacheCount+=i.getName()=="llc";releaseCount+=i.getName()=="release";});
      require(cacheCount==unsigned(llc)&&releaseCount==1,"wrong timing-model children");
      auto saved=print(root->getOperation());FModuleOp sentinel=model;
      require(failed(goldengate::materializeFASEDLatencyPipeTimingModel(circuit,capacity,llc,sentinel,error)),"duplicate accepted");
      require(saved==print(root->getOperation())&&sentinel==model,"duplicate mutated original IR or result");++rejections;
      for(unsigned invalid:{0,33}) {
        require(failed(goldengate::materializeFASEDLatencyPipeTimingModel(circuit,invalid,llc,sentinel,error)),"invalid capacity accepted");
        require(saved==print(root->getOperation())&&sentinel==model,"invalid capacity mutated original IR or result");++rejections;
      }
      ++variants;
    }
    for(bool external:{false,true})for(auto name:{"GGFASEDLLCMetadata","GGFASEDLLCMSHRTable","GGFASEDAXI4Releaser"}) {
      auto root=fixture(ctx,32);auto circuit=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);b.setInsertionPointToEnd(circuit.getBodyBlock());
      if(external)b.create<FExtModuleOp>(circuit.getLoc(),b.getStringAttr(name),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});
      else b.create<FModuleOp>(circuit.getLoc(),b.getStringAttr(name),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});
      auto before=print(root->getOperation());FModuleOp sentinel=*circuit.getOps<FModuleOp>().begin(),saved=sentinel;std::string error;
      require(failed(goldengate::materializeFASEDLatencyPipeTimingModel(circuit,10,true,sentinel,error)),"dependency collision accepted");
      require(before==print(root->getOperation())&&sentinel==saved,"dependency failure mutated original IR or result");++rejections;
    }
    llvm::outs()<<"LatencyPipe timing model: "<<variants<<" compositions, "<<rejections<<" atomic rejections; stateful RTL comparison required separately\n";
    return 0;
  }catch(const std::exception &e){llvm::errs()<<e.what()<<"\n";return 1;}
}

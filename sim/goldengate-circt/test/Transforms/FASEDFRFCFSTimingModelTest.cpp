// See LICENSE for license details.
#include "goldengate/FASEDFRFCFSTimingModel.h"
#include "goldengate/FASEDBankStateTracker.h"
#include "goldengate/FASEDRankStateTracker.h"
#include "goldengate/FASEDCollapsingBuffer.h"
#include "goldengate/FASEDFRFCFSCommandScheduler.h"
#include "goldengate/FASEDFRFCFSController.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/ADT/APSInt.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/Support/raw_ostream.h"
#include <functional>
#include <random>
#include <stdexcept>
#include <vector>
using namespace mlir;
using namespace circt::firrtl;

static void require(bool ok, StringRef text) {
  if (!ok)
    throw std::runtime_error(text.str());
}
static std::string print(Operation *op) {
  std::string text;
  llvm::raw_string_ostream os(text);
  op->print(os);
  return text;
}
static void checkWiringAndAssertions(FModuleOp model) {
  llvm::DenseMap<Value, Value> sources;
  llvm::DenseMap<Value, uint64_t> values;
  auto arg = [&](StringRef name) -> Value {
    for (unsigned i = 0; i < model.getNumPorts(); ++i)
      if (model.getPortName(i) == name)
        return model.getBodyBlock()->getArgument(i);
    llvm_unreachable("unknown model port");
  };
  for (auto con : model.getOps<StrictConnectOp>())
    sources[con.getDest()] = con.getSrc();
  unsigned children = 0;
  InstanceOp llc, dram, monitor, releaser;
  for (auto i : model.getOps<InstanceOp>()) {
    ++children;
    if (i.getName() == "llc")
      llc = i;
    if (i.getName() == "dram")
      dram = i;
    if (i.getName() == "monitor")
      monitor = i;
    if (i.getName() == "release")
      releaser = i;
  }
  require(children == 4 && llc && dram && monitor && releaser,
          "timing model must own LLC, controller, monitor and releaser");
  auto pin = [&](InstanceOp i, StringRef name) -> Value {
    for (unsigned p = 0; p < i.getNumResults(); ++p)
      if (i.getPortName(p) == name)
        return i.getResult(p);
    llvm_unreachable("unknown child port");
  };
  for (auto n : {"clock", "reset", "targetFire"})
    for (auto child : {llc, dram, monitor, releaser})
      require(sources.lookup(pin(child, n)) == arg(n),
              "clock/reset/fire wiring differs");
  for (auto n : {"pendingAWReq", "pendingWReq"})
    require(sources.lookup(pin(dram, n)) == pin(monitor, n),
            "controller must use native target pending counts");
  require(sources.lookup(pin(llc, "memRValid")) ==
              pin(dram, "completedReadValid"),
          "LLC must consume native backend completion");
  require(sources.lookup(pin(dram, "completedReadReady")) ==
              pin(llc, "memRReady"),
          "completion backpressure must return from native LLC");
  require(sources.lookup(pin(releaser, "nextReadValid")) ==
              pin(llc, "rRespValid"),
          "target responses must be released from native LLC");
  require(sources.lookup(pin(llc, "rRespReady")) ==
              pin(releaser, "nextReadReady"),
          "LLC must observe native response occupancy");
  require(sources.lookup(arg("targetCycle")) == pin(dram, "targetCycle"),
          "model must share one native target-cycle counter");

  std::function<uint64_t(Value)> eval = [&](Value v) -> uint64_t {
    if (values.count(v))
      return values.lookup(v);
    if (sources.count(v))
      return eval(sources.lookup(v));
    Operation *op = v.getDefiningOp();
    if (auto c = dyn_cast_or_null<ConstantOp>(op))
      return c.getValue().getZExtValue();
    if (isa_and_nonnull<AndPrimOp>(op))
      return eval(op->getOperand(0)) & eval(op->getOperand(1));
    if (isa_and_nonnull<OrPrimOp>(op))
      return eval(op->getOperand(0)) | eval(op->getOperand(1));
    if (isa_and_nonnull<NotPrimOp>(op))
      return !eval(op->getOperand(0));
    if (isa_and_nonnull<EQPrimOp>(op))
      return eval(op->getOperand(0)) == eval(op->getOperand(1));
    if (isa_and_nonnull<LEQPrimOp>(op))
      return eval(op->getOperand(0)) <= eval(op->getOperand(1));
    if (isa_and_nonnull<LTPrimOp>(op))
      return eval(op->getOperand(0)) < eval(op->getOperand(1));
    throw std::runtime_error("unsupported protocol predicate operation");
  };
  std::mt19937_64 rng(0x50524f544f);
  for (unsigned j = 0; j < 5000; ++j) {
    values.clear();
    bool fire = rng() & 1, reset = rng() & 1;
    values[arg("targetFire")] = fire;
    values[arg("reset")] = reset;
    unsigned a = 0;
    for (auto ch : {"ar", "aw"}) {
      std::string stem(ch);
      bool valid = rng() & 1, ready = rng() & 1;
      uint64_t length = rng() % 256, burst = rng() % 4;
      if (j % 5 == 0)
        length = 0;
      values[arg(stem + "Valid")] = valid;
      values[arg(stem + "Ready")] = ready;
      values[arg(stem + "Len")] = length;
      values[arg(stem + "Burst")] = burst;
      SmallVector<bool> expected{!valid || burst == 1 ||
                                     (burst == 0 && length == 0),
                                 !(valid && ready) || length < 8};
      unsigned k = 0;
      for (auto assertion : model.getOps<AssertOp>()) {
        if (k >= a && k < a + 2) {
          require(eval(assertion.getEnable()) == (fire && !reset),
                  "protocol assertion gating changed");
          require(bool(eval(assertion.getPredicate())) == expected[k - a],
                  "protocol assertion predicate changed");
        }
        ++k;
      }
      require(k == 4, "missing burst protocol/length diagnostics");
      a += 2;
    }
  }
}
static OwningOpRef<ModuleOp> organizationFixture(MLIRContext &ctx, unsigned size,
                                                StringRef profile, unsigned capacity,
                                                unsigned guestBits=37) {
  auto root=parseSourceString<ModuleOp>(
      "module { firrtl.circuit \"Top\" { firrtl.module @Top() {} } }",&ctx);
  auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
  c->setAttr("goldengate.fasedDRAMSizeBits",b.getI32IntegerAttr(size));
  c->setAttr("goldengate.fasedDRAMProfile",b.getStringAttr(profile));
  auto key=b.getDictionaryAttr({
      b.getNamedAttr("axi4Widths",b.getDictionaryAttr({
          b.getNamedAttr("addrBits",b.getI32IntegerAttr(guestBits)),
          b.getNamedAttr("dataBits",b.getI32IntegerAttr(64)),
          b.getNamedAttr("idBits",b.getI32IntegerAttr(4))})),
      b.getNamedAttr("axi4Edge",b.getDictionaryAttr({
          b.getNamedAttr("maxFlight",b.getI32IntegerAttr(capacity)),
          b.getNamedAttr("maxReadTransfer",b.getI32IntegerAttr(8)),
          b.getNamedAttr("maxWriteTransfer",b.getI32IntegerAttr(8)),
          b.getNamedAttr("idReuse",b.getI32IntegerAttr(1))}))});
  c->setAttr("rawAnnotations",b.getArrayAttr({b.getDictionaryAttr({
      b.getNamedAttr("widgetClass",b.getStringAttr("midas.models.FASEDMemoryTimingModel")),
      b.getNamedAttr("widgetConstructorKey",key)})}));
  return root;
}
static void checkOrganizations(MLIRContext &ctx) {
  for(unsigned size:{33u,34u,36u})
    for(StringRef profile:{"fcfs","fcfs-llc","frfcfs","frfcfs-llc"})
      for(unsigned guestBits:{24u,37u}) {
        auto root=organizationFixture(ctx,size,profile,4,guestBits);
        auto c=*root->getOps<CircuitOp>().begin();FModuleOp helper;std::string error;
        require(succeeded(goldengate::materializeFASEDFRFCFSTimingModel(c,4,helper,error)),error);
        require(succeeded(verify(*root)),"invalid organization/guest-width composition");
        unsigned fields=0;
        for(auto m:c.getOps<FModuleOp>())
          for(auto p:m.getPorts())
            if(p.getName()=="cmdRow"||p.getName()=="openRow"||p.getName()=="rowAddrMask") {
              require(p.type==UIntType::get(&ctx,size-8,false),"DDR row field did not follow source organization");
              ++fields;
            }
        require(fields>=6,"row fields were omitted from composed pipeline");
      }
  OpBuilder b(&ctx);unsigned rejected=0;
  for(auto value:SmallVector<Attribute>{b.getStringAttr("33"),b.getBoolAttr(true),
      b.getI32IntegerAttr(-1),b.getI32IntegerAttr(0),b.getI32IntegerAttr(32),
      b.getI32IntegerAttr(35),b.getI32IntegerAttr(37),b.getI32IntegerAttr(63),
      b.getIntegerAttr(b.getIntegerType(128),APInt(128,33))})
    for(auto create:std::vector<std::function<LogicalResult(CircuitOp,FModuleOp&,std::string&)>>{
        goldengate::materializeFASEDBankStateTracker,goldengate::materializeFASEDRankStateTracker,
        goldengate::materializeFASEDCollapsingBuffer,goldengate::materializeFASEDFRFCFSCommandScheduler,
        [](CircuitOp c,FModuleOp &m,std::string &e){return goldengate::materializeFASEDFRFCFSController(c,4,m,e);},
        [](CircuitOp c,FModuleOp &m,std::string &e){return goldengate::materializeFASEDFRFCFSTimingModel(c,4,m,e);}}) {
      auto root=organizationFixture(ctx,34,"frfcfs-llc",4);auto c=*root->getOps<CircuitOp>().begin();
      c->setAttr("goldengate.fasedDRAMSizeBits",value);auto before=print(root->getOperation());
      FModuleOp sentinel=*c.getOps<FModuleOp>().begin(),saved=sentinel;std::string error;
      require(failed(create(c,sentinel,error))&&!error.empty(),"malformed DRAM organization accepted");
      require(before==print(root->getOperation())&&sentinel==saved,"invalid organization mutated IR/result");
      ++rejected;
    }
  llvm::outs()<<"DDR organizations: 24 scheduler/LLC/guest-width compositions, "<<rejected<<" atomic attribute rejections\n";
}
int main(int argc, char **argv) {
  try {
    if ((argc==6||argc==7)&&StringRef(argv[1])=="--organization") {
      MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();
      unsigned size=std::stoul(argv[3]),capacity=std::stoul(argv[5]);StringRef profile(argv[4]);
      require((size==33||size==34||size==36)&&capacity>0&&capacity<=32,"invalid organization fixture parameters");
      require(profile=="fcfs"||profile=="fcfs-llc"||profile=="frfcfs"||profile=="frfcfs-llc","invalid organization profile");
      auto root=organizationFixture(ctx,size,profile,capacity,argc==7?std::stoul(argv[6]):37);
      auto c=*root->getOps<CircuitOp>().begin();FModuleOp helper;std::string error;
      require(succeeded(goldengate::materializeFASEDFRFCFSTimingModel(c,capacity,helper,error)),error);
      require(succeeded(verify(*root)),"invalid organization fixture");c.setName(helper.getName());
      // The synthetic constructor has served its purpose; it is not an
      // importer annotation for firtool to consume in this standalone fixture.
      c->removeAttr("rawAnnotations");
      std::error_code ec;llvm::raw_fd_ostream out(argv[2],ec);require(!ec,"fixture output failed");root->print(out);out<<"\n";
      return 0;
    }
    require(argc == 1 || argc == 3, "usage: test [10|20 output.mlir]");
    unsigned selected = argc == 3 ? std::stoul(argv[1]) : 0;
    require(!selected || selected == 10 || selected == 20,
            "unsupported selected capacity");
    MLIRContext ctx;
    ctx.loadDialect<FIRRTLDialect, circt::hw::HWDialect>();
    if(argc==1)checkOrganizations(ctx);
    for (unsigned capacity : {10, 20}) {
      if (selected && capacity != selected)
        continue;
      auto root = parseSourceString<ModuleOp>(
          "module { firrtl.circuit \"Top\" { firrtl.module @Top() {} } }",
          &ctx);
      auto circuit = *root->getOps<CircuitOp>().begin();
      auto top = *circuit.getOps<FModuleOp>().begin();
      auto original = print(top);
      FModuleOp helper;
      std::string error;
      require(succeeded(goldengate::materializeFASEDFRFCFSTimingModel(
                  circuit, capacity, helper, error)),
              error);
      require(succeeded(verify(*root)), "invalid composed timing model IR");
      require(print(top) == original && circuit.getName() == "Top",
              "original top changed");
      checkWiringAndAssertions(helper);
      auto saved = print(root->getOperation());
      auto sentinel = helper;
      require(failed(goldengate::materializeFASEDFRFCFSTimingModel(
                  circuit, capacity, sentinel, error)),
              "duplicate accepted");
      require(saved == print(root->getOperation()) && sentinel == helper,
              "duplicate changed circuit/result");
      require(failed(goldengate::materializeFASEDFRFCFSTimingModel(
                  circuit, 33, sentinel, error)),
              "unsupported capacity accepted");
      require(saved == print(root->getOperation()),
              "invalid capacity changed circuit");
      for (auto child : circuit.getOps<FModuleOp>()) {
        if (child == top)
          continue;
        for (bool external : {false, true}) {
          std::string text =
              "module { firrtl.circuit \"Top\" { firrtl.module @Top() {} ";
          text += external ? "firrtl.extmodule @" : "firrtl.module @";
          text += child.getName().str();
          text += external ? "() } }" : "() {} } }";
          auto collision = parseSourceString<ModuleOp>(text, &ctx);
          auto c = *collision->getOps<CircuitOp>().begin();
          auto before = print(collision->getOperation());
          require(failed(goldengate::materializeFASEDFRFCFSTimingModel(
                      c, capacity, sentinel, error)),
                  "dependency collision accepted");
          require(before == print(collision->getOperation()) &&
                      sentinel == helper,
                  "dependency failure partially mutated circuit/result");
        }
      }
      if (argc == 3) {
        circuit.setName(helper.getName());
        std::error_code ec;
        llvm::raw_fd_ostream os(argv[2], ec);
        require(!ec, "output failed");
        root->print(os);
        os << "\n";
      }
    }
    llvm::outs()
        << "FRFCFS timing model: both capacities, native feedback composition, "
           "10000 protocol vectors and atomic dependencies\n";
    return 0;
  } catch (const std::exception &e) {
    llvm::errs() << e.what() << "\n";
    return 1;
  }
}

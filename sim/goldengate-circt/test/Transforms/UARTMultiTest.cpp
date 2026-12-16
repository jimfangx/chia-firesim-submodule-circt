// See LICENSE for license details.
#include "goldengate/UARTSerialEngine.h"
#include "goldengate/ClockBridgeControl.h"
#include "goldengate/AnnotationClasses.h"
#include "goldengate/TargetUtils.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/raw_ostream.h"
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
static void require(bool ok, const std::string &s) { if (!ok) throw std::runtime_error(s); }
static std::string dump(Operation *op) { std::string s; llvm::raw_string_ostream out(s); op->print(out); return s; }
static FModuleOp named(CircuitOp c, StringRef name) {
  for (auto m : c.getOps<FModuleOp>()) if (m.getName() == name) return m;
  throw std::runtime_error("missing " + name.str());
}
static OwningOpRef<ModuleOp> fixture(MLIRContext &ctx, unsigned count) {
  std::string token = "!firrtl.bundle<ready flip: uint<1>, valid: uint<1>, bits: uint<1>>";
  std::string text = "module { firrtl.circuit \"GGResetPulseBridgeControlWrapper\" { firrtl.module @GGResetPulseBridgeControlWrapper(in %hostClock: !firrtl.clock, in %hostReset: !firrtl.uint<1>";
  for (unsigned i = 0; i < count; ++i) {
    auto n = std::to_string(i);
    text += ", out %resetTokens_" + n + ": " + token + ", out %txTokens_" + n + ": " + token +
        ", in %rxTokens_" + n + ": " + token + ", in %drive_reset_" + n + ": " + token +
        ", in %drive_tx_" + n + ": " + token + ", out %observe_rx_" + n + ": " + token;
  }
  text += ") {";
  for (unsigned i = 0; i < count; ++i) {
    auto n = std::to_string(i);
    text += " firrtl.connect %resetTokens_" + n + ", %drive_reset_" + n + " : " + token + ", " + token +
        " firrtl.connect %txTokens_" + n + ", %drive_tx_" + n + " : " + token + ", " + token +
        " firrtl.connect %observe_rx_" + n + ", %rxTokens_" + n + " : " + token + ", " + token;
  }
  text += "} } }";
  auto root = parseSourceString<ModuleOp>(text, &ctx); require(bool(root), "multi-UART fixture parse");
  auto c = *root->getOps<CircuitOp>().begin(); OpBuilder b(&ctx); SmallVector<Attribute> annotations;
  const StringRef locals[]{"reset", "uart_txd", "uart_rxd"}, names[]{"resetTokens_", "txTokens_", "rxTokens_"};
  for (unsigned i = 0; i < count; ++i) {
    NamedAttrList mapping;
    for (unsigned j = 0; j < 3; ++j) {
      auto global = "ep_" + std::to_string(i) + "_" + locals[j].str(); mapping.set(locals[j], b.getStringAttr(global));
      annotations.push_back(b.getDictionaryAttr({
          b.getNamedAttr("class", b.getStringAttr(goldengate::AnnotationClasses::ChannelConnection)),
          b.getNamedAttr("globalName", b.getStringAttr(global)),
          b.getNamedAttr("clock", b.getStringAttr("~GGResetPulseBridgeControlWrapper|GGResetPulseBridgeControlWrapper>hostClock")),
          b.getNamedAttr("channelInfo", b.getDictionaryAttr({
              b.getNamedAttr("class", b.getStringAttr(goldengate::AnnotationClasses::PipeChannel)), b.getNamedAttr("latency", b.getI32IntegerAttr(1))})),
          b.getNamedAttr(j == 2 ? "sinks" : "sources", b.getArrayAttr({b.getStringAttr(
              "~GGResetPulseBridgeControlWrapper|GGResetPulseBridgeControlWrapper>" + names[j].str() + std::to_string(i) + ".bits")}))}));
    }
    annotations.push_back(b.getDictionaryAttr({
        b.getNamedAttr("class", b.getStringAttr(goldengate::AnnotationClasses::BridgeIO)),
        b.getNamedAttr("widgetClass", b.getStringAttr("firechip.goldengateimplementations.UARTBridgeModule")),
        b.getNamedAttr("target", b.getStringAttr("~Original|Original>ep_" + std::to_string(i))),
        b.getNamedAttr("channelMapping", mapping.getDictionary(&ctx)),
        b.getNamedAttr("widgetConstructorKey", b.getDictionaryAttr({
            b.getNamedAttr("class", b.getStringAttr("firechip.bridgeinterfaces.UARTKey")),
            b.getNamedAttr("div", b.getI32IntegerAttr(i + 1))}))}));
  }
  c->setAttr("rawAnnotations", b.getArrayAttr(annotations)); return root;
}
static void materialize(CircuitOp c) {
  std::string error;
  require(succeeded(goldengate::addUARTSerialEngine(c, error)), error);
  require(succeeded(goldengate::addUARTByteQueues(c, error)), error);
  require(succeeded(goldengate::addUARTMMIOBank(c, error)), error);
  require(succeeded(goldengate::mapUARTBridgeControl(c, 32, 12, error)), error);
}
int main(int argc, char **argv) {
  try {
    MLIRContext ctx; ctx.loadDialect<FIRRTLDialect, circt::hw::HWDialect>();
    for (unsigned count : {1, 2, 4, 8}) {
      auto root = fixture(ctx, count); auto c = *root->getOps<CircuitOp>().begin(); materialize(c);
      require(succeeded(verify(*root)), "multi-UART IR invalid");
      auto top = named(c, "GGUARTBridgeControlWrapper"); std::string error;
      for (unsigned i = 0; i < count; ++i) {
        auto engine = named(c, goldengate::indexedUARTName("GGUARTSerialEngine", i));
        require(engine->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor").getAs<IntegerAttr>("div").getInt() == i + 1, "baud constructor reordered");
        named(c, goldengate::indexedUARTName("GGUARTByteQueue128", i));
        named(c, goldengate::indexedUARTName("GGUARTMMIOBank", i));
        require(succeeded(goldengate::validateUARTControlRoute(c, top, i, count, error)), error);
      }
      if (count > 1) {
        auto broken = cast<CircuitOp>(c->clone()); auto bt = named(broken, "GGUARTBridgeControlWrapper");
        auto adapter = named(broken, goldengate::indexedUARTName("GGUARTMCRFile", count - 1));
        for (auto instance : bt.getOps<InstanceOp>()) if (instance.getModuleName() == adapter.getName()) instance.setNameAttr(StringAttr::get(&ctx, "wrongUART"));
        require(failed(goldengate::validateUARTControlRoute(broken, bt, count - 1, count, error)), "detached UART route accepted"); broken.erase();
      }
    }
    for (unsigned bad = 0; bad < 3; ++bad) {
      auto root = fixture(ctx, 4); auto c = *root->getOps<CircuitOp>().begin(); OpBuilder b(&ctx);
      auto raw = c->getAttrOfType<ArrayAttr>("rawAnnotations"); SmallVector<Attribute> changed(raw.begin(), raw.end());
      if (bad == 0) { NamedAttrList bridge(cast<DictionaryAttr>(changed.back())); NamedAttrList key(cast<DictionaryAttr>(bridge.get("widgetConstructorKey"))); key.set("div", b.getI32IntegerAttr(0)); bridge.set("widgetConstructorKey", key.getDictionary(&ctx)); changed.back() = bridge.getDictionary(&ctx); }
      if (bad == 1) { NamedAttrList channel(cast<DictionaryAttr>(changed[12])); channel.set("sources", cast<DictionaryAttr>(changed[0]).get("sources")); changed[12] = channel.getDictionary(&ctx); }
      c->setAttr("rawAnnotations", b.getArrayAttr(changed)); if (bad == 2) c->setAttr("goldengate.uartEnabled", b.getStringAttr("true"));
      auto before = dump(*root); std::string error;
      require(failed(goldengate::addUARTSerialEngine(c, error)) && before == dump(*root), "invalid final UART mutated IR");
    }
    for (unsigned stage = 0; stage < 3; ++stage) {
      auto root = fixture(ctx, 4); auto c = *root->getOps<CircuitOp>().begin(); std::string error;
      require(succeeded(goldengate::addUARTSerialEngine(c, error)), error);
      if (stage > 0) require(succeeded(goldengate::addUARTByteQueues(c, error)), error);
      if (stage > 1) require(succeeded(goldengate::addUARTMMIOBank(c, error)), error);
      auto top = named(c, c.getName()); OpBuilder b(&ctx);
      auto missing = goldengate::indexedUARTName(stage == 0 ? "uart_fifoReset" : stage == 1 ? "uart_rx" : "uartBridge_mcr", 3);
      SmallVector<Attribute> names(top.getPortNames().begin(), top.getPortNames().end());
      bool changed = false;
      for (auto &name : names) if (cast<StringAttr>(name).getValue() == missing) { name = b.getStringAttr("missingLastUART"); changed = true; }
      require(changed, "missing late-bound test port"); top.setPortNames(names);
      auto before = dump(*root);
      auto result = stage == 0 ? goldengate::addUARTByteQueues(c, error) : stage == 1 ?
          goldengate::addUARTMMIOBank(c, error) : goldengate::mapUARTBridgeControl(c, 32, 12, error);
      require(failed(result) && !error.empty() && before == dump(*root), "late malformed UART partially materialized");
    }
    if (argc == 3) {
      auto count = unsigned(std::stoul(argv[2])); require(count > 0 && count <= 8, "fixture export count");
      auto root = fixture(ctx, count); auto c = *root->getOps<CircuitOp>().begin(); materialize(c);
      c->removeAttr("rawAnnotations");
      std::error_code error; llvm::raw_fd_ostream out(argv[1], error); require(!error, error.message()); root->print(out);
    }
    llvm::outs() << "Multi-UART: 1/2/4/8 independent constructors, queues, banks, control routes and atomic rejection passed\n";
    return 0;
  } catch (const std::exception &e) { llvm::errs() << e.what() << '\n'; return 1; }
}

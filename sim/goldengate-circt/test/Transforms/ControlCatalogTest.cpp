// See LICENSE for license details.
#include "goldengate/ControlCatalog.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include <stdexcept>

using namespace mlir;
using namespace circt::firrtl;

static void check(bool ok, const std::string &message) {
  if (!ok) throw std::runtime_error(message);
}
static std::string dump(Operation *op) {
  std::string text;
  llvm::raw_string_ostream out(text);
  op->print(out, OpPrintingFlags().useLocalScope().assumeVerified());
  return text;
}
static OwningOpRef<ModuleOp> fixture(MLIRContext &ctx, StringRef name) {
  OpBuilder b(&ctx);
  auto loc = UnknownLoc::get(&ctx);
  OwningOpRef<ModuleOp> root = ModuleOp::create(loc);
  b.setInsertionPointToStart(root->getBody());
  auto c = b.create<CircuitOp>(loc, b.getStringAttr(name));
  b.setInsertionPointToEnd(c.getBodyBlock());
  b.create<FModuleOp>(loc, b.getStringAttr(name),
      ConventionAttr::get(&ctx, Convention::Internal), ArrayRef<PortInfo>{});
  auto bit = UIntType::get(&ctx, 1);
  SmallVector<PortInfo> ports{{b.getStringAttr("out"), bit, Direction::Out}};
  auto child = b.create<FModuleOp>(loc, b.getStringAttr("Child"),
      ConventionAttr::get(&ctx, Convention::Internal), ports);
  b.setInsertionPointToStart(child.getBodyBlock());
  auto value = b.create<ConstantOp>(loc, bit, APInt(1, 1));
  b.create<StrictConnectOp>(loc, child.getArgument(0), value.getResult());
  b.setInsertionPointToEnd(c.getBodyBlock());
  auto bank = b.create<FModuleOp>(loc, b.getStringAttr("Bank"),
      ConventionAttr::get(&ctx, Convention::Internal), ports);
  b.setInsertionPointToStart(bank.getBodyBlock());
  auto instance = b.create<InstanceOp>(loc, child, "child");
  b.create<StrictConnectOp>(loc, bank.getArgument(0), instance.getResult(0));
  check(succeeded(verify(*root)), "invalid catalog fixture");
  return root;
}
int main() {
  try {
    MLIRContext ctx;
    ctx.loadDialect<FIRRTLDialect, circt::hw::HWDialect>();
    unsigned positives = 0, negatives = 0;
    for (bool parseSource : {false, true}) {
      auto source = fixture(ctx, "Source");
      auto destination = fixture(ctx, "Destination");
      auto &selected = parseSource ? source : destination;
      selected = parseSourceString<ModuleOp>(dump(*selected), &ctx);
      check(bool(selected), "catalog round trip did not parse");
      auto src = *source->getOps<CircuitOp>().begin();
      auto dst = *destination->getOps<CircuitOp>().begin();
      auto beforeSource = dump(*source), beforeDestination = dump(*destination);
      std::string error;
      auto result = goldengate::importControlCatalog(dst, src, {"Bank"}, error);
      check(succeeded(result), "shared parsed/native definition: " + error);
      check(dump(*source) == beforeSource && dump(*destination) == beforeDestination,
            "sharing equivalent definitions changed source or destination");
      ++positives;
      // A matching bank instance symbol cannot authorize different child RTL.
      ConstantOp constant;
      for (auto m : src.getOps<FModuleOp>()) if (m.getName() == "Child")
        constant = *m.getOps<ConstantOp>().begin();
      check(bool(constant), "catalog child constant is missing");
      OpBuilder b(&ctx);
      auto valueType = cast<IntegerAttr>(constant->getAttr("value")).getType();
      constant->setAttr("value", b.getIntegerAttr(valueType, 0));
      beforeSource = dump(*source);
      error.clear();
      result = goldengate::importControlCatalog(dst, src, {"Bank"}, error);
      check(failed(result) && !error.empty(), "changed shared child was accepted");
      check(dump(*source) == beforeSource && dump(*destination) == beforeDestination,
            "failed shared-child import modified a circuit");
      check(succeeded(verify(*source)) && succeeded(verify(*destination)),
            "catalog rejection fixtures are not valid FIRRTL");
      ++negatives;
    }
    llvm::outs() << "{\"passed\":true,\"parsed_native_directions\":" << positives
                 << ",\"changed_child_rejections\":" << negatives << "}\n";
    return 0;
  } catch (const std::exception &e) {
    llvm::errs() << e.what() << '\n';
    return 1;
  }
}

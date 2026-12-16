// See LICENSE for license details.
#include "goldengate/CospikeTokenEngine.h"
#include "goldengate/CospikeConfig.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/raw_ostream.h"
#include <array>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool pass, llvm::StringRef message) {
  if (!pass) throw std::runtime_error(message.str());
}
DictionaryAttr constructor(OpBuilder &b, unsigned retire, unsigned pc,
    unsigned insn, unsigned cause, unsigned tval, int wdata) {
  NamedAttrList widths;
  for (auto entry : {std::pair<llvm::StringRef, unsigned>{"retireWidth", retire},
                    {"iaddrWidth", pc}, {"insnWidth", insn},
                    {"causeWidth", cause}, {"tvalWidth", tval}})
    widths.set(entry.first, b.getI64IntegerAttr(entry.second));
  widths.set("wdataWidth", wdata < 0 ? Attribute(b.getUnitAttr()) : Attribute(b.getI64IntegerAttr(wdata)));
  return b.getDictionaryAttr({
      b.getNamedAttr("class", b.getStringAttr("firechip.bridgeinterfaces.CospikeBridgeParams")),
      b.getNamedAttr("widths", widths.getDictionary(b.getContext())),
      b.getNamedAttr("hartid", b.getI64IntegerAttr(0)),
      b.getNamedAttr("cfg", b.getDictionaryAttr({b.getNamedAttr("isa", b.getStringAttr("rv64gc"))}))});
}
OwningOpRef<ModuleOp> build(MLIRContext &ctx, DictionaryAttr key) {
  auto root = parseSourceString<ModuleOp>(R"(module { firrtl.circuit "GGCospikeTokenEngine" {
    firrtl.module @GGCospikeTokenEngine() {}
  } })", &ctx);
  require(bool(root), "failed fixture parse");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto placeholder = *circuit.getOps<FModuleOp>().begin();
  OwningOpRef<FModuleOp> engine;
  std::string error;
  require(succeeded(goldengate::buildCospikeTokenEngine(ctx, circuit.getLoc(), key,
      "GGCospikeTokenEngine", engine, error)), error);
  placeholder.erase();
  circuit.getBodyBlock()->getOperations().push_back(engine.release());
  require(succeeded(verify(*root)), "invalid generated Cospike FIRRTL");
  auto module = *circuit.getOps<FModuleOp>().begin();
  require(module->getAttr("goldengate.bridgeConstructor") == key, "constructor identity lost");
  require(std::distance(module.getOps<RegResetOp>().begin(), module.getOps<RegResetOp>().end()) == 1,
      "source requires exactly one reset counter");
  require(module.getOps<RegOp>().empty(), "unexpected unreset state");
  return root;
}
}
int main(int argc, char **argv) {
  try {
    MLIRContext ctx;
    ctx.loadDialect<FIRRTLDialect, circt::hw::HWDialect>();
    OpBuilder b(&ctx);
    if (argc == 9 && llvm::StringRef(argv[1]) == "--emit") {
      auto key = constructor(b, std::stoul(argv[3]), std::stoul(argv[4]), std::stoul(argv[5]),
          std::stoul(argv[6]), std::stoul(argv[7]), std::stoi(argv[8]));
      auto root = build(ctx, key);
      std::error_code error;
      llvm::raw_fd_ostream stream(argv[2], error);
      require(!error, "cannot open output MLIR");
      root->print(stream); stream << '\n';
      return 0;
    }
    require(argc == 1, "expected --emit output.mlir retire pc insn cause tval wdata-or-minus-one");
    // Real CPU shapes plus non-byte widths, multiple records per beat, a
    // partial last arm, and enough arms to exercise a wider selector.
    for (auto shape : {std::array<int, 6>{3, 40, 32, 64, 40, 64},
                       {1, 39, 31, 63, 39, -1}, {5, 32, 32, 32, 32, -1},
                       {9, 39, 31, 63, 39, 63}, {17, 40, 32, 64, 40, 64},
                       {5, 8, 8, 8, 8, -1}, {2, 40, 32, 0, 40, 64}})
      build(ctx, constructor(b, shape[0], shape[1], shape[2], shape[3], shape[4], shape[5]));
    auto good = constructor(b, 3, 40, 32, 64, 40, 64);
    SmallVector<DictionaryAttr> bad;
    NamedAttrList invalidClass(good); invalidClass.set("class", b.getStringAttr("test.WrongBridge"));
    bad.push_back(invalidClass.getDictionary(&ctx));
    for (auto entry : {std::pair<llvm::StringRef, int64_t>{"retireWidth", 0},
                       {"retireWidth", -1}, {"iaddrWidth", -1}, {"iaddrWidth", 1024},
                       {"wdataWidth", -1}, {"tvalWidth", -1}}) {
      NamedAttrList widths(good.getAs<DictionaryAttr>("widths"));
      widths.set(entry.first, b.getI64IntegerAttr(entry.second));
      NamedAttrList key(good); key.set("widths", widths.getDictionary(&ctx));
      bad.push_back(key.getDictionary(&ctx));
    }
    // Source require failures: exactly full records and three records rounded
    // to 176 bits each. These must not be "fixed" by changing the layout.
    bad.push_back(constructor(b, 3, 32, 32, 96, 40, -1));
    bad.push_back(constructor(b, 3, 16, 24, 32, 40, -1));
    OwningOpRef<FModuleOp> previous;
    std::string error;
    require(succeeded(goldengate::buildCospikeTokenEngine(ctx, b.getUnknownLoc(), good,
        "preserved", previous, error)), error);
    auto *identity = previous->getOperation();
    for (auto key : bad) {
      require(failed(goldengate::buildCospikeTokenEngine(ctx, b.getUnknownLoc(), key,
          "rejected", previous, error)), "invalid constructor accepted");
      require(previous->getOperation() == identity, "rejection changed the caller's result");
    }
    require(failed(goldengate::buildCospikeTokenEngine(ctx, b.getUnknownLoc(), good,
        "", previous, error)) && previous->getOperation() == identity, "empty name was not atomic");
    llvm::outs() << "PASS seven source Cospike layouts and ten atomic invalid-constructor/name rejections\n";
    return 0;
  } catch (const std::exception &error) {
    llvm::errs() << "FAIL " << error.what() << '\n';
    return 1;
  }
}

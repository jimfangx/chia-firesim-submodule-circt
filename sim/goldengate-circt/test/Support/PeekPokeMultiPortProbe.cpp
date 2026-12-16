// See LICENSE for license details.
// Export the canonical standalone engine for an actual serialized constructor.
#include "goldengate/PeekPokeMultiPort.h"
#include "goldengate/FIRRTLModuleEquivalence.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/raw_ostream.h"
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
Attribute convert(const llvm::json::Value &value, OpBuilder &builder) {
  if (auto text = value.getAsString()) return builder.getStringAttr(*text);
  if (auto integer = value.getAsInteger()) return builder.getI64IntegerAttr(*integer);
  if (auto array = value.getAsArray()) {
    SmallVector<Attribute> values; for (auto &entry : *array) values.push_back(convert(entry, builder));
    return builder.getArrayAttr(values);
  }
  if (auto object = value.getAsObject()) {
    NamedAttrList values;
    for (auto &entry : *object) values.set(entry.first.str(), convert(entry.second, builder));
    return values.getDictionary(builder.getContext());
  }
  throw std::runtime_error("unsupported constructor JSON value");
}
int main(int argc, char **argv) {
  try {
    if (argc < 3 || argc > 5)
      throw std::runtime_error("constructor JSON, output MLIR, optional actual graph and preceding graph");
    auto input = llvm::MemoryBuffer::getFile(argv[1]);
    if (!input) throw std::runtime_error("cannot open constructor JSON");
    auto json = llvm::json::parse(input.get()->getBuffer());
    if (!json) throw std::runtime_error(llvm::toString(json.takeError()));
    MLIRContext context; context.loadDialect<FIRRTLDialect, circt::hw::HWDialect>();
    OpBuilder builder(&context);
    NamedAttrList key(cast<DictionaryAttr>(convert(*json, builder)));
    key.set("class", builder.getStringAttr("firesim.lib.bridges.PeekPokeKey"));
    goldengate::detail::PeekPokeLayout layout; std::string error;
    if (failed(goldengate::detail::parsePeekPokeLayout(key.getDictionary(&context), layout, error)))
      throw std::runtime_error(error);
    OwningOpRef<ModuleOp> root = ModuleOp::create(builder.getUnknownLoc());
    builder.setInsertionPointToStart(root->getBody());
    auto circuit = builder.create<CircuitOp>(builder.getUnknownLoc(), builder.getStringAttr("GGPeekPokeCycleEngine"));
    auto expected = goldengate::detail::buildMultiPortPeekPokeEngine(circuit, layout);
    if (failed(verify(*root))) throw std::runtime_error("invalid engine IR");
    if (argc >= 4) {
      auto actualRoot = parseSourceFile<ModuleOp>(argv[3], &context);
      if (!actualRoot) throw std::runtime_error("actual graph parse failed");
      auto actual = *actualRoot->getOps<CircuitOp>().begin();
      FModuleOp engine;
      for (auto module : actual.getOps<FModuleOp>()) if (module.getName() == expected.getName()) engine = module;
      if (!engine || !goldengate::haveEquivalentFIRRTLModuleDefinitions(engine, expected))
        throw std::runtime_error("actual installed engine differs from canonical exported definition");
      unsigned preserved = 0;
      if (argc == 5) {
        auto previousRoot = parseSourceFile<ModuleOp>(argv[4], &context);
        if (!previousRoot) throw std::runtime_error("preceding graph parse failed");
        auto previous = *previousRoot->getOps<CircuitOp>().begin();
        llvm::StringMap<FModuleOp> modules;
        for (auto module : actual.getOps<FModuleOp>()) modules[module.getName()] = module;
        for (auto module : previous.getOps<FModuleOp>()) {
          auto next = modules.lookup(module.getName());
          if (!next || !goldengate::haveEquivalentFIRRTLModuleDefinitions(next, module))
            throw std::runtime_error("caller module definition changed: " + module.getName().str());
          ++preserved;
        }
      }
      llvm::outs() << "Actual engine canonical; caller modules preserved=" << preserved << '\n';
    }
    std::error_code ec; llvm::raw_fd_ostream output(argv[2], ec);
    if (ec) throw std::runtime_error(ec.message());
    root->print(output); output << '\n';
    return 0;
  } catch (const std::exception &error) { llvm::errs() << error.what() << '\n'; return 1; }
}

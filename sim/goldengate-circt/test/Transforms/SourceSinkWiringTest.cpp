// See LICENSE for license details.
#include "goldengate/LowerTypes.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include <stdexcept>

using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool ok, const std::string &why) {
  if (!ok) throw std::runtime_error(why);
}
std::string dump(Operation *op) {
  std::string text; llvm::raw_string_ostream os(text); op->print(os); return text;
}
const char *fixture = R"mlir(module {
  firrtl.circuit "Top" attributes {rawAnnotations = []} {
    firrtl.module private @Source(in %x: !firrtl.uint<774>) {
      %payload = firrtl.wire : !firrtl.uint<774>
      firrtl.strictconnect %payload, %x : !firrtl.uint<774>
    }
    firrtl.module private @Sink(out %y: !firrtl.uint<774>) {
      %response = firrtl.wire : !firrtl.uint<774>
      %responseEnable = firrtl.wire : !firrtl.uint<1>
      %wide = firrtl.wire : !firrtl.uint<774>
      %zero = firrtl.constant 0 : !firrtl.uint<774>
      firrtl.strictconnect %wide, %zero : !firrtl.uint<774>
      %selected = firrtl.mux(%responseEnable, %response, %zero) : (!firrtl.uint<1>, !firrtl.uint<774>, !firrtl.uint<774>) -> !firrtl.uint<774>
      firrtl.strictconnect %y, %selected : !firrtl.uint<774>
    }
    firrtl.module @Top(in %x: !firrtl.uint<774>, in %enable: !firrtl.uint<1>,
                       out %resultA: !firrtl.uint<774>, out %resultB: !firrtl.uint<774>) {
      %s_x = firrtl.instance s @Source(in x: !firrtl.uint<774>)
      %a_y = firrtl.instance a @Sink(out y: !firrtl.uint<774>)
      %b_y = firrtl.instance b @Sink(out y: !firrtl.uint<774>)
      firrtl.strictconnect %s_x, %x : !firrtl.uint<774>
      firrtl.strictconnect %resultA, %a_y : !firrtl.uint<774>
      firrtl.strictconnect %resultB, %b_y : !firrtl.uint<774>
    }
  }
})mlir";
void run(MLIRContext &ctx, StringRef output) {
  OpBuilder b(&ctx);
  auto annotation = [&](StringRef cls, StringRef target, StringRef pin) {
    return b.getDictionaryAttr({b.getNamedAttr("class", b.getStringAttr(cls)),
        b.getNamedAttr("target", b.getStringAttr(target)),
        b.getNamedAttr("pin", b.getStringAttr(pin))});
  };
  const auto source = "firrtl.passes.wiring.SourceAnnotation";
  const auto sink = "firrtl.passes.wiring.SinkAnnotation";
  auto retained = annotation("test.Unknown", "~Foreign|Missing>literal", "opaque");
  SmallVector<Attribute> wires{
      annotation(source, "Top.Source.payload", "wide"),
      annotation(sink, "Top.Sink.response", "wide"),
      annotation(source, "~Top|Top>enable", "enable"),
      annotation(sink, "~Top|Sink>responseEnable", "enable"), retained};
  auto root = parseSourceString<ModuleOp>(fixture, &ctx);
  require(bool(root), "source/sink fixture parse failed");
  auto circuit = *root->getOps<CircuitOp>().begin();
  circuit->setAttr("rawAnnotations", b.getArrayAttr(wires));
  std::string error;
  require(succeeded(goldengate::lowerSourceSinkWiring(*root, circuit, error)), error);
  require(succeeded(verify(*root)), "wired hierarchy failed verification");
  require(circuit->getAttrOfType<ArrayAttr>("rawAnnotations") ==
              b.getArrayAttr({retained}), "unrelated raw annotation was replayed or changed");
  for (auto module : circuit.getOps<FModuleOp>()) {
    for (auto port : module.getPorts())
      require(isa<FIRRTLBaseType>(port.type), "wiring introduced reference ports");
    if (module.getName() == "Source") require(module.getNumPorts() == 2, "sibling source was not exported");
    if (module.getName() == "Sink") require(module.getNumPorts() == 3, "both sink nets were not imported");
  }
  auto before = dump(*root);
  require(succeeded(goldengate::lowerSourceSinkWiring(*root, circuit, error)) &&
              dump(*root) == before, "consumed wiring is not idempotent");
  require(succeeded(goldengate::normalizeFAMEInput(*root, circuit, error)), error);
  require(succeeded(verify(*root)), "wired hierarchy failed ground normalization");
  if (!output.empty()) {
    std::error_code ec; llvm::raw_fd_ostream os(output, ec);
    require(!ec, "cannot write wired runtime fixture"); root->print(os);
  }
  // Valid earlier nets must not be published if a later annotation is bad.
  for (unsigned mode = 0; mode < 4; ++mode) {
    auto bad = parseSourceString<ModuleOp>(fixture, &ctx);
    auto bc = *bad->getOps<CircuitOp>().begin();
    SmallVector<Attribute> annotations(wires);
    if (mode == 0) annotations.push_back(annotation(sink, "Top.Sink.absent", "wide"));
    if (mode == 1) annotations.push_back(annotation(source, "Top.Top.x", "wide"));
    if (mode == 2) annotations.push_back(annotation(sink, "Top.Sink.response", "missing"));
    if (mode == 3) annotations.push_back(annotation(sink, "Top.Sink.response", ""));
    bc->setAttr("rawAnnotations", b.getArrayAttr(annotations));
    before = dump(*bad); error.clear();
    require(failed(goldengate::lowerSourceSinkWiring(*bad, bc, error)) &&
                !error.empty() && dump(*bad) == before,
            "bad wiring accepted or partially published, mode " + std::to_string(mode));
  }
}
void replaceOnce(std::string &text, StringRef from, StringRef to) {
  auto offset = text.find(from.str());
  require(offset != std::string::npos, "missing fixture replacement");
  text.replace(offset, from.size(), to.str());
}
void structuredAndConditional(MLIRContext &ctx, StringRef output) {
  OpBuilder b(&ctx);
  for (unsigned mode = 0; mode < 3; ++mode) {
    const bool nested = mode != 0;
    std::string text(fixture);
    StringRef oldSource = R"mlir(firrtl.module private @Source(in %x: !firrtl.uint<774>) {
      %payload = firrtl.wire : !firrtl.uint<774>
      firrtl.strictconnect %payload, %x : !firrtl.uint<774>
    })mlir";
    if (nested) {
      if (mode == 1) replaceOnce(text, oldSource, R"mlir(firrtl.module private @Source() {
      %payload = firrtl.wire : !firrtl.uint<774>
      %constant = firrtl.constant 23 : !firrtl.uint<774>
      firrtl.strictconnect %payload, %constant : !firrtl.uint<774>
    })mlir");
      replaceOnce(text, "firrtl.strictconnect %s_x, %x : !firrtl.uint<774>", "");
      replaceOnce(text, "%s_x = firrtl.instance s @Source(in x: !firrtl.uint<774>)",
          mode == 1 ? "firrtl.when %enable : !firrtl.uint<1> { firrtl.instance s @Source() }" :
          "firrtl.when %enable : !firrtl.uint<1> { %s_x = firrtl.instance s @Source(in x: !firrtl.uint<774>) firrtl.strictconnect %s_x, %x : !firrtl.uint<774> }");
    } else {
      replaceOnce(text, oldSource, R"mlir(firrtl.module private @Source(in %x: !firrtl.uint<774>) {
      %payload = firrtl.wire : !firrtl.bundle<big: uint<774>>
      %big = firrtl.subfield %payload[big] : !firrtl.bundle<big: uint<774>>
      firrtl.strictconnect %big, %x : !firrtl.uint<774>
    })mlir");
      // Exercise CIRCT's field-reference fallback, which needs unique sinks.
      replaceOnce(text, "%b_y = firrtl.instance b @Sink(out y: !firrtl.uint<774>)", "");
      replaceOnce(text, "firrtl.strictconnect %resultB, %b_y", "firrtl.strictconnect %resultB, %a_y");
    }
    auto root = parseSourceString<ModuleOp>(text, &ctx);
    require(bool(root), "structured/conditional fixture parse failed");
    auto circuit = *root->getOps<CircuitOp>().begin();
    auto anno = [&](StringRef cls, StringRef target, StringRef pin) {
      return b.getDictionaryAttr({b.getNamedAttr("class", b.getStringAttr(cls)),
          b.getNamedAttr("target", b.getStringAttr(target)),
          b.getNamedAttr("pin", b.getStringAttr(pin))});
    };
    circuit->setAttr("rawAnnotations", b.getArrayAttr({
        anno("firrtl.passes.wiring.SourceAnnotation",
             nested ? "~Top|Source>payload" : "~Top|Source>payload.big", "wide"),
        anno("firrtl.passes.wiring.SinkAnnotation", "~Top|Sink>response", "wide"),
        anno("firrtl.passes.wiring.SourceAnnotation", "~Top|Top>enable", "enable"),
        anno("firrtl.passes.wiring.SinkAnnotation", "~Top|Sink>responseEnable", "enable")}));
    std::string error;
    require(succeeded(goldengate::normalizeFAMEInput(*root, circuit, error)), error);
    require(succeeded(verify(*root)), "structured/conditional normalized IR invalid");
    circuit.walk([&](InstanceOp instance) {
      require(instance->getBlock() == instance->getParentOfType<FModuleOp>().getBodyBlock(),
              "conditional source instance declaration was not hoisted");
    });
    if (!output.empty()) {
      std::string name = output.str() + (mode == 0 ? ".field.mlir" :
          mode == 1 ? ".nested-constant.mlir" : ".nested-input.mlir");
      std::error_code ec; llvm::raw_fd_ostream os(name, ec);
      require(!ec, "cannot write structured/conditional runtime fixture"); root->print(os);
    }
  }
}
} // namespace
int main(int argc, char **argv) {
  try {
    MLIRContext context;
    context.loadDialect<FIRRTLDialect, circt::hw::HWDialect>();
    run(context, argc > 1 ? argv[1] : "");
    structuredAndConditional(context, argc > 1 ? argv[1] : "");
  } catch (const std::exception &e) { llvm::errs() << e.what() << '\n'; return 1; }
  return 0;
}

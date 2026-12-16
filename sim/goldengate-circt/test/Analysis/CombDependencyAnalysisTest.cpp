// See LICENSE for license details.
#include "goldengate/CombDependencyAnalysis.h"
#include "goldengate/AnnotationClasses.h"
#include "goldengate/LowerTypes.h"
#include "goldengate/FAMEOutputValid.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/ADT/APSInt.h"
#include "llvm/Support/raw_ostream.h"
#include <set>
#include <functional>
#include <stdexcept>

using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool ok, const std::string &message) {
  if (!ok) throw std::runtime_error(message);
}
std::vector<goldengate::LocalChannelDependency> analyze(FModuleOp model) {
  // One channel per port makes missed and spurious dependencies observable.
  SmallVector<goldengate::ModelPortGroup> groups;
  for (auto [i, port] : llvm::enumerate(model.getPorts()))
    groups.push_back({port.name.getValue().str(), model, port.direction,
                      std::nullopt, {static_cast<unsigned>(i)}});
  SmallVector<goldengate::ModelChannelBinding> bindings;
  for (auto [i, group] : llvm::enumerate(groups))
    bindings.push_back({group.name, &group, {}, {static_cast<unsigned>(i)}});
  return goldengate::analyzeLocalChannelDependencies(model, bindings);
}
void expect(FModuleOp model, StringRef output, std::set<std::string> inputs) {
  auto dependencies = analyze(model);
  auto row = llvm::find_if(dependencies, [&](auto &d) {
    return d.outputChannel == output;
  });
  require(row != dependencies.end(), "missing output " + output.str());
  require(row->unresolvedPorts.empty() && row->unresolvedCauses.empty(),
          "unresolved output " + output.str() + ": " +
              (row->unresolvedCauses.empty() ? "" : row->unresolvedCauses.front()));
  require(std::set<std::string>(row->inputChannels.begin(),
                               row->inputChannels.end()) == inputs,
          "wrong dependencies for " + output.str());
}
void expectOrder(FModuleOp model, StringRef output,
                 std::vector<std::string> inputs) {
  expect(model, output, {inputs.begin(), inputs.end()});
  auto dependencies = analyze(model);
  auto row = llvm::find_if(dependencies, [&](auto &d) {
    return d.outputChannel == output;
  });
  require(row->inputChannels == inputs,
          "wrong ordered dependencies for " + output.str());
}
void expectArbiter(FModuleOp model) {
  expectOrder(model, "io_in_0_ready", {"io_out_ready"});
  expectOrder(model, "io_in_1_ready", {"io_out_ready", "io_in_0_valid"});
  expectOrder(model, "io_in_2_ready",
              {"io_out_ready", "io_in_0_valid", "io_in_1_valid"});
  expectOrder(model, "io_in_3_ready",
              {"io_out_ready", "io_in_2_valid", "io_in_0_valid", "io_in_1_valid"});
  expectOrder(model, "io_out_valid",
              {"io_in_3_valid", "io_in_2_valid", "io_in_0_valid", "io_in_1_valid"});
  for (auto &row : analyze(model)) {
    if (!StringRef(row.outputChannel).ends_with("ready") &&
        row.outputChannel != "io_out_valid")
      continue;
    llvm::outs() << model.getName() << ": " << row.outputChannel << " <- ";
    llvm::interleaveComma(row.inputChannels, llvm::outs());
    llvm::outs() << '\n';
  }
}
// Assertion payloads in the original AMBA/TileLink suites can contain tens of
// thousands of inline operations. Dependency tracing must not consume native
// stack proportional to expression or named-signal depth. The unequal named
// depths also make an accidental change from electrical BFS to SSA DFS visible.
void deepSignals(MLIRContext &context) {
  constexpr unsigned depth = 20000;
  std::string text;
  llvm::raw_string_ostream out(text);
  out << "module { firrtl.circuit \"Model\" { firrtl.module @Model("
         "in %deep: !firrtl.uint<1>, in %direct: !firrtl.uint<1>, "
         "out %expr: !firrtl.uint<1>, out %named: !firrtl.uint<1>, "
         "out %cycle: !firrtl.uint<1>) {\n"
         "%alias = firrtl.node %deep : !firrtl.uint<1>\n"
         "%e0 = firrtl.not %alias : (!firrtl.uint<1>) -> !firrtl.uint<1>\n"
         "%n0 = firrtl.node %deep : !firrtl.uint<1>\n"
         "%w0 = firrtl.wire : !firrtl.uint<1>\n";
  for (unsigned i = 1; i < depth; ++i) {
    out << "%e" << i << " = firrtl.not %e" << i - 1
        << " : (!firrtl.uint<1>) -> !firrtl.uint<1>\n"
        << "%n" << i << " = firrtl.node %n" << i - 1
        << " : !firrtl.uint<1>\n"
        << "%w" << i << " = firrtl.wire : !firrtl.uint<1>\n"
        << "firrtl.strictconnect %w" << i - 1 << ", %w" << i
        << " : !firrtl.uint<1>\n";
  }
  out << "%sum = firrtl.and %e" << depth - 1
      << ", %direct : (!firrtl.uint<1>, !firrtl.uint<1>) -> !firrtl.uint<1>\n"
         "firrtl.strictconnect %expr, %sum : !firrtl.uint<1>\n"
         "firrtl.strictconnect %named, %n" << depth - 1
      << " : !firrtl.uint<1>\n"
         "firrtl.strictconnect %w" << depth - 1
      << ", %w0 : !firrtl.uint<1>\n"
         "firrtl.strictconnect %cycle, %w0 : !firrtl.uint<1>\n"
         "} } }\n";
  auto root = parseSourceString<ModuleOp>(out.str(), &context);
  require(bool(root) && succeeded(verify(*root)), "deep signal fixture invalid");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto model = *circuit.getOps<FModuleOp>().begin();
  auto rows = analyze(model);
  require(rows.size() == 3 && rows[0].outputChannel == "expr" &&
              rows[0].inputChannels == std::vector<std::string>({"direct", "deep"}) &&
              rows[0].unresolvedCauses.empty() && rows[0].unresolvedPorts.empty(),
          "deep inline expression changed ordered dependencies");
  require(rows[1].outputChannel == "named" &&
              rows[1].inputChannels == std::vector<std::string>({"deep"}) &&
              rows[1].unresolvedCauses.empty() && rows[1].unresolvedPorts.empty(),
          "deep named chain changed dependencies");
  require(rows[2].outputChannel == "cycle" && rows[2].inputChannels.empty() &&
              llvm::is_contained(rows[2].unresolvedCauses,
                                 "Model:combinational cycle"),
          "deep combinational cycle was not rejected");
}
// Unequal named-signal depths distinguish electrical BFS from both DFS and
// breadth-first traversal of every primitive SSA operation. Also check a
// duplicate input first encountered on a deeper path and hierarchical edges.
void orderedSignals(MLIRContext &context) {
  auto root = parseSourceString<ModuleOp>(R"mlir(module {
    firrtl.circuit "Model" {
      firrtl.module @Child(in %deep: !firrtl.uint<1>,
          in %direct: !firrtl.uint<1>, out %out: !firrtl.uint<1>) {
        %alias = firrtl.node %deep : !firrtl.uint<1>
        %sum = firrtl.and %alias, %direct : (!firrtl.uint<1>, !firrtl.uint<1>) -> !firrtl.uint<1>
        firrtl.strictconnect %out, %sum : !firrtl.uint<1>
      }
      firrtl.module @Model(in %deep: !firrtl.uint<1>,
          in %direct: !firrtl.uint<1>, out %local: !firrtl.uint<1>,
          out %duplicate: !firrtl.uint<1>, out %child: !firrtl.uint<1>) {
        %alias = firrtl.node %deep : !firrtl.uint<1>
        %one = firrtl.constant 1 : !firrtl.uint<1>
        %inline = firrtl.and %direct, %one : (!firrtl.uint<1>, !firrtl.uint<1>) -> !firrtl.uint<1>
        %sum = firrtl.and %alias, %inline : (!firrtl.uint<1>, !firrtl.uint<1>) -> !firrtl.uint<1>
        firrtl.strictconnect %local, %sum : !firrtl.uint<1>
        %again = firrtl.or %sum, %deep : (!firrtl.uint<1>, !firrtl.uint<1>) -> !firrtl.uint<1>
        firrtl.strictconnect %duplicate, %again : !firrtl.uint<1>
        %i_deep, %i_direct, %i_out = firrtl.instance i @Child(in deep: !firrtl.uint<1>, in direct: !firrtl.uint<1>, out out: !firrtl.uint<1>)
        firrtl.strictconnect %i_deep, %deep : !firrtl.uint<1>
        firrtl.strictconnect %i_direct, %direct : !firrtl.uint<1>
        firrtl.strictconnect %child, %i_out : !firrtl.uint<1>
      }
    }
  })mlir", &context);
  require(bool(root) && succeeded(verify(*root)), "ordered signals fixture invalid");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto model = *std::next(circuit.getOps<FModuleOp>().begin());
  expectOrder(model, "local", {"direct", "deep"});
  expectOrder(model, "duplicate", {"direct", "deep"});
  expectOrder(model, "child", {"direct", "deep"});
}
void expectUserYanker(FModuleOp model) {
  for (StringRef field : {"source", "size"}) {
    std::set<std::string> inputs{"index"};
    for (unsigned i = 0; i < 10; ++i)
      inputs.insert(field.str() + std::to_string(i));
    expect(model, field, inputs);
  }
}
// Consume the actual field dependencies as channels, then evaluate the emitted
// FIRRTL valid predicates. Source-only and combined size/source payloads must
// wait for precisely their required tokens, independently of fired state.
void checkEchoValids(FModuleOp model, StringRef outputPath = {}) {
  SmallVector<goldengate::ModelPortGroup> inputs;
  for (StringRef field : {"index", "source", "size"}) {
    goldengate::ModelPortGroup group{field.str() + "Input", model,
                                    Direction::In, std::nullopt, {}};
    for (auto [i, port] : llvm::enumerate(model.getPorts()))
      if (port.direction == Direction::In && port.name.getValue().starts_with(field))
        group.ports.push_back(i);
    require(!group.ports.empty(), "missing echo input group");
    inputs.push_back(std::move(group));
  }
  SmallVector<goldengate::LocalChannelDependency> dependencies;
  for (StringRef name : {"source", "pair"}) {
    goldengate::ModelPortGroup output{name.str(), model, Direction::Out,
                                      std::nullopt, {}};
    for (auto [i, port] : llvm::enumerate(model.getPorts()))
      if (port.direction == Direction::Out &&
          (port.name.getValue() == "source" ||
           (name == "pair" && port.name.getValue() == "size")))
        output.ports.push_back(i);
    SmallVector<goldengate::ModelChannelBinding> bindings;
    for (auto &input : inputs)
      bindings.push_back({input.name, &input, {}, input.ports});
    bindings.push_back({output.name, &output, {}, output.ports});
    auto rows = goldengate::analyzeLocalChannelDependencies(model, bindings);
    require(rows.size() == 1 && rows.front().unresolvedCauses.empty() &&
                rows.front().unresolvedPorts.empty(), "unresolved grouped echo output");
    dependencies.push_back(rows.front());
  }
  auto controls = parseSourceString<ModuleOp>(R"mlir(module {
    firrtl.circuit "Controls" {
      firrtl.module @Controls(in %hostClock: !firrtl.clock,
          in %hostReset: !firrtl.uint<1>,
          in %indexInput_sink: !firrtl.bundle<ready flip: uint<1>, valid: uint<1>, bits: uint<1>>,
          in %sourceInput_sink: !firrtl.bundle<ready flip: uint<1>, valid: uint<1>, bits: uint<8>>,
          in %sizeInput_sink: !firrtl.bundle<ready flip: uint<1>, valid: uint<1>, bits: uint<8>>,
          out %source_source: !firrtl.bundle<ready flip: uint<1>, valid: uint<1>, bits: uint<8>>,
          out %pair_source: !firrtl.bundle<ready flip: uint<1>, valid: uint<1>, bits: uint<8>>) {
        %zero = firrtl.constant 0 : !firrtl.uint<1>
        %source_fired_0 = firrtl.regreset %hostClock, %hostReset, %zero : !firrtl.clock, !firrtl.uint<1>, !firrtl.uint<1>, !firrtl.uint<1>
        %pair_fired_0 = firrtl.regreset %hostClock, %hostReset, %zero : !firrtl.clock, !firrtl.uint<1>, !firrtl.uint<1>, !firrtl.uint<1>
        firrtl.strictconnect %source_fired_0, %source_fired_0 : !firrtl.uint<1>
        firrtl.strictconnect %pair_fired_0, %pair_fired_0 : !firrtl.uint<1>
      }
    }
  })mlir", model.getContext());
  require(bool(controls), "echo controls parse failed");
  auto controlCircuit = *controls->getOps<CircuitOp>().begin();
  auto control = *controlCircuit.getOps<FModuleOp>().begin();
  std::string error;
  require(succeeded(goldengate::rewriteFAMEOutputValids(control, dependencies, error)), error);
  require(succeeded(verify(*controls)), "echo valid controls invalid");
  for (StringRef name : {"source", "pair"}) {
    Value predicate;
    control.walk([&](StrictConnectOp connect) {
      auto field = connect.getDest().getDefiningOp<SubfieldOp>();
      if (field && field.getFieldName() == "valid")
        if (auto port = dyn_cast<BlockArgument>(field.getInput());
            port && control.getPortName(port.getArgNumber()) == (name + "_source").str())
          predicate = connect.getSrc();
    });
    require(bool(predicate), "missing echo valid predicate");
    std::string table;
    for (unsigned flags = 0; flags < 32; ++flags) {
      std::function<bool(Value)> eval = [&](Value value) -> bool {
        if (auto op = value.getDefiningOp<SubfieldOp>()) {
          auto port = cast<BlockArgument>(op.getInput());
          return (flags >> (port.getArgNumber() - 2)) & 1;
        }
        if (auto op = value.getDefiningOp<RegResetOp>())
          return (flags >> (op.getName() == "source_fired_0" ? 3 : 4)) & 1;
        if (auto op = value.getDefiningOp<NotPrimOp>()) return !eval(op.getInput());
        if (auto op = value.getDefiningOp<AndPrimOp>())
          return eval(op.getLhs()) && eval(op.getRhs());
        throw std::runtime_error("unsupported echo valid expression");
      };
      bool expected = (flags & 3) == 3 && !(flags & (name == "source" ? 8 : 16)) &&
                      (name == "source" || (flags & 4));
      require(eval(predicate) == expected, "echo output waited for wrong channel tokens");
      table.push_back(eval(predicate) ? '1' : '0');
    }
    if (!outputPath.empty()) llvm::outs() << "valid " << name << " <- " << table << '\n';
  }
  if (!outputPath.empty()) {
    std::error_code ec;
    llvm::raw_fd_ostream out(outputPath, ec);
    require(!ec, "cannot write echo valid candidate: " + ec.message());
    controls->print(out);
    out << '\n';
  }
}
// CIRCT's multibit mux stores its arms in descending element order. Keep the
// same named vector boundary while replacing the dynamic read representation.
void useMultibitMuxes(FModuleOp model) {
  SmallVector<SubaccessOp> accesses;
  model.walk([&](SubaccessOp op) { accesses.push_back(op); });
  for (auto access : accesses) {
    OpBuilder b(access);
    auto type = access.getInput().getType().base();
    SmallVector<Value> arms;
    for (unsigned i = type.getNumElements(); i > 0; --i)
      arms.push_back(b.create<SubindexOp>(access.getLoc(), access.getInput(), i - 1));
    Value mux = b.create<MultibitMuxOp>(access.getLoc(), access.getIndex(), arms);
    access.getResult().replaceAllUsesWith(mux);
    access.erase();
  }
}
// Native aggregate construction must preserve the selected leaf just like
// the equivalent FIRRTL aggregate connects. Include nested vector/bundle
// selection, a dynamic read, and a grouped output whose dependency is a union.
void constructedAggregates(MLIRContext &context) {
  auto root = parseSourceString<ModuleOp>(R"mlir(module {
    firrtl.circuit "Model" {
      firrtl.module @Model(in %index: !firrtl.uint<1>,
          in %size0: !firrtl.uint<4>, in %source0: !firrtl.uint<4>,
          in %size1: !firrtl.uint<4>, in %source1: !firrtl.uint<4>,
          out %size: !firrtl.uint<4>, out %source: !firrtl.uint<4>,
          out %fixed: !firrtl.uint<4>) {
        %entry0 = firrtl.bundlecreate %size0, %source0 : (!firrtl.uint<4>, !firrtl.uint<4>) -> !firrtl.bundle<size: uint<4>, source: uint<4>>
        %entry1 = firrtl.bundlecreate %size1, %source1 : (!firrtl.uint<4>, !firrtl.uint<4>) -> !firrtl.bundle<size: uint<4>, source: uint<4>>
        %vector = firrtl.vectorcreate %entry0, %entry1 : (!firrtl.bundle<size: uint<4>, source: uint<4>>, !firrtl.bundle<size: uint<4>, source: uint<4>>) -> !firrtl.vector<bundle<size: uint<4>, source: uint<4>>, 2>
        %wrapped = firrtl.bundlecreate %vector : (!firrtl.vector<bundle<size: uint<4>, source: uint<4>>, 2>) -> !firrtl.bundle<entries: vector<bundle<size: uint<4>, source: uint<4>>, 2>>
        %entries = firrtl.subfield %wrapped[entries] : !firrtl.bundle<entries: vector<bundle<size: uint<4>, source: uint<4>>, 2>>
        %chosen = firrtl.subaccess %entries[%index] : !firrtl.vector<bundle<size: uint<4>, source: uint<4>>, 2>, !firrtl.uint<1>
        %size_value = firrtl.subfield %chosen[size] : !firrtl.bundle<size: uint<4>, source: uint<4>>
        %source_value = firrtl.subfield %chosen[source] : !firrtl.bundle<size: uint<4>, source: uint<4>>
        firrtl.strictconnect %size, %size_value : !firrtl.uint<4>
        firrtl.strictconnect %source, %source_value : !firrtl.uint<4>
        %second = firrtl.subindex %entries[1] : !firrtl.vector<bundle<size: uint<4>, source: uint<4>>, 2>
        %fixed_value = firrtl.subfield %second[source] : !firrtl.bundle<size: uint<4>, source: uint<4>>
        firrtl.strictconnect %fixed, %fixed_value : !firrtl.uint<4>
      }
    }
  })mlir", &context);
  require(bool(root) && succeeded(verify(*root)), "constructed aggregate fixture invalid");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto model = *circuit.getOps<FModuleOp>().begin();
  expectOrder(model, "size", {"index", "size1", "size0"});
  expectOrder(model, "source", {"index", "source1", "source0"});
  expect(model, "fixed", {"source1"});
  useMultibitMuxes(model);
  require(succeeded(verify(*root)), "constructed multibit mux fixture invalid");
  expectOrder(model, "size", {"index", "size1", "size0"});
  expectOrder(model, "source", {"index", "source1", "source0"});
  checkEchoValids(model);
  goldengate::ModelPortGroup input{"request", model, Direction::In,
                                    std::nullopt, {0, 2, 4}};
  goldengate::ModelPortGroup output{"response", model, Direction::Out,
                                     std::nullopt, {6, 7}};
  auto grouped = goldengate::analyzeLocalChannelDependencies(
      model, {{"request", &input, {}, input.ports},
              {"response", &output, {}, output.ports}});
  require(grouped.size() == 1 && grouped.front().inputChannels ==
              std::vector<std::string>{"request"} &&
              grouped.front().unresolvedCauses.empty(),
          "constructed aggregate lost or repeated a grouped input dependency");
}
// Re-express the extracted SFC UserYanker vector's whole-element connects as
// native constructors. Preserve the source leaves and named vector boundary;
// this changes the CIRCT representation, not the selected echo function.
void constructUserYankerVector(FModuleOp model) {
  WireOp wire;
  for (auto candidate : model.getOps<WireOp>())
    if (candidate.getName() == "_r_bits_WIRE") wire = candidate;
  require(bool(wire), "missing extracted UserYanker vector");
  auto type = cast<FVectorType>(wire.getResult().getType());
  SmallVector<Value> elements(type.getNumElements());
  SmallVector<Operation *> connects;
  model.walk([&](StrictConnectOp connect) {
    auto selection = connect.getDest().getDefiningOp<SubindexOp>();
    if (selection && selection.getInput() == wire.getResult()) {
      require(!elements[selection.getIndex()], "duplicate extracted vector element");
      elements[selection.getIndex()] = connect.getSrc();
      connects.push_back(connect);
    }
  });
  require(connects.size() == elements.size(), "incomplete extracted vector connects");
  // All original element sources precede the vector declaration. Rebuild
  // there so the constructor node dominates every original vector selection.
  OpBuilder b(wire.getOperation());
  auto rebuild = [&](auto &&self, Value value) -> Value {
    if (auto bundle = dyn_cast<BundleType>(value.getType())) {
      SmallVector<Value> fields;
      for (auto element : bundle.getElements()) {
        Value field = b.create<SubfieldOp>(model.getLoc(), value,
                                           element.name.getValue());
        fields.push_back(self(self, field));
      }
      return b.create<BundleCreateOp>(model.getLoc(), bundle, fields).getResult();
    }
    return value;
  };
  for (auto &element : elements) element = rebuild(rebuild, element);
  Value value = b.create<VectorCreateOp>(model.getLoc(), type, elements);
  value = b.create<NodeOp>(model.getLoc(), value, wire.getName()).getResult();
  for (auto *connect : connects) connect->erase();
  wire.getResult().replaceAllUsesWith(value);
  wire.erase();
}
void conditionalDrivers(MLIRContext &context) {
  auto root = parseSourceString<ModuleOp>(R"mlir(module {
    firrtl.circuit "Model" {
      firrtl.module @Model(in %clock: !firrtl.clock,
          in %select: !firrtl.uint<1>, in %nested: !firrtl.uint<1>,
          in %a: !firrtl.uint<8>, in %b: !firrtl.uint<8>,
          out %chosen: !firrtl.uint<8>, out %overwritten: !firrtl.uint<8>,
          out %state: !firrtl.uint<8>) {
        %q = firrtl.reg %clock : !firrtl.clock, !firrtl.uint<8>
        firrtl.strictconnect %q, %a : !firrtl.uint<8>
        firrtl.strictconnect %chosen, %a : !firrtl.uint<8>
        firrtl.strictconnect %overwritten, %a : !firrtl.uint<8>
        firrtl.when %select : !firrtl.uint<1> {
          firrtl.strictconnect %chosen, %b : !firrtl.uint<8>
          firrtl.strictconnect %overwritten, %a : !firrtl.uint<8>
          firrtl.when %nested : !firrtl.uint<1> {
            firrtl.strictconnect %chosen, %a : !firrtl.uint<8>
            firrtl.strictconnect %q, %b : !firrtl.uint<8>
          }
        }
        firrtl.strictconnect %overwritten, %b : !firrtl.uint<8>
        firrtl.strictconnect %state, %q : !firrtl.uint<8>
      }
    }
  })mlir", &context);
  require(bool(root), "conditional fixture parse failed");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto model = *circuit.getOps<FModuleOp>().begin();
  OpBuilder b(&context);
  auto retained = b.getArrayAttr({b.getDictionaryAttr({
      b.getNamedAttr("class", b.getStringAttr(goldengate::AnnotationClasses::DontTouch)),
      b.getNamedAttr("target", b.getStringAttr("~Model|Model>q"))})});
  circuit->setAttr("rawAnnotations", retained);
  auto unnormalized = analyze(model);
  require(!unnormalized.empty() &&
              !unnormalized.front().unresolvedCauses.empty(),
          "unnormalized when was silently analyzed");
  std::string error;
  require(succeeded(goldengate::normalizeFAMEInput(
              *root, circuit, error)), error);
  require(succeeded(verify(*root)), "conditional normalization invalid");
  require(circuit->getAttr("rawAnnotations") == retained,
          "conditional normalization changed retained register identity");
  bool hasWhen = false;
  circuit.walk([&](WhenOp) { hasWhen = true; });
  require(!hasWhen, "FAME normalization left unresolved when semantics");
  expect(model, "chosen", {"select", "nested", "a", "b"});
  expect(model, "overwritten", {"b"});
  expect(model, "state", {});
}
void constantConditionalDrivers(MLIRContext &context) {
  // PTW's statically selected way mask appears under a dynamic outer when
  // in BOOM and Shuttle. CIRCT imports that mask as a const UInt predicate.
  auto root = parseSourceString<ModuleOp>(R"mlir(module {
    firrtl.circuit "Model" {
      firrtl.module @Model(in %select: !firrtl.uint<1>,
          in %a: !firrtl.uint<8>, in %b: !firrtl.uint<8>,
          out %chosen: !firrtl.uint<8>) {
        %one = firrtl.constant 1 : !firrtl.const.uint<1>
        firrtl.strictconnect %chosen, %a : !firrtl.uint<8>
        firrtl.when %select : !firrtl.uint<1> {
          firrtl.when %one : !firrtl.const.uint<1> {
            firrtl.strictconnect %chosen, %b : !firrtl.uint<8>
          }
        }
      }
    }
  })mlir", &context);
  require(bool(root) && succeeded(verify(*root)), "const when fixture invalid");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto model = *circuit.getOps<FModuleOp>().begin();
  OpBuilder b(&context);
  auto retained = b.getArrayAttr({b.getDictionaryAttr({
      b.getNamedAttr("class", b.getStringAttr(goldengate::AnnotationClasses::DontTouch)),
      b.getNamedAttr("target", b.getStringAttr("~Model|Model>chosen"))})});
  circuit->setAttr("rawAnnotations", retained);
  std::string error;
  require(succeeded(goldengate::normalizeFAMEInput(*root, circuit, error)), error);
  require(succeeded(verify(*root)), "const conditional normalization invalid");
  require(circuit->getAttr("rawAnnotations") == retained,
          "const lowering changed retained output identity");
  bool hasWhen = false, hasConst = false;
  circuit.walk([&](Operation *op) {
    hasWhen |= isa<WhenOp>(op);
    for (auto result : op->getResults())
      hasConst |= circt::firrtl::containsConst(result.getType());
  });
  require(!hasWhen && !hasConst, "const conditional semantics not normalized");
  expect(model, "chosen", {"select", "a", "b"});
  Value driver;
  for (auto connect : model.getOps<ConnectOp>())
    if (connect.getDest() == model.getBodyBlock()->getArgument(3)) driver = connect.getSrc();
  for (auto connect : model.getOps<StrictConnectOp>())
    if (connect.getDest() == model.getBodyBlock()->getArgument(3)) driver = connect.getSrc();
  require(bool(driver), "normalized conditional output has no driver");
  for (unsigned select = 0; select < 2; ++select)
    for (unsigned a = 0; a < 4; ++a) for (unsigned b = 0; b < 4; ++b) {
      const uint64_t inputs[]{select, a, b};
      std::function<uint64_t(Value)> eval = [&](Value value) -> uint64_t {
        if (auto arg = dyn_cast<BlockArgument>(value)) return inputs[arg.getArgNumber()];
        auto *op = value.getDefiningOp();
        if (auto c = dyn_cast<ConstantOp>(op)) return c.getValue().getZExtValue();
        if (isa<MuxPrimOp>(op)) return eval(op->getOperand(eval(op->getOperand(0)) ? 1 : 2));
        if (isa<AndPrimOp>(op)) return eval(op->getOperand(0)) & eval(op->getOperand(1));
        if (isa<NodeOp, PadPrimOp>(op)) return eval(op->getOperand(0));
        throw std::runtime_error("unexpected normalized conditional operation");
      };
      require(eval(driver) == (select ? b : a), "const nested when changed selection priority");
    }
}
void repeatedDrivers(MLIRContext &context) {
  auto root = parseSourceString<ModuleOp>(R"mlir(module {
    firrtl.circuit "Model" {
      firrtl.module @Model(in %a: !firrtl.uint<1>, in %b: !firrtl.uint<1>,
                          out %out: !firrtl.uint<1>) {
        firrtl.strictconnect %out, %a : !firrtl.uint<1>
        firrtl.strictconnect %out, %b : !firrtl.uint<1>
      }
    }
  })mlir", &context);
  require(bool(root), "multiple-driver fixture parse failed");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto model = *circuit.getOps<FModuleOp>().begin();
  auto dependencies = analyze(model);
  require(dependencies.size() == 1 && !dependencies[0].unresolvedCauses.empty(),
          "last-connect priority was silently replaced by a dependency union");
  OpBuilder b(&context);
  circuit->setAttr("rawAnnotations", b.getArrayAttr({}));
  std::string error;
  require(succeeded(goldengate::normalizeFAMEInput(*root, circuit, error)), error);
  expect(model, "out", {"b"});
}

void selectedMemoryData(MLIRContext &context) {
  auto root = parseSourceString<ModuleOp>(R"mlir(module {
    firrtl.circuit "Model" {
      firrtl.module @Model(in %clock: !firrtl.clock,
          in %address: !firrtl.uint<1>, in %enable: !firrtl.uint<1>,
          out %async: !firrtl.uint<8>, out %sync: !firrtl.uint<8>,
          out %alias: !firrtl.uint<8>) {
        %read = firrtl.mem Undefined {depth = 2 : i64, name = "async_ram",
          portNames = ["r"], readLatency = 0 : i32, writeLatency = 1 : i32}
          : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock,
                           data flip: vector<uint<8>, 2>>
        %addr = firrtl.subfield %read[addr] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, data flip: vector<uint<8>, 2>>
        %en = firrtl.subfield %read[en] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, data flip: vector<uint<8>, 2>>
        %clk = firrtl.subfield %read[clk] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, data flip: vector<uint<8>, 2>>
        firrtl.strictconnect %addr, %address : !firrtl.uint<1>
        firrtl.strictconnect %en, %enable : !firrtl.uint<1>
        firrtl.strictconnect %clk, %clock : !firrtl.clock
        %data = firrtl.subfield %read[data] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, data flip: vector<uint<8>, 2>>
        %element = firrtl.subindex %data[1] : !firrtl.vector<uint<8>, 2>
        firrtl.strictconnect %async, %element : !firrtl.uint<8>
        %data_alias = firrtl.node %data : !firrtl.vector<uint<8>, 2>
        %alias_element = firrtl.subindex %data_alias[0] : !firrtl.vector<uint<8>, 2>
        firrtl.strictconnect %alias, %alias_element : !firrtl.uint<8>
        %sync_read = firrtl.mem Undefined {depth = 2 : i64, name = "sync_ram",
          portNames = ["r"], readLatency = 1 : i32, writeLatency = 1 : i32}
          : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock,
                           data flip: vector<uint<8>, 2>>
        %sync_addr = firrtl.subfield %sync_read[addr] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, data flip: vector<uint<8>, 2>>
        %sync_en = firrtl.subfield %sync_read[en] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, data flip: vector<uint<8>, 2>>
        %sync_clk = firrtl.subfield %sync_read[clk] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, data flip: vector<uint<8>, 2>>
        firrtl.strictconnect %sync_addr, %address : !firrtl.uint<1>
        firrtl.strictconnect %sync_en, %enable : !firrtl.uint<1>
        firrtl.strictconnect %sync_clk, %clock : !firrtl.clock
        %sync_data = firrtl.subfield %sync_read[data] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, data flip: vector<uint<8>, 2>>
        %sync_element = firrtl.subindex %sync_data[0] : !firrtl.vector<uint<8>, 2>
        firrtl.strictconnect %sync, %sync_element : !firrtl.uint<8>
      }
    }
  })mlir", &context);
  require(bool(root), "memory fixture parse failed");
  require(succeeded(verify(*root)), "memory fixture is invalid");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto model = *circuit.getOps<FModuleOp>().begin();
  expect(model, "async", {"address", "enable"});
  expect(model, "alias", {"address", "enable"});
  expect(model, "sync", {});
  auto memory = *model.getOps<MemOp>().begin();
  memory.setRuw(RUWAttr::New);
  auto dependencies = analyze(model);
  require(llvm::any_of(dependencies.front().unresolvedCauses, [](auto &cause) {
    return StringRef(cause).ends_with(":new read-under-write memory");
  }), "new read-under-write was silently treated as stored-state-only data");
}

void selectedAggregateAliases(MLIRContext &context) {
  auto root = parseSourceString<ModuleOp>(R"mlir(module {
    firrtl.circuit "Model" {
      firrtl.module @Model(in %clock: !firrtl.clock,
          in %address0: !firrtl.uint<5>, in %address1: !firrtl.uint<5>,
          in %select: !firrtl.uint<1>, in %unrelated: !firrtl.uint<64>,
          out %alias: !firrtl.uint<64>, out %chosen: !firrtl.uint<64>,
          out %other: !firrtl.uint<64>) {
        %read0 = firrtl.mem Undefined {depth = 31 : i64, name = "rf0",
          portNames = ["r"], readLatency = 0 : i32, writeLatency = 1 : i32}
          : !firrtl.bundle<addr: uint<5>, en: uint<1>, clk: clock, data flip: uint<64>>
        %addr0 = firrtl.subfield %read0[addr] : !firrtl.bundle<addr: uint<5>, en: uint<1>, clk: clock, data flip: uint<64>>
        %en0 = firrtl.subfield %read0[en] : !firrtl.bundle<addr: uint<5>, en: uint<1>, clk: clock, data flip: uint<64>>
        %clk0 = firrtl.subfield %read0[clk] : !firrtl.bundle<addr: uint<5>, en: uint<1>, clk: clock, data flip: uint<64>>
        %data0 = firrtl.subfield %read0[data] : !firrtl.bundle<addr: uint<5>, en: uint<1>, clk: clock, data flip: uint<64>>
        %read1 = firrtl.mem Undefined {depth = 31 : i64, name = "rf1",
          portNames = ["r"], readLatency = 0 : i32, writeLatency = 1 : i32}
          : !firrtl.bundle<addr: uint<5>, en: uint<1>, clk: clock, data flip: uint<64>>
        %addr1 = firrtl.subfield %read1[addr] : !firrtl.bundle<addr: uint<5>, en: uint<1>, clk: clock, data flip: uint<64>>
        %en1 = firrtl.subfield %read1[en] : !firrtl.bundle<addr: uint<5>, en: uint<1>, clk: clock, data flip: uint<64>>
        %clk1 = firrtl.subfield %read1[clk] : !firrtl.bundle<addr: uint<5>, en: uint<1>, clk: clock, data flip: uint<64>>
        %data1 = firrtl.subfield %read1[data] : !firrtl.bundle<addr: uint<5>, en: uint<1>, clk: clock, data flip: uint<64>>
        %one = firrtl.constant 1 : !firrtl.uint<1>
        firrtl.strictconnect %addr0, %address0 : !firrtl.uint<5>
        firrtl.strictconnect %addr1, %address1 : !firrtl.uint<5>
        firrtl.strictconnect %en0, %one : !firrtl.uint<1>
        firrtl.strictconnect %en1, %one : !firrtl.uint<1>
        firrtl.strictconnect %clk0, %clock : !firrtl.clock
        firrtl.strictconnect %clk1, %clock : !firrtl.clock
        %left = firrtl.wire : !firrtl.bundle<read: uint<64>, other: uint<64>>
        %right = firrtl.wire : !firrtl.bundle<read: uint<64>, other: uint<64>>
        %lread = firrtl.subfield %left[read] : !firrtl.bundle<read: uint<64>, other: uint<64>>
        %lother = firrtl.subfield %left[other] : !firrtl.bundle<read: uint<64>, other: uint<64>>
        %rread = firrtl.subfield %right[read] : !firrtl.bundle<read: uint<64>, other: uint<64>>
        %rother = firrtl.subfield %right[other] : !firrtl.bundle<read: uint<64>, other: uint<64>>
        firrtl.strictconnect %lread, %data0 : !firrtl.uint<64>
        firrtl.strictconnect %rread, %data1 : !firrtl.uint<64>
        firrtl.strictconnect %lother, %unrelated : !firrtl.uint<64>
        firrtl.strictconnect %rother, %unrelated : !firrtl.uint<64>
        %copy = firrtl.node %left : !firrtl.bundle<read: uint<64>, other: uint<64>>
        %copy_read = firrtl.subfield %copy[read] : !firrtl.bundle<read: uint<64>, other: uint<64>>
        firrtl.strictconnect %alias, %copy_read : !firrtl.uint<64>
        %mux = firrtl.mux(%select, %copy, %right) : (!firrtl.uint<1>, !firrtl.bundle<read: uint<64>, other: uint<64>>, !firrtl.bundle<read: uint<64>, other: uint<64>>) -> !firrtl.bundle<read: uint<64>, other: uint<64>>
        %mux_read = firrtl.subfield %mux[read] : !firrtl.bundle<read: uint<64>, other: uint<64>>
        firrtl.strictconnect %chosen, %mux_read : !firrtl.uint<64>
        %mux_other = firrtl.subfield %mux[other] : !firrtl.bundle<read: uint<64>, other: uint<64>>
        firrtl.strictconnect %other, %mux_other : !firrtl.uint<64>
      }
    }
  })mlir", &context);
  require(bool(root) && succeeded(verify(*root)), "aggregate alias fixture invalid");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto model = *circuit.getOps<FModuleOp>().begin();
  expect(model, "alias", {"address0"});
  expect(model, "chosen", {"select", "address0", "address1"});
  expect(model, "other", {"select", "unrelated"});
  auto dependencies = analyze(model);
  require(dependencies[1].inputChannels ==
              std::vector<std::string>({"select", "address1", "address0"}),
          "selected mux lost named-signal breadth-first order");
}

void selectedDynamicVector(MLIRContext &context) {
  auto root = parseSourceString<ModuleOp>(R"mlir(module {
    firrtl.circuit "Model" {
      firrtl.module @Model(in %clock: !firrtl.clock,
          in %index: !firrtl.uint<1>, in %a: !firrtl.uint<8>,
          in %b: !firrtl.uint<8>, in %unrelated: !firrtl.uint<8>,
          out %chosen: !firrtl.uint<8>, out %other: !firrtl.uint<8>,
          out %state: !firrtl.uint<8>) {
        %source_values = firrtl.wire : !firrtl.vector<bundle<read: uint<8>, other: uint<8>>, 2>
        %v0 = firrtl.subindex %source_values[0] : !firrtl.vector<bundle<read: uint<8>, other: uint<8>>, 2>
        %v1 = firrtl.subindex %source_values[1] : !firrtl.vector<bundle<read: uint<8>, other: uint<8>>, 2>
        %a_field = firrtl.subfield %v0[read] : !firrtl.bundle<read: uint<8>, other: uint<8>>
        %b_field = firrtl.subfield %v1[read] : !firrtl.bundle<read: uint<8>, other: uint<8>>
        %other0 = firrtl.subfield %v0[other] : !firrtl.bundle<read: uint<8>, other: uint<8>>
        %other1 = firrtl.subfield %v1[other] : !firrtl.bundle<read: uint<8>, other: uint<8>>
        firrtl.strictconnect %a_field, %a : !firrtl.uint<8>
        firrtl.strictconnect %b_field, %b : !firrtl.uint<8>
        firrtl.strictconnect %other0, %unrelated : !firrtl.uint<8>
        firrtl.strictconnect %other1, %unrelated : !firrtl.uint<8>
        %values = firrtl.wire : !firrtl.vector<bundle<read: uint<8>, other: uint<8>>, 2>
        firrtl.strictconnect %values, %source_values : !firrtl.vector<bundle<read: uint<8>, other: uint<8>>, 2>
        %copy = firrtl.node %values : !firrtl.vector<bundle<read: uint<8>, other: uint<8>>, 2>
        %selected = firrtl.subaccess %copy[%index] : !firrtl.vector<bundle<read: uint<8>, other: uint<8>>, 2>, !firrtl.uint<1>
        %read = firrtl.subfield %selected[read] : !firrtl.bundle<read: uint<8>, other: uint<8>>
        %other_field = firrtl.subfield %selected[other] : !firrtl.bundle<read: uint<8>, other: uint<8>>
        firrtl.strictconnect %chosen, %read : !firrtl.uint<8>
        firrtl.strictconnect %other, %other_field : !firrtl.uint<8>
        %q = firrtl.reg %clock : !firrtl.clock, !firrtl.vector<bundle<read: uint<8>, other: uint<8>>, 2>
        firrtl.strictconnect %q, %values : !firrtl.vector<bundle<read: uint<8>, other: uint<8>>, 2>
        %state_selected = firrtl.subaccess %q[%index] : !firrtl.vector<bundle<read: uint<8>, other: uint<8>>, 2>, !firrtl.uint<1>
        %state_read = firrtl.subfield %state_selected[read] : !firrtl.bundle<read: uint<8>, other: uint<8>>
        firrtl.strictconnect %state, %state_read : !firrtl.uint<8>
      }
    }
  })mlir", &context);
  require(bool(root) && succeeded(verify(*root)), "dynamic vector fixture invalid");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto model = *circuit.getOps<FModuleOp>().begin();
  expect(model, "chosen", {"index", "a", "b"});
  expect(model, "other", {"index", "unrelated"});
  expect(model, "state", {"index"});
  require(analyze(model).front().inputChannels ==
              std::vector<std::string>({"index", "b", "a"}),
          "dynamic vector lost SFC last-connect traversal order");
  OpBuilder builder(&context);
  circuit->setAttr("rawAnnotations", builder.getArrayAttr({}));
  std::string error;
  require(succeeded(goldengate::normalizeFAMEInput(*root, circuit, error)), error);
  require(succeeded(verify(*root)), "dynamic vector normalization invalid");
  model = *circuit.getOps<FModuleOp>().begin();
  expect(model, "chosen", {"index", "a", "b"});
  expect(model, "other", {"index", "unrelated"});
  expect(model, "state", {"index"});
  require(analyze(model).front().inputChannels ==
              std::vector<std::string>({"index", "b", "a"}),
          "dynamic vector dependencies differ after CIRCT normalization");
}

void aggregateConnections(MLIRContext &context) {
  auto root = parseSourceString<ModuleOp>(R"mlir(module {
    firrtl.circuit "Model" {
      firrtl.module @Model(in %index: !firrtl.uint<1>,
          in %a: !firrtl.uint<4>, in %b: !firrtl.uint<4>,
          in %reverse: !firrtl.uint<1>, in %override: !firrtl.uint<8>,
          out %chosen: !firrtl.uint<8>, out %returned: !firrtl.uint<1>) {
        %lhs = firrtl.wire : !firrtl.bundle<forward: bundle<bits: vector<uint<8>, 2>>, reverse flip: uint<1>>
        %rhs = firrtl.wire : !firrtl.bundle<forward: bundle<bits: vector<uint<4>, 2>>, reverse flip: uint<1>>
        %lhs_forward = firrtl.subfield %lhs[forward] : !firrtl.bundle<forward: bundle<bits: vector<uint<8>, 2>>, reverse flip: uint<1>>
        %lhs_bits = firrtl.subfield %lhs_forward[bits] : !firrtl.bundle<bits: vector<uint<8>, 2>>
        %lhs0 = firrtl.subindex %lhs_bits[0] : !firrtl.vector<uint<8>, 2>
        %lhs_reverse = firrtl.subfield %lhs[reverse] : !firrtl.bundle<forward: bundle<bits: vector<uint<8>, 2>>, reverse flip: uint<1>>
        %rhs_forward = firrtl.subfield %rhs[forward] : !firrtl.bundle<forward: bundle<bits: vector<uint<4>, 2>>, reverse flip: uint<1>>
        %rhs_bits = firrtl.subfield %rhs_forward[bits] : !firrtl.bundle<bits: vector<uint<4>, 2>>
        %rhs0 = firrtl.subindex %rhs_bits[0] : !firrtl.vector<uint<4>, 2>
        %rhs1 = firrtl.subindex %rhs_bits[1] : !firrtl.vector<uint<4>, 2>
        %rhs_reverse = firrtl.subfield %rhs[reverse] : !firrtl.bundle<forward: bundle<bits: vector<uint<4>, 2>>, reverse flip: uint<1>>
        firrtl.strictconnect %rhs0, %a : !firrtl.uint<4>
        firrtl.strictconnect %rhs1, %b : !firrtl.uint<4>
        firrtl.strictconnect %lhs_reverse, %reverse : !firrtl.uint<1>
        firrtl.connect %lhs, %rhs : !firrtl.bundle<forward: bundle<bits: vector<uint<8>, 2>>, reverse flip: uint<1>>, !firrtl.bundle<forward: bundle<bits: vector<uint<4>, 2>>, reverse flip: uint<1>>
        %selected = firrtl.subaccess %lhs_bits[%index] : !firrtl.vector<uint<8>, 2>, !firrtl.uint<1>
        firrtl.strictconnect %chosen, %selected : !firrtl.uint<8>
        firrtl.strictconnect %returned, %rhs_reverse : !firrtl.uint<1>
      }
    }
  })mlir", &context);
  require(bool(root) && succeeded(verify(*root)), "aggregate connect fixture invalid");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto model = *circuit.getOps<FModuleOp>().begin();
  expect(model, "chosen", {"index", "a", "b"});
  expect(model, "returned", {"reverse"});
  // An individual-field override overlaps the whole-bundle driver. Do not
  // manufacture a complete dependency set until ExpandWhens resolves priority.
  OpBuilder builder(model.getBodyBlock(), model.getBodyBlock()->end());
  Value lhs0;
  // Locate the UInt8 field selected from the destination bundle.
  for (auto op : model.getOps<SubindexOp>())
    if (op.getType() == UIntType::get(&context, 8)) {
      lhs0 = op.getResult();
      break;
    }
  require(bool(lhs0), "missing aggregate override field");
  builder.create<StrictConnectOp>(model.getLoc(), lhs0,
                                  model.getBodyBlock()->getArgument(4));
  auto dependencies = analyze(model);
  require(llvm::any_of(dependencies.front().unresolvedCauses, [](auto &cause) {
    return StringRef(cause).ends_with(
        ":unresolved last-connect semantics; run FIRRTL ExpandWhens");
  }), "aggregate/leaf overlap silently resolved priority");
  expect(model, "returned", {"reverse"});
  circuit->setAttr("rawAnnotations", builder.getArrayAttr({}));
  std::string error;
  require(succeeded(goldengate::normalizeFAMEInput(*root, circuit, error)), error);
  require(succeeded(verify(*root)), "aggregate normalization invalid");
  expect(model, "chosen", {"index", "b", "override"});
  expect(model, "returned", {"reverse"});
}

void foreignConnections(MLIRContext &context) {
  auto root = parseSourceString<ModuleOp>(R"mlir(module {
    firrtl.circuit "Model" {
      firrtl.module @Model(in %a: i8, out %out: i8) {
        firrtl.strictconnect %out, %a : i8
      }
    }
  })mlir", &context);
  require(bool(root) && succeeded(verify(*root)), "foreign connect fixture invalid");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto dependencies = analyze(*circuit.getOps<FModuleOp>().begin());
  require(dependencies.size() == 1 &&
      llvm::any_of(dependencies.front().unresolvedCauses, [](auto &cause) {
        return StringRef(cause).ends_with(":unsupported foreign connect");
      }), "foreign connect appeared fully analyzed");
}

void boundedDynamicVector(MLIRContext &context) {
  auto root = parseSourceString<ModuleOp>(R"mlir(module {
    firrtl.circuit "Model" {
      firrtl.module @Model(in %index: !firrtl.uint<1>,
          in %a: !firrtl.uint<8>, in %b: !firrtl.uint<8>,
          in %unreachable: !firrtl.uint<8>, out %narrow: !firrtl.uint<8>,
          out %fixed: !firrtl.uint<8>, out %invalid: !firrtl.uint<8>) {
        %values = firrtl.wire : !firrtl.vector<uint<8>, 3>
        %v0 = firrtl.subindex %values[0] : !firrtl.vector<uint<8>, 3>
        %v1 = firrtl.subindex %values[1] : !firrtl.vector<uint<8>, 3>
        %v2 = firrtl.subindex %values[2] : !firrtl.vector<uint<8>, 3>
        firrtl.strictconnect %v0, %a : !firrtl.uint<8>
        firrtl.strictconnect %v1, %b : !firrtl.uint<8>
        firrtl.strictconnect %v2, %unreachable : !firrtl.uint<8>
        %selected = firrtl.subaccess %values[%index] : !firrtl.vector<uint<8>, 3>, !firrtl.uint<1>
        firrtl.strictconnect %narrow, %selected : !firrtl.uint<8>
        %one = firrtl.constant 1 : !firrtl.uint<1>
        %fixed_value = firrtl.subaccess %values[%one] : !firrtl.vector<uint<8>, 3>, !firrtl.uint<1>
        firrtl.strictconnect %fixed, %fixed_value : !firrtl.uint<8>
        %seven = firrtl.constant 7 : !firrtl.uint<3>
        %invalid_value = firrtl.subaccess %values[%seven] : !firrtl.vector<uint<8>, 3>, !firrtl.uint<3>
        firrtl.strictconnect %invalid, %invalid_value : !firrtl.uint<8>
      }
    }
  })mlir", &context);
  require(bool(root) && succeeded(verify(*root)), "bounded vector fixture invalid");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto model = *circuit.getOps<FModuleOp>().begin();
  expect(model, "narrow", {"index", "a", "b"});
  expect(model, "fixed", {"b"});
  auto dependencies = analyze(model);
  require(llvm::any_of(dependencies.back().unresolvedCauses, [](auto &cause) {
    return StringRef(cause).ends_with(":out-of-range vector selection");
  }), "out-of-range vector selection appeared dependency-free");
  useMultibitMuxes(model);
  require(succeeded(verify(*root)), "bounded multibit mux fixture invalid");
  expectOrder(model, "narrow", {"index", "b", "a"});
  expect(model, "fixed", {"b"});
  dependencies = analyze(model);
  require(llvm::any_of(dependencies.back().unresolvedCauses, [](auto &cause) {
    return StringRef(cause).ends_with(":out-of-range multibit mux selection");
  }), "out-of-range multibit mux selection appeared dependency-free");
}

void asynchronousReadWrite(MLIRContext &context) {
  auto root = parseSourceString<ModuleOp>(R"mlir(module {
    firrtl.circuit "Model" {
      firrtl.module @Model(in %clock: !firrtl.clock,
          in %address: !firrtl.uint<1>, in %enable: !firrtl.uint<1>,
          in %mode: !firrtl.uint<1>, in %write: !firrtl.uint<8>,
          out %out: !firrtl.uint<8>) {
        %rw = firrtl.mem Undefined {depth = 2 : i64, name = "ram",
          portNames = ["rw"], readLatency = 0 : i32, writeLatency = 1 : i32}
          : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock,
              rdata flip: uint<8>, wmode: uint<1>, wdata: uint<8>, wmask: uint<1>>
        %addr = firrtl.subfield %rw[addr] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, rdata flip: uint<8>, wmode: uint<1>, wdata: uint<8>, wmask: uint<1>>
        %en = firrtl.subfield %rw[en] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, rdata flip: uint<8>, wmode: uint<1>, wdata: uint<8>, wmask: uint<1>>
        %clk = firrtl.subfield %rw[clk] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, rdata flip: uint<8>, wmode: uint<1>, wdata: uint<8>, wmask: uint<1>>
        %data = firrtl.subfield %rw[rdata] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, rdata flip: uint<8>, wmode: uint<1>, wdata: uint<8>, wmask: uint<1>>
        %wmode = firrtl.subfield %rw[wmode] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, rdata flip: uint<8>, wmode: uint<1>, wdata: uint<8>, wmask: uint<1>>
        %wdata = firrtl.subfield %rw[wdata] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, rdata flip: uint<8>, wmode: uint<1>, wdata: uint<8>, wmask: uint<1>>
        %wmask = firrtl.subfield %rw[wmask] : !firrtl.bundle<addr: uint<1>, en: uint<1>, clk: clock, rdata flip: uint<8>, wmode: uint<1>, wdata: uint<8>, wmask: uint<1>>
        %one = firrtl.constant 1 : !firrtl.uint<1>
        firrtl.strictconnect %addr, %address : !firrtl.uint<1>
        firrtl.strictconnect %en, %enable : !firrtl.uint<1>
        firrtl.strictconnect %clk, %clock : !firrtl.clock
        firrtl.strictconnect %wmode, %mode : !firrtl.uint<1>
        firrtl.strictconnect %wdata, %write : !firrtl.uint<8>
        firrtl.strictconnect %wmask, %one : !firrtl.uint<1>
        firrtl.strictconnect %out, %data : !firrtl.uint<8>
      }
    }
  })mlir", &context);
  require(bool(root) && succeeded(verify(*root)), "readwrite fixture invalid");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto model = *circuit.getOps<FModuleOp>().begin();
  auto dependencies = analyze(model);
  require(dependencies.size() == 1 && dependencies.front().onlyOpaqueSources &&
      llvm::any_of(dependencies.front().unresolvedCauses, [](auto &cause) {
        return StringRef(cause).ends_with(":asynchronous readwrite memory");
      }), "asynchronous readwrite omitted write mode without a blocker");
  (*model.getOps<MemOp>().begin()).setRuw(RUWAttr::New);
  require(!analyze(model).front().onlyOpaqueSources,
          "mixed readwrite and new read-under-write blockers were treated as opaque");
}
} // namespace
int main(int argc, char **argv) {
  try {
    MLIRContext context;
    context.loadDialect<FIRRTLDialect, circt::hw::HWDialect>();
    deepSignals(context);
    if (argc == 2 && StringRef(argv[1]) == "--deep-only")
      return 0;
    orderedSignals(context);
    constructedAggregates(context);
    conditionalDrivers(context);
    constantConditionalDrivers(context);
    repeatedDrivers(context);
    selectedMemoryData(context);
    selectedAggregateAliases(context);
    selectedDynamicVector(context);
    aggregateConnections(context);
    foreignConnections(context);
    boundedDynamicVector(context);
    asynchronousReadWrite(context);
    require(argc <= 5, "expected input MLIR, normalized output, optional constructed and mux outputs");
    if (argc >= 2) {
      // Optional immutable Rocket extraction, normalized by the real tool.
      auto root = parseSourceFile<ModuleOp>(argv[1], &context);
      require(bool(root), "golden module MLIR parse failed");
      auto circuit = *root->getOps<CircuitOp>().begin();
      FModuleOp opcodeProbe;
      FModuleOp userYankerProbe;
      FModuleOp arbiter;
      for (auto candidate : circuit.getOps<FModuleOp>())
        if (candidate.getName() == "Arbiter4_DCacheDataReq") arbiter = candidate;
        else if (candidate.getName() == "OpcodeProbe") opcodeProbe = candidate;
        else if (candidate.getName() == "UserYankerProbe")
          userYankerProbe = candidate;
      if (userYankerProbe) expectUserYanker(userYankerProbe);
      if (argc >= 4) {
        require(bool(userYankerProbe), "constructor comparison needs UserYanker extraction");
        constructUserYankerVector(userYankerProbe);
        require(succeeded(verify(*root)), "constructed UserYanker candidate invalid");
        expectUserYanker(userYankerProbe);
        for (const auto &row : analyze(userYankerProbe)) {
          llvm::outs() << "constructed " << row.outputChannel << " <- ";
          llvm::interleaveComma(row.inputChannels, llvm::outs());
          llvm::outs() << '\n';
        }
        std::error_code ec;
        llvm::raw_fd_ostream out(argv[3], ec);
        require(!ec, "cannot write constructed candidate: " + ec.message());
        root->print(out);
        out << '\n';
        llvm::outs() << "Native bundle/vector constructors match the extracted "
                        "UserYanker source/size dependency sets\n";
      }
      if (argc == 5) {
        useMultibitMuxes(userYankerProbe);
        require(succeeded(verify(*root)), "multibit UserYanker candidate invalid");
        expectUserYanker(userYankerProbe);
        for (const auto &row : analyze(userYankerProbe)) {
          llvm::outs() << "multibit " << row.outputChannel << " <- ";
          llvm::interleaveComma(row.inputChannels, llvm::outs());
          llvm::outs() << '\n';
        }
        std::error_code ec;
        llvm::raw_fd_ostream out(argv[4], ec);
        require(!ec, "cannot write multibit candidate: " + ec.message());
        root->print(out);
        out << '\n';
        checkEchoValids(userYankerProbe, std::string(argv[4]) + ".valid.mlir");
      }
      if (opcodeProbe) {
        unsigned dynamicReads = 0;
        opcodeProbe.walk([&](SubaccessOp) { ++dynamicReads; });
        require(dynamicReads == 1, "opcode import lost its dynamic lookup");
        expect(opcodeProbe, "out", {"index"});
      }
      std::string error;
      require(succeeded(goldengate::normalizeFAMEInput(*root, circuit, error)), error);
      require(succeeded(verify(*root)), "golden normalization invalid");
      FModuleOp rfProbe;
      for (auto candidate : circuit.getOps<FModuleOp>())
        if (candidate.getName() == "RFReadProbe") rfProbe = candidate;
      if (arbiter) {
        expectArbiter(arbiter);
      } else if (userYankerProbe) {
        expectUserYanker(userYankerProbe);
        llvm::outs() << "AXI4UserYanker lookup: source <- {index, source0..9}; "
                        "size <- {index, size0..9} before and after CIRCT "
                        "FAME normalization; matched SFC RTL field isolation\n";
      } else if (opcodeProbe) {
        expect(opcodeProbe, "out", {"index"});
        bool hasAccess = false;
        opcodeProbe.walk([&](SubaccessOp) { hasAccess = true; });
        require(!hasAccess, "opcode normalization retained a dynamic access");
        llvm::outs() << "TLError opcode lookup: out <- {index} before and after "
                        "CIRCT FAME normalization; matched SFC RTL\n";
      } else if (rfProbe) {
        auto memories = rfProbe.getOps<MemOp>();
        require(std::distance(memories.begin(), memories.end()) == 1,
                "RF extraction changed memory count");
        auto memory = *memories.begin();
        require(memory.getDepth() == 31 && memory.getReadLatency() == 0 &&
                    memory.getWriteLatency() == 1 && memory.getNumResults() == 3,
                "RF extraction changed memory depth, latency or port count");
        expect(rfProbe, "raw0", {"id_raddr1"});
        expect(rfProbe, "raw1", {"id_raddr2"});
        expect(rfProbe, "read0", {"id_raddr1", "rf_wen", "rf_waddr", "rf_wdata"});
        expect(rfProbe, "read1", {"id_raddr2", "rf_wen", "rf_waddr", "rf_wdata"});
        llvm::outs() << "Rocket RF read boundary: raw0 <- {id_raddr1}; "
                        "raw1 <- {id_raddr2}; bypassed reads add "
                        "{rf_wen, rf_waddr, rf_wdata}; matched SFC RTL\n";
      } else {
        FModuleOp model;
        for (auto candidate : circuit.getOps<FModuleOp>())
          if (candidate.getName() == "Queue1_AXI4BundleW") model = candidate;
        require(bool(model), "missing golden module");
        expect(model, "io_deq_valid", {"io_enq_valid"});
        expect(model, "io_enq_ready", {});
        expect(model, "io_count", {});
        for (StringRef field : {"data", "strb", "last"}) {
          expect(model, "io_deq_bits_" + field.str(),
                 {"io_enq_bits_" + field.str()});
        }
        // Also exercise recursive instance tracing through the probe wrapper.
        auto probe = *circuit.getOps<FModuleOp>().begin();
        expect(probe, "io_deq_valid", {"io_enq_valid"});
        for (StringRef field : {"data", "strb", "last"})
          expect(probe, "io_deq_bits_" + field.str(),
                 {"io_enq_bits_" + field.str()});
        llvm::outs() << "Rocket Queue1_AXI4BundleW: io_deq_valid <- {io_enq_valid}; "
                        "io_enq_ready <- {} matched SFC RTL; "
                        "io_count <- {} matched SFC FIRRTL register boundary\n"
                        "Payload data/strb/last each depends only on matching "
                        "enqueue field, including through the probe instance; "
                        "matched SFC RTL\n";
      }
      if (argc >= 3) {
        std::error_code ec;
        llvm::raw_fd_ostream out(argv[2], ec);
        require(!ec, "cannot write normalized golden MLIR: " + ec.message());
        root->print(out);
        out << '\n';
      }
    }
    llvm::outs() << "Nested when conditions, last-connect override and register "
                    "boundaries passed; static memory selections and aliases "
                    "follow async address/enable and stop at sync state; "
                    "selected node/mux fields preserve dependencies and order; "
                    "dynamic vector reads retain selected fields and index bounds; "
                    "unsupported memory modes rejected\n";
    return 0;
  } catch (const std::exception &e) {
    llvm::errs() << e.what() << '\n';
    return 1;
  }
}

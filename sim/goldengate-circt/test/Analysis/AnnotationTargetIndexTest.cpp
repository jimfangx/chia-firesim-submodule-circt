// See LICENSE for license details.
#include "goldengate/AnnotationTargetIndex.h"
#include "goldengate/AnnotationClasses.h"
#include "goldengate/ModelAnalysis.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include <chrono>
#include <stdexcept>

using namespace mlir;
using namespace circt::firrtl;
using namespace goldengate;
namespace {
void require(bool ok, const std::string &message) {
  if (!ok) throw std::runtime_error(message);
}
bool equal(const GGTarget &a, const GGTarget &b) {
  return a.circuit == b.circuit && a.module == b.module && a.port == b.port &&
         a.fieldID == b.fieldID && a.groundPortName == b.groundPortName;
}
void compare(CircuitOp circuit, AnnotationTargetIndex &index, StringRef name) {
  std::string oldError = "retained diagnostic", newError = oldError;
  auto old = resolveAnnotationTarget(circuit, name, oldError);
  auto now = index.resolve(name, newError);
  require(bool(old) == bool(now) && oldError == newError &&
              (!old || equal(*old, *now)),
          "indexed resolution differs for " + name.str());
}
void run(MLIRContext &context) {
  auto root = parseSourceString<ModuleOp>(R"mlir(module {
    firrtl.circuit "Top" {
      firrtl.module @Top(in %clock: !firrtl.clock, in %valid: !firrtl.uint<1>,
          in %ready: !firrtl.uint<1>,
          in %io: !firrtl.bundle<a: uint<8>, rows: vector<bundle<x: uint<3>>, 2>>,
          out %data: !firrtl.uint<8>) {}
      firrtl.extmodule private @External(in input: !firrtl.uint<1>)
    }
  })mlir", &context);
  require(bool(root), "target index fixture parse failed");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto top = *circuit.getOps<FModuleOp>().begin();
  OpBuilder b(&context);
  auto before = top.getNumPorts();
  {
    AnnotationTargetIndex index(circuit);
    for (StringRef name : {
             "~Top|Top", "~Top|Top>clock", "~Top|Top>io", "~Top|Top>io.a",
             "~Top|Top>io.rows[1].x", "~Top|Top>io.rows.0.x",
             "~Top|External>input", "Top|Top>data", "~Other|Top>data",
             "~Top", "~Top|", "~Top|Missing>data", "~Top|Top>missing",
             "~Top|Top/child:Child>data", "~Top|Top>data>extra",
             "~Top|Top>io.", "~Top|Top>io.bad", "~Top|Top>io.rows[2].x",
             "~Top|Top>io.rows[-1].x", "~Top|Top>io.rows[1",
             "~Top|Top>io.rows[0]extra", "~Top|Top>data.x"})
      compare(circuit, index, name);
    // Consumers must retain field IDs, direction and clock identities too.
    auto strings = [&](ArrayRef<StringRef> names) {
      SmallVector<Attribute> values;
      for (auto name : names) values.push_back(b.getStringAttr(name));
      return b.getArrayAttr(values);
    };
    for (StringRef endpoint : {"~Top|Top>io.a", "~Top|Top>io.rows[1].x",
                               "~Top|Top>missing", "~Top|Top"}) {
      Annotation group(b.getDictionaryAttr({
          b.getNamedAttr("class", b.getStringAttr(AnnotationClasses::ChannelPorts)),
          b.getNamedAttr("localName", b.getStringAttr("local")),
          b.getNamedAttr("ports", strings({endpoint})),
          b.getNamedAttr("clockPort", b.getStringAttr("~Top|Top>clock"))}));
      std::string a, z;
      auto old = analyzeModelPortGroup(circuit, group, a);
      auto now = analyzeModelPortGroup(circuit, group, z, &index);
      require(bool(old) == bool(now) && a == z &&
                  (!old || (old->name == now->name && old->module == now->module &&
                            old->direction == now->direction &&
                            old->ports == now->ports && old->clockPort == now->clockPort)),
              "indexed group analysis differs");
      Annotation channel(b.getDictionaryAttr({
          b.getNamedAttr("class", b.getStringAttr(AnnotationClasses::ChannelConnection)),
          b.getNamedAttr("globalName", b.getStringAttr("global")),
          b.getNamedAttr("clock", b.getStringAttr("~Top|Top>clock")),
          b.getNamedAttr("sources", strings({endpoint, "~Top|Top>valid"})),
          b.getNamedAttr("channelInfo", b.getDictionaryAttr({
              b.getNamedAttr("class", b.getStringAttr(AnnotationClasses::DecoupledForwardChannel)),
              b.getNamedAttr("readySink", b.getStringAttr("~Top|Top>ready")),
              b.getNamedAttr("validSource", b.getStringAttr("~Top|Top>valid"))}))}));
      a.clear(); z.clear();
      auto oldChannel = analyzeChannelConnection(circuit, channel, a);
      auto nowChannel = analyzeChannelConnection(circuit, channel, z, &index);
      require(bool(oldChannel) == bool(nowChannel) && a == z,
              "indexed channel success/diagnostic differs");
      if (oldChannel) {
        require(oldChannel->name == nowChannel->name &&
                    oldChannel->kind == nowChannel->kind &&
                    equal(*oldChannel->clock, *nowChannel->clock) &&
                    oldChannel->sources.size() == nowChannel->sources.size() &&
                    oldChannel->sinks.size() == nowChannel->sinks.size() &&
                    oldChannel->handshake.size() == nowChannel->handshake.size(),
                "indexed channel metadata differs");
        for (unsigned i = 0; i < oldChannel->sources.size(); ++i)
          require(equal(oldChannel->sources[i], nowChannel->sources[i]),
                  "indexed channel endpoint differs");
        for (const auto &[name, target] : oldChannel->handshake)
          require(equal(target, nowChannel->handshake.at(name)),
                  "indexed channel handshake differs");
      }
    }
  } // No lookup index survives the port mutation below.
  top.insertPorts({{0, PortInfo(b.getStringAttr("inserted"),
                               UIntType::get(&context, 1), Direction::In)}});
  require(top.getNumPorts() == before + 1, "port insertion failed");
  {
    AnnotationTargetIndex index(circuit);
    compare(circuit, index, "~Top|Top>clock");
    compare(circuit, index, "~Top|Top>inserted");
    std::string error;
    require(index.resolve("~Top|Top>clock", error)->port == 1,
            "rebuilt index retained the old port position");
  }

  // Diagnostic microbenchmark: verify every result, but impose no timing
  // threshold. Whole-target output equality is validated separately.
  SmallVector<std::pair<unsigned, PortInfo>> ports;
  std::vector<std::string> targets;
  for (unsigned i = 0; i < 2048; ++i) {
    auto name = "payload" + std::to_string(i);
    ports.emplace_back(top.getNumPorts(), PortInfo(b.getStringAttr(name),
                         UIntType::get(&context, 8), Direction::In));
    targets.push_back("~Top|Top>" + name);
  }
  top.insertPorts(ports);
  auto benchmark = [&](AnnotationTargetIndex *index) {
    auto start = std::chrono::steady_clock::now();
    uint64_t checksum = 0;
    for (unsigned round = 0; round < 8; ++round)
      for (unsigned i = 0; i < targets.size(); ++i) {
        std::string error;
        auto target = index ? index->resolve(targets[i], error)
                            : resolveAnnotationTarget(circuit, targets[i], error);
        require(target && error.empty() && target->port == before + 1 + i,
                "large indexed/linear port lookup is incorrect");
        checksum += *target->port;
      }
    return std::make_pair(checksum,
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
  };
  auto linear = benchmark(nullptr);
  AnnotationTargetIndex index(circuit);
  auto indexed = benchmark(&index);
  require(linear.first == indexed.first, "lookup checksums differ");
  llvm::outs() << "16384 lookups across 2048 added ports: checksum=" << linear.first
               << " linear_seconds=" << linear.second
               << " indexed_seconds=" << indexed.second << '\n';
}
} // namespace
int main() {
  try {
    MLIRContext context;
    context.loadDialect<FIRRTLDialect>();
    run(context);
    return 0;
  } catch (const std::exception &error) {
    llvm::errs() << error.what() << '\n';
    return 1;
  }
}

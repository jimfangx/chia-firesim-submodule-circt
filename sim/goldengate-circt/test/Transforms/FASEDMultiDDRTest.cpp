// See LICENSE for license details.
#include "goldengate/FASEDFRFCFSBridge.h"
#include "goldengate/FASEDFRFCFSTimingModel.h"
#include "goldengate/FASEDModelStage.h"
#include "goldengate/FASEDDRAMProfile.h"
#include "FASEDFRFCFSBridgeFixture.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Verifier.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/FormatVariadic.h"
#include "llvm/Support/FileSystem.h"
#include <map>
#include <set>
#include <stdexcept>
#include <tuple>
#include <vector>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool v, const std::string &message) {
  if (!v) throw std::runtime_error(message);
}
void pass(LogicalResult r, const std::string &error) { require(succeeded(r), error); }
std::string dump(Operation *op) {
  std::string text; llvm::raw_string_ostream out(text); op->print(out); return text;
}
struct IRState {
  using Op = std::tuple<Operation *, StringRef, DictionaryAttr, Location, Block *,
      SmallVector<Value>, SmallVector<Type>, SmallVector<Block *>, unsigned>;
  using BB = std::tuple<Block *, Region *, SmallVector<Type>, SmallVector<Location>>;
  std::vector<Op> ops; std::vector<BB> blocks;
  explicit IRState(Operation *root) {
    root->walk<WalkOrder::PreOrder>([&](Operation *op) {
      SmallVector<Value> operands(op->getOperands());
      SmallVector<Type> results(op->getResultTypes());
      SmallVector<Block *> successors(op->getSuccessors());
      ops.emplace_back(op, op->getName().getStringRef(), op->getAttrDictionary(),
          op->getLoc(), op->getBlock(), std::move(operands), std::move(results),
          std::move(successors), op->getNumRegions());
      for (auto &region : op->getRegions()) for (auto &block : region) {
        SmallVector<Type> types; SmallVector<Location> locations;
        for (auto arg : block.getArguments()) {
          types.push_back(arg.getType()); locations.push_back(arg.getLoc());
        }
        blocks.emplace_back(&block, &region, std::move(types), std::move(locations));
      }
    });
  }
  bool operator==(const IRState &other) const { return ops == other.ops && blocks == other.blocks; }
};
FModuleOp named(CircuitOp c, StringRef n) {
  for (auto m : c.getOps<FModuleOp>()) if (m.getName() == n) return m;
  throw std::runtime_error("missing module " + n.str());
}
std::string idx(StringRef s, unsigned i) { return goldengate::indexedFASEDName(s, i); }
std::string normalize(StringRef s, unsigned i) {
  auto suffix = "_" + std::to_string(i);
  if (i && (s.starts_with("GGFASED") || s.starts_with("fased_") || s.starts_with("fasedBridge_")) && s.ends_with(suffix))
    return s.drop_back(suffix.size()).str();
  return s.str();
}
std::string canonical(FModuleOp m, unsigned i) {
  auto copy = cast<FModuleOp>(m->clone()); OpBuilder b(m.getContext());
  std::function<Attribute(Attribute)> rewrite = [&](Attribute a) -> Attribute {
    if (auto s = dyn_cast<StringAttr>(a)) return b.getStringAttr(normalize(s.getValue(), i));
    if (auto s = dyn_cast<FlatSymbolRefAttr>(a)) return FlatSymbolRefAttr::get(m.getContext(), normalize(s.getValue(), i));
    if (auto xs = dyn_cast<ArrayAttr>(a)) {
      SmallVector<Attribute> out; for (auto x : xs) out.push_back(rewrite(x));
      return b.getArrayAttr(out);
    }
    return a;
  };
  copy->walk([&](Operation *op) {
    NamedAttrList attrs;
    for (auto a : op->getAttrs()) attrs.set(a.getName(), rewrite(a.getValue()));
    op->setAttrs(attrs.getDictionary(m.getContext()));
  });
  auto text = dump(copy); copy.erase(); return text;
}
void profile(CircuitOp c, StringRef name, unsigned size) {
  OpBuilder b(c.getContext());
  if(name=="latency-pipe-llc")c->setAttr("goldengate.fasedMemoryModel",b.getStringAttr(name));
  else {
    c->setAttr("goldengate.fasedDRAMProfile", b.getStringAttr(name));
    c->setAttr("goldengate.fasedDRAMSizeBits", b.getI64IntegerAttr(size));
  }
  c->setAttr("goldengate.fasedBaseCapacity", b.getI64IntegerAttr(goldengate::getFASEDDRAMBaseCapacity(c)));
}
OwningOpRef<ModuleOp> fixture(MLIRContext &ctx, unsigned count, bool selected,
                             StringRef kind, unsigned size) {
  unsigned ids[]{4, 7, 3, 8, 6, 5, 4, 3};
  if (kind == "fcfs" || kind == "frfcfs") { ids[2] = 1; ids[3] = 2; ids[7] = 16; }
  const unsigned data[]{64, 128, 32, 8, 256, 64, 16, 128};
  const unsigned addr[]{35, 32, 40, 33, 36, 42, 35, 32};
  const unsigned flights[]{1, 10, 17, 33, 2, 8, 32, 4};
  auto root = goldengate::test::makeFASEDFRFCFSWriteEgressFixture(ctx,
      flights[0], selected, 0, addr[0], ids[0], data[0]);
  auto c = *root->getOps<CircuitOp>().begin(); OpBuilder b(&ctx);
  profile(c, kind, size);
  auto oldTop = named(c, c.getName()); auto ports = oldTop.getPorts();
  SmallVector<Attribute> rows;
  for (unsigned i = 0; i < count; ++i) {
    auto one = goldengate::test::makeFASEDFRFCFSWriteEgressFixture(ctx,
        flights[i], selected, 0, addr[i], ids[i], data[i]);
    auto single = *one->getOps<CircuitOp>().begin();
    auto key = named(single, "GGFASEDTokenEngine")->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor");
    FModuleOp engine;
    if (i) {
      for (auto p : named(single, single.getName()).getPorts()) if (p.getName().starts_with("fased_")) {
        p.name = b.getStringAttr(idx(p.getName(), i)); ports.push_back(p);
      }
      b.setInsertionPointToEnd(c.getBodyBlock());
      engine = b.create<FModuleOp>(c.getLoc(), b.getStringAttr(idx("GGFASEDTokenEngine", i)),
          ConventionAttr::get(&ctx, Convention::Internal), ArrayRef<PortInfo>{});
    } else engine = named(c, "GGFASEDTokenEngine");
    engine->setAttr("goldengate.bridgeConstructor", key);
    if (count > 1) engine->setAttr("goldengate.fasedModelIndex", b.getI32IntegerAttr(i));
    rows.push_back(b.getDictionaryAttr({
      b.getNamedAttr("class", b.getStringAttr("firesim.lib.bridgeutils.BridgeIOAnnotation")),
      b.getNamedAttr("widgetClass", b.getStringAttr("midas.models.FASEDMemoryTimingModel")),
      b.getNamedAttr("widgetConstructorKey", key)}));
  }
  rows.push_back(b.getDictionaryAttr({b.getNamedAttr("class", b.getStringAttr("test.Target")),
      b.getNamedAttr("target", b.getStringAttr("~" + c.getName().str() + "|" + c.getName().str() + ">other"))}));
  c->setAttr("rawAnnotations", b.getArrayAttr(rows));
  oldTop.erase(); b.setInsertionPointToEnd(c.getBodyBlock());
  auto top = b.create<FModuleOp>(c.getLoc(), b.getStringAttr(c.getName()),
      ConventionAttr::get(&ctx, Convention::Internal), ports);
  goldengate::test::initializeFASEDFRFCFSWriteEgressFixture(top);
  require(succeeded(verify(*root)), "invalid multi DDR input fixture");
  return root;
}
std::multiset<std::string> helperRoutes(FModuleOp owner, unsigned index, StringRef helper="timingModel") {
  std::function<std::string(Value)> leaf = [&](Value v) -> std::string {
    if (auto f = v.getDefiningOp<SubfieldOp>()) return leaf(f.getInput()) + "." + f.getFieldName().str();
    if (auto f = v.getDefiningOp<SubindexOp>()) return leaf(f.getInput()) + "[" + std::to_string(f.getIndex()) + "]";
    if (auto a = dyn_cast<BlockArgument>(v)) return "port." + normalize(owner.getPortName(a.getArgNumber()), index);
    if (auto r = dyn_cast<OpResult>(v)) if (auto i = dyn_cast<InstanceOp>(r.getOwner()))
      return i.getName().str() + "." + normalize(i.getPortNameStr(r.getResultNumber()), index);
    throw std::runtime_error("unexpected timing wrapper expression");
  };
  std::multiset<std::string> result;
  for (auto &op : *owner.getBodyBlock()) if (isa<ConnectOp, StrictConnectOp>(op)) {
    auto d = leaf(op.getOperand(0)), s = leaf(op.getOperand(1));
    if (!StringRef(d).starts_with(helper.str()+".") && !StringRef(s).starts_with(helper.str()+".")) continue;
    std::function<void(Type, std::string, bool)> expand = [&](Type t, std::string path, bool flip) {
      if (auto b = dyn_cast<BundleType>(t)) {
        for (auto e : b.getElements()) expand(e.type, path + "." + e.name.str(), flip != e.isFlip);
      } else if (auto a = dyn_cast<FVectorType>(t)) {
        for (unsigned j = 0; j < a.getNumElements(); ++j) expand(a.getElementType(), path + "[" + std::to_string(j) + "]", flip);
      } else result.insert((flip ? s : d) + path + " <- " + (flip ? d : s) + path);
    };
    expand(op.getOperand(0).getType(), "", false);
  }
  return result;
}
unsigned checkModels(CircuitOp c, unsigned count, unsigned &routes) {
  auto *ctx = c.getContext(); bool selected = c.getName().starts_with("GGSelectedPrint");
  unsigned helpers = 0;
  for (unsigned i = 0; i < count; ++i) {
    auto key = named(c, idx("GGFASEDTokenEngine", i))->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor");
    auto g = goldengate::getFASEDGeometryFromConstructor(key);
    auto one = goldengate::test::makeFASEDFRFCFSWriteEgressFixture(*ctx,
        unsigned(g.maxFlight), selected, 0, g.addrBits, g.idBits, g.dataBits);
    auto single = *one->getOps<CircuitOp>().begin();
    named(single, "GGFASEDTokenEngine")->setAttr("goldengate.bridgeConstructor", key);
    for(StringRef attr:{"goldengate.fasedDRAMProfile","goldengate.fasedDRAMSizeBits",
        "goldengate.fasedBaseCapacity","goldengate.fasedMemoryModel"})
      if(auto value=c->getAttr(attr))single->setAttr(attr,value);
    if (auto banks = c->getAttr("goldengate.fasedLLCBanks"))
      single->setAttr("goldengate.fasedLLCBanks", banks);
    std::string error; pass(goldengate::addFASEDFRFCFSBridge(single, error), error);
    require(succeeded(verify(*one)), "invalid isolated DDR replay");
    std::set<std::string> cluster;
    for (auto m : single.getOps<FModuleOp>()) {
      if (m.getName() == single.getName() || m.getName().ends_with("FASEDWriteEgressWrapper") || m.getName() == "GGFASEDTokenEngine") continue;
      auto target = idx(m.getName(), i); cluster.insert(target);
      require(canonical(named(c, target), i) == canonical(m, 0), "constructor-sized DDR helper replay differs: " + target);
      ++helpers;
    }
    for (auto &name : cluster) for (auto child : named(c, name).getOps<InstanceOp>())
      require(cluster.count(child.getModuleName().str()), "DDR dependency refers to another model cluster");
    std::string base = "GG" + std::string(selected ? "SelectedPrint" : "") + "FASEDFRFCFSBridgeWrapper";
    auto wrapper = named(c, i + 1 == count ? base : base + "_" + std::to_string(i));
    auto actual = helperRoutes(wrapper, i), expected = helperRoutes(named(single, single.getName()), 0);
    require(actual == expected, "DDR timing/egress/export routes differ"); routes += actual.size();
    unsigned uses = 0; std::string timing;
    for (auto child : wrapper.getOps<InstanceOp>()) if (child.getName() == "timingModel") timing = child.getModuleName().str();
    require(!timing.empty(), "DDR model instance missing");
    c.walk([&](InstanceOp child) { uses += child.getModuleName() == timing; });
    require(uses == 1, "DDR model is shared or disconnected");
    for (auto p : wrapper.getPorts()) for (StringRef closed : {"fased_timing", "fased_read_egress_req", "fased_read_egress_resp", "fased_write_egress_req", "fased_write_egress_resp"})
      require(p.name != idx(closed, i), "DDR timing/egress boundary remains open");
  }
  return helpers;
}
void attachPreserving(CircuitOp c) {
  std::vector<std::pair<Operation *, IRState>> originals;
  for (auto &op : *c.getBodyBlock()) originals.emplace_back(&op, IRState(&op));
  auto raw = c->getAttrOfType<ArrayAttr>("rawAnnotations");
  std::vector<DictionaryAttr> keys;
  for (auto a : raw) if (auto d = dyn_cast<DictionaryAttr>(a)) if (auto key = d.getAs<DictionaryAttr>("widgetConstructorKey")) keys.push_back(key);
  std::string error; pass(goldengate::addFASEDFRFCFSBridge(c, error), error);
  for (auto &[op, state] : originals) require(state == IRState(op), "DDR attachment changed an original operation or body");
  auto current = c->getAttrOfType<ArrayAttr>("rawAnnotations");
  require(raw.size() == current.size(), "DDR attachment lost annotations");
  std::vector<DictionaryAttr> after;
  for (auto a : current) if (auto d = dyn_cast<DictionaryAttr>(a)) if (auto key = d.getAs<DictionaryAttr>("widgetConstructorKey")) after.push_back(key);
  require(keys == after, "DDR attachment changed constructor order or contents");
}

// Export the exact attached timing dependency clusters at their request,
// functional-egress and programming ports for comparison with original Scala.
// Wrapper attachment and preservation are checked separately above.
void exportTiming(CircuitOp c, unsigned count) {
  auto *ctx = c.getContext(); OpBuilder b(ctx);
  SmallVector<PortInfo> ports{{b.getStringAttr("clock"), ClockType::get(ctx), Direction::In}};
  SmallVector<FModuleOp> models;
  std::set<Operation *> keep;
  for (unsigned i = 0; i < count; ++i) {
    FModuleOp model;
    auto key = named(c, idx("GGFASEDTokenEngine", i))->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor");
    auto g = goldengate::getFASEDGeometryFromConstructor(key);
    auto name = idx("GGFASEDFRFCFSTimingModel" + std::to_string(std::min<uint64_t>(
        g.maxFlight, goldengate::getFASEDDRAMBaseCapacity(c))), i);
    model = named(c, name); models.push_back(model);
    for (auto p : model.getPorts()) if (p.getName() != "clock") {
      p.name = b.getStringAttr(p.getName().str() + "_" + std::to_string(i));
      ports.push_back(p);
    }
  }
  std::function<void(FModuleOp)> visit = [&](FModuleOp m) {
    if (!keep.insert(m.getOperation()).second) return;
    for (auto child : m.getOps<InstanceOp>()) visit(named(c, child.getModuleName()));
  };
  for (auto m : models) visit(m);
  b.setInsertionPointToEnd(c.getBodyBlock());
  auto top = b.create<FModuleOp>(c.getLoc(), b.getStringAttr("MultiFASEDDDRNative"),
      ConventionAttr::get(ctx, Convention::Internal), ports);
  keep.insert(top.getOperation()); b.setInsertionPointToStart(top.getBodyBlock());
  unsigned outer = 1;
  for (auto [index, model] : llvm::enumerate(models)) {
    auto child = b.create<InstanceOp>(c.getLoc(), model, "model_" + std::to_string(index));
    for (auto [i, p] : llvm::enumerate(model.getPorts())) {
      Value arg = top.getArgument(p.getName() == "clock" ? 0 : outer++);
      b.create<ConnectOp>(c.getLoc(), p.direction == Direction::In ? child.getResult(i) : arg,
          p.direction == Direction::In ? arg : child.getResult(i));
    }
  }
  require(outer == top.getNumPorts(), "DDR export port count differs");
  for (auto m : llvm::make_early_inc_range(c.getOps<FModuleOp>())) if (!keep.count(m.getOperation())) m.erase();
  c.setName(top.getName()); c->removeAttr("rawAnnotations");
}
} // namespace

#ifndef GOLDENGATE_MULTI_DDR_FIXTURE_ONLY
int main(int argc, char **argv) {
  try {
    MLIRContext ctx; ctx.loadDialect<FIRRTLDialect, circt::hw::HWDialect>();
    if ((argc == 6 || argc == 7) && StringRef(argv[1]) == "--export") {
      unsigned count = std::stoul(argv[3]), size = std::stoul(argv[5]);
      require(count > 0 && count <= 8 && (size == 33 || size == 34 || size == 36), "invalid export count/organization");
      StringRef kind(argv[4]); require(kind == "fcfs" || kind == "fcfs-llc" || kind == "frfcfs" || kind == "frfcfs-llc", "invalid export profile");
      auto root = fixture(ctx, count, false, kind, size); auto c = *root->getOps<CircuitOp>().begin();
      if (argc == 7) {
        unsigned banks = std::stoul(argv[6]);
        require(banks == 2 && kind == "frfcfs-llc", "banked export requires the two-bank FRFCFS LLC profile");
        c->setAttr("goldengate.fasedLLCBanks", IntegerAttr::get(IntegerType::get(&ctx, 32), banks));
      }
      attachPreserving(c); unsigned routes = 0; checkModels(c, count, routes);
      exportTiming(c, count); require(succeeded(verify(*root)), "invalid DDR export");
      std::error_code ec; llvm::raw_fd_ostream out(argv[2], ec); require(!ec, "DDR export output"); root->print(out); out << '\n';
      return 0;
    }
    if (argc == 5 && StringRef(argv[1]) == "--attach") {
      auto root = parseSourceFile<ModuleOp>(argv[2], &ctx);
      require(bool(root) && succeeded(verify(*root)), "invalid original DDR snapshot");
      auto c = *root->getOps<CircuitOp>().begin(); unsigned count; std::string error;
      pass(goldengate::getFASEDModelCount(c, count, error), error);
      attachPreserving(c); require(succeeded(verify(*root)), "invalid attached original DDR snapshot");
      unsigned routes = 0, helpers = checkModels(c, count, routes);
      std::error_code ec; llvm::raw_fd_ostream out(argv[3], ec); require(!ec, "snapshot output"); root->print(out); out << '\n'; out.close();
      llvm::raw_fd_ostream report(argv[4], ec); require(!ec, "DDR report output");
      report << llvm::formatv("{0:2}", llvm::json::Value(llvm::json::Object{
        {"passed", true}, {"models", count}, {"helper_body_replays", helpers},
        {"wrapper_leaf_routes", routes}, {"original_operations_preserved", true},
        {"source_constructor_order_preserved", true}, {"scope", "Per-model DDR timing attachment and exact isolated helper replay; not complete simulator or source RTL equivalence."}})) << '\n';
      return 0;
    }
    require(argc == 1, "expected no arguments, --export output.mlir count profile size [banks], or --attach input.mlir output.mlir report.json");
    unsigned models = 0, helpers = 0, routes = 0, cases = 0, negatives = 0;
    for (StringRef kind : {"fcfs", "fcfs-llc", "frfcfs", "frfcfs-llc"})
      for (unsigned count : {1u, 2u, 4u, 8u}) for (bool selected : {false, true}) {
        auto root = fixture(ctx, count, selected, kind, count == 2 ? 33 : count == 4 ? 36 : 34);
        auto c = *root->getOps<CircuitOp>().begin(); attachPreserving(c);
        require(succeeded(verify(*root)), "invalid multiple DDR timing circuit");
        helpers += checkModels(c, count, routes); models += count; ++cases;
        auto saved = IRState(root.get()); std::string error;
        require(failed(goldengate::addFASEDFRFCFSBridge(c, error)) && !error.empty() && saved == IRState(root.get()), "repeated DDR attachment changed circuit");
      }
    for (unsigned size : {34u, 36u}) for (bool selected : {false, true}) {
      auto root = fixture(ctx, 2, selected, "frfcfs-llc", size);
      auto c = *root->getOps<CircuitOp>().begin();
      c->setAttr("goldengate.fasedLLCBanks", IntegerAttr::get(IntegerType::get(&ctx, 32), 2));
      attachPreserving(c);
      require(succeeded(verify(*root)), "invalid independent banked DDR timing circuit");
      helpers += checkModels(c, 2, routes); models += 2; ++cases;
    }
    for (unsigned bad = 0; bad < 8; ++bad) {
      auto root = fixture(ctx, 4, false, "frfcfs-llc", 36);
      auto c = *root->getOps<CircuitOp>().begin(); OpBuilder b(&ctx);
      auto engine = named(c, "GGFASEDTokenEngine_3");
      if (bad == 0) {
        auto top = named(c, c.getName()); auto names = llvm::to_vector(top.getPortNames());
        for (auto &n : names) if (cast<StringAttr>(n).getValue() == "fased_model_reset_3") n = b.getStringAttr("broken_reset");
        top.setPortNames(names);
      } else if (bad == 1) {
        b.setInsertionPointToEnd(c.getBodyBlock());
        b.create<FModuleOp>(c.getLoc(), b.getStringAttr("GGFASEDAXI4Releaser_3"),
            ConventionAttr::get(&ctx, Convention::Internal), ArrayRef<PortInfo>{});
      } else if (bad == 2) engine->setAttr("goldengate.fasedModelIndex", b.getI32IntegerAttr(0));
      else if (bad == 3) c->setAttr("goldengate.fasedDRAMSizeBits", b.getI64IntegerAttr(127));
      else {
        NamedAttrList key(engine->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor"));
        NamedAttrList widths(cast<DictionaryAttr>(key.get("axi4Widths"))), edge(cast<DictionaryAttr>(key.get("axi4Edge")));
        if (bad == 4) widths.set("idBits", b.getBoolAttr(true));
        if (bad == 5) edge.set("maxFlight", b.getBoolAttr(true));
        if (bad == 6) widths.set("idBits", b.getI64IntegerAttr(2));
        if (bad == 7) edge.set("idReuse", b.getI64IntegerAttr(-1));
        key.set("axi4Widths", widths.getDictionary(&ctx)); key.set("axi4Edge", edge.getDictionary(&ctx));
        auto constructor = key.getDictionary(&ctx); engine->setAttr("goldengate.bridgeConstructor", constructor);
        auto raw = c->getAttrOfType<ArrayAttr>("rawAnnotations");
        SmallVector<Attribute> rows(raw.begin(), raw.end());
        NamedAttrList row(cast<DictionaryAttr>(rows[3])); row.set("widgetConstructorKey", constructor); rows[3] = row.getDictionary(&ctx);
        c->setAttr("rawAnnotations", b.getArrayAttr(rows));
      }
      auto saved = IRState(root.get()); std::string error;
      require(failed(goldengate::addFASEDFRFCFSBridge(c, error)) && !error.empty() && saved == IRState(root.get()), "late DDR failure changed original circuit"); ++negatives;
    }
    llvm::outs() << "Multi FASED DDR timing: " << cases << " configurations, " << models
      << " models, " << helpers << " helper body replays, " << routes << " wrapper leaf routes, "
      << cases << " repeats and " << negatives << " atomic negatives passed\n";
    return 0;
  } catch (const std::exception &e) { llvm::errs() << e.what() << '\n'; return 1; }
}

#endif

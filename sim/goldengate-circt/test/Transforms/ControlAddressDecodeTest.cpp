#include "goldengate/CospikeControl.h"
// See LICENSE for license details.
#include "goldengate/ControlAddressDecode.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/APSInt.h"
#include "llvm/Support/raw_ostream.h"
#include <array>
#include <deque>
#include <map>
#include <random>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool ok, llvm::StringRef message) {
  if (!ok) throw std::runtime_error(message.str());
}
FModuleOp named(CircuitOp c, llvm::StringRef name) {
  for (auto m : c.getOps<FModuleOp>()) if (m.getName() == name) return m;
  throw std::runtime_error("missing module");
}
struct Interpreter {
  FModuleOp module;
  std::map<std::string, Value> drivers;
  std::map<std::string, uint64_t> memo;
  llvm::DenseMap<Value, uint64_t> state;
  std::string key(Value v) {
    if (auto f = v.getDefiningOp<SubfieldOp>()) return key(f.getInput()) + "." + f.getFieldName().str();
    if (auto f = v.getDefiningOp<SubindexOp>()) return key(f.getInput()) + "[" + std::to_string(f.getIndex()) + "]";
    return std::to_string(reinterpret_cast<uintptr_t>(v.getAsOpaquePointer()));
  }
  Interpreter(FModuleOp m) : module(m) {
    for (auto c : m.getOps<StrictConnectOp>())
      require(drivers.emplace(key(c.getDest()), c.getSrc()).second, "multiple drivers");
    for (auto r : m.getOps<RegOp>()) state[r.getResult()] = 0;
    for (auto r : m.getOps<RegResetOp>()) state[r.getResult()] = 0;
  }
  Value arg(unsigned i) { return module.getBodyBlock()->getArgument(i); }
  uint64_t output(unsigned i, llvm::StringRef field) { return eval(drivers.at(key(arg(i)) + "." + field.str())); }
  uint64_t eval(Value v) {
    auto k = key(v); if (memo.count(k)) return memo.at(k);
    auto *op = v.getDefiningOp(); uint64_t n;
    if (isa_and_nonnull<RegOp, RegResetOp>(op)) n = state.lookup(v);
    else if (drivers.count(k)) n = eval(drivers.at(k));
    else if (auto c = dyn_cast_or_null<ConstantOp>(op)) n = c.getValue().getZExtValue();
    else if (isa_and_nonnull<AddPrimOp>(op)) n = eval(op->getOperand(0)) + eval(op->getOperand(1));
    else if (isa_and_nonnull<SubPrimOp>(op)) n = eval(op->getOperand(0)) - eval(op->getOperand(1));
    else if (isa_and_nonnull<AndPrimOp>(op)) n = eval(op->getOperand(0)) & eval(op->getOperand(1));
    else if (isa_and_nonnull<XorPrimOp>(op)) n = eval(op->getOperand(0)) ^ eval(op->getOperand(1));
    else if (isa_and_nonnull<EQPrimOp>(op)) n = eval(op->getOperand(0)) == eval(op->getOperand(1));
    else if (isa_and_nonnull<LTPrimOp>(op)) n = eval(op->getOperand(0)) < eval(op->getOperand(1));
    else if (isa_and_nonnull<GTPrimOp>(op)) n = eval(op->getOperand(0)) > eval(op->getOperand(1));
    else if (isa_and_nonnull<NotPrimOp>(op)) n = !eval(op->getOperand(0));
    else if (isa_and_nonnull<CatPrimOp>(op)) n = (eval(op->getOperand(0)) << cast<UIntType>(op->getOperand(1).getType()).getWidthOrSentinel()) | eval(op->getOperand(1));
    else if (isa_and_nonnull<PadPrimOp>(op)) n = eval(op->getOperand(0));
    else if (isa_and_nonnull<MuxPrimOp>(op)) n = eval(op->getOperand(eval(op->getOperand(0)) ? 1 : 2));
    else if (auto bits = dyn_cast_or_null<BitsPrimOp>(op))
      n = (eval(bits.getInput()) >> bits.getLo()) & ((uint64_t(1) << (bits.getHi() - bits.getLo() + 1)) - 1);
    else throw std::runtime_error("unsupported operation or missing driver");
    unsigned width = cast<UIntType>(v.getType()).getWidthOrSentinel();
    if (width < 64) n &= (uint64_t(1) << width) - 1;
    memo[k] = n; return n;
  }
  void edge() {
    llvm::DenseMap<Value, uint64_t> next;
    for (auto r : module.getOps<RegOp>()) next[r.getResult()] = eval(drivers.at(key(r.getResult())));
    for (auto r : module.getOps<RegResetOp>())
      next[r.getResult()] = eval(r.getResetSignal()) ? eval(r.getResetValue()) : eval(drivers.at(key(r.getResult())));
    state = std::move(next);
  }
};
OwningOpRef<ModuleOp> fixture(MLIRContext &context) {
  auto root = parseSourceString<ModuleOp>(R"(module { firrtl.circuit "GGControlErrorWrapper" {
    firrtl.module @GGControlErrorWrapper(in %hostClock: !firrtl.clock,
      in %hostReset: !firrtl.uint<1>, out %other: !firrtl.uint<8>) {}
  } })", &context);
  require(bool(root), "fixture parse"); auto c = *root->getOps<CircuitOp>().begin(); OpBuilder b(&context);
  SmallVector<Attribute> annotations;
  for (auto name : {"hostClock", "hostReset", "other"}) annotations.push_back(b.getDictionaryAttr({
      b.getNamedAttr("class", b.getStringAttr("test.Annotation")),
      b.getNamedAttr("target", b.getStringAttr("~GGControlErrorWrapper|GGControlErrorWrapper>" + std::string(name)))}));
  annotations.push_back(b.getDictionaryAttr({b.getNamedAttr("class", b.getStringAttr("test.Internal")),
      b.getNamedAttr("targets", b.getArrayAttr({b.getStringAttr("~GGControlErrorWrapper"),
          b.getStringAttr("~GGControlErrorWrapper|Model>state")}))}));
  c->setAttr("rawAnnotations", b.getArrayAttr(annotations)); return root;
}
const goldengate::ControlMMIORegion regions[]{
    {"BlockDevBridgeModule_0", 0, 128}, {"FASEDMemoryTimingModel_0", 128, 128},
    {"TracerVBridgeModule_0", 256, 64}, {"TSIBridgeModule_0", 320, 64},
    {"LoadMemWidget_0", 384, 64}, {"PeekPokeBridgeModule_0", 448, 32},
    {"UARTBridgeModule_0", 480, 32}, {"ClockBridgeModule_0", 512, 32},
    {"SimulationMaster_0", 544, 16}, {"ResetPulseBridgeModule_0", 560, 8},
    {"CPUManagedStreamEngine_0", 568, 4}};
unsigned samples = 0;
void checkDecoder(FModuleOp helper, unsigned width,
                  llvm::ArrayRef<goldengate::ControlMMIORegion> entries) {
  Interpreter sim(helper);
  require(helper.getOps<RegOp>().empty() && helper.getOps<RegResetOp>().empty() &&
      helper.getOps<MemOp>().empty(), "decoder must be combinational");
  auto catalog = helper->getAttrOfType<ArrayAttr>("goldengate.controlRegions");
  require(catalog && catalog.size() == entries.size(), "region catalog lost");
  for (auto [i, entry] : llvm::enumerate(entries)) {
    auto row = cast<DictionaryAttr>(catalog[i]);
    require(row.getAs<StringAttr>("name").getValue() == entry.name &&
        row.getAs<IntegerAttr>("start").getValue().getZExtValue() == entry.start &&
        row.getAs<IntegerAttr>("size").getValue().getZExtValue() == entry.size &&
        row.getAs<IntegerAttr>("slave").getInt() == int64_t(i), "region catalog differs");
  }
  uint64_t mask = (uint64_t(1) << width) - 1;
  auto sample = [&](uint64_t aw, uint64_t ar) {
    ++samples; sim.memo.clear(); sim.memo[sim.key(sim.arg(0))] = aw; sim.memo[sim.key(sim.arg(1))] = ar;
    for (unsigned ch = 0; ch < 2; ++ch) {
      uint64_t address = ch ? ar : aw, onehot = 0; unsigned target = entries.size();
      for (auto [i, region] : llvm::enumerate(entries))
        if (address >= region.start && address - region.start < region.size) {
          onehot = uint64_t(1) << i; target = i;
        }
      require(sim.eval(sim.arg(2 + ch)) == onehot && sim.eval(sim.arg(4 + ch)) == target &&
          sim.eval(sim.arg(6 + ch)) == (onehot == 0), "region selection or error encoding differs");
    }
  };
  for (auto region : entries) {
    for (uint64_t delta = 0; delta < std::min(uint64_t(1024), region.size); ++delta)
      sample(region.start + delta, region.start + region.size - 1 - delta);
    for (auto address : {region.start, region.start + region.size - 1,
                         (region.start + region.size) & mask, (region.start - 1) & mask})
      sample(address, mask - address);
  }
  std::mt19937_64 random(176);
  for (unsigned i = 0; i < 20000; ++i) sample(random() & mask, random() & mask);
}
void checkMap(MLIRContext &context, unsigned width,
              llvm::ArrayRef<goldengate::ControlMMIORegion> entries) {
  auto root = fixture(context); auto c = *root->getOps<CircuitOp>().begin(); std::string error;
  require(succeeded(goldengate::addControlAddressDecode(c, width, entries, error)), error);
  require(succeeded(verify(*root)), "decoder invalid");
  checkDecoder(named(c, "GGControlAddressDecode"), width, entries);
}
void allocation(MLIRContext &context) {
  // FPGATop registration order: master, BridgeIO annotations, LoadMem, stream.
  const goldengate::ControlMMIOWidget widgets[]{
      {"SimulationMaster_0", 3}, {"PeekPokeBridgeModule_0", 7},
      {"ResetPulseBridgeModule_0", 2}, {"BlockDevBridgeModule_0", 26},
      {"UARTBridgeModule_0", 6}, {"FASEDMemoryTimingModel_0", 21},
      {"TracerVBridgeModule_0", 15}, {"TSIBridgeModule_0", 9},
      {"ClockBridgeModule_0", 6}, {"LoadMemWidget_0", 9},
      {"CPUManagedStreamEngine_0", 1}};
  SmallVector<goldengate::ControlMMIORegion> allocated;
  std::string error;
  require(succeeded(goldengate::allocateControlMMIORegions(25, widgets, allocated, error)), error);
  require(allocated.size() == std::size(regions), "baseline allocation count");
  for (auto [i, expected] : llvm::enumerate(regions))
    require(allocated[i].name == expected.name && allocated[i].start == expected.start &&
        allocated[i].size == expected.size, "HasWidgets allocation differs from immutable U250 map");
  checkMap(context, 25, allocated);

  // Two synthesized Print widgets register after existing BridgeIO peers and
  // before LoadMem/stream. Six MMIO words round to 32 bytes, with stable ties.
  SmallVector<goldengate::ControlMMIOWidget> enabled(std::begin(widgets), std::end(widgets));
  enabled.insert(enabled.begin() + 9, {{"PrintBridgeModule_0", 6}, {"PrintBridgeModule_1", 6}});
  require(succeeded(goldengate::allocateControlMMIORegions(25, enabled, allocated, error)), error);
  require(allocated.size() == 13 && allocated[8].name == "PrintBridgeModule_0" &&
      allocated[8].start == 0x220 && allocated[8].size == 0x20 &&
      allocated[9].name == "PrintBridgeModule_1" && allocated[9].start == 0x240 &&
      allocated[10].name == "SimulationMaster_0" && allocated[10].start == 0x260 &&
      allocated[11].start == 0x270 && allocated[12].start == 0x278,
      "Print allocation did not shift smaller widgets in stable order");
  checkMap(context, 25, allocated);

  // Custom regions replace bank-derived size, including an empty custom bank.
  // Equal-size ties must follow input order, even when names sort differently.
  const goldengate::ControlMMIOWidget custom[]{
      {"z", 0, 8}, {"a", 1, 8}, {"large", 1, 32}, {"rounded", 3}};
  require(succeeded(goldengate::allocateControlMMIORegions(6, custom, allocated, error)), error);
  require(allocated[0].name == "large" && allocated[0].start == 0 &&
      allocated[1].name == "rounded" && allocated[1].start == 32 &&
      allocated[2].name == "z" && allocated[2].start == 48 &&
      allocated[3].name == "a" && allocated[3].start == 56, "custom/tie allocation differs");
  checkMap(context, 6, allocated);
  const goldengate::ControlMMIOWidget full[]{{"full", uint64_t(1) << 61}};
  require(succeeded(goldengate::allocateControlMMIORegions(63, full, allocated, error)) &&
      allocated[0].size == uint64_t(1) << 63, "full address space allocation failed");
  checkMap(context, 63, allocated);

  // Each FRFCFS + LLC instance needs 68 words rounded to a 512-byte
  // region. Eight fit exactly in Vitis's default aperture, nine overflow.
  std::deque<std::string> names;
  SmallVector<goldengate::ControlMMIOWidget> models;
  for (unsigned i = 0; i < 9; ++i) {
    names.push_back("FASEDMemoryTimingModel_" + std::to_string(i));
    models.push_back({names.back(), 68});
  }
  require(succeeded(goldengate::allocateControlMMIORegions(
              12, ArrayRef(models).take_front(8), allocated, error)), error);
  require(allocated.size() == 8 && allocated.back().start == 3584,
          "exact 4 KiB allocation differs");
  models.push_back({"SimulationMaster_0", 4});
  require(failed(goldengate::allocateControlMMIORegions(12, models, allocated, error)) &&
              error.find("4624 bytes required, 4096 available") != std::string::npos &&
              error.find("--control-address-bits=13") != std::string::npos &&
              allocated.size() == 8, "missing full allocation diagnostic");
  require(succeeded(goldengate::allocateControlMMIORegions(13, models, allocated, error)), error);
  require(allocated[8].start == 4096 && allocated[9].start == 4608,
          "widened control regions alias");
  checkMap(context, 13, allocated);
  const goldengate::ControlMMIOWidget oversized[]{
      {"full", uint64_t(1) << 61}, {"extra", 1}};
  require(failed(goldengate::allocateControlMMIORegions(63, oversized, allocated, error)) &&
              error.find("--control-address-bits") == std::string::npos,
          "unsupported control width suggested");

  for (unsigned bad = 0; bad < 12; ++bad) {
    SmallVector<goldengate::ControlMMIOWidget> invalid{{"widget", 1}};
    unsigned width = 25;
    if (bad == 0) width = 0;
    if (bad == 1) width = 64;
    if (bad == 2) invalid.clear();
    if (bad == 3) invalid[0].name = "";
    if (bad == 4) invalid.push_back(invalid[0]);
    if (bad == 5) invalid[0].registerCount = 0;
    if (bad == 6) invalid[0].registerCount = UINT64_MAX;
    if (bad == 7) invalid[0].customSize = 0;
    if (bad == 8) invalid[0].customSize = 12;
    if (bad == 9) invalid[0].customSize = uint64_t(1) << 26;
    if (bad == 10) {
      width = 4; invalid = {{"first", 3}, {"second", 1}};
    }
    if (bad == 11) {
      width = 63; invalid[0].registerCount = (uint64_t(1) << 61) + 1;
    }
    SmallVector<goldengate::ControlMMIORegion> result{{"sentinel", 123, 456}};
    require(failed(goldengate::allocateControlMMIORegions(width, invalid, result, error)),
        "invalid allocation accepted");
    require(result.size() == 1 && result[0].name == "sentinel" &&
        result[0].start == 123 && result[0].size == 456, "failed allocation changed output");
  }
}
// Build a live CIRCT registry split across two sparse fragments. Deliberately
// reverse row and module order: allocation must follow widget registration,
// while register identity comes from offsets rather than visitation order.
void registry(MLIRContext &context) {
  const unsigned counts[]{1, 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63};
  auto setup = [&](CircuitOp c, unsigned count, unsigned fault) {
    OpBuilder b(&context); b.setInsertionPointToEnd(c.getBodyBlock());
    auto uint = [&](unsigned width) { return UIntType::get(&context, width); };
    auto token = BundleType::get(&context, {{b.getStringAttr("ready"), true, uint(1)},
        {b.getStringAttr("valid"), false, uint(1)},
        {b.getStringAttr("bits"), false, uint(fault == 13 ? 64 : 32)}});
    auto lanes = FVectorType::get(token, count + (fault == 14));
    auto mcr = BundleType::get(&context, {{b.getStringAttr("read"), false, lanes},
        {b.getStringAttr("write"), fault != 15, lanes},
        {b.getStringAttr("wstrb"), true, uint(fault == 16 ? 8 : 4)}});
    SmallVector<PortInfo> ports{{b.getStringAttr(fault == 17 ? "wrong" : "mcr"), mcr,
        fault == 18 ? Direction::Out : Direction::In}};
    if (fault != 19) b.create<FModuleOp>(c.getLoc(), b.getStringAttr("Adapter"),
        ConventionAttr::get(&context, Convention::Internal), ports);
    for (unsigned fragment = 0; fragment < (count == 1 ? 1u : 2u); ++fragment) {
      auto bank = b.create<FModuleOp>(c.getLoc(), b.getStringAttr(fragment ? "Odd" : "Even"),
          ConventionAttr::get(&context, Convention::Internal), ArrayRef<PortInfo>{});
      SmallVector<Attribute> rows;
      for (unsigned j = count; j-- > 0;) if (j % 2 == fragment) {
        unsigned offset = 4 * j;
        if (j == 0 && fault == 0) offset = 1;
        if (j == 0 && fault == 1) offset = 4;
        if (j == count - 1 && fault == 2) offset += 4;
        auto row = b.getDictionaryAttr({
            b.getNamedAttr("name", b.getStringAttr(j == 0 && fault == 3 ? "word1" :
                j == 0 && fault == 4 ? "" : "word" + std::to_string(j))),
            b.getNamedAttr("offset", b.getI64IntegerAttr(j == 0 && fault == 5 ? -4 : int64_t(offset))),
            b.getNamedAttr("readable", b.getBoolAttr(fault != 6)),
            b.getNamedAttr("writeable", b.getBoolAttr(false))});
        NamedAttrList attrs(row);
        if (j == 0 && fault == 7) attrs.erase("name");
        if (j == 0 && fault == 8) attrs.erase("offset");
        if (j == 0 && fault == 9) attrs.erase("readable");
        if (j == 0 && fault == 10) attrs.erase("writeable");
        rows.push_back(j == 0 && fault == 11 ? Attribute(b.getStringAttr("bad")) :
            Attribute(attrs.getDictionary(&context)));
      }
      if (!(fault == 12 && fragment == 0))
        bank->setAttr("goldengate.mmioRegisters", b.getArrayAttr(rows));
    }
  };
  auto printed = [](ModuleOp root) {
    std::string text; llvm::raw_string_ostream out(text); root.print(out); return text;
  };
  for (auto count : counts) {
    auto root = fixture(context); auto c = *root->getOps<CircuitOp>().begin();
    setup(c, count, 99);
    auto before = printed(*root);
    SmallVector<llvm::StringRef> modules = count == 1 ? SmallVector<llvm::StringRef>{"Even"} :
        SmallVector<llvm::StringRef>{"Odd", "Even"};
    goldengate::ControlMMIOWidget widget{"sentinel", 999, 8}; std::string error;
    require(succeeded(goldengate::deriveControlMMIOWidget(c, "stream", "Adapter", modules, widget, error)), error);
    require(widget.name == "stream" && widget.registerCount == count && !widget.customSize,
        "live registry count or identity differs");
    require(printed(*root) == before, "registry query mutated IR");
    // Allocation can query the complete fragments before the adapter exists.
    // Removing the adapter must not change identity/count/IR; typed validation
    // remains mandatory when the adapter is subsequently assembled.
    named(c, "Adapter").erase();
    auto withoutAdapter = printed(*root);
    goldengate::ControlMMIOWidget early{"sentinel", 999, 8};
    require(succeeded(goldengate::deriveControlMMIORegistry(c, "stream", modules, early, error)) &&
        early.name == widget.name && early.registerCount == widget.registerCount && !early.customSize &&
        printed(*root) == withoutAdapter, "early fragment allocation differs or mutated IR");
    require(failed(goldengate::deriveControlMMIOWidget(c, "stream", "Adapter", modules, early, error)) &&
        early.name == widget.name && early.registerCount == count && !early.customSize &&
        printed(*root) == withoutAdapter, "missing late adapter accepted or changed result");
    // A growing stream bank moves ahead of its peer when rounded size grows.
    // At equal sizes it stays first, preserving registration order.
    const goldengate::ControlMMIOWidget widgets[]{widget, {"peer", 3}};
    SmallVector<goldengate::ControlMMIORegion> regions;
    require(succeeded(goldengate::allocateControlMMIORegions(12, widgets, regions, error)), error);
    auto index = count <= 2 ? 1u : 0u;
    uint64_t bytes = 4; while (bytes < 4 * count) bytes *= 2;
    require(regions[index].name == "stream" && regions[index].size == bytes &&
        regions[index].start == (index ? 16 : 0), "derived growth/tie allocation differs");
  }
  for (unsigned fault = 0; fault < 25; ++fault) {
    auto root = fixture(context); auto c = *root->getOps<CircuitOp>().begin(); setup(c, 9, fault);
    SmallVector<llvm::StringRef> modules{"Odd", "Even"};
    if (fault == 20) modules.push_back("Even");
    if (fault == 21) modules[0] = "Missing";
    if (fault == 22) modules[0] = "";
    if (fault == 23) modules.clear();
    auto before = printed(*root); std::string error;
    goldengate::ControlMMIOWidget widget{"sentinel", 999, 8};
    require(failed(goldengate::deriveControlMMIOWidget(c, fault == 24 ? "" : "stream",
        "Adapter", modules, widget, error)) && !error.empty(), "bad live registry accepted");
    require(widget.name == "sentinel" && widget.registerCount == 999 && widget.customSize == 8 &&
        printed(*root) == before, "failed registry query changed output or IR");
    // Adapter faults do not affect the fragment registry; every fragment fault
    // must still fail atomically before address allocation.
    bool fragmentFault = fault < 13 || fault >= 20;
    bool ok = succeeded(goldengate::deriveControlMMIORegistry(c,
        fault == 24 ? "" : "stream", modules, widget, error));
    require(ok == !fragmentFault, "early fragment validation differs");
    require(printed(*root) == before, "early registry query mutated IR");
    if (fragmentFault) require(widget.name == "sentinel" && widget.registerCount == 999 &&
        widget.customSize == 8 && !error.empty(), "failed early query changed result");
    else require(widget.name == "stream" && widget.registerCount == 9 && !widget.customSize,
        "adapter-independent registry count differs");
  }
}
void mapping(MLIRContext &context) {
  auto root = fixture(context); auto c = *root->getOps<CircuitOp>().begin(); std::string error;
  require(succeeded(goldengate::addControlAddressDecode(c, 25, regions, error)), error);
  auto wrapper = named(c, "GGControlDecodeWrapper"), helper = named(c, "GGControlAddressDecode");
  require(wrapper.getNumPorts() == 11 && helper.getNumPorts() == 8, "wrong decoder boundary");
  Interpreter keys(helper); std::map<std::string, Value> wires; InstanceOp decoder, sim;
  for (auto instance : wrapper.getOps<InstanceOp>()) {
    if (instance.getName() == "controlDecode") decoder = instance;
    if (instance.getName() == "sim") sim = instance;
  }
  for (auto connect : wrapper.getOps<StrictConnectOp>()) wires.emplace(keys.key(connect.getDest()), connect.getSrc());
  for (unsigned i = 0; i < helper.getNumPorts(); ++i) {
    Value external = wrapper.getBodyBlock()->getArgument(i + 3);
    require(wires.at(keys.key(i < 2 ? decoder.getResult(i) : external)) ==
        (i < 2 ? external : decoder.getResult(i)), "decoder binding differs");
    require(wrapper.getPortName(i + 3) == "ctrl_decode_" + helper.getPortName(i).str(), "decoder field name differs");
  }
  unsigned copied = 0;
  for (auto connect : wrapper.getOps<ConnectOp>()) {
    unsigned i = copied++;
    require(connect.getDest() == (i < 2 ? sim.getResult(i) : wrapper.getBodyBlock()->getArgument(i)) &&
        connect.getSrc() == (i < 2 ? wrapper.getBodyBlock()->getArgument(i) : sim.getResult(i)), "copied port binding differs");
  }
  require(copied == 3, "copied port missing");
  auto raw = c->getAttrOfType<ArrayAttr>("rawAnnotations"); require(raw.size() == 4, "annotations lost");
  for (unsigned i = 0; i < 3; ++i)
    require(cast<DictionaryAttr>(raw[i]).getAs<StringAttr>("target").getValue() ==
        "~GGControlDecodeWrapper|GGControlDecodeWrapper>" + wrapper.getPortName(i).str(), "copied target transfer differs");
  auto targets = cast<DictionaryAttr>(raw[3]).getAs<ArrayAttr>("targets");
  require(cast<StringAttr>(targets[0]).getValue() == "~GGControlDecodeWrapper" &&
      cast<StringAttr>(targets[1]).getValue() == "~GGControlDecodeWrapper|Model>state", "internal identity transfer differs");
}
void rejection(MLIRContext &context) {
  for (unsigned bad = 0; bad < 15; ++bad) {
    auto root = fixture(context); auto c = *root->getOps<CircuitOp>().begin(); auto top = named(c, "GGControlErrorWrapper");
    OpBuilder b(&context); unsigned address = 25;
    SmallVector<goldengate::ControlMMIORegion> entries(std::begin(regions), std::end(regions));
    if (bad == 0) c.setName("WrongTop"); if (bad == 1) c->removeAttr("rawAnnotations");
    if (bad == 2) {
      SmallVector<Attribute> names(top.getPortNames().begin(), top.getPortNames().end());
      names[2] = b.getStringAttr("ctrl_decode_aw_addr"); top.setPortNames(names);
    }
    if (bad == 3) { b.setInsertionPointToStart(top.getBodyBlock()); b.create<InstanceOp>(c.getLoc(), top, "used"); }
    if (bad == 4 || bad == 5) {
      b.setInsertionPointToEnd(c.getBodyBlock()); b.create<FModuleOp>(c.getLoc(), b.getStringAttr(
          bad == 4 ? "GGControlAddressDecode" : "GGControlDecodeWrapper"), top.getConventionAttr(), ArrayRef<PortInfo>{});
    }
    if (bad == 6) address = 0; if (bad == 7) address = 64;
    if (bad == 8) entries.clear(); if (bad == 9) entries[0].size = 0;
    if (bad == 10) entries[0].start = uint64_t(1) << address;
    if (bad == 11) entries[0].size = UINT64_MAX;
    if (bad == 12) entries[0].name = "";
    if (bad == 13) entries[1].name = entries[0].name;
    if (bad == 14) entries[1].start = 0;
    std::string before, after, error; { llvm::raw_string_ostream out(before); root->print(out); }
    require(failed(goldengate::addControlAddressDecode(c, address, entries, error)), "bad decoder accepted");
    { llvm::raw_string_ostream out(after); root->print(out); } require(before == after, "rejection mutated IR");
  }
}
// Materialized register/MCR contracts for NIC/TracerV/Cospike interleaving.
// The catalog is read-only; the full NIC AXI/queue paths are checked separately.
void multiNICCatalog(MLIRContext &ctx) {
  std::vector<std::string> orders{"NNTT","NTNT","NTTN","TNNT","TNTN","TTNN"};
  for (const char *order : {"CNNTT", "NTCTCN", "CCTTNN", "NNCC"}) orders.push_back(order);
  orders.push_back(""); // No TracerV/NIC means no CPU stream engine or MMIO region.
  orders.push_back(std::string(64, 'N') + std::string(64, 'T'));
  orders.push_back(std::string(65, 'T') + std::string(65, 'N'));
  for (const auto &order : orders) {
    unsigned nicCount=std::count(order.begin(),order.end(),'N');
    unsigned tracerCount=std::count(order.begin(),order.end(),'T');
    unsigned cospikeCount=std::count(order.begin(),order.end(),'C');
    auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);std::string error;
    auto uint=[&](unsigned w){return UIntType::get(&ctx,w,false);};
    auto token=BundleType::get(&ctx,{{b.getStringAttr("ready"),true,uint(1)},
      {b.getStringAttr("valid"),false,uint(1)},{b.getStringAttr("bits"),false,uint(32)}});
    auto add=[&](StringRef name,unsigned words,Direction direction,unsigned offset=0,bool mcr=true) {
      b.setInsertionPointToEnd(c.getBodyBlock());auto lanes=FVectorType::get(token,words);
      auto type=BundleType::get(&ctx,{{b.getStringAttr("read"),false,lanes},
        {b.getStringAttr("write"),true,lanes},{b.getStringAttr("wstrb"),true,uint(4)}});
      SmallVector<PortInfo> ports;if(mcr)ports.push_back({b.getStringAttr("mcr"),type,direction});
      auto m=b.create<FModuleOp>(c.getLoc(),b.getStringAttr(name),ConventionAttr::get(&ctx,Convention::Internal),ports);
      SmallVector<Attribute> rows;
      for(unsigned i=0;i<words;++i)rows.push_back(b.getDictionaryAttr({
        b.getNamedAttr("name",b.getStringAttr(name.str()+"_"+std::to_string(i))),
        b.getNamedAttr("offset",b.getI32IntegerAttr((i+offset)*4)),
        b.getNamedAttr("readable",b.getBoolAttr(true)),b.getNamedAttr("writeable",b.getBoolAttr(false))}));
      m->setAttr("goldengate.mmioRegisters",b.getArrayAttr(rows));return m;
    };
    add("GGSimulationMasterBank",3,Direction::Out);
    add("GGPeekPokeMMIOBank",7,Direction::Out);add("GGPeekPokeMCRFile",7,Direction::In);
    add("GGResetPulseBridge",2,Direction::Out);add("GGResetPulseBridgeMCRFile",2,Direction::In);
    add("GGBlockDevMMIOBank",32,Direction::Out);
    add("GGUARTMMIOBank",6,Direction::Out);add("GGUARTMCRFile",6,Direction::In);
    const StringRef fased[]{"GGFASEDLatencyRegisters","GGFASEDRequestLimits","GGFASEDHistograms",
      "GGFASEDStatistics","GGFASEDFunctionalModelRegister","GGFASEDResponseErrors"};
    for(unsigned i=0;i<6;++i)add(fased[i],1,Direction::Out,i,false);
    add("GGNICMMIOBank",6,Direction::Out);
    for(unsigned i=0;i<nicCount;++i)add("GGNICMCRFile"+(i?"_"+std::to_string(i):""),6,Direction::In);
    for(unsigned i=0;i<tracerCount;++i){auto suffix=i?"_"+std::to_string(i):"";add("GGTracerVTriggerConfig"+std::string(suffix),15,Direction::Out);add("GGTracerVMCRFile"+std::string(suffix),15,Direction::In);}
    for(unsigned i=0;i<cospikeCount;++i) {
      OwningOpRef<FModuleOp> adapter;
      require(succeeded(goldengate::buildCospikeEmptyControl(ctx,c.getLoc(),32,12,
          "GGCospikeMCRFile"+(i?"_"+std::to_string(i):""),i,adapter,error)),error);
      c.getBodyBlock()->getOperations().push_back(adapter.release().getOperation());
    }
    add("GGTSIMMIOBank",9,Direction::Out);add("GGSingleClockBridge",6,Direction::Out);add("GGClockBridgeMCRFile",6,Direction::In);
    const StringRef load[]{"GGLoadMemWriteMMIOBank","GGLoadMemWriteDataWrapper","GGLoadMemReadRequestWrapper","GGLoadMemReadDataWrapper"};
    for(unsigned i=0;i<4;++i)add(load[i],1,Direction::Out,i,false);
    add("GGLoadMemMCRFile",4,Direction::In);
    auto counts=add("GGCPUStreamCountBank",2*nicCount+tracerCount+cospikeCount,Direction::Out);add("GGCPUStreamMCRFile",2*nicCount+tracerCount+cospikeCount,Direction::In);
    auto read=add("GGCPUStreamRead",1,Direction::In,0,false),write=add("GGCPUStreamWrite",1,Direction::In,0,false);
    if (order.empty()) {
      for (StringRef name : {"GGNICMMIOBank", "GGCPUStreamCountBank", "GGCPUStreamMCRFile",
                             "GGCPUStreamRead", "GGCPUStreamWrite"}) named(c,name).erase();
      c->setAttr("rawAnnotations",b.getArrayAttr({}));
      SmallVector<goldengate::ControlMMIOWidget> catalog;
      SmallVector<goldengate::ControlMMIORegion> regions;
      require(succeeded(goldengate::allocateRocketControlMMIORegions(c,32,{},catalog,regions,error)),error);
      require(catalog.size()==9 && regions.size()==9,"no-stream catalog contains a dummy CPU widget");
      for (const auto &widget : catalog)
        require(!widget.name.starts_with("TracerV") && widget.name!="CPUManagedStreamEngine_0",
                "no-stream catalog allocated disabled widgets");
      {
        auto noBlock = cast<CircuitOp>(c->clone());
        noBlock->setAttr("goldengate.blockDevEnabled", b.getBoolAttr(false));
        require(failed(goldengate::allocateRocketControlMMIORegions(noBlock,32,{},catalog,regions,error)),
                "disabled BlockDev accepted an orphan programming bank");
        named(noBlock,"GGBlockDevMMIOBank").erase();
        require(succeeded(goldengate::allocateRocketControlMMIORegions(noBlock,32,{},catalog,regions,error)),error);
        require(catalog.size()==8 && regions.size()==8,"disabled BlockDev retained an MMIO region");
        for (const auto &widget : catalog)
          require(widget.name!="BlockDevBridgeModule_0","disabled BlockDev retained a constructor slot");
        noBlock->setAttr("goldengate.blockDevEnabled",b.getBoolAttr(true));
        require(failed(goldengate::allocateRocketControlMMIORegions(noBlock,32,{},catalog,regions,error)),
                "enabled BlockDev accepted a missing programming bank");
        noBlock.erase();
      }
      {
        auto noUART=cast<CircuitOp>(c->clone());
        noUART->setAttr("goldengate.uartEnabled",b.getBoolAttr(false));
        require(failed(goldengate::allocateRocketControlMMIORegions(noUART,32,{},catalog,regions,error)),
                "disabled UART accepted an orphan programming bank");
        named(noUART,"GGUARTMMIOBank").erase();named(noUART,"GGUARTMCRFile").erase();
        require(succeeded(goldengate::allocateRocketControlMMIORegions(noUART,32,{},catalog,regions,error)),error);
        require(catalog.size()==8&&regions.size()==8,"disabled UART retained an MMIO region");
        for(const auto &widget:catalog)require(widget.name!="UARTBridgeModule_0","disabled UART retained a constructor slot");
        noUART->setAttr("goldengate.uartEnabled",b.getStringAttr("false"));
        require(failed(goldengate::allocateRocketControlMMIORegions(noUART,32,{},catalog,regions,error)),
                "non-Boolean UART selection accepted");
        noUART->setAttr("goldengate.uartEnabled",b.getBoolAttr(true));
        require(failed(goldengate::allocateRocketControlMMIORegions(noUART,32,{},catalog,regions,error)),
                "enabled UART accepted a missing programming bank");
        noUART.erase();
      }
      {
        auto noTSI=cast<CircuitOp>(c->clone());
        noTSI->setAttr("goldengate.tsiEnabled",b.getBoolAttr(false));
        require(failed(goldengate::allocateRocketControlMMIORegions(noTSI,32,{},catalog,regions,error)),
                "disabled TSI accepted an orphan programming bank");
        named(noTSI,"GGTSIMMIOBank").erase();
        require(succeeded(goldengate::allocateRocketControlMMIORegions(noTSI,32,{},catalog,regions,error)),error);
        require(catalog.size()==8&&regions.size()==8,"disabled TSI retained an MMIO region");
        for(const auto &widget:catalog)require(widget.name!="TSIBridgeModule_0","disabled TSI retained a constructor slot");
        noTSI->setAttr("goldengate.tsiEnabled",b.getStringAttr("false"));
        require(failed(goldengate::allocateRocketControlMMIORegions(noTSI,32,{},catalog,regions,error)),"non-Boolean TSI selection accepted");
        noTSI->setAttr("goldengate.tsiEnabled",b.getBoolAttr(true));
        require(failed(goldengate::allocateRocketControlMMIORegions(noTSI,32,{},catalog,regions,error)),"enabled TSI accepted a missing programming bank");
        noTSI.erase();
      }
      // Exercise production allocation after DDR-bank materialization. FCFS
      // shares base16 with LatencyPipe but has a different register catalog.
      auto dump = [](Operation *op) {
        std::string text; llvm::raw_string_ostream os(text); op->print(os); return text;
      };
      {
        require(succeeded(goldengate::allocateRocketControlMMIORegions(
            c,32,{},catalog,regions,error)),error);
        auto originalRegion=llvm::find_if(regions,[](const auto &r){return r.name=="FASEDMemoryTimingModel_0";});
        require(originalRegion!=regions.end(),"original LatencyPipe region missing");
        auto originalSize=originalRegion->size;
        auto latency=cast<CircuitOp>(c->clone());
        latency->setAttr("goldengate.fasedBaseCapacity",b.getI32IntegerAttr(32));
        latency->setAttr("goldengate.fasedMemoryModel",b.getStringAttr("latency-pipe"));
        auto before=dump(latency);
        require(succeeded(goldengate::allocateRocketControlMMIORegions(
            latency,32,{},catalog,regions,error))&&before==dump(latency),
            "base32 LatencyPipe did not keep its programming banks");
        auto region=llvm::find_if(regions,[](const auto &r){return r.name=="FASEDMemoryTimingModel_0";});
        require(region!=regions.end()&&region->size==originalSize,"base32 LatencyPipe used a DDR region");
        latency->setAttr("goldengate.fasedMemoryModel",b.getBoolAttr(true));before=dump(latency);
        require(failed(goldengate::allocateRocketControlMMIORegions(
            latency,32,{},catalog,regions,error))&&before==dump(latency),"untyped latency selection accepted");
        latency->removeAttr("goldengate.fasedMemoryModel");before=dump(latency);
        require(failed(goldengate::allocateRocketControlMMIORegions(
            latency,32,{},catalog,regions,error))&&before==dump(latency),"base32 DDR fallback lost");
        latency.erase();
      }
      for (auto name : fased) named(c, name).erase();
      for (StringRef profile : {"fcfs", "fcfs-llc", "frfcfs", "frfcfs-llc", ""}) {
        unsigned capacity = (profile == "fcfs" || profile == "fcfs-llc") ? 16 : 32;
        unsigned words = profile == "fcfs" ? 58 : profile == "fcfs-llc" ? 66 : profile == "frfcfs" ? 60 : 68;
        if (profile.empty()) c->removeAttr("goldengate.fasedDRAMProfile");
        else c->setAttr("goldengate.fasedDRAMProfile", b.getStringAttr(profile));
        c->setAttr("goldengate.fasedBaseCapacity", b.getI32IntegerAttr(capacity));
        auto ddr = add("GGFASEDFRFCFSMMIO", words, Direction::Out);
        auto before = dump(*root);
        require(succeeded(goldengate::allocateRocketControlMMIORegions(
            c,32,{},catalog,regions,error)), error);
        require(before == dump(*root), "DDR catalog allocation mutated IR");
        auto widget = llvm::find_if(catalog, [](const auto &w) {
          return w.name == "FASEDMemoryTimingModel_0";
        });
        auto region = llvm::find_if(regions, [](const auto &r) {
          return r.name == "FASEDMemoryTimingModel_0";
        });
        require(widget != catalog.end() && widget->registerCount == words &&
            region != regions.end() && region->size == (words > 64 ? 512 : 256),
            "DDR register count or region size differs from selected profile");
        // A stale LatencyPipe fragment must not be silently ignored.
        auto stale = add("GGFASEDRequestLimits",1,Direction::Out,0,false);
        require(failed(goldengate::allocateRocketControlMMIORegions(
            c,32,{},catalog,regions,error)), "mixed DDR/LatencyPipe banks accepted");
        stale.erase();
        ddr.erase();
        ddr = add("GGFASEDFRFCFSMMIO", words-1, Direction::Out);
        require(failed(goldengate::allocateRocketControlMMIORegions(
            c,32,{},catalog,regions,error)), "wrong DDR register count accepted");
        ddr.erase();
      }
      c->removeAttr("goldengate.fasedDRAMProfile");
      c->removeAttr("goldengate.fasedBaseCapacity");
      for(unsigned i=0;i<6;++i)add(fased[i],1,Direction::Out,i,false);
      add("GGTracerVMCRFile",15,Direction::In);
      require(failed(goldengate::allocateRocketControlMMIORegions(c,32,{},catalog,regions,error)),
              "orphan TracerV adapter accepted as a tracing-disabled target");
      continue;
    }
    SmallVector<Attribute> raw,sources,sinks,words;unsigned ni=0,ti=0,ci=0;
    auto stream=[&](const std::string &name,unsigned index){return b.getDictionaryAttr({b.getNamedAttr("name",b.getStringAttr(name)),b.getNamedAttr("index",b.getI64IntegerAttr(index))});};
    auto count=[&](const std::string &name){words.push_back(b.getDictionaryAttr({b.getNamedAttr("name",b.getStringAttr(name+"_count")),b.getNamedAttr("offset",b.getI32IntegerAttr(words.size()*4)),b.getNamedAttr("readable",b.getBoolAttr(true)),b.getNamedAttr("writeable",b.getBoolAttr(false))}));};
    for(char ch:order){bool nic=ch=='N',cospike=ch=='C';unsigned i=nic?ni++:cospike?ci++:ti++;
      const char *widget=nic?"firechip.goldengateimplementations.SimpleNICBridgeModule":cospike?"firechip.goldengateimplementations.CospikeBridgeModule":"firechip.goldengateimplementations.TracerVBridgeModule";
      raw.push_back(b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("firesim.lib.bridgeutils.BridgeIOAnnotation")),b.getNamedAttr("widgetClass",b.getStringAttr(widget))}));
      auto name=std::string(nic?"SIMPLENICBRIDGEMODULE_":cospike?"COSPIKEBRIDGEMODULE_":"TRACERVBRIDGEMODULE_")+std::to_string(i)+"_to_cpu_stream";
      sources.push_back(stream(name,sources.size()));count(name);
    }
    for(unsigned i=0;i<nicCount;++i){auto name="SIMPLENICBRIDGEMODULE_"+std::to_string(i)+"_from_cpu_stream";sinks.push_back(stream(name,i));count(name);}
    c->setAttr("rawAnnotations",b.getArrayAttr(raw));read->setAttr("goldengate.sourceStreams",b.getArrayAttr(sources));write->setAttr("goldengate.sinkStreams",b.getArrayAttr(sinks));counts->setAttr("goldengate.mmioRegisters",b.getArrayAttr(words));
    SmallVector<goldengate::ControlMMIOWidget> catalog;SmallVector<goldengate::ControlMMIORegion> regions;
    auto dump=[&](){std::string text;llvm::raw_string_ostream os(text);root->print(os);return text;};auto before=dump();
    require(succeeded(goldengate::allocateRocketControlMMIORegions(c,32,{},catalog,regions,error)),error);
    require(catalog.size()==10+nicCount+tracerCount+cospikeCount&&regions.size()==catalog.size()&&before==dump(),"multi NIC catalog count or mutation");
    for(auto widget:catalog)if(widget.name.starts_with("CospikeBridgeModule_"))
      require(widget.registerCount==0&&widget.customSize==2,"Cospike zero registers lost its two-byte region");
    unsigned seen=0;for(auto &widget:catalog)if(widget.name.starts_with("SimpleNICBridgeModule_"))require(widget.name=="SimpleNICBridgeModule_"+std::to_string(seen++)&&widget.registerCount==6,"NIC constructor order");
    for(unsigned bad=0;bad<4;++bad){auto old=read->getAttr("goldengate.sourceStreams"),oldSink=write->getAttr("goldengate.sinkStreams"),oldRaw=c->getAttr("rawAnnotations");
      if(bad==0){auto rows=sources;NamedAttrList row(cast<DictionaryAttr>(rows.back()));row.set("name",b.getStringAttr("wrong"));rows.back()=row.getDictionary(&ctx);read->setAttr("goldengate.sourceStreams",b.getArrayAttr(rows));}
      if(bad==1)write->setAttr("goldengate.sinkStreams",b.getArrayAttr({sinks[0]}));
      if(bad==2){auto rows=raw;rows.pop_back();c->setAttr("rawAnnotations",b.getArrayAttr(rows));}
      if(bad==3)named(c,"GGNICMCRFile_1").setName("GGNICMCRFile_"+std::to_string(nicCount));
      auto snapshot=dump();SmallVector<goldengate::ControlMMIOWidget> ws{{"sentinel",1}};SmallVector<goldengate::ControlMMIORegion> rs{{"sentinel",9,4}};
      require(failed(goldengate::allocateRocketControlMMIORegions(c,32,{},ws,rs,error))&&dump()==snapshot&&ws.size()==1&&rs[0].start==9,"multi NIC invalid catalog accepted or mutated");
      read->setAttr("goldengate.sourceStreams",old);write->setAttr("goldengate.sinkStreams",oldSink);c->setAttr("rawAnnotations",oldRaw);if(bad==3)named(c,"GGNICMCRFile_"+std::to_string(nicCount)).setName("GGNICMCRFile_1");
    }
  }
}

void productionQuad(MLIRContext &ctx, llvm::StringRef input, llvm::StringRef output) {
  auto root = parseSourceFile<ModuleOp>(input, &ctx); require(bool(root), "quad parse failed");
  auto c = *root->getOps<CircuitOp>().begin(); std::string error; OpBuilder b(&ctx);
  auto dump = [](Operation *op) { std::string s; llvm::raw_string_ostream os(s); op->print(os); return s; };
  SmallVector<goldengate::ControlMMIOWidget> widgets;
  SmallVector<goldengate::ControlMMIORegion> regions;
  auto before = dump(*root);
  require(succeeded(goldengate::allocateRocketControlMMIORegions(c, 25, {}, widgets, regions, error)), error);
  require(before == dump(*root) && widgets.size() == 14 && regions.size() == 14, "quad allocation mutated IR or omitted widgets");
  for (unsigned i = 0; i < 4; ++i) {
    auto name = "TracerVBridgeModule_" + std::to_string(i);
    auto found = llvm::find_if(regions, [&](const auto &r) { return r.name == name; });
    require(found != regions.end() && found->start == 256 + i * 64 && found->size == 64,
            "quad TracerV regions differ from SFC");
  }
  auto cpu = llvm::find_if(regions, [](const auto &r) { return r.name == "CPUManagedStreamEngine_0"; });
  require(cpu != regions.end() && cpu->start == 752 && cpu->size == 16, "quad count addresses differ from SFC");
  // Module and registry row traversal order must not define constructor order.
  {
    OwningOpRef<ModuleOp> shuffled(cast<ModuleOp>(root->clone()));
    auto sc = *shuffled->getOps<CircuitOp>().begin();
    for (auto m : llvm::make_early_inc_range(sc.getOps<FModuleOp>()))
      if (m.getName().starts_with("GGTracerV")) m->moveBefore(&sc.getBodyBlock()->front());
    for (auto key : {"goldengate.sourceStreams", "goldengate.mmioRegisters"}) {
      auto m = named(sc, StringRef(key) == "goldengate.sourceStreams" ? "GGCPUStreamRead" : "GGCPUStreamCountBank");
      auto rows = llvm::to_vector(m->getAttrOfType<ArrayAttr>(key));
      std::reverse(rows.begin(), rows.end()); m->setAttr(key, b.getArrayAttr(rows));
    }
    SmallVector<goldengate::ControlMMIORegion> rs;
    require(succeeded(goldengate::allocateRocketControlMMIORegions(sc, 25, {}, widgets, rs, error)), error);
    for (auto [i, r] : llvm::enumerate(rs))
      require(r.name == regions[i].name && r.start == regions[i].start && r.size == regions[i].size,
              "quad allocation depends on traversal order");
  }
  for (unsigned mode = 0; mode < 15; ++mode) {
    OwningOpRef<ModuleOp> bad(cast<ModuleOp>(root->clone()));
    auto bc = *bad->getOps<CircuitOp>().begin();
    auto config = named(bc, "GGTracerVTriggerConfig_3"), adapter = named(bc, "GGTracerVMCRFile_3");
    if (mode < 4) (mode % 2 ? adapter : config).setName(mode < 2 ? "MissingBank" : "GGTracerVTriggerConfig_03");
    if (mode == 4 || mode == 5) {
      auto rows = llvm::to_vector(config->getAttrOfType<ArrayAttr>("goldengate.mmioRegisters"));
      if (mode == 4) rows.pop_back();
      else { NamedAttrList row(cast<DictionaryAttr>(rows.back())); row.set("offset", b.getI32IntegerAttr(0)); rows.back() = row.getDictionary(&ctx); }
      config->setAttr("goldengate.mmioRegisters", b.getArrayAttr(rows));
    }
    if (mode == 6) {
      auto types = llvm::to_vector(adapter.getPortTypes()); types.back() = TypeAttr::get(UIntType::get(&ctx, 32));
      adapter->setAttr("portTypes", b.getArrayAttr(types));
    }
    if (mode == 7) {
      b.setInsertionPointToEnd(bc.getBodyBlock());
      b.create<FModuleOp>(bc.getLoc(), b.getStringAttr("GGTracerVMCRFile_4"), adapter.getConventionAttr(), ArrayRef<PortInfo>{});
    }
    if (mode >= 8 && mode <= 10) {
      auto reader = named(bc, "GGCPUStreamRead"); auto rows = llvm::to_vector(reader->getAttrOfType<ArrayAttr>("goldengate.sourceStreams"));
      NamedAttrList row(cast<DictionaryAttr>(rows.back()));
      if (mode == 8) row.set("name", b.getStringAttr("PRINTBRIDGEMODULE_2_to_cpu_stream"));
      if (mode == 9) row.set("index", b.getI64IntegerAttr(2));
      rows.back() = row.getDictionary(&ctx); if (mode == 10) rows.pop_back();
      reader->setAttr("goldengate.sourceStreams", b.getArrayAttr(rows));
    }
    if (mode >= 11) {
      auto counts = named(bc, "GGCPUStreamCountBank"); auto rows = llvm::to_vector(counts->getAttrOfType<ArrayAttr>("goldengate.mmioRegisters"));
      NamedAttrList row(cast<DictionaryAttr>(rows.back()));
      if (mode == 11) row.set("name", b.getStringAttr("TRACERVBRIDGEMODULE_2_to_cpu_stream_count"));
      if (mode == 12) row.set("offset", b.getI32IntegerAttr(8));
      if (mode == 13) row.set("writeable", b.getBoolAttr(true));
      rows.back() = row.getDictionary(&ctx); if (mode == 14) rows.pop_back();
      counts->setAttr("goldengate.mmioRegisters", b.getArrayAttr(rows));
    }
    auto snapshot = dump(*bad);
    SmallVector<goldengate::ControlMMIOWidget> ws{{"sentinel", 1}};
    SmallVector<goldengate::ControlMMIORegion> rs{{"sentinel", 9, 4}};
    require(failed(goldengate::allocateRocketControlMMIORegions(bc, 25, {}, ws, rs, error)), "invalid fourth bank accepted");
    require(snapshot == dump(*bad) && ws.size() == 1 && ws[0].name == "sentinel" && rs.size() == 1 && rs[0].start == 9,
            "quad rejection mutated IR or output");
  }
  require(succeeded(goldengate::addControlAddressDecode(c, 25, regions, error)), error);
  require(succeeded(verify(*root)), "quad decoder invalid");
  auto helper = named(c, "GGControlAddressDecode"); checkDecoder(helper, 25, regions);
  auto standalone = ModuleOp::create(c.getLoc()); b.setInsertionPointToEnd(standalone.getBody());
  auto sc = b.create<CircuitOp>(c.getLoc(), helper.getNameAttr());
  b.setInsertionPointToEnd(sc.getBodyBlock()); b.insert(helper->clone());
  require(succeeded(verify(standalone)), "quad standalone decoder invalid");
  std::error_code ec; llvm::raw_fd_ostream os(output, ec); require(!ec, "cannot export quad decoder");
  standalone.print(os); os << '\n'; standalone.erase();
  llvm::outs() << "PASS production quad allocation: 14 widgets, four TracerV regions, count base 752, " << samples
               << " address pairs and 15 atomic fourth-bank rejections\n";
}
void nicLoopbackMode(MLIRContext &context) {
  auto root = parseSourceString<ModuleOp>(R"(module { firrtl.circuit "Top" {
    firrtl.module @GGNICMMIOBank() {}
    firrtl.module @Top() { firrtl.instance nic @GGNICMMIOBank() }
  } })", &context);
  require(bool(root), "loopback mode fixture parse");
  auto circuit = *root->getOps<CircuitOp>().begin();
  auto bank = named(circuit, "GGNICMMIOBank"), top = named(circuit, "Top");
  OpBuilder builder(&context);
  auto registers = builder.getArrayAttr({builder.getDictionaryAttr({
      builder.getNamedAttr("name", builder.getStringAttr("done")),
      builder.getNamedAttr("offset", builder.getI32IntegerAttr(0)),
      builder.getNamedAttr("readable", builder.getBoolAttr(true)),
      builder.getNamedAttr("writeable", builder.getBoolAttr(true))})});
  auto bindings = builder.getArrayAttr({builder.getDictionaryAttr({
      builder.getNamedAttr("mode", builder.getStringAttr("compile_time_loopback")),
      builder.getNamedAttr("widget", builder.getI64IntegerAttr(0)),
      builder.getNamedAttr("mcr", builder.getStringAttr("nicBridge_mcr")),
      builder.getNamedAttr("registers", builder.getStringAttr("nic"))})});
  bank->setAttr("goldengate.mmioRegisters", registers);
  top->setAttr("goldengate.nicMMIOBindings", bindings);
  std::string error;
  require(succeeded(goldengate::validateNICControlMMIOMode(circuit, 1, 1, error)), error);
  for (unsigned mode = 0; mode < 9; ++mode) {
    OwningOpRef<ModuleOp> bad(cast<ModuleOp>(root->clone()));
    auto c = *bad->getOps<CircuitOp>().begin();
    auto b = named(c, "GGNICMMIOBank"), t = named(c, "Top");
    NamedAttrList reg(cast<DictionaryAttr>(registers[0])), row(cast<DictionaryAttr>(bindings[0]));
    if (mode == 0) t->removeAttr("goldengate.nicMMIOBindings");
    if (mode == 1) row.set("mode", builder.getStringAttr("normal"));
    if (mode == 2) row.set("widget", builder.getI64IntegerAttr(1));
    if (mode == 3) row.set("mcr", builder.getStringAttr("wrong"));
    if (mode == 4) row.set("registers", builder.getStringAttr("detached"));
    if (mode == 5) reg.set("name", builder.getStringAttr("wrong"));
    if (mode == 6) reg.set("writeable", builder.getBoolAttr(false));
    if (mode == 7) reg.set("readable", builder.getBoolAttr(false));
    if (mode == 8) reg.set("offset", builder.getI32IntegerAttr(4));
    if (mode != 0) t->setAttr("goldengate.nicMMIOBindings", builder.getArrayAttr({row.getDictionary(&context)}));
    b->setAttr("goldengate.mmioRegisters", builder.getArrayAttr({reg.getDictionary(&context)}));
    require(failed(goldengate::validateNICControlMMIOMode(c, 1, 1, error)), "invalid loopback mode accepted");
  }
  require(failed(goldengate::validateNICControlMMIOMode(circuit, 2, 1, error)), "missing second binding accepted");
  require(failed(goldengate::validateNICControlMMIOMode(circuit, 1, 6, error)), "loopback binding with normal bank accepted");
  llvm::outs() << "PASS singleton loopback MMIO mode and eleven ABI/binding negative controls\n";
}
void production(MLIRContext &ctx, llvm::StringRef input, llvm::StringRef output) {
  auto root = parseSourceFile<ModuleOp>(input, &ctx); require(bool(root), "production parse failed");
  auto c = *root->getOps<CircuitOp>().begin(); std::string error;
  SmallVector<goldengate::ControlMMIOWidget> widgets;
  SmallVector<goldengate::ControlMMIORegion> allocated;
  require(succeeded(goldengate::allocateRocketControlMMIORegions(c, 25, {}, widgets, allocated, error)), error);
  require(allocated.size() == 12, "NIC catalog must contain twelve widgets");
  // Exercise the production metadata, including well-typed stale catalogs.
  for (unsigned mode = 0; mode < 10; ++mode) {
    OwningOpRef<ModuleOp> bad(cast<ModuleOp>(root->clone()));
    auto bc = *bad->getOps<CircuitOp>().begin(); OpBuilder b(&ctx);
    auto reader = named(bc, "GGCPUStreamRead"), writer = named(bc, "GGCPUStreamWrite");
    auto counts = named(bc, "GGCPUStreamCountBank");
    if (mode == 0) named(bc, "GGNICMMIOBank").setName("MissingNICBank");
    if (mode == 1) writer->removeAttr("goldengate.sinkStreams");
    if (mode == 2) writer.setName("MissingWriter");
    if (mode >= 3 && mode <= 5) {
      auto rows = llvm::to_vector(writer->getAttrOfType<ArrayAttr>("goldengate.sinkStreams"));
      NamedAttrList row(cast<DictionaryAttr>(rows[0]));
      if (mode == 3) row.set("index", b.getI64IntegerAttr(1));
      if (mode == 4) row.set("name", b.getStringAttr("WRONG_from_cpu_stream"));
      rows[0] = row.getDictionary(&ctx); if (mode == 5) rows.clear();
      writer->setAttr("goldengate.sinkStreams", b.getArrayAttr(rows));
    }
    if (mode == 6) {
      auto rows = llvm::to_vector(reader->getAttrOfType<ArrayAttr>("goldengate.sourceStreams"));
      NamedAttrList row(cast<DictionaryAttr>(rows[0])); row.set("name", b.getStringAttr("TRACERVBRIDGEMODULE_0_to_cpu_stream"));
      rows[0] = row.getDictionary(&ctx); reader->setAttr("goldengate.sourceStreams", b.getArrayAttr(rows));
    }
    if (mode >= 7) {
      auto rows = llvm::to_vector(counts->getAttrOfType<ArrayAttr>("goldengate.mmioRegisters"));
      NamedAttrList row(cast<DictionaryAttr>(rows.back()));
      if (mode == 7) row.set("offset", b.getI32IntegerAttr(4));
      if (mode == 8) row.set("writeable", b.getBoolAttr(true));
      rows.back() = row.getDictionary(&ctx); if (mode == 9) rows.pop_back();
      counts->setAttr("goldengate.mmioRegisters", b.getArrayAttr(rows));
    }
    auto dump = [](Operation *op) { std::string s; llvm::raw_string_ostream os(s); op->print(os); return s; };
    auto before = dump(*bad);
    SmallVector<goldengate::ControlMMIOWidget> ws{{"sentinel", 1}};
    SmallVector<goldengate::ControlMMIORegion> rs{{"sentinel", 9, 4}};
    require(failed(goldengate::allocateRocketControlMMIORegions(bc, 25, {}, ws, rs, error)), "invalid NIC catalog accepted");
    require(before == dump(*bad) && ws.size() == 1 && ws[0].name == "sentinel" &&
        rs.size() == 1 && rs[0].start == 9, "failed NIC allocation mutated IR or output");
  }
  require(succeeded(goldengate::addControlAddressDecode(c, 25, allocated, error)), error);
  require(succeeded(verify(*root)), "production decoder invalid");
  auto helper = named(c, "GGControlAddressDecode"); checkDecoder(helper, 25, allocated);
  auto standalone = ModuleOp::create(c.getLoc()); OpBuilder b(&ctx);
  b.setInsertionPointToEnd(standalone.getBody());
  auto sc = b.create<CircuitOp>(c.getLoc(), helper.getNameAttr());
  b.setInsertionPointToEnd(sc.getBodyBlock()); b.insert(helper->clone());
  require(succeeded(verify(standalone)), "standalone decoder invalid");
  std::error_code ec; llvm::raw_fd_ostream os(output, ec); require(!ec, "cannot export decoder");
  standalone.print(os); os << '\n'; standalone.erase();
  llvm::outs() << "PASS production NIC allocation: " << samples << " address pairs and 10 atomic catalog rejections\n";
}
}
int main(int argc, char **argv) {
  try { MLIRContext context; context.loadDialect<FIRRTLDialect, circt::hw::HWDialect>();
    if (argc == 4 && StringRef(argv[3]) == "--quad") { productionQuad(context, argv[1], argv[2]); return 0; }
    if (argc == 3) { production(context, argv[1], argv[2]); return 0; }
    allocation(context); registry(context); multiNICCatalog(context); nicLoopbackMode(context);
    // Nonzero base, holes, unsorted slave indices, and the full address-space
    // endpoint exercise the generic API independently of the U250 catalog.
    const goldengate::ControlMMIORegion sparse[]{{"high", 100, 10}, {"low", 4, 4}};
    const goldengate::ControlMMIORegion full[]{{"all", 0, uint64_t(1) << 63}};
    checkMap(context, 8, sparse); checkMap(context, 63, full);
    mapping(context); rejection(context);
    llvm::outs() << "Control decoder: " << samples << " address pairs; baseline/Print/custom allocations, catalog, wiring, targets, 13 live registry/growth cases, 25 registry, 12 allocation and 15 IR atomic rejections passed\n";
  } catch (const std::exception &error) { llvm::errs() << error.what() << '\n'; return 1; }
  return 0;
}

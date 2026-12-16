// See LICENSE for license details.
// Reuse real token/queue/bank construction and the typed synthetic control and
// address-translation fixture from the single-instance header tests.
#define main legacyTSIHeaderTestMain
#include "TSIHeaderTest.cpp"
#undef main
#include <map>

static OwningOpRef<ModuleOp> multiHeaderFixture(MLIRContext &ctx, unsigned mode) {
  auto root = parseSourceString<ModuleOp>(
      "module { firrtl.circuit \"MultiTSIHeaderFixture\" { firrtl.module @MultiTSIHeaderFixture() {} } }", &ctx);
  require(bool(root), "multi header fixture parse");
  auto c = *root->getOps<CircuitOp>().begin();
  auto top = named(c, "MultiTSIHeaderFixture");
  OpBuilder b(&ctx);
  SmallVector<Attribute> raw, regions;
  DictionaryAttr output;
  for (unsigned i = 0; i < 2; ++i) {
    // mode 0: distinct named regions and opposite-signed offsets;
    // mode 1: second bridge has None; mode 2: both share one allocation;
    // mode 3: both have None and no LoadMem header exists.
    auto part = fixture(ctx, i && mode == 0 ? 34 : 0);
    auto source = *part->getOps<CircuitOp>().begin();
    std::map<std::string, std::string> names;
    for (auto m : source.getOps<FModuleOp>()) {
      auto name = m.getName().str();
      bool phase = name == "GGTSIWordQueuesWrapper" || name == "GGTSIBridgeBoundWrapper";
      names[name] = phase ? name + (i ? "" : "_0") : name + (i ? "_1" : "");
    }
    auto regionName = b.getStringAttr(i && mode != 2 ? "OtherNamedRegion" : "MainMemory_0");
    auto sourceEngine = named(source, "GGTSITokenEngine");
    NamedAttrList key(sourceEngine->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor"));
    if ((i && mode == 1) || mode == 3) key.erase("memoryRegionNameOpt");
    else key.set("memoryRegionNameOpt", regionName);
    auto constructor = key.getDictionary(&ctx);
    for (auto a : source->getAttrOfType<ArrayAttr>("rawAnnotations")) {
      auto d = cast<DictionaryAttr>(a);
      auto cls = d.getAs<StringAttr>("class");
      if (cls.getValue() == goldengate::AnnotationClasses::BridgeIO) {
        NamedAttrList bridge(d); bridge.set("widgetConstructorKey", constructor);
        raw.push_back(bridge.getDictionary(&ctx));
      }
      if (!i && cls.getValue() == goldengate::AnnotationClasses::OutputFile) output = d;
    }
    auto sourceDecoder = named(source, "GGControlAddressDecode");
    NamedAttrList row(cast<DictionaryAttr>(sourceDecoder->getAttrOfType<ArrayAttr>("goldengate.controlRegions")[0]));
    row.set("name", b.getStringAttr("TSIBridgeModule_" + std::to_string(i)));
    row.set("slave", b.getI32IntegerAttr(i));
    row.set("start", b.getI64IntegerAttr(1024 + 64 * i));
    regions.push_back(row.getDictionary(&ctx));
    for (auto m : source.getOps<FModuleOp>()) {
      if (i && m == sourceDecoder) continue;
      auto copy = cast<FModuleOp>(m->clone());
      copy->setAttr("sym_name", b.getStringAttr(names.at(m.getName().str())));
      copy.walk([&](InstanceOp inst) {
        if (i && inst.getModuleName() == "GGControlAddressDecode") inst.erase();
        else inst.setModuleNameAttr(FlatSymbolRefAttr::get(&ctx, names.at(inst.getModuleName().str())));
      });
      if (m == sourceEngine) copy->setAttr("goldengate.bridgeConstructor", constructor);
      if (m.getName() == "GGTSIMMIOBank") copy->setAttr("goldengate.tsiIndex", b.getI32IntegerAttr(i));
      if (m.getName() == "GGTSIBridgeBoundWrapper") copy->setAttr("goldengate.tsiSlave", b.getI32IntegerAttr(i));
      if (auto region = copy->getAttrOfType<DictionaryAttr>("goldengate.memoryRegion")) {
        NamedAttrList changed(region); changed.set("name", regionName);
        copy->setAttr("goldengate.memoryRegion", changed.getDictionary(&ctx));
      }
      c.getBodyBlock()->getOperations().push_back(copy.getOperation());
    }
    // Control routing is independently tested by TSIMultiTest. The header's
    // instance-identity boundary only needs a unique live adapter definition.
    b.setInsertionPointToEnd(c.getBodyBlock());
    auto adapter = b.create<FModuleOp>(c.getLoc(), b.getStringAttr(goldengate::indexedTSIName("GGTSIMCRFile", i)),
        ConventionAttr::get(&ctx, Convention::Internal), ArrayRef<PortInfo>{});
    auto child = named(c, names.at("GGTSIMMIOWrapper"));
    b.setInsertionPointToStart(child.getBodyBlock()); b.create<InstanceOp>(c.getLoc(), adapter, "adapter");
    b.setInsertionPointToStart(top.getBodyBlock()); b.create<InstanceOp>(c.getLoc(), child, "host" + std::to_string(i));
  }
  named(c, "GGControlAddressDecode")->setAttr("goldengate.controlRegions", b.getArrayAttr(regions));
  if (mode == 3) {
    NamedAttrList changed(output); changed.set("goldengate.loadMemHeader", b.getBoolAttr(false));
    output = changed.getDictionary(&ctx);
  }
  raw.push_back(output); c->setAttr("rawAnnotations", b.getArrayAttr(raw));
  c->setAttr("goldengate.tsiCount", b.getI32IntegerAttr(2));
  return root;
}

int main() {
  try {
    MLIRContext ctx; ctx.loadDialect<FIRRTLDialect, circt::hw::HWDialect>();
    for (unsigned mode = 0; mode < 4; ++mode) {
      auto root = multiHeaderFixture(ctx, mode); auto c = *root->getOps<CircuitOp>().begin();
      auto body = run(c);
      require(StringRef(body).contains(".in_bits = 1024") && StringRef(body).contains(".in_bits = 1088"), "independent addresses");
      auto first = mode == 3 ? "false,\n  0ULL" : "true,\n  -64ULL";
      require(StringRef(body).contains("},\n  0,\n  args,\n  " + std::string(first)), "first region offset/index");
      auto second = mode == 1 || mode == 3 ? "false,\n  0ULL" : mode == 0 ? "true,\n  64ULL" : "true,\n  -64ULL";
      require(StringRef(body).contains("},\n  1,\n  args,\n  " + std::string(second)), "second memory mode/offset/index");
    }
    for (unsigned bad = 0; bad < 4; ++bad) {
      auto root = multiHeaderFixture(ctx, 0); auto c = *root->getOps<CircuitOp>().begin(); OpBuilder b(&ctx);
      if (bad == 0) named(c, "GGTSIMMIOBank_1")->setAttr("goldengate.tsiIndex", b.getI32IntegerAttr(0));
      if (bad == 1) named(c, "GGTSITokenEngine_1")->removeAttr("goldengate.bridgeConstructor");
      if (bad >= 2) {
        auto memory = named(c, "GGFASEDAddressTranslation_1");
        NamedAttrList region(memory->getAttrOfType<DictionaryAttr>("goldengate.memoryRegion"));
        if (bad == 2) region.set("offset", b.getI64IntegerAttr(63));
        else region.set("name", b.getStringAttr("UnrelatedRegion"));
        memory->setAttr("goldengate.memoryRegion", region.getDictionary(&ctx));
      }
      auto before = dump(*root); std::string error;
      require(failed(goldengate::prepareTSIHeader(c, error)) && !error.empty() && dump(*root) == before,
          "late multi-header rejection must preserve the complete original annotations and IR");
    }
    llvm::outs() << "Multi TSI headers: distinct/shared/None regions and four late atomic rejections passed\n";
    return 0;
  } catch (const std::exception &e) { llvm::errs() << e.what() << "\n"; return 1; }
}

// See LICENSE for license details.
#include "goldengate/PeekPokeHeader.h"
#include "goldengate/ClockBridgeHeader.h"
#include "goldengate/SimulationMasterHeader.h"
#include "goldengate/BlockDevMMIOBank.h"
#include "goldengate/BlockDevHeader.h"
#include "goldengate/TracerVHeader.h"
#include "goldengate/CPUManagedStreamHeader.h"
#include "goldengate/NICHeader.h"
#include "goldengate/TracerVTokenEngine.h"
#include "goldengate/CPUStreamRead.h"
#include "goldengate/TSIHeader.h"
#include "goldengate/UARTHeader.h"
#include "goldengate/ResetPulseHeader.h"
#include "goldengate/LoadMemHeader.h"
#include "goldengate/MetasimInterfaceHeader.h"
#include "goldengate/AnnotationEmission.h"
#include "goldengate/AnnotationClasses.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/Parser/Parser.h"
#include "mlir/IR/Verifier.h"
#include "llvm/Support/raw_ostream.h"
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool ok, const std::string &why) { if (!ok) throw std::runtime_error(why); }
std::string dump(Operation *op) {
  std::string s; llvm::raw_string_ostream out(s);
  op->print(out, OpPrintingFlags().useLocalScope()); return s;
}
const llvm::StringRef locals[]{"tiletrace_reset", "tiletrace_trace_retiredinsns_0_valid",
    "tiletrace_trace_retiredinsns_0_iaddr", "tiletrace_trace_retiredinsns_0_insn",
    "tiletrace_trace_retiredinsns_0_priv", "tiletrace_trace_retiredinsns_0_exception",
    "tiletrace_trace_retiredinsns_0_interrupt", "tiletrace_trace_retiredinsns_0_cause",
    "tiletrace_trace_retiredinsns_0_tval", "tiletrace_trace_time", "triggerCredit", "triggerDebit"};
const unsigned widths[]{1, 1, 40, 32, 3, 1, 1, 64, 40, 64, 1, 1};
FModuleOp named(CircuitOp c, llvm::StringRef name) {
  for (auto m : c.getOps<FModuleOp>()) if (m.getName() == name) return m;
  throw std::runtime_error("missing module");
}
OwningOpRef<ModuleOp> tokenFixture(MLIRContext &ctx, unsigned retire = 1, unsigned latency = 1, unsigned wdata = 0, unsigned pc=40, unsigned insn=32, unsigned cause=64, unsigned tval=40) {
  SmallVector<std::string> locals;SmallVector<unsigned> widths;
  auto add=[&](std::string name,unsigned width){locals.push_back(name);widths.push_back(width);};
  add("tiletrace_reset",1);
  for(unsigned lane=0;lane<retire;++lane)
    for(auto f:{std::pair<StringRef,unsigned>{"valid",1},{"iaddr",pc},{"insn",insn},{"priv",3},{"exception",1},{"interrupt",1},{"cause",cause},{"tval",tval}}) {
      add("tiletrace_trace_retiredinsns_"+std::to_string(lane)+"_"+f.first.str(),f.second);
      if(wdata&&f.first=="insn")add("tiletrace_trace_retiredinsns_"+std::to_string(lane)+"_wdata",wdata);
    }
  add("tiletrace_trace_time",64);add("triggerCredit",1);add("triggerDebit",1);
  unsigned inputs=locals.size()-2;
  auto root = parseSourceString<ModuleOp>(R"(module { firrtl.circuit "GGPeekPokeBridgeControlWrapper" {
    firrtl.module @GGPeekPokeBridgeControlWrapper() {}
  } })", &ctx);
  require(bool(root), "fixture parse failed");
  auto c = *root->getOps<CircuitOp>().begin();
  auto placeholder = *c.getOps<FModuleOp>().begin(); placeholder.erase();
  OpBuilder b(c.getBodyBlock(), c.getBodyBlock()->begin());
  auto uint = [&](unsigned w) { return UIntType::get(&ctx, w, false); };
  SmallVector<PortInfo> ports{{b.getStringAttr("hostClock"), ClockType::get(&ctx), Direction::In},
                            {b.getStringAttr("hostReset"), uint(1), Direction::In}};
  NamedAttrList mapping;
  for (unsigned j = 0; j < locals.size(); ++j) {
    auto type = BundleType::get(&ctx, {{b.getStringAttr("ready"), true, uint(1)},
        {b.getStringAttr("valid"), false, uint(1)}, {b.getStringAttr("bits"), false, uint(widths[j])}});
    ports.push_back({b.getStringAttr("token" + std::to_string(j)), type, j < inputs ? Direction::Out : Direction::In});
    mapping.set(locals[j], b.getStringAttr("tracerv_" + locals[j]));
  }
  ports.push_back({b.getStringAttr("other"), uint(8), Direction::Out});
  b.create<FModuleOp>(c.getLoc(), b.getStringAttr(c.getName()), ConventionAttr::get(&ctx, Convention::Internal), ports);
  auto str = [&](llvm::StringRef n, llvm::StringRef v) { return b.getNamedAttr(n, b.getStringAttr(v)); };
  auto dict = [&](std::initializer_list<NamedAttribute> attrs) { return b.getDictionaryAttr(attrs); };
  auto key = dict({str("class", "firechip.bridgeinterfaces.TraceBundleWidths"),
      b.getNamedAttr("retireWidth", b.getI64IntegerAttr(retire)), b.getNamedAttr("iaddrWidth", b.getI64IntegerAttr(pc)),
      b.getNamedAttr("insnWidth", b.getI64IntegerAttr(insn)), b.getNamedAttr("causeWidth", b.getI64IntegerAttr(cause)),
      b.getNamedAttr("tvalWidth", b.getI64IntegerAttr(tval))});
  if(wdata){NamedAttrList fields(key);fields.set("wdataWidth",b.getI64IntegerAttr(wdata));key=fields.getDictionary(&ctx);}
  SmallVector<Attribute> all{dict({str("class", "firesim.lib.bridgeutils.BridgeIOAnnotation"),
      str("widgetClass", "firechip.goldengateimplementations.TracerVBridgeModule"),
      str("target", "~FireSim|FireSim>tracerv"), b.getNamedAttr("widgetConstructorKey", key),
      b.getNamedAttr("channelMapping", mapping.getDictionary(&ctx))})};
  for (unsigned j = 0; j < locals.size(); ++j)
    all.push_back(dict({str("class", "midas.passes.fame.FAMEChannelConnectionAnnotation"),
        str("globalName", "tracerv_" + locals[j]),
        b.getNamedAttr("channelInfo", dict({str("class", "midas.passes.fame.PipeChannel"),
            b.getNamedAttr("latency", b.getI64IntegerAttr(latency))})),
        b.getNamedAttr(j < inputs ? "sources" : "sinks", b.getArrayAttr({b.getStringAttr(
            "~GGPeekPokeBridgeControlWrapper|GGPeekPokeBridgeControlWrapper>token" + std::to_string(j) + ".bits")}))}));
  all.push_back(dict({str("class", "test.Annotation"), str("target", "~GGPeekPokeBridgeControlWrapper|GGPeekPokeBridgeControlWrapper>other")}));
  c->setAttr("rawAnnotations", b.getArrayAttr(all)); return root;
}
// Real token, trigger, stream queue and CPU transport transforms; only the
// allocation graph is synthetic. Optional boundary mode exercises the complete compiler IR.
OwningOpRef<ModuleOp> fixture(MLIRContext &ctx, unsigned bad = 0, unsigned driverIndex = 0, unsigned retire = 1, unsigned wdata = 0, unsigned pc=40, unsigned insn=32, unsigned cause=64, unsigned tval=40) {
  auto root = tokenFixture(ctx,retire,1,wdata,pc,insn,cause,tval); auto c = *root->getOps<CircuitOp>().begin(); std::string error;
  require(succeeded(goldengate::addTracerVTokenEngine(c,error)),error);
  require(succeeded(goldengate::addTracerVTriggerConfig(c,error)),error);
  OpBuilder b(&ctx); auto loc = c.getLoc(); auto top = named(c,c.getName());
  auto bank = named(c,"GGTracerVTriggerConfig"), engine = named(c,"GGTracerVTokenEngine");
  auto uint = [&](unsigned w) { return UIntType::get(&ctx,w,false); };
  auto qr = parseSourceString<ModuleOp>(R"(module { firrtl.circuit "GGTracerVBridgeControlWrapper" {
    firrtl.module @GGTracerVBridgeControlWrapper(in %hostClock: !firrtl.clock, in %hostReset: !firrtl.uint<1>,
      out %tracerv_stream: !firrtl.bundle<ready flip: uint<1>, valid: uint<1>, bits: uint<512>>) {}
  } })",&ctx);
  auto qc = *qr->getOps<CircuitOp>().begin(); qc->setAttr("rawAnnotations",b.getArrayAttr({}));
  require(succeeded(goldengate::addTracerVStreamQueue(qc,error)),error);
  b.setInsertionPointToEnd(c.getBodyBlock()); auto queue = cast<FModuleOp>(b.clone(*named(qc,"GGTracerVStreamQueue6144")));
  auto stream = queue->getAttrOfType<DictionaryAttr>("goldengate.streamParameters"); NamedAttrList params(stream);
  params.set("name",b.getStringAttr("TRACERVBRIDGEMODULE_2_to_cpu_stream"));
  if (bad == 1) params.set("depth",b.getI64IntegerAttr(1024));
  if (bad == 2) params.set("index",b.getI64IntegerAttr(1));
  if (bad == 3) params.set("widthBytes",b.getI64IntegerAttr(32));
  if (bad == 4) params.set("name",b.getStringAttr("wrong_stream"));
  queue->setAttr("goldengate.streamParameters",params.getDictionary(&ctx));
  // Keep the CPU catalog identity consistent with the cloned queue's widget
  // number; the header now validates this identity as well as stream geometry.
  auto sourceQueue = named(qc,"GGTracerVStreamQueue6144");
  NamedAttrList sourceParams(sourceQueue->getAttrOfType<DictionaryAttr>("goldengate.streamParameters"));
  sourceParams.set("name",b.getStringAttr("TRACERVBRIDGEMODULE_2_to_cpu_stream"));
  sourceQueue->setAttr("goldengate.streamParameters",sourceParams.getDictionary(&ctx));
  auto streamTop = named(qc,qc.getName());
  SmallVector<goldengate::CPUStreamSourcePort> sources;
  for (unsigned i = 0; i < driverIndex; ++i) {
    std::string port = "other_stream_" + std::to_string(i);
    streamTop.insertPorts({{streamTop.getNumPorts(), PortInfo(b.getStringAttr(port),
        streamTop.getPortType(2), Direction::Out)}});
    sources.push_back({"OTHER_" + std::to_string(i),port,3072});
  }
  sources.push_back({"TRACERVBRIDGEMODULE_2_to_cpu_stream", "tracerv_stream", 6144});
  require(succeeded(goldengate::addCPUStreamRead(qc,sources,error)),error);
  b.setInsertionPointToEnd(c.getBodyBlock()); auto transport = cast<FModuleOp>(b.clone(*named(qc,"GGCPUStreamRead")));
  if (bad >= 35 && bad <= 43) {
    auto catalog = transport->getAttrOfType<ArrayAttr>("goldengate.sourceStreams");
    SmallVector<Attribute> entries(catalog.begin(),catalog.end());
    NamedAttrList row(cast<DictionaryAttr>(entries[driverIndex]));
    if (bad == 35) row.erase("index");
    if (bad == 36) row.set("index",b.getI64IntegerAttr(driverIndex + 1));
    if (bad == 37) row.set("name",b.getStringAttr("missing"));
    if (bad == 38) row.set("port",b.getStringAttr("wrong"));
    if (bad == 39) row.set("depth",b.getI64IntegerAttr(6143));
    if (bad == 40) row.set("widthBytes",b.getI64IntegerAttr(32));
    if (bad == 41) row.set("bufferBaseAddress",b.getI64IntegerAttr(0));
    entries[driverIndex] = row.getDictionary(&ctx);
    if (bad == 42) { NamedAttrList other(cast<DictionaryAttr>(entries[0]));
      other.set("name",row.get("name")); entries[0] = other.getDictionary(&ctx); }
    if (bad == 43) { NamedAttrList other(cast<DictionaryAttr>(entries[0]));
      other.set("index",b.getI64IntegerAttr(1)); entries[0] = other.getDictionary(&ctx); }
    transport->setAttr("goldengate.sourceStreams",b.getArrayAttr(entries));
  }
  if (bad == 44) {
    SmallVector<PortInfo> ports(transport.getPorts());
    ports[2 + driverIndex].name = b.getStringAttr("wrong_stream_port");
    transport.setPortNamesAttr(b.getArrayAttr(llvm::map_to_vector(ports,
        [&](const PortInfo &p) -> Attribute { return p.name; })));
  }
  if (bad == 5) transport->setAttr("goldengate.streamAddressSpaceBits",b.getI64IntegerAttr(18));
  auto decoder = b.create<FModuleOp>(loc,b.getStringAttr("GGControlAddressDecode"),top.getConventionAttr(),ArrayRef<PortInfo>{
    {b.getStringAttr("aw_addr"),uint(25),Direction::In}});
  auto row = b.getDictionaryAttr({b.getNamedAttr("name",b.getStringAttr(bad == 6 ? "Other_2" : "TracerVBridgeModule_2")),
    b.getNamedAttr("slave",b.getI32IntegerAttr(0)),b.getNamedAttr("start",b.getI64IntegerAttr(bad == 7 ? 1025 : bad == 8 ? (1<<25)-4 : 1024)),
    b.getNamedAttr("size",b.getI64IntegerAttr(bad == 9 ? 56 : 64))});
  auto overlap = b.getDictionaryAttr({b.getNamedAttr("name",b.getStringAttr("Other_0")),b.getNamedAttr("slave",b.getI32IntegerAttr(1)),
    b.getNamedAttr("start",b.getI64IntegerAttr(1028)),b.getNamedAttr("size",b.getI64IntegerAttr(32))});
  decoder->setAttr("goldengate.controlRegions",bad == 10 ? b.getArrayAttr({row,overlap}) : b.getArrayAttr({row}));
  auto binding = b.getDictionaryAttr({b.getNamedAttr("name",b.getStringAttr("TracerVBridgeModule_2")),
    b.getNamedAttr("port",b.getStringAttr("tracerv_ctrl")),b.getNamedAttr("slave",b.getI32IntegerAttr(bad == 11 ? 1 : 0))});
  SmallVector<FModuleOp> helpers{queue,transport,decoder};
  for (auto pair : {std::make_pair("GGControlWidgetWriteWrapper","goldengate.controlWriteBindings"),
                   std::make_pair("GGControlReadDispatchWrapper","goldengate.controlReadBindings")}) {
    auto m = b.create<FModuleOp>(loc,b.getStringAttr(pair.first),top.getConventionAttr(),ArrayRef<PortInfo>{});
    m->setAttr(pair.second,bad == 12 ? b.getArrayAttr({}) : b.getArrayAttr({binding})); helpers.push_back(m);
  }
  b.setInsertionPointToStart(top.getBodyBlock());
  for (auto m : helpers) if (bad != 13 || m != queue) b.create<InstanceOp>(loc,m,m.getName());
  if (bad == 14) b.create<InstanceOp>(loc,engine,"duplicateEngine");
  if (bad == 15) bank->removeAttr("goldengate.mmioRegisters");
  if (bad >= 16 && bad <= 19) {
    auto regs = bank->getAttrOfType<ArrayAttr>("goldengate.mmioRegisters"); SmallVector<Attribute> entries(regs.begin(),regs.end());
    NamedAttrList entry(cast<DictionaryAttr>(entries[2]));
    if (bad == 16) entry.set("name",b.getStringAttr("wrong"));
    if (bad == 17) entry.set("offset",b.getI32IntegerAttr(12));
    if (bad == 18) entry.set("readable",b.getBoolAttr(true));
    if (bad == 19) entry.set("writeable",b.getBoolAttr(false));
    entries[2] = entry.getDictionary(&ctx); bank->setAttr("goldengate.mmioRegisters",b.getArrayAttr(entries));
  }
  if (bad == 20) for (auto r : bank.getOps<RegResetOp>()) if (r.getName() == "traceEnable") {
    b.setInsertionPoint(r); auto zero = b.create<ConstantOp>(loc,uint(1),APInt(1,0)); r->setOperand(2,zero); break;
  }
  if (bad == 21) { auto conn = *bank.getOps<StrictConnectOp>().begin(); conn.erase(); }
  if (bad == 22) for (auto mux : bank.getOps<MuxPrimOp>()) if (mux.getLow().getDefiningOp<RegResetOp>()) { mux->setOperand(2,mux.getHigh()); break; }
  if (bad == 23) for (auto bits : bank.getOps<BitsPrimOp>()) { bits.setLoAttr(b.getI32IntegerAttr(1)); break; }
  if (bad == 24) for (auto reg : bank.getOps<RegResetOp>()) if (reg.getName() == "initDone") {
    b.setInsertionPoint(reg); auto clock = b.create<WireOp>(loc,ClockType::get(&ctx),"wrongClock"); reg->setOperand(0,clock.getResult()); break;
  }
  if (bad == 25) engine->removeAttr("goldengate.bridgeConstructor");
  if (bad == 26) for (auto mem : queue.getOps<MemOp>()) mem.setDepthAttr(b.getI64IntegerAttr(1024));
  if (bad == 32) for (auto bits : transport.getOps<BitsPrimOp>()) if (bits.getHi() == 63) { bits.setLoAttr(b.getI32IntegerAttr(18)); break; }
  if (bad == 33) for (auto eq : transport.getOps<EQPrimOp>()) {
    auto bits = eq.getLhs().getDefiningOp<BitsPrimOp>();
    if (bits && bits.getHi() == 63) { b.setInsertionPoint(eq); auto one = b.create<ConstantOp>(loc,uint(45),APInt(45,1)); eq->setOperand(1,one); break; }
  }
  auto clock = b.getDictionaryAttr({b.getNamedAttr("name",b.getStringAttr("test\"clock\\domain")),
    b.getNamedAttr("multiplier",b.getI64IntegerAttr(bad == 27 ? 0 : 3)),b.getNamedAttr("divisor",b.getI64IntegerAttr(2))});
  auto raw = c->getAttrOfType<ArrayAttr>("rawAnnotations"); SmallVector<Attribute> annos; NamedAttrList clocks;
  for (auto attr : raw) {
    auto d = cast<DictionaryAttr>(attr);
    if (d.getAs<StringAttr>("class") == goldengate::AnnotationClasses::BridgeIO) {
      NamedAttrList bridge(d); bridge.set("clockInfo",clock);
      if (bad == 28) bridge.set("target",b.getStringAttr("~GGTracerVTriggerWrapper|GGTracerVTriggerConfig>mcr"));
      for (auto mapping : d.getAs<DictionaryAttr>("channelMapping"))
        clocks.set(cast<StringAttr>(mapping.getValue()).getValue(),clock);
      if (bad == 34) {
        NamedAttrList mapping(d.getAs<DictionaryAttr>("channelMapping"));
        mapping.set(locals[0],mapping.get(locals[1]));
        bridge.set("channelMapping",mapping.getDictionary(&ctx));
      }
      annos.push_back(bridge.getDictionary(&ctx));
    } else annos.push_back(attr);
  }
  if (bad != 29) annos.push_back(b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr(goldengate::AnnotationClasses::ChannelClockInfo)),
    b.getNamedAttr("infoMap",clocks.getDictionary(&ctx))}));
  auto output = b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr(goldengate::AnnotationClasses::OutputFile)),
    b.getNamedAttr("fileSuffix",b.getStringAttr(".const.h")),b.getNamedAttr("body",b.getStringAttr("existing body\n"))});
  if (bad != 30) annos.push_back(output);
  if (bad == 31) annos.push_back(output);
  c->setAttr("rawAnnotations",b.getArrayAttr(annos)); return root;
}
// Exercise independent constructor identities even when the shared transport
// order differs from construction order and all constructor width keys match.
OwningOpRef<ModuleOp> multipleFixture(MLIRContext &ctx, unsigned count, unsigned bad = 0) {
  auto root = fixture(ctx, 0, count - 1);
  auto c = *root->getOps<CircuitOp>().begin();
  OpBuilder b(&ctx);
  auto top = named(c, c.getName());
  auto engine = named(c, "GGTracerVTokenEngine");
  auto bank = named(c, "GGTracerVTriggerConfig");
  auto queue = named(c, "GGTracerVStreamQueue6144");
  auto transport = named(c, "GGCPUStreamRead");
  auto raw = c->getAttrOfType<ArrayAttr>("rawAnnotations");
  SmallVector<Attribute> annotations(raw.begin(), raw.end());
  DictionaryAttr bridge;
  unsigned clockIndex = 0;
  NamedAttrList clocks;
  for (auto [i, attr] : llvm::enumerate(raw)) {
    auto d = cast<DictionaryAttr>(attr);
    if (d.getAs<StringAttr>("class") == goldengate::AnnotationClasses::BridgeIO) bridge = d;
    if (d.getAs<StringAttr>("class") == goldengate::AnnotationClasses::ChannelClockInfo) {
      clockIndex = i; clocks = NamedAttrList(d.getAs<DictionaryAttr>("infoMap"));
    }
  }
  auto catalog = transport->getAttrOfType<ArrayAttr>("goldengate.sourceStreams");
  SmallVector<Attribute> sources(catalog.begin(), catalog.end());
  auto decoder = named(c, "GGControlAddressDecode");
  auto firstRegion = cast<DictionaryAttr>(decoder->getAttrOfType<ArrayAttr>("goldengate.controlRegions")[0]);
  SmallVector<Attribute> regions{firstRegion};
  auto writes = named(c, "GGControlWidgetWriteWrapper");
  auto firstBinding = cast<DictionaryAttr>(writes->getAttrOfType<ArrayAttr>("goldengate.controlWriteBindings")[0]);
  SmallVector<Attribute> bindings{firstBinding};
  for (unsigned i = 1; i < count; ++i) {
    auto suffix = "_" + std::to_string(i);
    auto clone = [&](FModuleOp original) {
      b.setInsertionPointToEnd(c.getBodyBlock());
      auto m = cast<FModuleOp>(b.clone(*original));
      m->setAttr("sym_name", b.getStringAttr(original.getName().str() + suffix));
      b.setInsertionPointToStart(top.getBodyBlock());
      if (bad != 1 || i != count - 1) b.create<InstanceOp>(c.getLoc(), m, m.getName());
      return m;
    };
    auto nextEngine = clone(engine), nextBank = clone(bank), nextQueue = clone(queue);
    NamedAttrList params(nextQueue->getAttrOfType<DictionaryAttr>("goldengate.streamParameters"));
    auto streamName = b.getStringAttr("TRACERVBRIDGEMODULE_" + std::to_string(2 + i) + "_to_cpu_stream");
    params.set("index", b.getI64IntegerAttr(bad == 2 && i == count - 1 ? 0 : i));
    params.set("name", streamName);
    nextQueue->setAttr("goldengate.streamParameters", params.getDictionary(&ctx));
    NamedAttrList source(cast<DictionaryAttr>(sources[i - 1]));
    source.set("name", streamName);
    source.set("port", b.getStringAttr("tracerv_stream" + suffix));
    source.set("depth", b.getI64IntegerAttr(6144));
    sources[i - 1] = source.getDictionary(&ctx);
    NamedAttrList row(firstRegion);
    row.set("name", b.getStringAttr("TracerVBridgeModule_" + std::to_string(2 + i)));
    row.set("start", b.getI64IntegerAttr(1024 + 64 * i));
    row.set("slave", b.getI32IntegerAttr(i)); regions.push_back(row.getDictionary(&ctx));
    NamedAttrList binding(firstBinding);
    binding.set("name", row.get("name"));
    binding.set("slave", b.getI32IntegerAttr(i));
    binding.set("port", b.getStringAttr("tracerv_ctrl" + suffix));
    bindings.push_back(binding.getDictionary(&ctx));
    NamedAttrList next(bridge), mapping;
    NamedAttrList clock(bridge.getAs<DictionaryAttr>("clockInfo"));
    clock.set("name", b.getStringAttr("domain" + suffix));
    clock.set("multiplier", b.getI64IntegerAttr(i + 1));
    for (auto item : bridge.getAs<DictionaryAttr>("channelMapping")) {
      auto channel = b.getStringAttr(cast<StringAttr>(item.getValue()).getValue().str() + suffix);
      mapping.set(item.getName(), channel);
      clocks.set(channel.getValue(), clock.getDictionary(&ctx));
    }
    next.set("channelMapping", mapping.getDictionary(&ctx));
    next.set("clockInfo", clock.getDictionary(&ctx));
    next.set("target", b.getStringAttr("~" + c.getName().str() + "|" + nextEngine.getName().str() + ">hPort"));
    if (bad == 3 && i == count - 1) next.set("target", bridge.get("target"));
    if (bad == 4 && i == count - 1) next.erase("clockInfo");
    // Insert in reverse order to ensure identity resolution is independent of
    // retained annotation order. Failure of the last bank must publish nothing.
    annotations.insert(annotations.begin(), next.getDictionary(&ctx)); ++clockIndex;
    if (bad == 5 && i == count - 1) nextBank->removeAttr("goldengate.mmioRegisters");
    if (bad == 6 && i == count - 1) sources[i - 1] = sources.back();
    if (bad == 7 && i == count - 1) bindings.pop_back();
  }
  NamedAttrList clockRecord(cast<DictionaryAttr>(annotations[clockIndex]));
  clockRecord.set("infoMap", clocks.getDictionary(&ctx));
  annotations[clockIndex] = clockRecord.getDictionary(&ctx);
  c->setAttr("rawAnnotations", b.getArrayAttr(annotations));
  transport->setAttr("goldengate.sourceStreams", b.getArrayAttr(sources));
  decoder->setAttr("goldengate.controlRegions", b.getArrayAttr(regions));
  writes->setAttr("goldengate.controlWriteBindings", b.getArrayAttr(bindings));
  named(c, "GGControlReadDispatchWrapper")->setAttr("goldengate.controlReadBindings", b.getArrayAttr(bindings));
  return root;
}
std::string run(CircuitOp c) {
  SmallVector<std::string> modules;
  for (auto m : c.getOps<FModuleLike>()) modules.push_back(dump(m.getOperation()));
  auto raw = c->getAttrOfType<ArrayAttr>("rawAnnotations"); std::string error;
  require(succeeded(goldengate::prepareTracerVHeader(c, error)), error);
  auto updated = c->getAttrOfType<ArrayAttr>("rawAnnotations");
  require(raw.size() == updated.size(), "changed annotation count");
  unsigned changed = 0; std::string result;
  for (unsigned i = 0; i < raw.size(); ++i) {
    if (raw[i] == updated[i]) continue;
    ++changed; auto before = cast<DictionaryAttr>(raw[i]), after = cast<DictionaryAttr>(updated[i]);
    result = after.getAs<StringAttr>("body").getValue().str();
    require(StringRef(result).starts_with(before.getAs<StringAttr>("body").getValue()), "lost existing header body");
    for (auto a : before) if (a.getName() != "body") require(after.get(a.getName()) == a.getValue(), "changed output metadata");
  }
  require(changed == 1, "changed unrelated annotations");
  unsigned i = 0;
  for (auto m : c.getOps<FModuleLike>()) require(modules[i++] == dump(m.getOperation()), "changed hardware semantics");
  return result;
}
}
int main(int argc, char **argv) {
  try {
    require(argc == 1 || argc == 3 || (argc == 4 && (StringRef(argv[3]) == "--nic" || StringRef(argv[3]) == "--quad")),
      "usage: TracerVHeaderTest [boundary.mlir output-directory [--nic|--quad]]");
    MLIRContext ctx; ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();
    auto root = fixture(ctx); auto c = *root->getOps<CircuitOp>().begin(); auto body = run(c);
    for (auto text : {".initDone = 1024", ".traceEnable = 1028", ".triggerSelector = 1080",
        "registry.add_widget(new tracerv_t(","*registry.get_stream_engine()", "},\n  2,\n  args,\n  0,\n  6144,\n  1,\n",
        "ClockInfo{\"test\\\"clock\\\\domain\", 3U, 2U}",
        "sizeof(TRACERVBRIDGEMODULE_struct) == 15 * sizeof(uint64_t)"})
      require(StringRef(body).contains(text),"TracerV allocation/stream/clock ABI differs");
    for(unsigned retire:{2u,3u,4u,6u,7u}) {
      auto wider=fixture(ctx,0,1,retire,retire==3||retire==4||retire==6?64:0);
      auto header=run(*wider->getOps<CircuitOp>().begin());
      require(StringRef(header).contains("},\n  2,\n  args,\n  1,\n  6144,\n  "+std::to_string(retire)+",\n"),"wide constructor driver retire width");
    }
    for(unsigned pc:{0u,16u,32u,34u,40u,63u}) {
      auto varied=fixture(ctx,0,1,15,64,pc,pc==16?64:32,32,pc);
      auto header=run(*varied->getOps<CircuitOp>().begin());
      require(StringRef(header).contains("},\n  2,\n  args,\n  1,\n  6144,\n  15,\n"),"multi-arm constructor/variable trace widths changed driver ABI");
    }
    std::string error, before = dump(*root);
    require(failed(goldengate::prepareTracerVHeader(c,error)) && dump(*root) == before,"duplicate constructor changed IR");
    for (unsigned slot : {1U,2U}) {
      auto shared = fixture(ctx,0,slot); auto sharedCircuit = *shared->getOps<CircuitOp>().begin();
      auto header = run(sharedCircuit);
      require(StringRef(header).contains("},\n  2,\n  args,\n  " + std::to_string(slot) + ",\n  6144,\n  1,\n"),
        "shared stream index was confused with the queue-local index");
    }
    for (unsigned bad = 1; bad <= 44; ++bad) {
      auto negative = fixture(ctx,bad,bad >= 35 ? 1 : 0); auto nc = *negative->getOps<CircuitOp>().begin(); before = dump(*negative);
      require(failed(goldengate::prepareTracerVHeader(nc,error)) && !error.empty() && dump(*negative) == before,
        "invalid boundary accepted or mutated: " + std::to_string(bad));
    }
    for (unsigned count : {2U, 4U, 6U}) {
      auto multiple = multipleFixture(ctx, count);
      auto header = run(*multiple->getOps<CircuitOp>().begin());
      for (unsigned i = 0; i < count; ++i) {
        auto slot = i ? i - 1 : count - 1;
        require(StringRef(header).contains(".initDone = " + std::to_string(1024 + 64 * i)), "lost trace bank address");
        require(StringRef(header).contains("},\n  " + std::to_string(2 + i) + ",\n  args,\n  " +
          std::to_string(slot) + ",\n  6144,\n  1,\n"), "lost per-constructor widget/stream identity");
        if (i) require(StringRef(header).contains("ClockInfo{\"domain_" + std::to_string(i) + "\", " +
          std::to_string(i + 1) + "U, 2U}"), "lost per-constructor rational clock");
      }
    }
    for (unsigned bad = 1; bad <= 7; ++bad) {
      auto negative = multipleFixture(ctx, 4, bad);
      auto nc = *negative->getOps<CircuitOp>().begin(); before = dump(*negative);
      require(failed(goldengate::prepareTracerVHeader(nc, error)) && !error.empty() && dump(*negative) == before,
        "invalid later constructor accepted or mutated: " + std::to_string(bad));
    }
    llvm::outs() << "TracerV header: varied base/index/clock, fifteen words, stream geometry; preserved hardware/annotations; 2/4/6 constructors with independent clocks and reordered streams; 52 atomic rejections passed\n";
    if (argc >= 3) {
      bool nic = argc == 4 && StringRef(argv[3]) == "--nic";
      bool quad = argc == 4 && StringRef(argv[3]) == "--quad";
      auto boundary = parseSourceFile<ModuleOp>(argv[1],&ctx); require(bool(boundary),"boundary parse");
      auto bc = *boundary->getOps<CircuitOp>().begin();
      require(succeeded(verify(*boundary)),"invalid recorded input IR");
      // The quad production boundary already carries the physical interface
      // header; the older single-core diagnostic boundary predates it.
      if (!quad)
        require(succeeded(goldengate::prepareMetasimInterfaceHeader(bc,"FireSim",error)),error);
      if (nic) {
        require(succeeded(goldengate::prepareCPUManagedStreamHeader(bc,error)),error);
        require(succeeded(goldengate::prepareNICHeader(bc,error)),error);
      } else {
      require(succeeded(goldengate::prepareSimulationMasterHeader(bc,error)),error);
      require(succeeded(goldengate::prepareClockBridgeHeader(bc,error)),error);
      require(succeeded(goldengate::prepareResetPulseHeader(bc,error)),error);
      require(succeeded(goldengate::prepareLoadMemHeader(bc,error)),error);
      require(succeeded(goldengate::preparePeekPokeHeader(bc,error)),error);
      require(succeeded(goldengate::prepareUARTHeader(bc,error)),error);
      require(succeeded(goldengate::prepareTSIHeader(bc,error)),error);
      require(succeeded(goldengate::prepareBlockDevHeader(bc,error)),error);
      }
      body = run(bc);
      for (auto text : {".initDone = 256", ".traceEnable = 260", ".triggerSelector = 312",
          nic ? "},\n  0,\n  args,\n  1,\n  6144,\n  1,\n" : "},\n  0,\n  args,\n  0,\n  6144,\n  1,\n"})
        require(StringRef(body).contains(text),"recorded U250 TracerV ABI differs");
      if (quad) for (unsigned i = 1; i < 4; ++i) {
        require(StringRef(body).contains(".initDone = " + std::to_string(256 + 64 * i)), "quad trace MMIO differs");
        require(StringRef(body).contains("},\n  " + std::to_string(i) + ",\n  args,\n  " +
          std::to_string(i) + ",\n  6144,\n  1,\n"), "quad trace stream differs");
      }
      require(StringRef(body).contains("ClockInfo{\"uart_clock,clock_1000.0MHz,harnessbinder_clock,reference\", 1U, 1U}"),
        "recorded TracerV clock ABI differs");
      require(succeeded(verify(*boundary)),"header emission changed IR validity");
      require(succeeded(goldengate::emitAllAnnotations(bc,std::string(argv[2]) + "/tracerv-all.json",error)),error);
      before = dump(*boundary);
      require(failed(goldengate::prepareTracerVHeader(bc,error)) && dump(*boundary) == before,
        "recorded duplicate changed IR");
      require(succeeded(goldengate::emitOutputFiles(bc,argv[2],"FireSim-generated",error)),error);
      llvm::outs() << "Recorded U250 boundary: TracerV stream allocation, verified IR, unchanged hardware/annotations and atomic duplicate rejection\n";
    }
    return 0;
  } catch (const std::exception &e) { llvm::errs() << e.what() << '\n'; return 1; }
}

// See LICENSE for license details.
#include "goldengate/TracerVTokenEngine.h"
#include "goldengate/TracerVConfig.h"
#include "goldengate/TargetUtils.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/APSInt.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Support/FileSystem.h"
#include <map>
#include <random>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool ok, llvm::StringRef why) { if (!ok) throw std::runtime_error(why.str()); }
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
OwningOpRef<ModuleOp> fixture(MLIRContext &ctx, unsigned retire = 1, unsigned latency = 1, unsigned bridges = 1, unsigned wdata = 0,
                            unsigned pc=40,unsigned insn=32,unsigned cause=64,unsigned tval=40) {
  SmallVector<std::string> locals; SmallVector<unsigned> widths;
  auto add=[&](std::string n,unsigned w){locals.push_back(n);widths.push_back(w);};
  add("tiletrace_reset",1);
  for(unsigned lane=0;lane<retire;++lane) {
    for(auto field:{std::pair<StringRef,unsigned>{"valid",1},{"iaddr",pc},{"insn",insn},{"priv",3},{"exception",1},{"interrupt",1},{"cause",cause},{"tval",tval}})
    {
      add("tiletrace_trace_retiredinsns_"+std::to_string(lane)+"_"+field.first.str(),field.second);
      if(field.first=="insn" && wdata)add("tiletrace_trace_retiredinsns_"+std::to_string(lane)+"_wdata",wdata);
    }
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
  SmallVector<DictionaryAttr> mappings;
  for (unsigned bridge = 0; bridge < bridges; ++bridge) {
    NamedAttrList mapping;
    std::string suffix = bridge ? "_" + std::to_string(bridge) : "";
    for (unsigned j = 0; j < locals.size(); ++j) {
      auto type = BundleType::get(&ctx, {{b.getStringAttr("ready"), true, uint(1)},
          {b.getStringAttr("valid"), false, uint(1)}, {b.getStringAttr("bits"), false, uint(widths[j])}});
      ports.push_back({b.getStringAttr("token" + suffix + "_" + std::to_string(j)), type, j < inputs ? Direction::Out : Direction::In});
      mapping.set(locals[j], b.getStringAttr("tracerv" + suffix + "_" + locals[j]));
    }
    mappings.push_back(mapping.getDictionary(&ctx));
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
  SmallVector<Attribute> all;
  for (unsigned bridge = 0; bridge < bridges; ++bridge) {
    std::string suffix = bridge ? "_" + std::to_string(bridge) : "";
    all.push_back(dict({str("class", "firesim.lib.bridgeutils.BridgeIOAnnotation"),
        str("widgetClass", "firechip.goldengateimplementations.TracerVBridgeModule"),
        str("target", "~FireSim|FireSim>tracerv"), b.getNamedAttr("widgetConstructorKey", key),
        b.getNamedAttr("channelMapping", mappings[bridge])}));
    for (unsigned j = 0; j < locals.size(); ++j)
      all.push_back(dict({str("class", "midas.passes.fame.FAMEChannelConnectionAnnotation"),
          str("globalName", "tracerv" + suffix + "_" + locals[j]),
          b.getNamedAttr("channelInfo", dict({str("class", "midas.passes.fame.PipeChannel"),
              b.getNamedAttr("latency", b.getI64IntegerAttr(latency))})),
          b.getNamedAttr(j < inputs ? "sources" : "sinks", b.getArrayAttr({b.getStringAttr(
              "~GGPeekPokeBridgeControlWrapper|GGPeekPokeBridgeControlWrapper>token" + suffix + "_" + std::to_string(j) + ".bits")}))}));
  }
  all.push_back(dict({str("class", "test.Annotation"), str("target", "~GGPeekPokeBridgeControlWrapper|GGPeekPokeBridgeControlWrapper>other")}));
  c->setAttr("rawAnnotations", b.getArrayAttr(all)); return root;
}
struct Interpreter {
  FModuleOp module;
  std::map<std::string, Value> drivers;
  std::map<std::string, APInt> memo;
  llvm::DenseMap<Value, APInt> state;
  Interpreter(FModuleOp m) : module(m) {
    for (auto c : m.getOps<StrictConnectOp>()) require(drivers.emplace(key(c.getDest()), c.getSrc()).second, "multiple drivers");
    for (auto r : m.getOps<RegResetOp>()) state[r.getResult()] = APInt(width(r.getResult()), 0);
  }
  unsigned width(Value v) { return *cast<UIntType>(v.getType()).getWidth(); }
  std::string key(Value v) {
    if (auto f = v.getDefiningOp<SubfieldOp>()) return key(f.getInput()) + "." + f.getFieldName().str();
    if (auto f = v.getDefiningOp<SubindexOp>()) return key(f.getInput()) + "[" + std::to_string(f.getIndex()) + "]";
    return std::to_string(reinterpret_cast<uintptr_t>(v.getAsOpaquePointer()));
  }
  Value arg(unsigned i) { return module.getBodyBlock()->getArgument(i); }
  void put(Value v, llvm::StringRef path, uint64_t n) { memo[key(v) + (path.empty() ? "" : "." + path.str())] = APInt(64, n); }
  APInt output(Value v, llvm::StringRef path) { return eval(drivers.at(key(v) + "." + path.str())); }
  APInt eval(Value v) {
    auto k = key(v); unsigned w = width(v);
    if (memo.count(k)) return memo.at(k).zextOrTrunc(w);
    auto *op = v.getDefiningOp(); APInt n(w, 0);
    if (isa_and_nonnull<RegResetOp>(op)) n = state.lookup(v);
    else if (drivers.count(k)) n = eval(drivers.at(k));
    else if (auto c = dyn_cast_or_null<ConstantOp>(op)) n = c.getValue();
    else if (isa_and_nonnull<PadPrimOp>(op)) n = eval(op->getOperand(0)).zextOrTrunc(w);
    else if (isa_and_nonnull<MuxPrimOp>(op)) n = eval(op->getOperand(eval(op->getOperand(0)).isZero() ? 2 : 1));
    else if (auto bits = dyn_cast_or_null<BitsPrimOp>(op)) n = eval(bits.getInput()).lshr(bits.getLo()).zextOrTrunc(w);
    else if (isa_and_nonnull<AndPrimOp>(op)) n = eval(op->getOperand(0)) & eval(op->getOperand(1));
    else if (isa_and_nonnull<OrPrimOp>(op)) n = eval(op->getOperand(0)) | eval(op->getOperand(1));
    else if (isa_and_nonnull<XorPrimOp>(op)) n = eval(op->getOperand(0)) ^ eval(op->getOperand(1));
    else if (isa_and_nonnull<NotPrimOp>(op)) n = ~eval(op->getOperand(0));
    else if (isa_and_nonnull<EQPrimOp>(op)) n = APInt(1, eval(op->getOperand(0)) == eval(op->getOperand(1)));
    else if (isa_and_nonnull<GEQPrimOp>(op)) n = APInt(1, eval(op->getOperand(0)).uge(eval(op->getOperand(1))));
    else if (isa_and_nonnull<LEQPrimOp>(op)) n = APInt(1, eval(op->getOperand(0)).ule(eval(op->getOperand(1))));
    else if (isa_and_nonnull<AddPrimOp>(op)) n = eval(op->getOperand(0)).zextOrTrunc(w) + eval(op->getOperand(1)).zextOrTrunc(w);
    else if (isa_and_nonnull<CatPrimOp>(op)) n = eval(op->getOperand(0)).concat(eval(op->getOperand(1)));
    else throw std::runtime_error("unsupported operation or missing driver");
    n = n.zextOrTrunc(w); memo[k] = n; return n;
  }
  void edge() {
    llvm::DenseMap<Value, APInt> next;
    for (auto r : module.getOps<RegResetOp>())
      next[r.getResult()] = eval(r.getResetSignal()).isZero() ? eval(drivers.at(key(r.getResult()))) : eval(r.getResetValue());
    state = std::move(next);
  }
};
void behavior(MLIRContext &ctx, unsigned bridgeNumber = 0, unsigned bridges = 1) {
  auto root = fixture(ctx, 1, 1, bridges); auto c = *root->getOps<CircuitOp>().begin(); std::string error;
  require(succeeded(goldengate::addTracerVTokenEngine(c, error)), error);
  require(succeeded(verify(*root)), "engine/wrapper invalid IR");
  Interpreter sim(named(c, "GGTracerVTokenEngine" + (bridgeNumber ? "_" + std::to_string(bridgeNumber) : "")));
  std::map<std::string, Value> regs;
  for (auto r : sim.module.getOps<RegResetOp>()) regs[r.getName().str()] = r.getResult();
  require(regs.size() == 3 && sim.module.getOps<RegOp>().empty(), "wrong reset policy");
  auto read = [&](const std::string &n) { return sim.state.lookup(regs.at(n)).getZExtValue(); };
  std::mt19937_64 random(157); unsigned samples = 0;
  auto check = [&](uint64_t cycle, unsigned counter, unsigned prev, unsigned flags) {
    bool reset = flags & 1, input = flags & 2, output = flags & 4, ready = flags & 8,
         init = flags & 16, enable = flags & 32, trigger = flags & 64, targetReset = flags & 128, valid = flags & 256;
    uint64_t pc = random() & ((uint64_t(1) << 40) - 1);
    sim.state[regs.at("trace_cycle_counter")] = APInt(64, cycle);
    sim.state[regs.at("counter")] = APInt(1, counter); sim.state[regs.at("triggerReg")] = APInt(1, prev);
    sim.memo.clear(); sim.put(sim.arg(1), "", reset);
    sim.put(sim.arg(2), "toHost.hValid", input); sim.put(sim.arg(2), "fromHost.hReady", output);
    sim.put(sim.arg(2), "hBits.tiletrace_reset", targetReset);
    for (unsigned j = 1; j < 10; ++j) sim.put(sim.arg(2), "hBits." + locals[j].str(), j == 1 ? valid : j == 2 ? pc : random());
    sim.put(sim.arg(3), "initDone", init); sim.put(sim.arg(3), "traceEnable", enable); sim.put(sim.arg(3), "trigger", trigger);
    sim.put(sim.arg(4), "ready", ready);
    bool masked = valid && !targetReset, remain = !counter && masked;
    bool fire = input && output && ready && init;
    auto out = [&](unsigned i, llvm::StringRef p) { return sim.output(sim.arg(i), p).getZExtValue(); };
    require(out(2, "toHost.hReady") == (output && ready && init), "input readiness mismatch");
    require(out(2, "fromHost.hValid") == (input && ready && init), "output validity mismatch");
    require(out(2, "hBits.triggerCredit") == (trigger && !prev) && out(2, "hBits.triggerDebit") == (!trigger && prev), "credit history mismatch");
    require(out(4, "valid") == (remain && enable && input && output && init && trigger), "stream validity mismatch");
    APInt packet(512, cycle); packet |= APInt(512, pc).shl(64); packet |= APInt(512, masked).shl(127);
    require(sim.output(sim.arg(4), "bits") == packet && out(3, "tCycle") == cycle, "packet/cycle mismatch");
    sim.edge();
    require(read("trace_cycle_counter") == (reset ? 0 : cycle + uint64_t(fire)), "cycle next state mismatch");
    require(read("counter") == (reset || fire ? 0 : counter), "arm counter priority mismatch");
    require(read("triggerReg") == (reset ? 0 : fire ? trigger : prev), "trigger history next state mismatch");
    ++samples;
  };
  for (uint64_t cycle : {uint64_t(0), uint64_t(0xFFFFFFFF), UINT64_MAX})
    for (unsigned counter = 0; counter < 2; ++counter)
      for (unsigned prev = 0; prev < 2; ++prev)
        for (unsigned flags = 0; flags < 512; ++flags) check(cycle, counter, prev, flags);
  for (unsigned i = 0; i < 20000; ++i)
    check(read("trace_cycle_counter"), read("counter"), read("triggerReg"), unsigned(random()) & (i % 127 ? 510 : 511));
  llvm::outs() << samples << " native TracerV packet and next-state comparisons passed\n";
}
void wiring(MLIRContext &ctx) {
  auto root = fixture(ctx); auto c = *root->getOps<CircuitOp>().begin(); std::string error;
  require(succeeded(goldengate::addTracerVTokenEngine(c, error)), error);
  auto wrapper = named(c, "GGTracerVTokenWrapper"); Interpreter sim(wrapper);
  require(wrapper.getNumPorts() == 5, "wrong wrapper boundary");
  InstanceOp inner, tracer;
  for (auto i : wrapper.getOps<InstanceOp>()) {
    if (i.getModuleName() == "GGTracerVTokenEngine") tracer = i; else inner = i;
  }
  require(inner && tracer, "missing bridge instance");
  for (unsigned mask = 0; mask < 1024; ++mask)
    for (unsigned ready = 0; ready < 4; ++ready) {
      sim.memo.clear();
      for (unsigned j = 0; j < 12; ++j) sim.put(inner.getResult(j + 2), j < 10 ? "valid" : "ready", j < 10 ? (mask >> j) & 1 : (ready >> (j - 10)) & 1);
      sim.put(tracer.getResult(2), "toHost.hReady", 1); sim.put(tracer.getResult(2), "fromHost.hValid", 1);
      require(sim.output(tracer.getResult(2), "toHost.hValid").getBoolValue() == (mask == 1023), "aggregate input valid mismatch");
      require(sim.output(tracer.getResult(2), "fromHost.hReady").getBoolValue() == (ready == 3), "aggregate output ready mismatch");
      for (unsigned j = 0; j < 12; ++j) {
        unsigned all = j < 10 ? 1023 : 3, own = 1 << (j < 10 ? j : j - 10), observed = j < 10 ? mask : ready;
        require(sim.output(inner.getResult(j + 2), j < 10 ? "ready" : "valid").getBoolValue() == ((observed | own) == all), "channel helper includes own predicate");
      }
    }
  // A stalled engine suppresses every endpoint even when other tokens arrive.
  sim.memo.clear();
  for (unsigned j = 0; j < 12; ++j) sim.put(inner.getResult(j + 2), j < 10 ? "valid" : "ready", 1);
  sim.put(tracer.getResult(2), "toHost.hReady", 0); sim.put(tracer.getResult(2), "fromHost.hValid", 0);
  for (unsigned j = 0; j < 12; ++j) require(sim.output(inner.getResult(j + 2), j < 10 ? "ready" : "valid").isZero(), "stall lost");
  llvm::outs() << "4096 all-channel helper comparisons passed\n";
}
void wideBehavior(MLIRContext &ctx,unsigned retire,unsigned wdata,unsigned pcBits=40,unsigned insnBits=32,unsigned causeBits=64,unsigned tvalBits=40) {
  auto root=fixture(ctx,retire,1,1,wdata,pcBits,insnBits,causeBits,tvalBits);auto c=*root->getOps<CircuitOp>().begin();std::string error;
  require(succeeded(goldengate::addTracerVTokenEngine(c,error))&&succeeded(verify(*root)),error);
  Interpreter sim(named(c,"GGTracerVTokenEngine"));std::mt19937_64 random(931+retire);
  std::map<std::string,Value> regs;
  for(auto r:sim.module.getOps<RegResetOp>())regs[r.getName().str()]=r.getResult();
  for(unsigned sample=0;sample<2048;++sample) {
    bool targetReset=random()&1,input=random()&1,output=random()&1,ready=random()&1;
    bool init=random()&1,enable=random()&1,trigger=random()&1;
    uint64_t cycle=random();sim.memo.clear();
    sim.state[regs.at("trace_cycle_counter")]=APInt(64,cycle);
    sim.state[regs.at("counter")]=APInt(1,0);
    sim.put(sim.arg(1),"",0);sim.put(sim.arg(2),"toHost.hValid",input);sim.put(sim.arg(2),"fromHost.hReady",output);
    sim.put(sim.arg(2),"hBits.tiletrace_reset",targetReset);
    sim.put(sim.arg(3),"initDone",init);sim.put(sim.arg(3),"traceEnable",enable);sim.put(sim.arg(3),"trigger",trigger);
    sim.put(sim.arg(4),"ready",ready);
    APInt packet(512,cycle);bool any=false;
    for(unsigned lane=0;lane<retire;++lane) {
      bool valid=random()&1;uint64_t pc=random()&((uint64_t(1)<<pcBits)-1);
      auto prefix="hBits.tiletrace_trace_retiredinsns_"+std::to_string(lane)+"_";
      sim.put(sim.arg(2),prefix+"valid",valid);sim.put(sim.arg(2),prefix+"iaddr",pc);
      bool masked=valid&&!targetReset;any|=masked;
      packet|=APInt(512,pc).shl(64+64*lane);packet|=APInt(512,masked).shl(127+64*lane);
    }
    require(sim.output(sim.arg(4),"bits")==packet,"wide retirement order/PC/reset mask");
    require(sim.output(sim.arg(4),"valid").getBoolValue()==(any&&enable&&input&&output&&init&&trigger),"wide stream valid");
    require(sim.output(sim.arg(2),"toHost.hReady").getBoolValue()==(output&&ready&&init),"wide token ready");
    sim.edge();require(sim.state[regs.at("trace_cycle_counter")].getZExtValue()==cycle+uint64_t(input&&output&&ready&&init),"wide cycle advancement");
  }
  {
    Interpreter wrapper(named(c,"GGTracerVTokenWrapper"));InstanceOp inner,tracer;
    for(auto instance:wrapper.module.getOps<InstanceOp>()) {
      if(instance.getName()=="sim")inner=instance;else tracer=instance;
    }
    unsigned inputs=2+retire*(8+bool(wdata)),count=inputs+2;
    for(unsigned sample=0;sample<256;++sample) {
      wrapper.memo.clear();SmallVector<bool> predicates;
      bool allValid=true,allReady=true;
      for(unsigned j=0;j<count;++j) {
        bool value=(random()%8)!=0;predicates.push_back(value);
        wrapper.put(inner.getResult(2+j),j<inputs?"valid":"ready",value);
        if(j<inputs)allValid&=value;else allReady&=value;
      }
      wrapper.put(tracer.getResult(2),"toHost.hReady",1);wrapper.put(tracer.getResult(2),"fromHost.hValid",1);
      require(wrapper.output(tracer.getResult(2),"toHost.hValid").getBoolValue()==allValid,"wide all-channel valid join");
      require(wrapper.output(tracer.getResult(2),"fromHost.hReady").getBoolValue()==allReady,"wide all-channel ready join");
      for(unsigned j=0;j<count;++j) {
        bool expected=true;
        for(unsigned k=j<inputs?0:inputs;k<(j<inputs?inputs:count);++k)if(j!=k)expected&=predicates[k];
        require(wrapper.output(inner.getResult(2+j),j<inputs?"ready":"valid").getBoolValue()==expected,"wide helper must exclude own channel predicate");
      }
    }
  }
  require(succeeded(goldengate::addTracerVTriggerConfig(c,error))&&succeeded(verify(*root)),error);
  Interpreter bank(named(c,"GGTracerVTriggerConfig"));
  regs.clear();for(auto r:bank.module.getOps<RegResetOp>())regs[r.getName().str()]=r.getResult();
  for(unsigned sample=0;sample<1024;++sample) {
    bank.memo.clear();bank.put(bank.arg(1),"",0);bank.put(bank.arg(3),"tCycle",sample);
    unsigned selector=2+sample%2;bank.state[regs.at("triggerSelector")]=APInt(32,selector);
    bool anyPC=false,anyInsn=false;
    SmallVector<bool> expectedPC,expectedInsn;
    bank.state[regs.at("triggerPCStart")]=APInt(pcBits,17);bank.state[regs.at("triggerPCEnd")]=APInt(pcBits,23);
    for(auto n:{"hostTriggerStartInst","hostTriggerStartInstMask","hostTriggerEndInst","hostTriggerEndInstMask"})
      bank.state[regs.at(n)]=APInt(32,StringRef(n).ends_with("Mask")?0xffffffffu:StringRef(n).contains("Start")?17:23);
    for(unsigned lane=0;lane<retire;++lane) {
      bool pc=random()&1,insn=random()&1;anyPC|=pc;anyInsn|=insn;
      bank.state[regs.at("triggerPCValVec_"+std::to_string(lane))]=APInt(1,pc);
      bank.state[regs.at("triggerInstValVec_"+std::to_string(lane))]=APInt(1,insn);
      std::string suffix=lane?"_"+std::to_string(lane):"";
      bool valid=random()&1;uint64_t address=sample%3==0?17:sample%3==1?23:39;
      uint64_t instruction=(sample+lane)%3==0?17:(sample+lane)%3==1?23:39;
      bank.put(bank.arg(2),"valid"+suffix,valid);bank.put(bank.arg(2),"iaddr"+suffix,address);bank.put(bank.arg(2),"insn"+suffix,instruction);
      expectedPC.push_back(valid?(address==17?true:address==23?false:pc):pc);
      expectedInsn.push_back(valid?(instruction==17?true:instruction==23?false:insn):insn);
    }
    require(bank.output(bank.arg(3),"trigger").getBoolValue()==(selector==2?anyPC:anyInsn),"per-lane trigger OR");
    for(unsigned i=0;i<15;++i)bank.put(bank.arg(4),"write["+std::to_string(i)+"].valid",0);
    bank.edge();
    for(unsigned lane=0;lane<retire;++lane) {
      require(bank.state[regs.at("triggerPCValVec_"+std::to_string(lane))].getBoolValue()==expectedPC[lane],"per-lane PC history update");
      require(bank.state[regs.at("triggerInstValVec_"+std::to_string(lane))].getBoolValue()==expectedInsn[lane],"per-lane instruction history update");
    }
  }
  llvm::outs()<<"Wide TracerV retire="<<retire<<" wdata="<<wdata<<": 2048 packet/token cycles, 1024 trigger reductions\n";
}
void schedulerBehavior(MLIRContext &ctx,unsigned retire,unsigned pcBits) {
  auto root=fixture(ctx,retire,1,1,0,pcBits);auto c=*root->getOps<CircuitOp>().begin();std::string error;
  require(succeeded(goldengate::addTracerVTokenEngine(c,error))&&succeeded(verify(*root)),error);
  Interpreter sim(named(c,"GGTracerVTokenEngine"));std::map<std::string,Value> regs;
  for(auto r:sim.module.getOps<RegResetOp>())regs[r.getName().str()]=r.getResult();
  unsigned arms=(retire+6)/7,cb=sim.width(regs.at("counter")),mask=(1u<<cb)-1;
  std::mt19937_64 random(753+retire);unsigned partial=0,completed=0,invalid=0;
  for(unsigned sample=0;sample<8192;++sample) {
    unsigned counter=sample&mask,flags=sample>>cb;
    bool reset=flags&1,input=flags&2,output=flags&4,ready=flags&8,init=flags&16,
         enabled=flags&32,trigger=flags&64,targetReset=flags&128,previous=random()&1;
    uint64_t cycle=random();sim.memo.clear();
    sim.state[regs.at("counter")]=APInt(cb,counter);
    sim.state[regs.at("trace_cycle_counter")]=APInt(64,cycle);
    sim.state[regs.at("triggerReg")]=APInt(1,previous);
    sim.put(sim.arg(1),"",reset);sim.put(sim.arg(2),"toHost.hValid",input);
    sim.put(sim.arg(2),"fromHost.hReady",output);sim.put(sim.arg(2),"hBits.tiletrace_reset",targetReset);
    sim.put(sim.arg(3),"initDone",init);sim.put(sim.arg(3),"traceEnable",enabled);
    sim.put(sim.arg(3),"trigger",trigger);sim.put(sim.arg(4),"ready",ready);
    unsigned selected=counter<arms?counter:0;bool remaining=false;APInt packet(512,cycle);
    for(unsigned lane=0;lane<retire;++lane) {
      bool valid=(random()&1)&&!targetReset;uint64_t pc=random()&((uint64_t(1)<<pcBits)-1);
      sim.put(sim.arg(2),"hBits."+goldengate::TracerVConfig::lane(lane,"valid"),valid);
      sim.put(sim.arg(2),"hBits."+goldengate::TracerVConfig::lane(lane,"iaddr"),pc);
      if(counter<arms && lane>=counter*7)remaining|=valid;
      if(lane/7==selected) {
        packet|=APInt(512,pc).shl(64+64*(lane%7));packet|=APInt(512,valid).shl(127+64*(lane%7));
      }
    }
    bool maybeFire=!enabled||!remaining||counter==arms-1,common=input&&output&&ready&&init;
    bool fire=maybeFire&&common,enq=remaining&&enabled&&common;
    require(sim.output(sim.arg(4),"bits")==packet,"multi-arm packet/default arm/order");
    require(sim.output(sim.arg(4),"valid").getBoolValue()==(remaining&&enabled&&input&&output&&init&&trigger),"multi-arm stream valid");
    require(sim.output(sim.arg(2),"toHost.hReady").getBoolValue()==(maybeFire&&output&&ready&&init),"multi-arm token readiness");
    require(sim.output(sim.arg(2),"fromHost.hValid").getBoolValue()==(maybeFire&&input&&ready&&init),"multi-arm output validity");
    require(sim.output(sim.arg(2),"hBits.triggerCredit").getBoolValue()==(trigger&&!previous) &&
            sim.output(sim.arg(2),"hBits.triggerDebit").getBoolValue()==(!trigger&&previous),"multi-arm trigger credit history");
    sim.edge();
    require(sim.state[regs.at("counter")].getZExtValue()==(reset||fire?0:enq?(counter+1)&mask:counter),"multi-arm scheduler advance/priority");
    require(sim.state[regs.at("trace_cycle_counter")].getZExtValue()==(reset?0:cycle+uint64_t(fire)),"multi-arm cycle advance");
    require(sim.state[regs.at("triggerReg")].getBoolValue()==(reset?false:fire?trigger:previous),"multi-arm trigger next state");
    partial+=enq&&!fire;completed+=fire;invalid+=counter>=arms;
  }
  require(partial>10&&completed>10&&invalid>10,"multi-arm scheduler coverage");
  llvm::outs()<<"TracerV retire="<<retire<<" PC="<<pcBits<<": 8192 multi-arm state/packet comparisons\n";
}
std::string print(Operation *root) { std::string s; llvm::raw_string_ostream out(s); root->print(out); return s; }
void annotationsAndRejection(MLIRContext &ctx) {
  auto root = fixture(ctx); auto c = *root->getOps<CircuitOp>().begin(); std::string error;
  auto before = c->getAttrOfType<ArrayAttr>("rawAnnotations");
  require(succeeded(goldengate::addTracerVTokenEngine(c, error)), error);
  auto raw = c->getAttrOfType<ArrayAttr>("rawAnnotations"); require(raw.size() == before.size(), "annotation loss");
  for (unsigned i = 0; i < raw.size(); ++i) require(cast<DictionaryAttr>(raw[i]).get("class") == cast<DictionaryAttr>(before[i]).get("class"), "annotation class changed");
  for (auto n : {"widgetConstructorKey", "channelMapping"}) require(cast<DictionaryAttr>(raw[0]).get(n) == cast<DictionaryAttr>(before[0]).get(n), "bridge identity changed");
  for (unsigned j = 0; j < 12; ++j) {
    auto a = cast<DictionaryAttr>(raw[j + 1]);
    for (unsigned end = 0; end < 2; ++end) {
      auto s = cast<StringAttr>(a.getAs<ArrayAttr>(end ? "sinks" : "sources")[0]);
      auto target = goldengate::resolveAnnotationTarget(c, s.getValue(), error);
      require(target && target->module.getModuleName() == (((j < 10) == bool(end)) ? "GGTracerVTokenEngine" : "GGPeekPokeBridgeControlWrapper"), "endpoint retarget mismatch");
    }
  }
  auto copied = goldengate::resolveAnnotationTarget(c, cast<DictionaryAttr>(raw[13]).getAs<StringAttr>("target").getValue(), error);
  require(copied && copied->module.getModuleName() == "GGTracerVTokenWrapper", "copied port not transferred");
  {
    auto nullRoot=fixture(ctx);auto nullCircuit=*nullRoot->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
    auto raw=nullCircuit->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> retained(raw.begin(),raw.end());
    NamedAttrList bridge(cast<DictionaryAttr>(retained[0]));NamedAttrList key(cast<DictionaryAttr>(bridge.get("widgetConstructorKey")));
    key.set("wdataWidth",b.getUnitAttr());bridge.set("widgetConstructorKey",key.getDictionary(&ctx));retained[0]=bridge.getDictionary(&ctx);
    nullCircuit->setAttr("rawAnnotations",b.getArrayAttr(retained));
    require(succeeded(goldengate::addTracerVTokenEngine(nullCircuit,error))&&succeeded(verify(*nullRoot)),"JSON null optional wdata must preserve Rocket constructor");
  }
  auto snapshot = print(*root);
  require(failed(goldengate::addTracerVTokenEngine(c, error)) && print(*root) == snapshot, "repeat pass mutated IR");
  for (unsigned mode = 0; mode < 8; ++mode) {
    auto bad = fixture(ctx, 1, mode == 1 ? 0 : 1,1,0,mode==0?64:40); auto bc = *bad->getOps<CircuitOp>().begin();
    OpBuilder b(&ctx);
    if (mode == 2) bc->removeAttr("rawAnnotations");
    if (mode >= 3) {
      auto old = bc->getAttrOfType<ArrayAttr>("rawAnnotations"); SmallVector<Attribute> attrs(old.begin(), old.end());
      if (mode == 3) attrs.push_back(old[0]);
      else if(mode==4) { NamedAttrList a(cast<DictionaryAttr>(old[2])); a.set("sources", cast<DictionaryAttr>(old[1]).get("sources")); attrs[2] = a.getDictionary(&ctx); }
      else {
        NamedAttrList bridge(cast<DictionaryAttr>(old[0]));
        NamedAttrList key(cast<DictionaryAttr>(bridge.get("widgetConstructorKey")));
        if(mode==5)key.set("wdataWidth",b.getStringAttr("64"));
        else key.set(mode==6?"retireWidth":"iaddrWidth",IntegerAttr::get(IntegerType::get(&ctx,128),APInt(128,mode==6?1:40)));
        bridge.set("widgetConstructorKey",key.getDictionary(&ctx));attrs[0]=bridge.getDictionary(&ctx);
      }
      bc->setAttr("rawAnnotations", b.getArrayAttr(attrs));
    }
    auto saved = print(*bad);
    require(failed(goldengate::addTracerVTokenEngine(bc, error)) && !error.empty() && print(*bad) == saved, "unsupported boundary mutated IR");
  }
}
void multipleBridges(MLIRContext &ctx) {
  auto root = fixture(ctx, 1, 1, 4); auto c = *root->getOps<CircuitOp>().begin();
  auto before = c->getAttrOfType<ArrayAttr>("rawAnnotations"); std::string error;
  require(succeeded(goldengate::addTracerVTokenEngine(c, error)) && succeeded(verify(*root)), error);
  auto wrapper = named(c, "GGTracerVTokenWrapper");
  require(wrapper.getNumPorts() == 11, "four bridges need independent control/stream ports");
  SmallVector<InstanceOp> tracers; InstanceOp inner;
  for (auto inst : wrapper.getOps<InstanceOp>()) {
    if (inst.getName() == "sim") inner = inst; else tracers.push_back(inst);
  }
  require(inner && tracers.size() == 4, "four bridge instances were not preserved");
  auto raw = c->getAttrOfType<ArrayAttr>("rawAnnotations");
  require(raw.size() == before.size(), "multiple bridge annotation loss");
  for (unsigned n = 0; n < 4; ++n) {
    std::string suffix = n ? "_" + std::to_string(n) : "";
    auto bridge = cast<DictionaryAttr>(raw[13 * n]);
    auto old = cast<DictionaryAttr>(before[13 * n]);
    for (auto key : {"widgetConstructorKey", "channelMapping"})
      require(bridge.get(key) == old.get(key), "multiple bridge constructor identity changed");
    auto target = goldengate::resolveAnnotationTarget(c, bridge.getAs<StringAttr>("target").getValue(), error);
    require(target && target->module == named(c, "GGTracerVTokenEngine" + suffix), "multiple bridge identity aliased");
    require(tracers[n].getModuleName() == target->module.getModuleName(), "constructor ordering lost");
    for (unsigned j = 0; j < 12; ++j) {
      auto channel = cast<DictionaryAttr>(raw[13 * n + j + 1]);
      auto targets = channel.getAs<ArrayAttr>(j < 10 ? "sinks" : "sources");
      auto endpoint = goldengate::resolveAnnotationTarget(c, cast<StringAttr>(targets[0]).getValue(), error);
      require(endpoint && endpoint->module == target->module, "channel connected to another bridge");
    }
  }
  // Random independent arrivals and bridge stalls must never couple the four
  // helpers. Exclude each endpoint's own predicate, just as FPGATop does.
  Interpreter sim(wrapper); std::mt19937_64 random(237);
  for (unsigned sample = 0; sample < 4096; ++sample) {
    unsigned masks[4], readies[4], consume[4], produce[4]; sim.memo.clear();
    for (unsigned n = 0; n < 4; ++n) {
      masks[n] = random() & 1023; readies[n] = random() & 3;
      consume[n] = random() & 1; produce[n] = random() & 1;
      for (unsigned j = 0; j < 12; ++j)
        sim.put(inner.getResult(2 + 12 * n + j), j < 10 ? "valid" : "ready",
            j < 10 ? (masks[n] >> j) & 1 : (readies[n] >> (j - 10)) & 1);
      sim.put(tracers[n].getResult(2), "toHost.hReady", consume[n]);
      sim.put(tracers[n].getResult(2), "fromHost.hValid", produce[n]);
    }
    for (unsigned n = 0; n < 4; ++n) {
      require(sim.output(tracers[n].getResult(2), "toHost.hValid").getBoolValue() == (masks[n] == 1023), "cross-bridge input coupling");
      require(sim.output(tracers[n].getResult(2), "fromHost.hReady").getBoolValue() == (readies[n] == 3), "cross-bridge output coupling");
      for (unsigned j = 0; j < 12; ++j) {
        unsigned observed = j < 10 ? masks[n] : readies[n], all = j < 10 ? 1023 : 3;
        unsigned own = 1 << (j < 10 ? j : j - 10), gate = j < 10 ? consume[n] : produce[n];
        require(sim.output(inner.getResult(2 + 12 * n + j), j < 10 ? "ready" : "valid").getBoolValue() ==
            (gate && (observed | own) == all), "multiple bridge helper predicate mismatch");
      }
    }
  }
  require(succeeded(goldengate::addTracerVTriggerConfig(c, error)) && succeeded(verify(*root)), error);
  for (unsigned mode = 0; mode < 4; ++mode) {
    auto bad = fixture(ctx, 1, 1, 4); auto bc = *bad->getOps<CircuitOp>().begin(); OpBuilder b(&ctx);
    auto attrs = bc->getAttrOfType<ArrayAttr>("rawAnnotations"); SmallVector<Attribute> changed(attrs.begin(), attrs.end());
    NamedAttrList last(cast<DictionaryAttr>(attrs[39]));
    if (mode == 0) {
      NamedAttrList key(cast<DictionaryAttr>(last.get("widgetConstructorKey")));
      key.set("retireWidth", b.getI64IntegerAttr(2)); last.set("widgetConstructorKey", key.getDictionary(&ctx));
    }
    if (mode == 1) last.set("channelMapping", cast<DictionaryAttr>(attrs[0]).get("channelMapping"));
    changed[39] = last.getDictionary(&ctx); bc->setAttr("rawAnnotations", b.getArrayAttr(changed));
    auto top = named(bc, "GGPeekPokeBridgeControlWrapper");
    if (mode == 2) top.insertPorts({{top.getNumPorts(), PortInfo(b.getStringAttr("tracerv_stream_3"), UIntType::get(&ctx, 1), Direction::Out)}});
    if (mode == 3) {
      b.setInsertionPointToEnd(bc.getBodyBlock());
      b.create<FModuleOp>(bc.getLoc(), b.getStringAttr("GGTracerVTokenEngine_3"), top.getConventionAttr(), ArrayRef<PortInfo>{});
    }
    auto saved = print(*bad);
    require(failed(goldengate::addTracerVTokenEngine(bc, error)) && print(*bad) == saved, "late bridge rejection partially mutated circuit");
  }
  llvm::outs() << "4096 four-bridge stall/arrival comparisons, 48 channel identities and four late atomic rejections passed\n";
}
void triggerConfiguration(MLIRContext &ctx, unsigned bridge = 0, unsigned bridges = 1) {
  std::string suffix = bridge ? "_" + std::to_string(bridge) : "";
  auto root = fixture(ctx, 1, 1, bridges); auto c = *root->getOps<CircuitOp>().begin(); std::string error;
  require(succeeded(goldengate::addTracerVTokenEngine(c, error)), error);
  auto before = c->getAttrOfType<ArrayAttr>("rawAnnotations");
  require(succeeded(goldengate::addTracerVTriggerConfig(c, error)), error);
  require(succeeded(verify(*root)), "trigger stage invalid IR");
  auto raw = c->getAttrOfType<ArrayAttr>("rawAnnotations");
  require(raw.size() == before.size(), "trigger stage lost annotations");
  for (unsigned i = 0; i < raw.size(); ++i) require(cast<DictionaryAttr>(raw[i]).get("class") == cast<DictionaryAttr>(before[i]).get("class"), "trigger stage changed class");
  for (auto n : {"widgetConstructorKey", "channelMapping"}) require(cast<DictionaryAttr>(raw[0]).get(n) == cast<DictionaryAttr>(before[0]).get(n), "trigger stage changed constructor/mapping");
  Interpreter sim(named(c, "GGTracerVTriggerConfig" + suffix));
  const std::string names[]{"initDone", "traceEnable", "hostTriggerPCStartHigh", "hostTriggerPCStartLow",
      "hostTriggerPCEndHigh", "hostTriggerPCEndLow", "hostTriggerCycleCountStartHigh", "hostTriggerCycleCountStartLow",
      "hostTriggerCycleCountEndHigh", "hostTriggerCycleCountEndLow", "hostTriggerStartInst", "hostTriggerStartInstMask",
      "hostTriggerEndInst", "hostTriggerEndInstMask", "triggerSelector"};
  const unsigned widths[]{1, 1, 8, 32, 8, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32};
  std::map<std::string, Value> regs;
  for (auto r : sim.module.getOps<RegResetOp>()) regs[r.getName().str()] = r.getResult();
  require(regs.size() == 22 && sim.module.getOps<RegOp>().empty(), "trigger state/reset policy mismatch");
  auto read = [&](const std::string &n) { return sim.state.lookup(regs.at(n)).getZExtValue(); };
  auto set = [&](const std::string &n, uint64_t v) { sim.state[regs.at(n)] = APInt(sim.width(regs.at(n)), v); };
  std::mt19937_64 random(158 + bridge); unsigned samples = 0;
  auto check = [&](uint64_t cycle, bool reset, bool valid, uint64_t pc, uint32_t insn, bool writes) {
    std::map<std::string, uint64_t> old, expected;
    for (auto [name, v] : regs) old[name] = sim.state.lookup(v).getZExtValue();
    expected = old; sim.memo.clear(); sim.put(sim.arg(1), "", reset);
    sim.put(sim.arg(2), "valid", valid); sim.put(sim.arg(2), "iaddr", pc); sim.put(sim.arg(2), "insn", insn);
    sim.put(sim.arg(3), "tCycle", cycle); sim.put(sim.arg(4), "wstrb", random() & 15);
    for (unsigned i = 0; i < 15; ++i) {
      bool write = writes && (random() & 1); uint32_t data = random();
      sim.put(sim.arg(4), "write[" + std::to_string(i) + "].valid", write);
      sim.put(sim.arg(4), "write[" + std::to_string(i) + "].bits", data);
      if (write) expected[names[i]] = uint64_t(data) & ((uint64_t(1) << widths[i]) - 1);
      require(sim.output(sim.arg(4), "read[" + std::to_string(i) + "].bits").getZExtValue() == (i < 2 ? old[names[i]] : 0), "decoded read data mismatch");
      require(sim.output(sim.arg(4), "read[" + std::to_string(i) + "].valid").getBoolValue() &&
              sim.output(sim.arg(4), "write[" + std::to_string(i) + "].ready").getBoolValue(), "decoded handshakes mismatch");
    }
    expected["triggerPCStart"] = (old[names[2]] << 32) | old[names[3]];
    expected["triggerPCEnd"] = (old[names[4]] << 32) | old[names[5]];
    expected["triggerCycleCountStart"] = (old[names[6]] << 32) | old[names[7]];
    expected["triggerCycleCountEnd"] = (old[names[8]] << 32) | old[names[9]];
    expected["triggerCycleCountVal"] = cycle >= old["triggerCycleCountStart"] && cycle <= old["triggerCycleCountEnd"];
    if (valid) {
      if (pc == old["triggerPCStart"]) expected["triggerPCValVec_0"] = 1;
      else if (pc == old["triggerPCEnd"]) expected["triggerPCValVec_0"] = 0;
      if (((old[names[10]] ^ insn) & old[names[11]]) == 0) expected["triggerInstValVec_0"] = 1;
      else if (((old[names[12]] ^ insn) & old[names[13]]) == 0) expected["triggerInstValVec_0"] = 0;
    }
    bool trigger = old["triggerSelector"] == 0 ? true : old["triggerSelector"] == 1 ? old["triggerCycleCountVal"] :
        old["triggerSelector"] == 2 ? old["triggerPCValVec_0"] : old["triggerSelector"] == 3 ? old["triggerInstValVec_0"] : false;
    require(sim.output(sim.arg(3), "trigger").getBoolValue() == trigger, "trigger selection mismatch");
    require(sim.output(sim.arg(3), "initDone").getZExtValue() == old["initDone"] &&
            sim.output(sim.arg(3), "traceEnable").getZExtValue() == old["traceEnable"], "control outputs mismatch");
    sim.edge();
    for (auto [name, v] : expected) require(read(name) == (reset ? uint64_t(name == "traceEnable") : v), "trigger next state mismatch: " + name);
    ++samples;
  };
  // Enumerate both history flags, cycle bounds, selector defaults and coincident
  // start/end matches. Writes may be simultaneous; limits use pre-edge words.
  for (unsigned selector : {0U, 1U, 2U, 3U, 4U, 0xFFFFFFFFU})
    for (unsigned flags = 0; flags < 64; ++flags)
      for (unsigned pattern = 0; pattern < 6; ++pattern) {
        for (auto [name, v] : regs) set(name, random());
        set("triggerSelector", selector); set("triggerPCValVec_0", (flags >> 2) & 1);
        set("triggerInstValVec_0", (flags >> 3) & 1); set("triggerCycleCountVal", (flags >> 4) & 1);
        set("triggerCycleCountStart", 4); set("triggerCycleCountEnd", pattern == 5 ? 3 : 8);
        uint64_t pc = random() & ((uint64_t(1) << 40) - 1); uint32_t insn = random();
        set("triggerPCStart", pattern & 1 ? pc : pc ^ 1); set("triggerPCEnd", pattern & 2 ? pc : pc ^ 2);
        set("hostTriggerStartInst", pattern & 1 ? insn : insn ^ 1); set("hostTriggerEndInst", pattern & 2 ? insn : insn ^ 2);
        set("hostTriggerStartInstMask", pattern == 4 ? 0 : UINT32_MAX); set("hostTriggerEndInstMask", UINT32_MAX);
        check(pattern == 0 ? 3 : pattern == 1 ? 4 : pattern == 2 ? 8 : pattern == 3 ? 9 : UINT64_MAX,
              flags & 1, flags & 2, pc, insn, flags & 32);
      }
  for (unsigned i = 0; i < 20000; ++i) {
    // Keep trigger selection and matching meaningful in a sustained host-clock
    // trajectory instead of allowing random 32-bit selectors to dominate.
    if (i % 31 == 0) set("triggerSelector", (i / 31) % 6);
    check(i, i % 127 == 0, random() & 1, random() & ((uint64_t(1) << 40) - 1), random(), i % 7 == 0);
  }
  auto inner = named(c, "GGTracerVTokenWrapper"); Interpreter tap(inner); InstanceOp tracer;
  for (auto i : inner.getOps<InstanceOp>()) if (i.getModuleName() == "GGTracerVTokenEngine" + suffix) tracer = i;
  unsigned observedPort = inner.getNumPorts() - bridges + bridge;
  require(inner.getPortName(observedPort) == "tracerv_trace" + suffix, "missing trace observation port");
  for (unsigned flags = 0; flags < 4; ++flags) {
    tap.memo.clear(); tap.put(tracer.getResult(2), "hBits.tiletrace_reset", flags & 1);
    tap.put(tracer.getResult(2), "hBits.tiletrace_trace_retiredinsns_0_valid", (flags >> 1) & 1);
    tap.put(tracer.getResult(2), "hBits.tiletrace_trace_retiredinsns_0_iaddr", 0xABCDE12345);
    tap.put(tracer.getResult(2), "hBits.tiletrace_trace_retiredinsns_0_insn", 0x12345678);
    require(tap.output(tap.arg(observedPort), "valid").getBoolValue() == (flags == 2), "observation reset masking mismatch");
    require(tap.output(tap.arg(observedPort), "iaddr").getZExtValue() == 0xABCDE12345 &&
            tap.output(tap.arg(observedPort), "insn").getZExtValue() == 0x12345678, "observation payload mismatch");
  }
  auto outer = named(c, "GGTracerVTriggerWrapper");
  require(outer.getNumPorts() == 3 + 2 * bridges && outer.getPortName(3 + bridges + bridge) == "tracerv_mcr" + suffix, "wrong configuration wrapper boundary");
  auto metadata = sim.module->getAttrOfType<ArrayAttr>("goldengate.mmioRegisters");
  require(metadata.size() == 15, "wrong MMIO metadata count");
  for (unsigned i = 0; i < 15; ++i) {
    auto d = cast<DictionaryAttr>(metadata[i]);
    require(d.getAs<StringAttr>("name") == names[i] && d.getAs<IntegerAttr>("offset").getInt() == 4 * i &&
            d.getAs<BoolAttr>("readable").getValue() == (i < 2) && d.getAs<BoolAttr>("writeable").getValue(), "MMIO metadata mismatch");
  }
  auto copied = goldengate::resolveAnnotationTarget(c, cast<DictionaryAttr>(raw[13 * bridges]).getAs<StringAttr>("target").getValue(), error);
  require(copied && copied->module.getModuleName() == "GGTracerVTriggerWrapper", "trigger copied-port target not transferred");
  auto snapshot = print(*root);
  require(failed(goldengate::addTracerVTriggerConfig(c, error)) && print(*root) == snapshot, "repeated trigger stage mutated IR");
  for (unsigned mode = 0; mode < 3; ++mode) {
    auto bad = fixture(ctx); auto bc = *bad->getOps<CircuitOp>().begin();
    require(succeeded(goldengate::addTracerVTokenEngine(bc, error)), error); OpBuilder b(&ctx);
    if (mode == 0) bc->removeAttr("rawAnnotations");
    if (mode == 1) {
      auto e = named(bc, "GGTracerVTokenEngine"); NamedAttrList key(e->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor"));
      key.set("retireWidth", b.getI64IntegerAttr(2)); e->setAttr("goldengate.bridgeConstructor", key.getDictionary(&ctx));
    }
    if (mode == 2) {
      auto m = named(bc, "GGTracerVTokenWrapper"); m.insertPorts({{m.getNumPorts(), PortInfo(b.getStringAttr("tracerv_trace"), UIntType::get(&ctx, 1, false), Direction::Out)}});
    }
    auto saved = print(*bad);
    require(failed(goldengate::addTracerVTriggerConfig(bc, error)) && !error.empty() && print(*bad) == saved, "rejected trigger boundary mutated IR");
  }
  llvm::outs() << samples << " native trigger configuration comparisons and wrapper/identity checks passed\n";
}
void triggerBankReuse(MLIRContext &ctx) {
  auto oracle = fixture(ctx); auto oc = *oracle->getOps<CircuitOp>().begin();
  std::string error;
  require(succeeded(goldengate::addTracerVTokenEngine(oc, error)), error);
  require(succeeded(goldengate::addTracerVTriggerConfig(oc, error)), error);
  auto canonical = named(oc, "GGTracerVTriggerConfig");
  for (unsigned mode = 0; mode < 8; ++mode) {
    auto root = fixture(ctx); auto c = *root->getOps<CircuitOp>().begin();
    require(succeeded(goldengate::addTracerVTokenEngine(c, error)), error);
    // Reparse the real textual handoff as well as cloning in-memory IR.
    auto parsed = parseSourceString<ModuleOp>(print(*oracle), &ctx);
    require(bool(parsed), "cannot reparse trigger handoff");
    auto pc = *parsed->getOps<CircuitOp>().begin();
    auto bank = cast<FModuleOp>((mode == 7 ? named(pc, "GGTracerVTriggerConfig") : canonical)->clone());
    c.getBodyBlock()->push_back(bank);
    OpBuilder b(&ctx);
    // Declaration locations differ across imported source files.
    bank->setLoc(FileLineColLoc::get(&ctx, "catalog.fir", 37, 2));
    SmallVector<Attribute> locations(bank.getNumPorts(), bank.getLoc());
    bank.setPortLocationsAttr(b.getArrayAttr(locations));
    for (auto arg : bank.getBodyBlock()->getArguments()) arg.setLoc(bank.getLoc());
    if (mode == 1) {
      NamedAttrList key(bank->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor"));
      key.set("iaddrWidth", b.getI64IntegerAttr(39));
      bank->setAttr("goldengate.bridgeConstructor", key.getDictionary(&ctx));
    }
    if (mode == 2) {
      auto rows = bank->getAttrOfType<ArrayAttr>("goldengate.mmioRegisters");
      SmallVector<Attribute> changed(rows.begin(), rows.end()); NamedAttrList first(cast<DictionaryAttr>(rows[0]));
      first.set("offset", b.getI32IntegerAttr(4)); changed[0] = first.getDictionary(&ctx);
      bank->setAttr("goldengate.mmioRegisters", b.getArrayAttr(changed));
    }
    if (mode == 3) {
      auto reg = *bank.getOps<RegResetOp>().begin();
      b.setInsertionPoint(reg);
      reg->setOperand(2, b.create<ConstantOp>(reg.getLoc(), UIntType::get(&ctx, 1), APInt(1, 1)));
    }
    if (mode == 4) {
      Value start, end;
      for (auto reg : bank.getOps<RegResetOp>()) {
        if (reg.getName() == "triggerPCStart") start = reg.getResult();
        if (reg.getName() == "triggerPCEnd") end = reg.getResult();
      }
      for (auto conn : bank.getOps<StrictConnectOp>()) if (conn.getDest() == start) conn->setOperand(1, end);
    }
    if (mode == 5) {
      b.setInsertionPointToEnd(bank.getBodyBlock()); b.create<ConstantOp>(bank.getLoc(), UIntType::get(&ctx, 1), APInt(1, 0));
    }
    if (mode == 6) {
      SmallVector<Attribute> names(bank.getPortNames().begin(), bank.getPortNames().end());
      names[0] = b.getStringAttr("wrongClock"); bank.setPortNames(names);
    }
    auto before = print(*root), bankBefore = print(bank);
    auto result = goldengate::addTracerVTriggerConfig(c, error);
    if (mode == 0 || mode == 7) {
      require(succeeded(result) && succeeded(verify(*root)), error);
      require(named(c, "GGTracerVTriggerConfig") == bank && print(bank) == bankBefore,
          "equivalent catalog bank was replaced or mutated");
      unsigned count = 0;
      for (auto m : c.getOps<FModuleOp>()) count += m.getName() == "GGTracerVTriggerConfig";
      require(count == 1, "reused bank duplicated");
    } else {
      require(failed(result) && !error.empty() && print(*root) == before,
          "incompatible catalog trigger bank accepted or mutated circuit");
    }
  }
  llvm::outs() << "Native trigger bank reuse and six atomic hardware/metadata collision rejections passed\n";
}
void multipleTriggerBanks(MLIRContext &ctx) {
  auto oracle = fixture(ctx, 1, 1, 4); auto oc = *oracle->getOps<CircuitOp>().begin();
  std::string error;
  require(succeeded(goldengate::addTracerVTokenEngine(oc, error)), error);
  require(succeeded(goldengate::addTracerVTriggerConfig(oc, error)), error);
  for (unsigned mode = 0; mode < 7; ++mode) {
    auto root = fixture(ctx, 1, 1, 4); auto c = *root->getOps<CircuitOp>().begin();
    require(succeeded(goldengate::addTracerVTokenEngine(c, error)), error);
    OpBuilder b(&ctx); auto top = named(c, "GGTracerVTokenWrapper");
    if (mode < 2) {
      // Reject the last catalog bank after the first three have been staged.
      auto bank = cast<FModuleOp>(named(oc, "GGTracerVTriggerConfig_3")->clone());
      c.getBodyBlock()->push_back(bank);
      if (mode == 1) {
        auto reg = *bank.getOps<RegResetOp>().begin(); b.setInsertionPoint(reg);
        reg->setOperand(2, b.create<ConstantOp>(reg.getLoc(), UIntType::get(&ctx, 1), APInt(1, 1)));
      }
    }
    if (mode == 2) top.insertPorts({{top.getNumPorts(), PortInfo(b.getStringAttr("tracerv_mcr_3"), UIntType::get(&ctx, 1), Direction::Out)}});
    if (mode == 3) {
      auto rows = c->getAttrOfType<ArrayAttr>("rawAnnotations"); SmallVector<Attribute> changed(rows.begin(), rows.end());
      NamedAttrList last(cast<DictionaryAttr>(rows[39]));
      last.set("target", cast<DictionaryAttr>(rows[0]).get("target")); changed[39] = last.getDictionary(&ctx);
      c->setAttr("rawAnnotations", b.getArrayAttr(changed));
    }
    if (mode == 4) {
      InstanceOp first;
      for (auto inst : top.getOps<InstanceOp>()) if (inst.getModuleName() == "GGTracerVTokenEngine") first = inst;
      for (auto conn : top.getOps<ConnectOp>())
        if (auto arg = dyn_cast<BlockArgument>(conn.getDest()); arg && top.getPortName(arg.getArgNumber()) == "tracerv_control_3")
          conn->setOperand(1, first.getResult(3));
    }
    if (mode == 5) {
      auto bank = cast<FModuleOp>(named(oc, "GGTracerVTriggerConfig_3")->clone());
      // Same type and constructor with a wrong final-port identity is unsafe.
      SmallVector<Attribute> names(bank.getPortNames().begin(), bank.getPortNames().end());
      names[4] = b.getStringAttr("otherMCR"); bank.setPortNames(names);
      c.getBodyBlock()->push_back(bank);
    }
    if (mode == 6) {
      auto engine = named(c, "GGTracerVTokenEngine_3");
      b.setInsertionPointToEnd(top.getBodyBlock()); b.create<InstanceOp>(top.getLoc(), engine, "duplicate");
    }
    auto snapshot = print(*root); auto result = goldengate::addTracerVTriggerConfig(c, error);
    if (mode == 0) {
      require(succeeded(result) && succeeded(verify(*root)), error);
      unsigned banks = 0;
      for (auto m : c.getOps<FModuleOp>()) banks += m.getName().starts_with("GGTracerVTriggerConfig");
      require(banks == 4, "late equivalent bank duplicated");
    } else require(failed(result) && !error.empty() && print(*root) == snapshot, "late trigger rejection changed circuit");
  }
  llvm::outs() << "Four independent trigger banks, last-bank reuse and six late atomic rejections passed\n";
}

} // namespace
int main(int argc,char **argv) {
  try {
    MLIRContext ctx; ctx.loadDialect<FIRRTLDialect, circt::hw::HWDialect>();
    if(argc>1) {
      require(argc==8,"usage: test OUTDIR RETIRE PC INSN CAUSE TVAL WDATA");
      auto root=fixture(ctx,std::stoul(argv[2]),1,1,std::stoul(argv[7]),std::stoul(argv[3]),std::stoul(argv[4]),std::stoul(argv[5]),std::stoul(argv[6]));
      auto c=*root->getOps<CircuitOp>().begin();std::string error;
      require(succeeded(goldengate::addTracerVTokenEngine(c,error))&&succeeded(goldengate::addTracerVTriggerConfig(c,error))&&succeeded(verify(*root)),error);
      require(!llvm::sys::fs::create_directories(argv[1]),"cannot create helper directory");
      for(StringRef name:{"GGTracerVTokenEngine","GGTracerVTriggerConfig"}) {
        auto projected=ModuleOp::create(c.getLoc());OpBuilder b(&ctx);b.setInsertionPointToStart(projected.getBody());
        auto circuit=b.create<CircuitOp>(c.getLoc(),b.getStringAttr(name));circuit.getBodyBlock()->push_back(named(c,name)->clone());
        require(succeeded(verify(projected)),"projected tracer helper invalid");
        std::error_code ec;llvm::raw_fd_ostream out(std::string(argv[1])+"/"+name.str()+".mlir",ec);require(!ec,"cannot write tracer helper");projected.print(out);out<<'\n';projected.erase();
      }
      return 0;
    }
    for(unsigned retire:{2u,3u,4u,6u,7u})wideBehavior(ctx,retire,retire==3||retire==4||retire==6?64:0);
    wideBehavior(ctx,2,0,32,32,32,32);wideBehavior(ctx,1,0,34,32,64,34);
    wideBehavior(ctx,3,64,63,16,64,63);wideBehavior(ctx,2,64,16,64,32,16);
    for(unsigned retire:{8u,14u,15u,22u})schedulerBehavior(ctx,retire,retire==15?63:32);
    behavior(ctx);
    for (unsigned n = 0; n < 4; ++n) behavior(ctx, n, 4);
    wiring(ctx); multipleBridges(ctx); annotationsAndRejection(ctx); triggerConfiguration(ctx);
    for (unsigned n = 0; n < 4; ++n) triggerConfiguration(ctx, n, 4);
    triggerBankReuse(ctx); multipleTriggerBanks(ctx);
    llvm::outs() << "TracerV identity, target transfer and atomic rejection passed\n"; return 0;
  } catch (const std::exception &e) { llvm::errs() << e.what() << '\n'; return 1; }
}

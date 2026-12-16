// See LICENSE for license details.
#include "goldengate/PeekPokeCycleEngine.h"
#include "goldengate/PeekPokeMultiPort.h"
#include "goldengate/AnnotationClasses.h"
#include "goldengate/TargetUtils.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/APSInt.h"
#include "llvm/Support/raw_ostream.h"
#include <map>
#include <random>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool ok, llvm::StringRef message) { if (!ok) throw std::runtime_error(message.str()); }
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
  Interpreter(FModuleOp m, unsigned expectedResetRegisters = 4) : module(m) {
    for (auto c : m.getOps<StrictConnectOp>())
      require(drivers.emplace(key(c.getDest()), c.getSrc()).second, "multiple drivers");
    unsigned regular = 0, reset = 0;
    for (auto r : m.getOps<RegOp>()) ++regular;
    for (auto r : m.getOps<RegResetOp>()) { ++reset; state[r.getResult()] = 0; }
    require(regular == 0 && reset == expectedResetRegisters, "wrong engine reset policy");
  }
  Value arg(unsigned i) { return module.getBodyBlock()->getArgument(i); }
  uint64_t output(unsigned i, llvm::StringRef field) { return eval(drivers.at(key(arg(i)) + "." + field.str())); }
  uint64_t eval(Value v) {
    auto k = key(v); if (memo.count(k)) return memo.at(k);
    auto *op = v.getDefiningOp(); uint64_t n;
    if (isa_and_nonnull<RegOp, RegResetOp>(op)) n = state.lookup(v);
    else if (drivers.count(k)) n = eval(drivers.at(k));
    else if (auto c = dyn_cast_or_null<ConstantOp>(op)) n = c.getValue().getZExtValue();
    else if (isa_and_nonnull<PadPrimOp>(op)) n = eval(op->getOperand(0));
    else if (isa_and_nonnull<MuxPrimOp>(op)) n = eval(op->getOperand(eval(op->getOperand(0)) ? 1 : 2));
    else if (auto bits = dyn_cast_or_null<BitsPrimOp>(op))
      n = (eval(bits.getInput()) >> bits.getLo()) & (bits.getHi() - bits.getLo() == 63 ? UINT64_MAX : (uint64_t(1) << (bits.getHi() - bits.getLo() + 1)) - 1);
    else if (isa_and_nonnull<AndPrimOp>(op)) n = eval(op->getOperand(0)) & eval(op->getOperand(1));
    else if (isa_and_nonnull<OrPrimOp>(op)) n = eval(op->getOperand(0)) | eval(op->getOperand(1));
    else if (isa_and_nonnull<NotPrimOp>(op)) n = !eval(op->getOperand(0));
    else if (isa_and_nonnull<EQPrimOp>(op)) n = eval(op->getOperand(0)) == eval(op->getOperand(1));
    else if (isa_and_nonnull<LTPrimOp>(op)) n = eval(op->getOperand(0)) < eval(op->getOperand(1));
    else if (isa_and_nonnull<GEQPrimOp>(op)) n = eval(op->getOperand(0)) >= eval(op->getOperand(1));
    else if (isa_and_nonnull<AddPrimOp>(op)) n = eval(op->getOperand(0)) + eval(op->getOperand(1));
    else if (isa_and_nonnull<SubPrimOp>(op)) n = eval(op->getOperand(0)) - eval(op->getOperand(1));
    else throw std::runtime_error("unsupported operation or missing driver");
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
OwningOpRef<ModuleOp> fixture(MLIRContext &context, unsigned maximum = 2,
                            unsigned fieldWidth = 1, unsigned latency = 0,
                            bool hasSource = false, bool withoutUART = false) {
  auto root = parseSourceString<ModuleOp>(R"(module {
    firrtl.circuit "GGUARTBridgeControlWrapper" {
      firrtl.module @GGUARTBridgeControlWrapper(
        in %hostClock: !firrtl.clock, in %hostReset: !firrtl.uint<1>,
        in %resetToken: !firrtl.bundle<ready flip: uint<1>, valid: uint<1>, bits: uint<1>>,
        out %other: !firrtl.uint<8>) {}
    } })", &context);
  require(bool(root), "fixture parse failed");
  auto c = *root->getOps<CircuitOp>().begin(); OpBuilder b(&context);
  auto dict = [&](std::initializer_list<NamedAttribute> values) { return b.getDictionaryAttr(values); };
  auto str = [&](llvm::StringRef name, llvm::StringRef value) { return b.getNamedAttr(name, b.getStringAttr(value)); };
  auto key = dict({str("class", "firesim.lib.bridges.PeekPokeKey"),
      b.getNamedAttr("maxChannelDecoupling", b.getI64IntegerAttr(maximum)),
      b.getNamedAttr("peeks", b.getArrayAttr({})),
      b.getNamedAttr("pokes", b.getArrayAttr({dict({str("name", "reset"),
          b.getNamedAttr("fieldWidth", b.getI64IntegerAttr(fieldWidth)),
          b.getNamedAttr("tpe", dict({str("typeString", "UInt")}))})}))});
  auto bridge = dict({str("class", "firesim.lib.bridgeutils.BridgeIOAnnotation"),
      str("widgetClass", "midas.widgets.PeekPokeBridgeModule"),
      b.getNamedAttr("widgetConstructorKey", key),
      b.getNamedAttr("channelMapping", dict({str("reset", "peekPokeBridge_reset")})),
      str("target", "~FireSim|FireSim>peekPokeBridge")});
  NamedAttrList channel(dict({str("class", "midas.passes.fame.FAMEChannelConnectionAnnotation"),
      str("globalName", "peekPokeBridge_reset"),
      b.getNamedAttr("channelInfo", dict({str("class", "midas.passes.fame.PipeChannel"),
          b.getNamedAttr("latency", b.getI64IntegerAttr(latency))})),
      b.getNamedAttr("sinks", b.getArrayAttr({b.getStringAttr("~GGUARTBridgeControlWrapper|GGUARTBridgeControlWrapper>resetToken.bits")}))}));
  if (hasSource) channel.set("sources", b.getArrayAttr({b.getStringAttr("~GGUARTBridgeControlWrapper|GGUARTBridgeControlWrapper>other")}));
  auto copied = dict({str("class", "test.Annotation"), str("target", "~GGUARTBridgeControlWrapper|GGUARTBridgeControlWrapper>other")});
  c->setAttr("rawAnnotations", b.getArrayAttr({bridge, channel.getDictionary(&context), copied}));
  if (withoutUART) {
    c->setAttr("goldengate.uartEnabled", b.getBoolAttr(false));
    std::string text; llvm::raw_string_ostream out(text); root->print(out); out.flush();
    const std::string oldName="GGUARTBridgeControlWrapper",newName="GGResetPulseBridgeControlWrapper";
    for(size_t pos=0;(pos=text.find(oldName,pos))!=std::string::npos;pos+=newName.size())
      text.replace(pos,oldName.size(),newName);
    return parseSourceString<ModuleOp>(text,&context);
  }
  return root;
}
void behavior(MLIRContext &context,bool withoutUART=false) {
  auto root = fixture(context,2,1,0,false,withoutUART); auto c = *root->getOps<CircuitOp>().begin(); std::string error;
  require(succeeded(goldengate::addPeekPokeCycleEngine(c, error)), error);
  require(succeeded(verify(*root)), "engine IR verification failed");
  Interpreter sim(named(c, "GGPeekPokeCycleEngine"));
  std::map<std::string, Value> regs;
  for (auto r : sim.module.getOps<RegResetOp>()) regs[r.getName().str()] = r.getResult();
  auto read = [&](llvm::StringRef name) { return sim.state.lookup(regs.at(name.str())); };
  std::mt19937_64 random(154);
  unsigned samples = 0;
  auto check = [&](uint32_t horizon, unsigned ahead, unsigned credit, uint64_t cycles, unsigned flags) {
    sim.state[regs.at("cycleHorizon")] = horizon; sim.state[regs.at("cyclesAhead")] = ahead;
    sim.state[regs.at("wordsReceived")] = credit; sim.state[regs.at("tCycle")] = cycles;
    bool reset = flags & 1, ready = flags & 2, poke = flags & 4, stepValid = flags & 8, bits = flags & 16;
    uint32_t step = random();
    sim.memo.clear(); sim.memo[sim.key(sim.arg(1))] = reset;
    auto put = [&](unsigned i, llvm::StringRef path, uint64_t value) { sim.memo[sim.key(sim.arg(i)) + "." + path.str()] = value; };
    put(2, "reset.ready", ready); put(3, "step.valid", stepValid); put(3, "step.bits", step);
    put(3, "poke", poke); put(3, "resetValue", bits);
    bool done = horizon == 0, valid = credit || (ahead < 2 && ahead < horizon);
    bool sent = ready && valid, consumed = horizon != 0 && (ahead != 0 || sent);
    require(sim.output(2, "reset.valid") == valid && sim.output(2, "reset.bits") == bits, "token mismatch");
    require(sim.output(3, "step.ready") == done && sim.output(3, "done") == done &&
            sim.output(3, "precisePeekable") == done && sim.output(3, "tCycle") == cycles, "control mismatch");
    unsigned expectedAhead = ahead;
    if (sent != consumed) {
      if (sent && ahead < 2) ++expectedAhead;
      if (consumed && ahead != 0) --expectedAhead;
    }
    uint32_t expectedHorizon = done && stepValid ? step : horizon - unsigned(consumed);
    unsigned expectedCredit = poke ? credit ^ 1 : sent ? 0 : credit;
    sim.edge();
    require(read("cycleHorizon") == (reset ? 0 : expectedHorizon), "horizon next state mismatch");
    require(read("cyclesAhead") == (reset ? 0 : expectedAhead), "decoupling next state mismatch");
    require(read("wordsReceived") == (reset ? 0 : expectedCredit), "poke priority mismatch");
    require(read("tCycle") == (reset ? 0 : cycles + uint64_t(consumed)), "cycle next state mismatch");
    ++samples;
  };
  for (uint32_t horizon : {0U, 1U, 2U, 3U, 4U, 0xFFFFFFFFU})
    for (unsigned ahead = 0; ahead < 4; ++ahead)
      for (unsigned credit = 0; credit < 2; ++credit)
        for (unsigned flags = 0; flags < 32; ++flags)
          for (uint64_t cycles : {uint64_t(0), uint64_t(0xFFFFFFFF), UINT64_MAX})
            check(horizon, ahead, credit, cycles, flags);
  // Carry state through a sustained random sequence, with long stalls and
  // repeated pokes while stepping. A poke is allowed to bypass full/horizon.
  for (unsigned i = 0; i < 20000; ++i)
    check(read("cycleHorizon"), read("cyclesAhead"), read("wordsReceived"), read("tCycle"),
          unsigned(random()) & (i % 127 == 0 ? 31 : 30));
  llvm::outs() << samples << " native cycle scheduling comparisons passed\n";
}
std::string print(ModuleOp root) { std::string s; llvm::raw_string_ostream out(s); root.print(out); return s; }
void mappingAndRejection(MLIRContext &context) {
  auto root = fixture(context); auto c = *root->getOps<CircuitOp>().begin(); std::string error;
  auto before = c->getAttrOfType<ArrayAttr>("rawAnnotations");
  auto key = cast<DictionaryAttr>(before[0]).get("widgetConstructorKey");
  require(succeeded(goldengate::addPeekPokeCycleEngine(c, error)), error);
  auto raw = c->getAttrOfType<ArrayAttr>("rawAnnotations");
  require(raw.size() == before.size(), "annotation loss");
  require(cast<DictionaryAttr>(raw[0]).get("widgetConstructorKey") == key, "constructor changed");
  for (auto [i, a] : llvm::enumerate(raw))
    require(cast<DictionaryAttr>(a).get("class") == cast<DictionaryAttr>(before[i]).get("class"), "class changed");
  auto source = cast<StringAttr>(cast<DictionaryAttr>(raw[1]).getAs<ArrayAttr>("sources")[0]);
  auto resolved = goldengate::resolveAnnotationTarget(c, source.getValue(), error);
  require(resolved && resolved->module.getModuleName() == "GGPeekPokeCycleEngine", "source target unresolved");
  auto sink = cast<StringAttr>(cast<DictionaryAttr>(raw[1]).getAs<ArrayAttr>("sinks")[0]);
  resolved = goldengate::resolveAnnotationTarget(c, sink.getValue(), error);
  require(resolved && resolved->module.getModuleName() == "GGUARTBridgeControlWrapper", "removed sink moved outside queue wrapper");
  auto copied = cast<DictionaryAttr>(raw[2]).getAs<StringAttr>("target");
  resolved = goldengate::resolveAnnotationTarget(c, copied.getValue(), error);
  require(resolved && resolved->module.getModuleName() == "GGPeekPokeCycleWrapper", "copied port not transferred");
  auto outer = named(c, "GGPeekPokeCycleWrapper");
  require(outer.getNumPorts() == 4 && outer.getPortName(3) == "peekPokeBridge_cycle", "wrong wrapper boundary");
  unsigned producers = 0, connections = 0;
  outer.walk([&](InstanceOp i) { producers += i.getModuleName() == "GGPeekPokeCycleEngine"; });
  outer.walk([&](ConnectOp) { ++connections; });
  require(producers == 1 && connections == 5, "token/control wrapper wiring missing");
  auto snapshot = print(*root);
  require(failed(goldengate::addPeekPokeCycleEngine(c, error)) && print(*root) == snapshot, "repeat pass mutated IR");
  for (unsigned mode = 0; mode < 6; ++mode) {
    auto bad = fixture(context, mode == 0 ? 1 : 2, mode == 1 ? 2 : 1, mode == 2 ? 1 : 0, mode == 3);
    auto bc = *bad->getOps<CircuitOp>().begin();
    if (mode == 4) bc->removeAttr("rawAnnotations");
    if (mode == 5) {
      auto annos = bc->getAttrOfType<ArrayAttr>("rawAnnotations"); SmallVector<Attribute> all(annos.begin(), annos.end());
      all.push_back(annos[0]); OpBuilder b(&context); bc->setAttr("rawAnnotations", b.getArrayAttr(all));
    }
    auto saved = print(*bad);
    require(failed(goldengate::addPeekPokeCycleEngine(bc, error)) && !error.empty() && print(*bad) == saved,
            "unsupported boundary mutated IR");
  }
}
void optionalUARTContracts(MLIRContext &context) {
  for (unsigned mode=0;mode<5;++mode) {
    auto root=fixture(context,2,1,0,false,mode!=4);
    auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&context);
    if(mode==0)c->removeAttr("goldengate.uartEnabled");
    if(mode==1)c->setAttr("goldengate.uartEnabled",b.getStringAttr("false"));
    if(mode==2)c->setAttr("goldengate.uartEnabled",b.getBoolAttr(true));
    if(mode==3) {
      auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");
      SmallVector<Attribute> rows(raw.begin(),raw.end());
      rows.push_back(b.getDictionaryAttr({
        b.getNamedAttr("class",b.getStringAttr("firesim.lib.bridgeutils.BridgeIOAnnotation")),
        b.getNamedAttr("widgetClass",b.getStringAttr("firechip.goldengateimplementations.UARTBridgeModule"))}));
      c->setAttr("rawAnnotations",b.getArrayAttr(rows));
    }
    if(mode==4)c->setAttr("goldengate.uartEnabled",b.getBoolAttr(false));
    auto before=print(*root);std::string error;
    require(failed(goldengate::addPeekPokeCycleEngine(c,error))&&!error.empty()&&print(*root)==before,
            "inconsistent absent-UART boundary accepted or mutated IR");
  }
}

OwningOpRef<ModuleOp> multiFixture(MLIRContext &context, unsigned inputs,
    unsigned outputs, unsigned maximum, goldengate::detail::PeekPokeLayout &layout,
    bool signedReset = false) {
  OpBuilder b(&context);
  auto root = ModuleOp::create(UnknownLoc::get(&context));
  b.setInsertionPointToStart(root.getBody());
  auto circuit = b.create<CircuitOp>(root.getLoc(), b.getStringAttr("GGUARTBridgeControlWrapper"));
  auto str = [&](StringRef name, StringRef value) { return b.getNamedAttr(name, b.getStringAttr(value)); };
  SmallVector<Attribute> pokes, peeks;
  for (unsigned i = 0; i < inputs + outputs; ++i) {
    bool input = i < inputs; unsigned local = input ? i : i - inputs;
    // Exercise single/multiple chunks and signed data on both sides.
    unsigned widths[]{1,65,40,95,33};
    auto entry = b.getDictionaryAttr({str("name", signedReset ? std::string("reset") : (input ? "in" : "out") + std::to_string(local)),
      b.getNamedAttr("fieldWidth", b.getI64IntegerAttr(widths[i % 5])),
      b.getNamedAttr("tpe", b.getDictionaryAttr({str("typeString", signedReset || i % 3 == 2 ? "SInt" : "UInt")}))});
    (input ? pokes : peeks).push_back(entry);
  }
  auto key = b.getDictionaryAttr({str("class", "firesim.lib.bridges.PeekPokeKey"),
    str("literal", "~GGUARTBridgeControlWrapper|GGUARTBridgeControlWrapper>kept"),
    b.getNamedAttr("maxChannelDecoupling", b.getI64IntegerAttr(maximum)),
    b.getNamedAttr("pokes", b.getArrayAttr(pokes)), b.getNamedAttr("peeks", b.getArrayAttr(peeks))});
  std::string error;
  require(succeeded(goldengate::detail::parsePeekPokeLayout(key, layout, error)), error);
  SmallVector<PortInfo> ports{{b.getStringAttr("hostClock"), ClockType::get(&context), Direction::In},
    {b.getStringAttr("hostReset"), UIntType::get(&context,1), Direction::In}};
  NamedAttrList mapping; SmallVector<Attribute> channels;
  for (auto &entry : layout.fields) {
    ports.push_back({b.getStringAttr(entry.name), goldengate::detail::peekPokeToken(&context, entry.type(&context)),
                    entry.input ? Direction::In : Direction::Out});
    mapping.set(entry.name, b.getStringAttr("channel_" + entry.name));
    channels.push_back(b.getDictionaryAttr({str("class", goldengate::AnnotationClasses::ChannelConnection),
      str("globalName", "channel_" + entry.name),
      str("clock", "~GGUARTBridgeControlWrapper|GGUARTBridgeControlWrapper>hostClock"),
      b.getNamedAttr("channelInfo", b.getDictionaryAttr({str("class", goldengate::AnnotationClasses::PipeChannel),
        b.getNamedAttr("latency", b.getI64IntegerAttr(0))})),
      b.getNamedAttr(entry.input ? "sinks" : "sources", b.getArrayAttr({b.getStringAttr(
        "~GGUARTBridgeControlWrapper|GGUARTBridgeControlWrapper>" + entry.name + ".bits")}))}));
  }
  b.setInsertionPointToEnd(circuit.getBodyBlock());
  b.create<FModuleOp>(root.getLoc(), b.getStringAttr("GGUARTBridgeControlWrapper"),
      ConventionAttr::get(&context, Convention::Internal), ports);
  channels.insert(channels.begin(), b.getDictionaryAttr({
    str("class", goldengate::AnnotationClasses::BridgeIO),
    str("widgetClass", "midas.widgets.PeekPokeBridgeModule"),
    str("target", "~GGUARTBridgeControlWrapper|GGUARTBridgeControlWrapper>widget"),
    b.getNamedAttr("widgetConstructorKey", key), b.getNamedAttr("channelMapping", mapping.getDictionary(&context))}));
  circuit->setAttr("rawAnnotations", b.getArrayAttr(channels));
  return OwningOpRef<ModuleOp>(root);
}
void multiBehavior(MLIRContext &context, unsigned inputs, unsigned outputs, unsigned maximum,
    bool signedReset = false) {
  goldengate::detail::PeekPokeLayout layout;
  auto root = multiFixture(context, inputs, outputs, maximum, layout, signedReset);
  auto c = *root->getOps<CircuitOp>().begin(); std::string error;
  require(succeeded(goldengate::addPeekPokeCycleEngine(c,error)),error);
  require(succeeded(verify(*root)),"multi-channel engine IR verification failed");
  auto engine = named(c,"GGPeekPokeCycleEngine");
  require(engine->getAttr("goldengate.bridgeConstructor") == layout.key,"constructor literal changed");
  Interpreter sim(engine, 2 + inputs + outputs + inputs);
  std::map<std::string,Value> regs;
  for (auto reg : engine.getOps<RegResetOp>()) regs[reg.getName().str()] = reg.getResult();
  auto get = [&](const std::string &name) { return sim.state.lookup(regs.at(name)); };
  std::mt19937_64 random(0xBEE5 + inputs * 97 + outputs);
  unsigned countWidth=llvm::Log2_64_Ceil(uint64_t(maximum)+1);
  uint64_t countMask=(uint64_t(1)<<countWidth)-1;
  unsigned samples=0;
  for (unsigned trial=0;trial<24000;++trial) {
    bool direct=trial<4000;
    uint32_t horizon=direct ? (trial%7==0 ? UINT32_MAX : trial%5) : uint32_t(get("cycleHorizon"));
    uint64_t cycle=direct ? (trial%3==0 ? UINT64_MAX : random()) : get("tCycle");
    sim.state[regs.at("cycleHorizon")]=horizon;sim.state[regs.at("tCycle")]=cycle;
    bool reset=trial%263==0,stepValid=random()&1;uint32_t stepBits=random()%9;
    sim.memo.clear();sim.memo[sim.key(sim.arg(1))]=reset;
    auto put=[&](unsigned port,const std::string &path,uint64_t value){sim.memo[sim.key(sim.arg(port))+"."+path]=value;};
    put(3,"step.valid",stepValid);put(3,"step.bits",stepBits);
    bool all=true,precise=horizon==0;
    struct Expected {std::string name;uint64_t ahead,words;bool fire,poke;unsigned chunks;};
    SmallVector<Expected> expected;
    for(auto &field:layout.fields) {
      std::string name=field.name;
      uint64_t ahead=direct ? random()&countMask : get(name+"_cyclesAhead");
      sim.state[regs.at(name+"_cyclesAhead")]=ahead;
      uint64_t words=0;bool fire=false,poke=false;
      if(field.input) {
        unsigned width=llvm::Log2_64_Ceil(uint64_t(field.chunks)+1);
        words=direct ? random()&((uint64_t(1)<<width)-1) : get(name+"_wordsReceived");
        sim.state[regs.at(name+"_wordsReceived")]=words;
        bool ready=random()&1;poke=random()%5==0;
        uint64_t value=random();if(field.width<64)value&=(uint64_t(1)<<field.width)-1;
        put(2,name+".ready",ready);put(3,"pokes."+name+".poke",poke);put(3,"pokes."+name+".value",value);
        bool valid=(ahead<maximum&&ahead<horizon)||words==field.chunks;fire=ready&&valid;
        require(sim.output(2,name+".valid")==valid&&sim.output(2,name+".bits")==value,"multi-channel input mismatch");
      }else {
        bool valid=random()&1;uint64_t value=random();if(field.width<64)value&=(uint64_t(1)<<field.width)-1;
        put(2,name+".valid",valid);put(2,name+".bits",value);
        bool ready=ahead<uint32_t(horizon+1U);fire=ready&&valid;
        require(sim.output(2,name+".ready")==ready&&sim.output(3,"peeks."+name+".fire")==fire&&
          sim.output(3,"peeks."+name+".value")==value,"multi-channel output/capture mismatch");
        precise&=ahead==1;
      }
      all&=ahead!=0||fire;expected.push_back({name,ahead,words,fire,poke,field.chunks});
    }
    bool advance=all&&horizon!=0;
    require(sim.output(3,"step.ready")==uint64_t(horizon==0)&&sim.output(3,"done")==uint64_t(horizon==0)&&
      sim.output(3,"precisePeekable")==precise&&sim.output(3,"tCycle")==cycle,"multi-channel cycle status mismatch");
    sim.edge();
    require(get("cycleHorizon")==uint64_t(reset?0:horizon==0&&stepValid?stepBits:horizon-unsigned(advance)),"multi-channel horizon update mismatch");
    require(get("tCycle")==uint64_t(reset?0:cycle+uint64_t(advance)),"multi-channel cycle update mismatch");
    for(auto &entry:expected) {
      uint64_t next=entry.ahead;
      if(entry.fire&&!advance&&next<maximum)++next;
      else if(!entry.fire&&advance&&next!=0)--next;
      require(get(entry.name+"_cyclesAhead")==uint64_t(reset?0:next),"multi-channel decoupling mismatch");
      if(regs.count(entry.name+"_wordsReceived")) {
        unsigned width=llvm::Log2_64_Ceil(uint64_t(entry.chunks)+1);
        uint64_t received=entry.poke ? (entry.words+1)&((uint64_t(1)<<width)-1) : entry.fire?0:entry.words;
        require(get(entry.name+"_wordsReceived")==uint64_t(reset?0:received),"multiword poke priority mismatch");
      }
    }
    ++samples;
  }
  llvm::outs()<<samples<<" multi-channel scheduling comparisons inputs="<<inputs<<" outputs="<<outputs<<" maximum="<<maximum<<" passed\n";
}
void multiRejections(MLIRContext &context) {
  for(unsigned mode=0;mode<11;++mode) {
    goldengate::detail::PeekPokeLayout layout;auto root=multiFixture(context,2,2,5,layout);
    auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&context);
    auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> values(raw.begin(),raw.end());
    NamedAttrList channel(cast<DictionaryAttr>(values[1]));
    if(mode==0)channel.set("clock",b.getStringAttr("~Foreign|Other>clock"));
    if(mode==1)channel.erase("clock");
    if(mode==2)channel.set("sinks",b.getArrayAttr({b.getStringAttr("~GGUARTBridgeControlWrapper|GGUARTBridgeControlWrapper>in0.valid")}));
    if(mode==3)channel.set("sources",b.getArrayAttr({b.getStringAttr("~GGUARTBridgeControlWrapper|GGUARTBridgeControlWrapper>in1.bits")}));
    if(mode==4)channel.set("channelInfo",b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr(goldengate::AnnotationClasses::PipeChannel)),b.getNamedAttr("latency",b.getI64IntegerAttr(1))}));
    values[1]=channel.getDictionary(&context);
    if(mode==9||mode==10)for(unsigned i=1;i<values.size();++i) {
      NamedAttrList row(cast<DictionaryAttr>(values[i]));
      row.set("clock",b.getStringAttr(mode==9 ? "~Foreign|Other>clock" :
        "~GGUARTBridgeControlWrapper|GGUARTBridgeControlWrapper>hostReset"));
      values[i]=row.getDictionary(&context);
    }
    if(mode==5)values.push_back(values[1]);
    if(mode==6) {
      NamedAttrList bridge(cast<DictionaryAttr>(values[0]));
      NamedAttrList mapping(dyn_cast<DictionaryAttr>(bridge.get("channelMapping")));
      mapping.set("in1",mapping.get("in0"));bridge.set("channelMapping",mapping.getDictionary(&context));values[0]=bridge.getDictionary(&context);
    }
    if(mode==7) {
      NamedAttrList bridge(cast<DictionaryAttr>(values[0]));NamedAttrList key(layout.key);
      key.set("maxChannelDecoupling",b.getI64IntegerAttr(1));bridge.set("widgetConstructorKey",key.getDictionary(&context));values[0]=bridge.getDictionary(&context);
    }
    if(mode==8) {
      NamedAttrList bridge(cast<DictionaryAttr>(values[0]));NamedAttrList key(layout.key);
      key.set("pokes",b.getArrayAttr({cast<ArrayAttr>(key.get("pokes"))[0],cast<ArrayAttr>(key.get("pokes"))[0]}));
      bridge.set("widgetConstructorKey",key.getDictionary(&context));values[0]=bridge.getDictionary(&context);
    }
    c->setAttr("rawAnnotations",b.getArrayAttr(values));auto saved=print(*root);std::string error;
    require(failed(goldengate::addPeekPokeCycleEngine(c,error))&&!error.empty()&&print(*root)==saved,
      "malformed multi-channel boundary mutated IR or was accepted");
  }
}
void multiClockDeclarations(MLIRContext &context) {
  for(unsigned mode=0;mode<8;++mode) {
    goldengate::detail::PeekPokeLayout layout;auto root=multiFixture(context,2,2,5,layout);
    auto circuit=*root->getOps<CircuitOp>().begin();FModuleOp top;
    for(auto module:circuit.getOps<FModuleOp>())if(module.getName()==circuit.getName())top=module;
    OpBuilder b(&context);b.setInsertionPointToStart(top.getBodyBlock());auto loc=top.getLoc();
    if(mode>=4) {
      b.setInsertionPointToEnd(circuit.getBodyBlock());
      auto child=b.create<FModuleOp>(loc,b.getStringAttr("ClockChild"),top.getConventionAttr(),ArrayRef<PortInfo>{});
      b.setInsertionPointToStart(child.getBodyBlock());
      b.create<WireOp>(loc,mode==7?Type(UIntType::get(&context,1)):Type(ClockType::get(&context)),"metadataClock");
      b.setInsertionPointToStart(top.getBodyBlock());b.create<InstanceOp>(loc,child,"clockOwner");
    } else if(mode==1)b.create<NodeOp>(loc,top.getArgument(0),"metadataClock");
    else {
      Type type=mode==2?Type(UIntType::get(&context,1)):Type(ClockType::get(&context));
      auto wire=b.create<WireOp>(loc,type,"metadataClock");
      b.create<StrictConnectOp>(loc,wire.getResult(),top.getArgument(mode==2?1:0));
      if(mode==3)b.create<WireOp>(loc,type,"metadataClock");
    }
    auto raw=circuit->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(raw.begin(),raw.end());
    for(unsigned i=1;i<rows.size();++i) {
      NamedAttrList row(cast<DictionaryAttr>(rows[i]));
      std::string target="~GGUARTBridgeControlWrapper|GGUARTBridgeControlWrapper";
      if(mode>=4)target+=mode==5?"/clockOwner:WrongChild":mode==6?"/missing:ClockChild":"/clockOwner:ClockChild";
      row.set("clock",b.getStringAttr(target+">metadataClock"));rows[i]=row.getDictionary(&context);
    }
    circuit->setAttr("rawAnnotations",b.getArrayAttr(rows));auto before=print(*root);std::string error;
    auto result=goldengate::addPeekPokeCycleEngine(circuit,error);
    if(mode<2||mode==4)require(succeeded(result)&&succeeded(verify(*root)),"valid internal channel clock was rejected: "+error);
    else require(failed(result)&&print(*root)==before,"non-clock or ambiguous declaration was accepted or mutated IR");
  }
  llvm::outs()<<"PeekPoke RAM/threading clock wire and node identities bind; UInt and ambiguous declarations reject atomically\n";
}
} // namespace
int main() {
  try {
    MLIRContext context; context.loadDialect<FIRRTLDialect, circt::hw::HWDialect>();
    behavior(context); behavior(context,true); mappingAndRejection(context); optionalUARTContracts(context);
    multiBehavior(context,3,2,5);multiBehavior(context,2,32,2);
    multiBehavior(context,0,2,3);multiBehavior(context,2,0,7);multiRejections(context);
    multiBehavior(context,1,0,2,true);
    multiClockDeclarations(context);
    llvm::outs() << "PeekPoke cycle engine: wrapper, annotation targets, constructor and atomic rejection passed\n";
    return 0;
  } catch (const std::exception &e) { llvm::errs() << e.what() << '\n'; return 1; }
}

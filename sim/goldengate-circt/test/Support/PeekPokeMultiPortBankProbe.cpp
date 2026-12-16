// See LICENSE for license details.
// Standalone complete native widget for original-source AXI/stream replay.
#define main peekPokeCycleExporterMain
#include "PeekPokeMultiPortProbe.cpp"
#undef main
#include "goldengate/PeekPokeMultiPortBank.h"
#include "goldengate/RegisterBankAXI.h"
int main(int argc,char **argv) {
  try {
    if(argc!=3)throw std::runtime_error("constructor JSON, output MLIR");
    auto input=llvm::MemoryBuffer::getFile(argv[1]);if(!input)throw std::runtime_error("constructor JSON missing");
    auto json=llvm::json::parse(input.get()->getBuffer());if(!json)throw std::runtime_error(llvm::toString(json.takeError()));
    MLIRContext context;context.printOpOnDiagnostic(true);context.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();OpBuilder b(&context);auto loc=b.getUnknownLoc();
    NamedAttrList key(cast<DictionaryAttr>(convert(*json,b)));key.set("class",b.getStringAttr("firesim.lib.bridges.PeekPokeKey"));
    goldengate::detail::PeekPokeLayout layout;std::string error;
    if(failed(goldengate::detail::parsePeekPokeLayout(key.getDictionary(&context),layout,error)))throw std::runtime_error(error);
    OwningOpRef<ModuleOp> root=ModuleOp::create(loc);b.setInsertionPointToStart(root->getBody());
    auto circuit=b.create<CircuitOp>(loc,b.getStringAttr("GGPeekPokeReference"));circuit->setAttr("rawAnnotations",b.getArrayAttr({}));
    auto engine=goldengate::detail::buildMultiPortPeekPokeEngine(circuit,layout);
    auto queue=goldengate::detail::buildPeekPokeStepQueue(circuit);
    auto bank=goldengate::detail::buildMultiPortPeekPokeBank(circuit,layout,queue);
    b.setInsertionPointToEnd(circuit.getBodyBlock());
    SmallVector<PortInfo> seedPorts{{b.getStringAttr("hostClock"),ClockType::get(&context),Direction::In},
      {b.getStringAttr("hostReset"),UIntType::get(&context,1),Direction::In},
      {b.getStringAttr("control"),bank.getPortType(2),Direction::In},
      {b.getStringAttr("mcr"),bank.getPortType(3),Direction::Out}};
    auto seed=b.create<FModuleOp>(loc,b.getStringAttr("GGPeekPokeBankSeed"),ConventionAttr::get(&context,Convention::Internal),seedPorts);
    seed->setAttr("goldengate.mmioRegisters",bank->getAttr("goldengate.mmioRegisters"));
    b.setInsertionPointToStart(seed.getBodyBlock());auto registers=b.create<InstanceOp>(loc,bank,"registers");
    b.create<StrictConnectOp>(loc,registers.getResult(0),seed.getArgument(0));b.create<StrictConnectOp>(loc,registers.getResult(1),seed.getArgument(1));
    b.create<ConnectOp>(loc,registers.getResult(2),seed.getArgument(2));b.create<ConnectOp>(loc,seed.getArgument(3),registers.getResult(3));
    FModuleOp host;
    if(failed(goldengate::materializeRegisterBankAXI(circuit,seed,25,12,"GGPeekPokeBankHost","GGPeekPokeMCRFile",host,error)))throw std::runtime_error(error);
    SmallVector<PortInfo> ports{{b.getStringAttr("clock"),ClockType::get(&context),Direction::In},
      {b.getStringAttr("reset"),UIntType::get(&context,1),Direction::In},
      {b.getStringAttr("hPort"),engine.getPortType(2),Direction::Out},
      {b.getStringAttr("ctrl"),host.getPortType(3),Direction::In},
      {b.getStringAttr("observe_tCycle"),UIntType::get(&context,64),Direction::Out},
      {b.getStringAttr("observe_done"),UIntType::get(&context,1),Direction::Out},
      {b.getStringAttr("observe_precise"),UIntType::get(&context,1),Direction::Out}};
    b.setInsertionPointToEnd(circuit.getBodyBlock());auto top=b.create<FModuleOp>(loc,b.getStringAttr("GGPeekPokeReference"),ConventionAttr::get(&context,Convention::Internal),ports);
    b.setInsertionPointToStart(top.getBodyBlock());auto e=b.create<InstanceOp>(loc,engine,"engine"),h=b.create<InstanceOp>(loc,host,"host");
    auto field=[&](Value v,StringRef name)->Value{return b.create<SubfieldOp>(loc,v,name);};
    for(auto instance:{e,h}) {b.create<StrictConnectOp>(loc,instance.getResult(0),top.getArgument(0));b.create<StrictConnectOp>(loc,instance.getResult(1),top.getArgument(1));}
    b.create<ConnectOp>(loc,top.getArgument(2),e.getResult(2));b.create<ConnectOp>(loc,h.getResult(2),e.getResult(3));
    b.create<ConnectOp>(loc,h.getResult(3),top.getArgument(3));
    const StringRef observations[]{"tCycle","done","precisePeekable"};
    for(auto [index,name]:llvm::enumerate(observations))
      b.create<StrictConnectOp>(loc,top.getArgument(index+4),field(e.getResult(3),name));
    if(failed(verify(*root)))throw std::runtime_error("assembled native widget IR is invalid");
    std::error_code ec;llvm::raw_fd_ostream out(argv[2],ec);if(ec)throw std::runtime_error(ec.message());root->print(out);out<<'\n';
    return 0;
  }catch(const std::exception &error){llvm::errs()<<error.what()<<'\n';return 1;}
}

// See LICENSE for license details.
#include "goldengate/DMIBridge.h"
#include "goldengate/RegisterBankAXIAdapter.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include <sstream>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool ok,const std::string &s){if(!ok)throw std::runtime_error(s);}
std::string print(Operation *op){std::string s;llvm::raw_string_ostream out(s);op->print(out);return s;}
OwningOpRef<ModuleOp> fixture(MLIRContext &ctx) {
  return parseSourceString<ModuleOp>(R"(module { firrtl.circuit "OriginalTop" {
    firrtl.module @OriginalTop(in %hostClock: !firrtl.clock, in %hostReset: !firrtl.uint<1>) {}
  } })",&ctx);
}
DictionaryAttr constructor(OpBuilder &b,unsigned width,bool memory=false) {
  NamedAttrList key;
  key.set("class",b.getStringAttr("firechip.bridgeinterfaces.DMIBridgeParams"));
  key.set("addrBits",b.getI32IntegerAttr(width));
  key.set("memoryRegionNameOpt",memory?Attribute(b.getStringAttr("MainMemory_0")):Attribute(b.getUnitAttr()));
  return key.getDictionary(b.getContext());
}
void check(MLIRContext &ctx) {
  OpBuilder b(&ctx);std::string error;
  for(unsigned width:{0u,1u,7u,12u,32u})for(bool memory:{false,true}) {
    auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();auto key=constructor(b,width,memory);
    c->setAttr("rawAnnotations",b.getArrayAttr({b.getStringAttr("opaque unchanged")}));
    auto prior=c->getAttr("rawAnnotations");auto top=*c.getOps<FModuleOp>().begin();auto before=print(top);
    FModuleOp widget;
    require(succeeded(goldengate::materializeDMIBridge(c,key,"DMI",widget,error)),error);
    require(succeeded(verify(*root)),"invalid DMI IR");
    require(c.getName()=="OriginalTop" && print(top)==before && c->getAttr("rawAnnotations")==prior,
      "DMI materialization changed original boundary or annotations");
    require(widget->getAttr("goldengate.bridgeConstructor")==key,"DMI constructor changed");
    auto regs=widget->getAttrOfType<ArrayAttr>("goldengate.mmioRegisters");
    const StringRef names[]{"in_bits_addr","in_bits_data","in_bits_op","in_valid","in_ready",
      "out_bits_data","out_bits_resp","out_valid","out_ready","step_size","done","start"};
    require(regs.size()==12,"DMI registry size");
    for(unsigned i=0;i<12;++i) {
      auto r=cast<DictionaryAttr>(regs[i]);
      require(r.getAs<StringAttr>("name").getValue()==names[i] && r.getAs<IntegerAttr>("offset").getInt()==i*4 &&
        r.getAs<BoolAttr>("readable").getValue() && r.getAs<BoolAttr>("writeable").getValue(),"DMI registry differs from original Widget");
    }
    unsigned regular=0,reset=0,memories=0;
    widget.walk([&](RegOp){++regular;});widget.walk([&](RegResetOp){++reset;});
    c.walk([&](MemOp){++memories;});
    require(regular==9 && reset==4 && memories==2,"DMI widget reset/state policy");
    auto unchanged=print(*root);FModuleOp sentinel=top;
    require(failed(goldengate::materializeDMIBridge(c,key,"DMI",sentinel,error)) && sentinel==top &&
      print(*root)==unchanged,"duplicate DMI materialization was not atomic");
  }
  for(unsigned bad=0;bad<12;++bad) {
    auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();auto sentinel=*c.getOps<FModuleOp>().begin();
    NamedAttrList key(constructor(b,7));std::string name="DMI";
    if(bad==0)key.set("addrBits",b.getStringAttr("0"));
    if(bad==1)key.set("addrBits",b.getI32IntegerAttr(33));
    if(bad==2)key.set("addrBits",b.getI32IntegerAttr(-1));
    if(bad==3)key.set("addrBits",b.getBoolAttr(true));
    if(bad==4)key.set("addrBits",b.getIntegerAttr(b.getIntegerType(128),7));
    if(bad==5)key.erase("addrBits");
    if(bad==6)key.set("class",b.getStringAttr("TSIBridgeParams"));
    if(bad==7)key.set("memoryRegionNameOpt",b.getStringAttr(""));
    if(bad==8)key.set("memoryRegionNameOpt",b.getBoolAttr(true));
    if(bad==9)name="";
    if(bad==10||bad==11) {
      b.setInsertionPointToEnd(c.getBodyBlock());b.create<FModuleOp>(c.getLoc(),
        b.getStringAttr(bad==10?"DMI_RequestQueue16":"DMI_ResponseQueue16"),
        ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});
    }
    auto before=print(*root);FModuleOp result=sentinel;
    require(failed(goldengate::materializeDMIBridge(c,key.getDictionary(&ctx),name,result,error)) &&
      !error.empty() && result==sentinel && print(*root)==before,"invalid DMI constructor mutated IR/result");
  }
  llvm::outs()<<"DMI original twelve-word registry, widths 0/1/7/12/32, memory modes, reset policy and atomic rejection passed\n";
}
void exportHost(MLIRContext &ctx,StringRef path,const std::vector<unsigned> &widths,unsigned bits) {
  require(!widths.empty() && bits>=6 && bits<=64,"export geometry");
  auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);std::string error;
  SmallVector<FModuleOp> widgets,adapters;SmallVector<PortInfo> ports{
    {b.getStringAttr("clock"),ClockType::get(&ctx),Direction::In},
    {b.getStringAttr("reset"),UIntType::get(&ctx,1),Direction::In}};
  for(auto [i,w]:llvm::enumerate(widths)) {
    FModuleOp widget;auto suffix=std::to_string(i);
    require(succeeded(goldengate::materializeDMIBridge(c,constructor(b,w),"DMI_"+suffix,widget,error)),error);
    auto adapter=goldengate::detail::buildRegisterBankAXIAdapter(c,12,bits,12,"DMI_MCR_"+suffix);
    widgets.push_back(widget);adapters.push_back(adapter);
    ports.push_back({b.getStringAttr("debug_"+suffix),widget.getPortType(2),Direction::In});
    ports.push_back({b.getStringAttr("control_"+suffix+"_ctrl"),adapter.getPortType(2),Direction::In});
  }
  auto old=*c.getOps<FModuleOp>().begin();old.erase();
  b.setInsertionPointToEnd(c.getBodyBlock());auto top=b.create<FModuleOp>(c.getLoc(),b.getStringAttr("DMINative"),
    ConventionAttr::get(&ctx,Convention::Internal),ports);
  b.setInsertionPointToStart(top.getBodyBlock());
  auto connect=[&](Value d,Value s){b.create<ConnectOp>(c.getLoc(),d,s);};
  for(unsigned i=0;i<widths.size();++i) {
    auto widget=b.create<InstanceOp>(c.getLoc(),widgets[i],"dmi_"+std::to_string(i));
    auto adapter=b.create<InstanceOp>(c.getLoc(),adapters[i],"mcr_"+std::to_string(i));
    for(auto instance:{widget,adapter}){connect(instance.getResult(0),top.getArgument(0));connect(instance.getResult(1),top.getArgument(1));}
    connect(widget.getResult(2),top.getArgument(2+2*i));connect(adapter.getResult(2),top.getArgument(3+2*i));
    connect(adapter.getResult(3),widget.getResult(3));
  }
  c.setName("DMINative");require(succeeded(verify(*root)),"invalid DMI host export");
  std::error_code ec;llvm::raw_fd_ostream out(path,ec);require(!ec,"DMI export output");root->print(out);out<<'\n';
}
}
int main(int argc,char **argv) {
  try {
    MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();
    if(argc==1){check(ctx);return 0;}
    require(argc==4,"expected output.mlir widths-comma-separated controlAddressBits");
    std::stringstream in(argv[2]);std::string token;std::vector<unsigned> widths;
    while(std::getline(in,token,','))widths.push_back(std::stoul(token));
    exportHost(ctx,argv[1],widths,std::stoul(argv[3]));return 0;
  }catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

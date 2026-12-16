// See LICENSE for license details.
#include "goldengate/FPGAManagedStreamFabric.h"
#include "goldengate/FPGAManagedStreamEngine.h"
#include "goldengate/AnnotationClasses.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/raw_ostream.h"
#include <sstream>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
using goldengate::FPGAManagedStreamFabricOptions;
static void require(bool ok,std::string message){if(!ok)throw std::runtime_error(message);}
static std::string dump(Operation *op){std::string s;llvm::raw_string_ostream out(s);op->print(out);return s;}
static OwningOpRef<ModuleOp> fixture(MLIRContext &ctx,unsigned streams=0){
  auto root=OwningOpRef<ModuleOp>(ModuleOp::create(UnknownLoc::get(&ctx)));OpBuilder b(&ctx);auto loc=root->getLoc();
  b.setInsertionPointToStart(root->getBody());auto c=b.create<CircuitOp>(loc,b.getStringAttr("Harness"));
  auto u=[&](unsigned w){return UIntType::get(&ctx,w,false);};
  auto token=BundleType::get(&ctx,{{b.getStringAttr("ready"),true,u(1)},{b.getStringAttr("valid"),false,u(1)},{b.getStringAttr("bits"),false,u(512)}});
  SmallVector<PortInfo> ports{{b.getStringAttr("hostClock"),ClockType::get(&ctx),Direction::In},{b.getStringAttr("hostReset"),u(1),Direction::In}};
  for(unsigned i=0;i<streams;i++){ports.push_back({b.getStringAttr("inject_"+std::to_string(i)),token,Direction::In});ports.push_back({b.getStringAttr("source_"+std::to_string(i)),token,Direction::Out});}
  b.setInsertionPointToEnd(c.getBodyBlock());auto top=b.create<FModuleOp>(loc,b.getStringAttr("Harness"),ConventionAttr::get(&ctx,Convention::Internal),ports);
  b.setInsertionPointToStart(top.getBodyBlock());for(unsigned i=0;i<streams;i++)b.create<ConnectOp>(loc,top.getArgument(3+2*i),top.getArgument(2+2*i));
  c->setAttr("rawAnnotations",b.getArrayAttr({b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr(goldengate::AnnotationClasses::OutputFile)),b.getNamedAttr("fileSuffix",b.getStringAttr(".const.h")),b.getNamedAttr("body",b.getStringAttr(""))})}));return root;
}
static void write(StringRef path,StringRef text){std::error_code ec;llvm::raw_fd_ostream out(path,ec);require(!ec,"open output");out<<text;}
int main(int argc,char **argv){
  try{
    require(argc==1||argc==5||argc==6,"usage: FabricTest [directory sources address-bits physical-id-bits] or [directory comma-depths p2p address-bits physical-id-bits]");
    MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();std::string error;
    auto primitive=[&](FPGAManagedStreamFabricOptions p){
      auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();auto dummy=*c.getOps<FModuleOp>().begin();FModuleOp fabric;
      auto result=goldengate::materializeFPGAManagedStreamFabric(c,p,fabric,error);require(succeeded(result),error);
      if(fabric){dummy.erase();c.setName(fabric.getName());}require(succeeded(verify(*root)),"fabric FIRRTL validity");return root;
    };
    if(argc==5){
      auto root=primitive({"NativeFabric",unsigned(std::stoul(argv[2])),unsigned(std::stoul(argv[3])),unsigned(std::stoul(argv[4]))});
      require(!llvm::sys::fs::create_directories(argv[1]),"create output directory");write(std::string(argv[1])+"/native.mlir",dump(*root));return 0;
    }
    auto compose=[&](const std::vector<unsigned> &depths,bool p2p,unsigned address,unsigned ids){
      auto root=fixture(ctx,depths.size());auto c=*root->getOps<CircuitOp>().begin();
      goldengate::FPGAManagedStreamEngineParameters params;params.moduleName="NativeFPGAStreams";params.peerToPeer=p2p;
      if(p2p){params.controlAddressBits=25;params.controlIDBits=12;}
      SmallVector<std::string> storage;for(unsigned i=0;i<depths.size();i++){params.sources.push_back({"source"+std::to_string(i),depths[i],64});storage.push_back("source_"+std::to_string(i));}
      SmallVector<StringRef> names;for(auto &s:storage)names.push_back(s);FModuleOp engine;
      auto result=goldengate::materializeFPGAManagedStreamEngine(c,params,engine,error);require(succeeded(result),error);
      result=goldengate::attachFPGAManagedStreamEngine(c,engine,names,error);require(succeeded(result),error);
      result=goldengate::attachFPGAManagedStreamFabric(c,engine,{"NativeFabric",unsigned(depths.size()),address,ids},error);require(succeeded(result),error);
      require(succeeded(verify(*root)),"composed engine/fabric FIRRTL validity");
      goldengate::ControlMMIOWidget widget;const StringRef banks[]{"NativeFPGAStreamsBank"};
      result=goldengate::deriveControlMMIOWidget(c,"FPGAManagedStreamEngine_0","NativeFPGAStreamsMCRFile",banks,widget,error);require(succeeded(result),error);
      const goldengate::ControlMMIOWidget widgets[]{{"dummy",64},widget};SmallVector<goldengate::ControlMMIORegion> regions;
      result=goldengate::allocateControlMMIORegions(params.controlAddressBits,widgets,regions,error);require(succeeded(result),error);
      std::string header;for(auto region:regions)if(region.name==widget.name){result=goldengate::prepareFPGAManagedStreamHeader(c,engine,region,0,header,error);require(succeeded(result),error);}
      require(!header.empty(),"header after physical fabric attachment");return root;
    };
    if(argc==6){
      std::stringstream values(argv[2]);std::string value;std::vector<unsigned> depths;while(std::getline(values,value,','))depths.push_back(std::stoul(value));
      auto root=compose(depths,std::stoi(argv[3]),std::stoul(argv[4]),std::stoul(argv[5]));require(!llvm::sys::fs::create_directories(argv[1]),"create output directory");
      write(std::string(argv[1])+"/native.mlir",dump(*root));return 0;
    }
    unsigned geometries=0,negatives=0;
    for(auto p:{FPGAManagedStreamFabricOptions{"NativeFabric",1,64,4},{"NativeFabric",2,22,1},{"NativeFabric",3,64,4},{"NativeFabric",3,22,1},{"NativeFabric",3,22,0},{"NativeFabric",17,64,4},{"NativeFabric",65,64,6}}){auto root=primitive(p);geometries++;}
    for(auto p:{FPGAManagedStreamFabricOptions{"",3,64,4},{"NativeFabric",3,11,4},{"NativeFabric",3,65,4},{"NativeFabric",3,64,31},{"NativeFabric",unsigned(INT32_MAX),64,4}}){
      auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();std::string before=dump(*root);FModuleOp sentinel=*c.getOps<FModuleOp>().begin(),saved=sentinel;
      require(failed(goldengate::materializeFPGAManagedStreamFabric(c,p,sentinel,error))&&!error.empty()&&sentinel==saved&&dump(*root)==before,"invalid fabric must reject before mutation");negatives++;
    }
    {
      auto root=primitive({"NativeFabric",3,64,4});auto c=*root->getOps<CircuitOp>().begin();auto before=dump(*root);FModuleOp old=*c.getOps<FModuleOp>().begin(),saved=old;
      require(failed(goldengate::materializeFPGAManagedStreamFabric(c,{"NativeFabric",3,64,4},old,error))&&old==saved&&dump(*root)==before,"repeat fabric must reject atomically");negatives++;
    }
    {
      auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();auto before=dump(*root);FModuleOp out;
      require(succeeded(goldengate::materializeFPGAManagedStreamFabric(c,{"",0,0,0},out,error))&&!out&&dump(*root)==before,"unused fabric omission");
    }
    auto normal=compose({65,128,257},false,64,4);auto peer=compose({3,5,8},true,64,4);
    llvm::outs()<<"FPGA fabric: "<<geometries<<" geometries, zero omission, "<<negatives<<" atomic negatives and normal/P2P engine attachment/header passed\n";return 0;
  }catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

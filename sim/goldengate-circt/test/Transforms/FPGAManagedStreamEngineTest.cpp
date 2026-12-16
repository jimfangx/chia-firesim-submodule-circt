// See LICENSE for license details.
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
using goldengate::FPGAManagedStreamEngineParameters;
static void require(bool ok,std::string message){if(!ok)throw std::runtime_error(message);}
static std::string dump(Operation *op){std::string s;llvm::raw_string_ostream out(s);op->print(out);return s;}
static FModuleOp named(CircuitOp c,StringRef name){for(auto m:c.getOps<FModuleOp>())if(m.getName()==name)return m;return {};}
static OwningOpRef<ModuleOp> fixture(MLIRContext &ctx,unsigned count) {
  auto root=OwningOpRef<ModuleOp>(ModuleOp::create(UnknownLoc::get(&ctx)));OpBuilder b(&ctx);auto loc=root->getLoc();
  b.setInsertionPointToStart(root->getBody());auto c=b.create<CircuitOp>(loc,b.getStringAttr("Harness"));
  auto u=[&](unsigned w){return UIntType::get(&ctx,w,false);};
  auto token=BundleType::get(&ctx,{{b.getStringAttr("ready"),true,u(1)},
    {b.getStringAttr("valid"),false,u(1)},{b.getStringAttr("bits"),false,u(512)}});
  SmallVector<PortInfo> ports{{b.getStringAttr("hostClock"),ClockType::get(&ctx),Direction::In},
    {b.getStringAttr("hostReset"),u(1),Direction::In},{b.getStringAttr("other"),u(8),Direction::In}};
  for(unsigned i=0;i<count;i++) {
    ports.push_back({b.getStringAttr("inject_"+std::to_string(i)),token,Direction::In});
    ports.push_back({b.getStringAttr("source_"+std::to_string(i)),token,Direction::Out});
  }
  b.setInsertionPointToEnd(c.getBodyBlock());auto top=b.create<FModuleOp>(loc,b.getStringAttr("Harness"),ConventionAttr::get(&ctx,Convention::Internal),ports);
  b.setInsertionPointToStart(top.getBodyBlock());
  for(unsigned i=0;i<count;i++)b.create<ConnectOp>(loc,top.getArgument(4+2*i),top.getArgument(3+2*i));
  c->setAttr("rawAnnotations",b.getArrayAttr({b.getDictionaryAttr({
    b.getNamedAttr("class",b.getStringAttr(goldengate::AnnotationClasses::OutputFile)),
    b.getNamedAttr("fileSuffix",b.getStringAttr(".const.h")),b.getNamedAttr("body",b.getStringAttr("// retained header\n"))}),
    b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("test.Annotation")),
      b.getNamedAttr("target",b.getStringAttr("~Harness|Harness>other"))})}));
  return root;
}
static void write(StringRef path,StringRef text){std::error_code ec;llvm::raw_fd_ostream out(path,ec);require(!ec,"open output");out<<text;}
int main(int argc,char **argv) {
  try {
    require(argc==1||argc==4,"usage: FPGAManagedStreamEngineTest [output-directory comma-depths p2p]");
    MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();
    FPGAManagedStreamEngineParameters p;p.moduleName="NativeFPGAStreams";
    if(argc==4) {
      std::stringstream values(argv[2]);std::string value;
      while(std::getline(values,value,','))p.sources.push_back({"source"+std::to_string(p.sources.size()),unsigned(std::stoul(value)),64});
      p.peerToPeer=std::stoi(argv[3]);
    } else p.sources={{"source0",65,64},{"source1",128,64},{"source2",257,64}};
    if(p.peerToPeer){p.controlAddressBits=25;p.controlIDBits=12;}
    auto make=[&](const FPGAManagedStreamEngineParameters &params,bool attach) {
      auto root=fixture(ctx,params.sources.size());auto c=*root->getOps<CircuitOp>().begin();FModuleOp host;std::string error;
      auto result=goldengate::materializeFPGAManagedStreamEngine(c,params,host,error);require(succeeded(result),error);
      require(succeeded(verify(*root)),"engine materialization FIRRTL");
      if(attach&&host) {
        SmallVector<std::string> storage;for(unsigned i=0;i<params.sources.size();i++)storage.push_back("source_"+std::to_string(i));
        SmallVector<StringRef> names;for(auto &s:storage)names.push_back(s);
        result=goldengate::attachFPGAManagedStreamEngine(c,host,names,error);require(succeeded(result),error);
        require(succeeded(verify(*root)),"engine attachment FIRRTL");
      }
      return root;
    };
    auto root=make(p,true);auto c=*root->getOps<CircuitOp>().begin();auto host=named(c,p.moduleName);
    require(bool(host),"nonempty fixture host");std::string error,header;
    goldengate::ControlMMIOWidget widget;
    const std::string widgetName="FPGAManagedStreamEngine_0",bankName=p.moduleName+"Bank",mcrName=p.moduleName+"MCRFile";
    const StringRef banks[]{bankName};
    auto ok=goldengate::deriveControlMMIOWidget(c,widgetName,mcrName,banks,widget,error);require(succeeded(ok),error);
    require(widget.registerCount==7*p.sources.size(),"register catalog count");
    SmallVector<goldengate::ControlMMIORegion> regions;
    const goldengate::ControlMMIOWidget widgets[]{{"dummy",64},widget};
    ok=goldengate::allocateControlMMIORegions(p.controlAddressBits,widgets,regions,error);require(succeeded(ok),error);
    goldengate::ControlMMIORegion region;
    for(auto r:regions)if(r.name==widgetName)region=r;
    std::string hardware;for(auto m:c.getOps<FModuleOp>())hardware+=dump(m);
    ok=goldengate::prepareFPGAManagedStreamHeader(c,host,region,0,header,error);require(succeeded(ok),error);
    require(succeeded(verify(*root)),"header changed FIRRTL validity");
    std::string after;for(auto m:c.getOps<FModuleOp>())after+=dump(m);require(after==hardware,"header changed hardware");
    require(dump(*root).find("~NativeFPGAStreamsWrapper|NativeFPGAStreamsWrapper>other")!=std::string::npos,"copied top annotation did not retarget");
    auto before=dump(*root);std::string unchanged="untouched";
    require(failed(goldengate::prepareFPGAManagedStreamHeader(c,host,region,0,unchanged,error))&&unchanged=="untouched"&&dump(*root)==before,"repeat header must reject atomically");
    if(argc==4) {
      require(!llvm::sys::fs::create_directories(argv[1]),"create output directory");
      write(std::string(argv[1])+"/native.mlir",dump(*root));write(std::string(argv[1])+"/native.const.h",header);
      std::string values;llvm::raw_string_ostream out(values);out<<"{\"base\":"<<region.start<<",\"size\":"<<region.size<<",\"sources\":"<<p.sources.size()<<"}\n";out.flush();
      write(std::string(argv[1])+"/allocation.json",values);return 0;
    }
    unsigned negatives=0;
    for(unsigned mode=0;mode<11;mode++) {
      auto f=make(p,true);auto cc=*f->getOps<CircuitOp>().begin();auto hh=named(cc,p.moduleName);auto badRegion=region;
      OpBuilder b(&ctx);auto loc=cc.getLoc();
      if(mode==0||mode==1) {
        auto module=named(cc,p.moduleName+"Stream0"+(mode==1?"OutgoingQueue":""));
        auto reg=*module.getOps<RegResetOp>().begin();b.setInsertionPoint(reg);
        auto type=cast<UIntType>(reg.getResetValue().getType());unsigned width=*type.getWidth();
        reg->setOperand(2,b.create<ConstantOp>(loc,type,APInt(width,1)));
      } else if(mode==2) {
        auto bank=named(cc,bankName);
        for(auto connect:bank.getOps<ConnectOp>())if(connect.getSrc()==bank.getArgument(3)) {connect->setOperand(1,bank.getArgument(4));break;}
      } else if(mode==3) {
        auto adapter=named(cc,mcrName);
        for(auto connect:adapter.getOps<StrictConnectOp>())if(connect.getDest().getType()==UIntType::get(&ctx,1,false)) {
          b.setInsertionPoint(connect);connect->setOperand(1,b.create<ConstantOp>(loc,UIntType::get(&ctx,1,false),APInt(1,0)));break;
        }
      } else if(mode==4) {
        auto wrapper=named(cc,p.moduleName+"Wrapper");
        for(auto connect:wrapper.getOps<StrictConnectOp>())if(isa<ClockType>(connect.getDest().getType())) {
          b.setInsertionPoint(connect);auto zero=b.create<ConstantOp>(loc,UIntType::get(&ctx,1,false),APInt(1,0));
          connect->setOperand(1,b.create<AsClockPrimOp>(loc,zero));break;
        }
      } else if(mode==5) {
        auto metadata=hh->getAttrOfType<DictionaryAttr>("goldengate.fpgaManagedStreamEngine");NamedAttrList changed(metadata);
        auto sources=metadata.getAs<ArrayAttr>("sources");SmallVector<Attribute> rows(sources.begin(),sources.end());NamedAttrList first(cast<DictionaryAttr>(rows[0]));
        first.set("depth",b.getI32IntegerAttr(128));rows[0]=first.getDictionary(&ctx);changed.set("sources",b.getArrayAttr(rows));hh->setAttr("goldengate.fpgaManagedStreamEngine",changed.getDictionary(&ctx));
      } else if(mode==6)cc.setName("Harness");
      else if(mode==7)badRegion.size/=2;
      else if(mode==8)badRegion.start++;
      else if(mode==9)badRegion.name="other";
      else {
        auto raw=cc->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(raw.begin(),raw.end());rows.push_back(rows[0]);cc->setAttr("rawAnnotations",b.getArrayAttr(rows));
      }
      require(succeeded(verify(*f)),"corruption fixture must remain valid FIRRTL");
      std::string before=dump(*f),unchanged="untouched";
      require(failed(goldengate::prepareFPGAManagedStreamHeader(cc,hh,badRegion,0,unchanged,error))&&!error.empty()&&unchanged=="untouched"&&dump(*f)==before,"damaged live hardware/binding/header must reject atomically");negatives++;
    }
    for(unsigned mode=0;mode<5;mode++) {
      auto f=fixture(ctx,3);auto cc=*f->getOps<CircuitOp>().begin();auto bad=p;
      if(mode==0)bad.sources[1].depth=64;
      if(mode==1)bad.sources[1].name=bad.sources[0].name;
      if(mode==2)bad.sources[1].widthBytes=32;
      if(mode==3)bad.controlAddressBits=3;
      if(mode==4)bad.sinks.push_back({"sink",128,64});
      auto before=dump(*f);FModuleOp sentinel=host;
      require(failed(goldengate::materializeFPGAManagedStreamEngine(cc,bad,sentinel,error))&&sentinel==host&&dump(*f)==before,"late invalid stream must not publish partial hardware");negatives++;
    }
    {
      auto f=make(p,false);auto cc=*f->getOps<CircuitOp>().begin();auto hh=named(cc,p.moduleName);OpBuilder b(&ctx);
      b.setInsertionPointToEnd(cc.getBodyBlock());
      b.create<FExtModuleOp>(cc.getLoc(),b.getStringAttr(p.moduleName+"Wrapper"),
          ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{},"ReservedExternal");
      require(succeeded(verify(*f)),"external symbol collision fixture");
      SmallVector<StringRef> names{"source_0","source_1","source_2"};auto before=dump(*f);
      require(failed(goldengate::attachFPGAManagedStreamEngine(cc,hh,names,error))&&!error.empty()&&dump(*f)==before,"external wrapper symbol must reject before mutation");negatives++;
    }
    auto empty=fixture(ctx,0);auto ec=*empty->getOps<CircuitOp>().begin();auto emptyParams=p;emptyParams.sources.clear();FModuleOp absent=host;before=dump(*empty);
    require(succeeded(goldengate::materializeFPGAManagedStreamEngine(ec,emptyParams,absent,error))&&!absent&&dump(*empty)==before,"unused engine must be omitted");
    auto pp=p;pp.sources={{"source0",3,64},{"source1",5,64},{"source2",8,64}};pp.peerToPeer=true;pp.controlAddressBits=25;pp.controlIDBits=12;auto peer=make(pp,true);
    llvm::outs()<<"FPGA stream engine: ordered normal/P2P banks, shared MCRFile, allocation, header, empty omission and "<<negatives+1<<" atomic negatives passed\n";return 0;
  }catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

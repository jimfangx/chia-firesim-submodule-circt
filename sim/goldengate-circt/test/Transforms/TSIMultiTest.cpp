// See LICENSE for license details.
#define main legacyTSITokenTestMain
#include "TSITokenEngineTest.cpp"
#undef main
#include "goldengate/TSIWordQueues.h"
#include "goldengate/TSIMMIOBank.h"
#include "goldengate/ClockBridgeControl.h"
#include "mlir/IR/SymbolTable.h"
#include "llvm/ADT/StringSet.h"

static OwningOpRef<ModuleOp> multiple(MLIRContext &ctx, unsigned count, bool memory=false) {
  auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
  auto old=named(c,"GGSimulationMasterBoundWrapper");SmallVector<PortInfo> ports(old.getPorts());
  for(unsigned i=1;i<count;++i)for(unsigned j=0;j<5;++j) {
    auto p=old.getPorts()[j+2];p.name=b.getStringAttr("bridge"+std::to_string(i)+"_token"+std::to_string(j));ports.push_back(p);
  }
  auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> annotations;
  for(unsigned i=0;i<count;++i) {
    std::function<Attribute(Attribute)> rewrite=[&](Attribute attr)->Attribute {
      if(auto s=dyn_cast<StringAttr>(attr)) {
        std::string text=s.getValue().str();
        auto replace=[&](const std::string &a,const std::string &v) {size_t p=0;while((p=text.find(a,p))!=std::string::npos){text.replace(p,a.size(),v);p+=v.size();}};
        if(i){replace("ep_3","ep_"+std::to_string(100+i));replace(">token",">bridge"+std::to_string(i)+"_token");}
        if(text=="sameClock")text="clock"+std::to_string(i);
        return b.getStringAttr(text);
      }
      if(auto a=dyn_cast<ArrayAttr>(attr)){SmallVector<Attribute> values;for(auto x:a)values.push_back(rewrite(x));return b.getArrayAttr(values);}
      if(auto a=dyn_cast<DictionaryAttr>(attr)){NamedAttrList values;for(auto x:a)values.set(x.getName(),rewrite(x.getValue()));return values.getDictionary(&ctx);}
      return attr;
    };
    for(unsigned j=0;j<6;++j) {
      auto attr=rewrite(raw[j]);
      if(!j) {
        NamedAttrList bridge(cast<DictionaryAttr>(attr));NamedAttrList key(cast<DictionaryAttr>(bridge.get("widgetConstructorKey")));
        key.erase("memoryRegionNameOpt");if(memory)key.set("memoryRegionNameOpt",b.getStringAttr("MainMemory_"+std::to_string(i)));
        bridge.set("widgetConstructorKey",key.getDictionary(&ctx));attr=bridge.getDictionary(&ctx);
      }
      annotations.push_back(attr);
    }
  }
  annotations.push_back(raw[6]);c->setAttr("rawAnnotations",b.getArrayAttr(annotations));
  old.erase();b.setInsertionPointToStart(c.getBodyBlock());b.create<FModuleOp>(c.getLoc(),b.getStringAttr("GGSimulationMasterBoundWrapper"),ConventionAttr::get(&ctx,Convention::Internal),ports);
  if(count>1)c->setAttr("goldengate.tsiCount",b.getI32IntegerAttr(count));return root;
}
static void complete(CircuitOp c,unsigned addressBits=32) {
  std::string error;FModuleOp bank;
  require(succeeded(goldengate::materializeTSIMMIOBank(c,bank,error)),error);
  require(succeeded(goldengate::addTSITokenEngine(c,error)),error);
  require(succeeded(goldengate::addTSIWordQueues(c,error)),error);
  require(succeeded(goldengate::attachTSIMMIOBank(c,bank,error)),error);
  require(succeeded(goldengate::mapTSIBridgeControl(c,addressBits,12,error)),error);
}
static void exportHost(CircuitOp c,unsigned count) {
  OpBuilder b(c.getContext());auto loc=c.getLoc();auto u=[&](unsigned width){return UIntType::get(c.getContext(),width,false);};
  SmallVector<PortInfo> ports{{b.getStringAttr("clock"),ClockType::get(c.getContext()),Direction::In},{b.getStringAttr("reset"),u(1),Direction::In}};
  llvm::StringSet<> keep;
  for(unsigned i=0;i<count;++i) {
    auto e=named(c,goldengate::indexedTSIName("GGTSITokenEngine",i)),a=named(c,goldengate::indexedTSIName("GGTSIMCRFile",i));
    ports.push_back({b.getStringAttr("hPort_"+std::to_string(i)),e.getPortType(2),Direction::In});
    ports.push_back({b.getStringAttr("ctrl_"+std::to_string(i)),a.getPortType(2),Direction::In});
    for(StringRef base:{StringRef("GGTSITokenEngine"),StringRef("GGTSIMCRFile"),StringRef("GGTSIMMIOBank"),StringRef("GGTSIWordQueue16")})keep.insert(goldengate::indexedTSIName(base,i));
  }
  b.setInsertionPointToEnd(c.getBodyBlock());auto top=b.create<FModuleOp>(loc,b.getStringAttr("MultiTSINative"),ConventionAttr::get(c.getContext(),Convention::Internal),ports);
  b.setInsertionPointToStart(top.getBodyBlock());
  auto connect=[&](Value dest,Value src){b.create<ConnectOp>(loc,dest,src);};
  for(unsigned i=0;i<count;++i) {
    auto instance=[&](StringRef base,StringRef suffix) {return b.create<InstanceOp>(loc,named(c,goldengate::indexedTSIName(base,i)),base.str()+std::to_string(i)+suffix.str());};
    auto e=instance("GGTSITokenEngine",""),a=instance("GGTSIMCRFile",""),r=instance("GGTSIMMIOBank","");
    auto in=instance("GGTSIWordQueue16","in"),out=instance("GGTSIWordQueue16","out");
    for(auto x:{e,a,r}){connect(x.getResult(0),top.getArgument(0));connect(x.getResult(1),top.getArgument(1));}
    for(auto x:{in,out}){connect(x.getResult(0),top.getArgument(0));connect(x.getResult(1),e.getResult(6));}
    connect(e.getResult(2),top.getArgument(2+2*i));connect(a.getResult(2),top.getArgument(3+2*i));
    connect(a.getResult(3),r.getResult(5));connect(r.getResult(4),e.getResult(3));
    connect(in.getResult(2),r.getResult(2));connect(e.getResult(4),in.getResult(3));
    connect(out.getResult(2),e.getResult(5));connect(r.getResult(3),out.getResult(3));
  }
  for(auto m:llvm::make_early_inc_range(c.getOps<FModuleOp>()))if(m!=top && !keep.count(m.getName()))m.erase();
  c.setName("MultiTSINative");c->setAttr("rawAnnotations",b.getArrayAttr({}));
}
int main(int argc,char **argv) {
  try {
    MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();std::string error;
    if(argc==4) {
      unsigned count=std::stoul(argv[2]),bits=std::stoul(argv[3]);require(count>0 && count<=8,"export count");
      auto root=multiple(ctx,count);auto c=*root->getOps<CircuitOp>().begin();complete(c,bits);exportHost(c,count);
      require(succeeded(verify(*root)),"invalid native host export");std::error_code ec;llvm::raw_fd_ostream out(argv[1],ec);require(!ec,"export output");root->print(out);out<<'\n';return 0;
    }
    require(argc==1,"expected no arguments or output.mlir count addressBits");
    for(unsigned count:{2u,4u,8u})
      goldengate::test::selectedBoundaryChecks(ctx,
          [&](){return multiple(ctx,count,true);},
          [](CircuitOp c,std::string &e){return goldengate::addTSITokenEngine(c,e);},
          [](CircuitOp c,llvm::StringRef n,std::string &e){return goldengate::attachTSITokenEngine(c,n,e);},
          goldengate::indexedTSIName("GGTSITokenEngine",count-1));
    for(unsigned count:{1u,2u,3u,4u,8u}) {
      auto root=multiple(ctx,count,true);auto c=*root->getOps<CircuitOp>().begin();complete(c);require(succeeded(verify(*root)),"multi-TSI IR invalid");
      auto top=named(c,"GGTSIBridgeControlWrapper");
      for(unsigned i=0;i<count;++i) {
        auto e=named(c,goldengate::indexedTSIName("GGTSITokenEngine",i));
        require(e->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor").getAs<StringAttr>("memoryRegionNameOpt")=="MainMemory_"+std::to_string(i),"constructor order changed");
        named(c,goldengate::indexedTSIName("GGTSIWordQueue16",i));named(c,goldengate::indexedTSIName("GGTSIMMIOBank",i));
        require(succeeded(goldengate::validateTSIControlRoute(c,top,i,count,error)),error);
      }
      if(count>1) {
        Value arg;for(unsigned p=0;p<top.getNumPorts();++p)
          if(top.getPortName(p)==goldengate::indexedTSIName("tsiBridge_ctrl",count-1))arg=top.getArgument(p);
        require(bool(arg),"missing final TSI control port");
        for(auto op:llvm::make_early_inc_range(top.getOps<ConnectOp>()))if(op.getSrc()==arg)op.erase();
        require(failed(goldengate::validateTSIControlRoute(c,top,count-1,count,error)),"detached TSI control accepted");
      }
    }
    for(unsigned bad=0;bad<5;++bad) {
      auto root=multiple(ctx,4);auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
      auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(raw.begin(),raw.end());
      if(bad==0){NamedAttrList row(cast<DictionaryAttr>(rows[18]));row.set("widgetConstructorKey",b.getDictionaryAttr({}));rows[18]=row.getDictionary(&ctx);}
      if(bad==1){NamedAttrList row(cast<DictionaryAttr>(rows[18]));row.set("channelMapping",cast<DictionaryAttr>(rows[0]).get("channelMapping"));rows[18]=row.getDictionary(&ctx);}
      if(bad==2){NamedAttrList row(cast<DictionaryAttr>(rows[21]));row.set("channelInfo",b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr(goldengate::AnnotationClasses::PipeChannel)),b.getNamedAttr("latency",b.getIntegerAttr(b.getIntegerType(128),1))}));rows[21]=row.getDictionary(&ctx);}
      c->setAttr("rawAnnotations",b.getArrayAttr(rows));if(bad==3)c->setAttr("goldengate.tsiCount",b.getBoolAttr(true));if(bad==4)c->setAttr("goldengate.tsiEnabled",b.getBoolAttr(false));
      auto before=print(*root);require(failed(goldengate::addTSITokenEngine(c,error)) && before==print(*root),"late invalid TSI constructor/channel mutated IR");
      error.clear();
      require(failed(goldengate::attachTSITokenEngine(c,c.getName(),error)) &&
          !error.empty() && before==print(*root),
          "late invalid selected TSI constructor/channel mutated IR");
    }
    llvm::outs()<<"Multi-TSI 1/2/3/4/8 constructors, independent queues/banks/control routes and atomic rejection passed\n";return 0;
  }catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

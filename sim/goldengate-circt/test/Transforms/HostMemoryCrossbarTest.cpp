// See LICENSE for license details.
#include "goldengate/HostMemoryCrossbar.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "llvm/Support/raw_ostream.h"
#include <filesystem>
#include <algorithm>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool value,StringRef message) {if(!value)throw std::runtime_error(message.str());}
std::string dump(Operation *op) {std::string s;llvm::raw_string_ostream out(s);op->print(out);return s;}
OwningOpRef<ModuleOp> fixture(MLIRContext &ctx) {
  OwningOpRef<ModuleOp> root(ModuleOp::create(UnknownLoc::get(&ctx)));OpBuilder b(&ctx);
  b.setInsertionPointToStart(root->getBody());b.create<CircuitOp>(root->getLoc(),b.getStringAttr("GGHostMemoryCrossbar"));return root;
}
}
int main(int argc,char **argv) {
  try {
    MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();
    auto multi=[&](unsigned count,unsigned channels,const char *output) {
      auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();std::string error;
      goldengate::HostMemoryCrossbarOptions options;options.channels=channels;
      options.channelAddressBits=34;options.channelIDBits=16;
      const unsigned ids[]{4,7,1,3},flights[]{1,2,7,8};
      for(unsigned i=0;i<count;++i)options.targets.push_back({ids[i%4],flights[i%4]});
      require(succeeded(goldengate::buildHostMemoryCrossbar(c,options,error)),error);
      require(succeeded(verify(*root)),"multiple-source crossbar IR is invalid");
      FModuleOp top;for(auto m:c.getOps<FModuleOp>())if(m.getName()=="GGHostMemoryCrossbar")top=m;
      require(top&&top.getNumPorts()==count+4,"multiple-source port contract");
      auto ranges=top->getAttrOfType<ArrayAttr>("goldengate.hostMemoryInputIDRanges");
      require(ranges&&ranges.size()==count+1,"missing source ID range metadata");
      for(unsigned i=0;i<=count;++i) {
        unsigned size=i?1u<<ids[(i-1)%4]:1,start=0;
        for(unsigned j=0;j<=count;++j) {
          unsigned other=j?1u<<ids[(j-1)%4]:1;
          if(other>size||(other==size&&j>i))start+=other;
        }
        auto row=cast<DictionaryAttr>(ranges[i]);
        require(row.getAs<IntegerAttr>("size").getInt()==size&&
          row.getAs<IntegerAttr>("start").getInt()==start,"incorrect original assignRanges ID allocation");
        auto input=cast<BundleType>(top.getPortType(i+2));
        auto aw=cast<BundleType>(input.getElements()[0].type);
        auto bits=cast<BundleType>(aw.getElements()[2].type);
        require(cast<UIntType>(bits.getElements()[0].type).getWidth()==(i?ids[(i-1)%4]:1),"source ID width lost");
      }
      auto mem=cast<FVectorType>(top.getPortType(count+3));
      require(mem.getNumElements()==channels,"missing physical output channel");
      auto before=dump(*root);require(failed(goldengate::buildHostMemoryCrossbar(c,options,error))&&dump(*root)==before,"multiple-source repeat mutated IR");
      if(output) {
        std::error_code ec;llvm::raw_fd_ostream out(output,ec);require(!ec,"cannot write multiple-source crossbar");root->print(out);out<<'\n';
      }
    };
    if(argc==5&&StringRef(argv[1])=="--multi") {
      multi(std::stoul(argv[3]),std::stoul(argv[4]),argv[2]);return 0;
    }
    auto reuse=[&](unsigned count,unsigned channels,unsigned indexed,unsigned cap,unsigned physical,
                   const char *output) {
      auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();std::string error;
      goldengate::HostMemoryCrossbarOptions options;options.channels=channels;
      options.channelIDBits=physical;options.idSpace=goldengate::HostMemoryIDSpaceConstraint{indexed,cap};
      for(unsigned i=0;i<count;++i)options.targets.push_back({4,1});
      require(succeeded(goldengate::buildHostMemoryCrossbar(c,options,error)),error);
      require(succeeded(verify(*root)),"ID reuse crossbar has invalid IR");
      FModuleOp helper;for(auto m:c.getOps<FModuleOp>())if(m.getName()=="GGHostXbarIDReuse")helper=m;
      require(bool(helper),"missing complete ID reuse adapter");
      auto depths=helper->getAttrOfType<ArrayAttr>("goldengate.hostIDReuseQueueDepths");
      require(depths&&depths.size()==(1u<<indexed),"missing per-domain source flight caps");
      for(unsigned id=0;id<(1u<<indexed);++id) {
        unsigned wanted=0;
        for(unsigned global=0;global<count*16;++global)
          if((global&((1u<<indexed)-1))==id)wanted=std::min(cap,wanted+1);
        if(((count*16)&((1u<<indexed)-1))==id)wanted=cap;
        require(cast<IntegerAttr>(depths[id]).getInt()==wanted,"incorrect aliased finite/unbounded source cap");
      }
      auto saved=dump(*root);require(failed(goldengate::buildHostMemoryCrossbar(c,options,error))&&dump(*root)==saved,"repeated ID reuse mutated IR");
      if(output) {
        std::error_code ec;llvm::raw_fd_ostream out(output,ec);require(!ec,"cannot export ID reuse crossbar");root->print(out);out<<'\n';
      }
    };
    if(argc==8&&StringRef(argv[1])=="--reuse") {
      reuse(std::stoul(argv[3]),std::stoul(argv[4]),std::stoul(argv[5]),std::stoul(argv[6]),std::stoul(argv[7]),argv[2]);return 0;
    }
    if(argc==10&&StringRef(argv[1])=="--reuse-targets") {
      auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();std::string error;
      goldengate::HostMemoryCrossbarOptions options;
      options.channels=std::stoul(argv[3]);options.channelAddressBits=std::stoul(argv[4]);
      options.channelIDBits=std::stoul(argv[5]);
      options.idSpace=goldengate::HostMemoryIDSpaceConstraint{unsigned(std::stoul(argv[6])),unsigned(std::stoul(argv[7]))};
      SmallVector<StringRef> ids,flights;StringRef(argv[8]).split(ids,",");StringRef(argv[9]).split(flights,",");
      require(!ids.empty()&&ids.size()==flights.size(),"matching source IDs/flights are required");
      for(unsigned i=0;i<ids.size();++i)options.targets.push_back({unsigned(std::stoul(ids[i].str())),unsigned(std::stoul(flights[i].str()))});
      require(succeeded(goldengate::buildHostMemoryCrossbar(c,options,error)),error);
      require(succeeded(verify(*root)),"invalid heterogeneous ID reuse export");
      std::error_code ec;llvm::raw_fd_ostream out(argv[2],ec);require(!ec,"cannot export heterogeneous ID reuse crossbar");root->print(out);out<<'\n';return 0;
    }
    for(unsigned indexed:{0u,1u,2u,4u,7u})for(unsigned cap:{1u,3u,8u})
      reuse(4,2,indexed,cap,8,nullptr);
    reuse(4,1,0,2,1,nullptr);
    reuse(4,1,4,65537,6,nullptr);reuse(4,1,4,2147483647,6,nullptr);
    for(unsigned bad=0;bad<4;++bad) {
      auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();std::string error;
      goldengate::HostMemoryCrossbarOptions options;options.targets={{4,1},{4,1},{4,1},{4,1}};
      options.idSpace=goldengate::HostMemoryIDSpaceConstraint{4,8};
      if(bad==0)options.idSpace->idBits=7;
      if(bad==1)options.idSpace->maxFlight=0;
      if(bad==2)options.idSpace->maxFlight=2147483648u;
      if(bad==3) {
        OpBuilder b(&ctx);b.setInsertionPointToEnd(c.getBodyBlock());
        b.create<FModuleOp>(c.getLoc(),b.getStringAttr("GGHostXbarIDReuse"),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});
      }
      auto saved=dump(*root);require(failed(goldengate::buildHostMemoryCrossbar(c,options,error))&&!error.empty()&&dump(*root)==saved,"invalid ID reuse options mutated IR or were accepted");
    }
    { // Decode only the actual selected source setting; reject malformed state.
      OpBuilder b(&ctx);
      auto good=b.getDictionaryAttr({b.getNamedAttr("idBits",b.getI32IntegerAttr(0)),
                                    b.getNamedAttr("maxFlight",b.getI32IntegerAttr(2147483647))});
      SmallVector<Attribute> bad{b.getStringAttr("4,8"),b.getBoolAttr(true),b.getDictionaryAttr({}),
        b.getDictionaryAttr({b.getNamedAttr("idBits",b.getBoolAttr(false)),b.getNamedAttr("maxFlight",b.getI32IntegerAttr(8))}),
        b.getDictionaryAttr({b.getNamedAttr("idBits",b.getI32IntegerAttr(-1)),b.getNamedAttr("maxFlight",b.getI32IntegerAttr(8))}),
        b.getDictionaryAttr({b.getNamedAttr("idBits",b.getI32IntegerAttr(17)),b.getNamedAttr("maxFlight",b.getI32IntegerAttr(8))}),
        b.getDictionaryAttr({b.getNamedAttr("idBits",b.getI32IntegerAttr(4)),b.getNamedAttr("maxFlight",b.getBoolAttr(true))}),
        b.getDictionaryAttr({b.getNamedAttr("idBits",b.getI32IntegerAttr(4)),b.getNamedAttr("maxFlight",b.getI32IntegerAttr(0))}),
        b.getDictionaryAttr({b.getNamedAttr("idBits",b.getI32IntegerAttr(4)),b.getNamedAttr("maxFlight",b.getI64IntegerAttr(2147483648))}),
        b.getDictionaryAttr({b.getNamedAttr("idBits",b.getIntegerAttr(b.getIntegerType(128),APInt(128,4))),b.getNamedAttr("maxFlight",b.getI32IntegerAttr(8))}),
        b.getDictionaryAttr({b.getNamedAttr("idBits",b.getI32IntegerAttr(4)),b.getNamedAttr("maxFlight",b.getI32IntegerAttr(8)),b.getNamedAttr("extra",b.getI32IntegerAttr(1))})};
      auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();std::string error;
      c->setAttr("goldengate.hostMemoryIDReuse",good);
      std::optional<goldengate::HostMemoryIDSpaceConstraint> selected;
      require(succeeded(goldengate::getHostMemoryIDSpaceConstraint(c,selected,error))&&selected&&
          selected->idBits==0&&selected->maxFlight==2147483647,"source ID-space setting decoded incorrectly");
      for(auto attr:bad) {
        c->setAttr("goldengate.hostMemoryIDReuse",attr);auto before=dump(*root);
        require(failed(goldengate::getHostMemoryIDSpaceConstraint(c,selected,error))&&!error.empty()&&
            selected&&selected->idBits==0&&selected->maxFlight==2147483647&&dump(*root)==before,
            "malformed ID-space setting changed the result or circuit");
      }
    }
    for(unsigned count:{1u,2u,4u,8u,16u})for(unsigned channels:{1u,2u,3u,4u})multi(count,channels,nullptr);
    // Exercise masks wider than a machine word without imposing an artificial
    // model-count limit. One physical channel avoids unnecessary ID trackers.
    multi(64,1,nullptr);
    for(unsigned bad=0;bad<5;++bad) {
      auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();std::string error;
      goldengate::HostMemoryCrossbarOptions options;options.targets={{4,2},{7,2}};options.channelIDBits=16;
      if(bad==0)options.targets[1].idBits=0;
      if(bad==1)options.targets[1].idBits=17;
      if(bad==2)options.targets[1].maxFlightPerID=0;
      if(bad==3)options.targets[1].maxFlightPerID=65537;
      if(bad==4)options.channelIDBits=5;
      auto before=dump(*root);require(failed(goldengate::buildHostMemoryCrossbar(c,options,error))&&dump(*root)==before&&!error.empty(),"invalid source options accepted or mutated IR");
    }
    for(unsigned channels:{1u,2u,3u,4u})for(unsigned flight:{1u,2u,7u,8u,32u,64u,65536u}) {
      auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();std::string error;
      goldengate::HostMemoryCrossbarOptions options;options.channels=channels;options.fasedMaxFlightPerID=flight;
      if(channels>2||(argc==3&&StringRef(argv[2])=="f1")){options.channelAddressBits=34;options.channelIDBits=16;}
      require(succeeded(goldengate::buildHostMemoryCrossbar(c,options,error)),error);
      require(succeeded(verify(*root)),"crossbar IR is invalid");
      FModuleOp top;for(auto m:c.getOps<FModuleOp>())if(m.getName()=="GGHostMemoryCrossbar")top=m;
      require(bool(top)&&top.getNumPorts()==5,"crossbar input/output contract");
      auto mem=cast<FVectorType>(top.getPortType(4));require(mem.getNumElements()==channels,"missing independent memory channel");
      auto before=dump(*root);require(failed(goldengate::buildHostMemoryCrossbar(c,options,error))&&dump(*root)==before,"repeat mutated IR");
      if(argc>=2) {
        std::filesystem::create_directories(argv[1]);auto file=std::string(argv[1])+"/native-"+std::to_string(channels)+"ch-flight"+std::to_string(flight)+".mlir";
        std::error_code ec;llvm::raw_fd_ostream out(file,ec);require(!ec,"cannot write crossbar");root->print(out);out<<'\n';
      }
    }
    for(unsigned bad=0;bad<8;++bad) {
      auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();std::string error;goldengate::HostMemoryCrossbarOptions options;
      if(bad==0)options.channels=0;if(bad==1)options.channels=5;
      if(bad==2)options.channelAddressBits=0;if(bad==3)options.channelAddressBits=61;
      if(bad==4)options.channelIDBits=4;if(bad==5)options.channelIDBits=17;
      if(bad==6)options.fasedMaxFlightPerID=0;if(bad==7)options.fasedMaxFlightPerID=65537;
      auto before=dump(*root);require(failed(goldengate::buildHostMemoryCrossbar(c,options,error))&&dump(*root)==before&&!error.empty(),"invalid options accepted or mutated IR");
    }
    llvm::outs()<<"Host memory crossbar: twenty-eight legacy, twenty-one multiple-source and eighteen ID-reuse geometries; sixty-seven repeat and seventeen invalid-option atomic rejections passed\n";
    return 0;
  } catch(const std::exception &e) {llvm::errs()<<e.what()<<'\n';return 1;}
}

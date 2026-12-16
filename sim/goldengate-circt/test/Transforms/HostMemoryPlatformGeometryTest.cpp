// See LICENSE for license details.
#include "goldengate/HostMemoryGeometry.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "llvm/Support/raw_ostream.h"
#include <limits>
#include <stdexcept>
#include <vector>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool yes,StringRef message){if(!yes)throw std::runtime_error(message.str());}
OwningOpRef<ModuleOp> fixture(MLIRContext &ctx,ArrayRef<std::pair<uint64_t,uint64_t>> ranges) {
  OwningOpRef<ModuleOp> root(ModuleOp::create(UnknownLoc::get(&ctx)));OpBuilder b(&ctx);
  b.setInsertionPointToStart(root->getBody());auto c=b.create<CircuitOp>(root->getLoc(),b.getStringAttr("Geometry"));
  SmallVector<Attribute> addresses;
  for(auto [base,mask]:ranges)addresses.push_back(b.getDictionaryAttr({
    b.getNamedAttr("base",b.getI64IntegerAttr(base)),b.getNamedAttr("mask",b.getI64IntegerAttr(mask))}));
  auto key=b.getDictionaryAttr({b.getNamedAttr("memoryRegionName",b.getStringAttr("MainMemory_0")),
    b.getNamedAttr("axi4Widths",b.getDictionaryAttr({b.getNamedAttr("addrBits",b.getI64IntegerAttr(40))})),
    b.getNamedAttr("axi4Edge",b.getDictionaryAttr({b.getNamedAttr("address",b.getArrayAttr(addresses))}))});
  c->setAttr("rawAnnotations",b.getArrayAttr({b.getDictionaryAttr({
    b.getNamedAttr("widgetClass",b.getStringAttr("midas.models.FASEDMemoryTimingModel")),
    b.getNamedAttr("widgetConstructorKey",key)})}));return root;
}
}
int main() {
  try {
    MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();OpBuilder b(&ctx);std::string error;
    constexpr uint64_t GiB=uint64_t(1)<<30,base=uint64_t(1)<<36;
    struct Case {std::vector<std::pair<uint64_t,uint64_t>> ranges;unsigned channels,bits;bool accepted;};
    std::vector<Case> cases{
      {{{base,4095}},1,31,true},{{{base,(GiB/4)-1}},1,31,true},
      {{{base,GiB-1}},1,31,true},{{{base,2*GiB-1}},1,31,true},
      {{{base,2*GiB-1},{base+2*GiB,4095}},2,32,true},
      {{{base,4*GiB-1}},2,32,true},
      // Disjoint guest ranges still reserve the complete virtual span.
      {{{base,4095},{base+2*GiB,4095}},2,32,true},
      {{{base,4*GiB-1},{base+4*GiB,4095}},0,0,false},
      {{{base,8*GiB-1}},0,0,false}};
    for(auto test:cases) {
      auto root=fixture(ctx,test.ranges);auto c=*root->getOps<CircuitOp>().begin();unsigned channels=99,bits=98;
      auto applied=goldengate::selectHostMemoryChannels(c,2,31,channels,bits,error);
      require(succeeded(applied)==test.accepted,"incorrect physical capacity/channel selection");
      require(test.accepted?(channels==test.channels&&bits==test.bits):(channels==99&&bits==98),"channel negotiation changed outputs on failure or selected wrong widths");
      if(!test.accepted)continue;
      c->setAttr("goldengate.hostMemoryAddressBits",b.getI64IntegerAttr(bits));
      c->setAttr("goldengate.hostMemoryChannels",b.getI64IntegerAttr(2));
      c->setAttr("goldengate.hostMemoryConnectedChannels",b.getI64IntegerAttr(channels));
      c->setAttr("goldengate.hostMemoryChannelAddressBits",b.getI64IntegerAttr(31));
      c->setAttr("goldengate.hostMemoryIDBits",b.getI64IntegerAttr(6));
      goldengate::HostMemoryPlatformGeometry geometry;
      require(succeeded(goldengate::getHostMemoryPlatformGeometry(c,geometry,error)),error);
      require(geometry.channels==2&&geometry.connectedChannels==channels&&geometry.addressBits==31&&geometry.idBits==6,"physical and aggregate geometry conflated");
    }
    for(unsigned connected=1;connected<=4;++connected) {
      SmallVector<std::pair<uint64_t,uint64_t>> ranges;
      for(unsigned i=0;i<connected;++i)ranges.push_back({base+uint64_t(i)*16*GiB,16*GiB-1});
      auto root=fixture(ctx,ranges);auto c=*root->getOps<CircuitOp>().begin();unsigned channels=0,bits=0;
      require(succeeded(goldengate::selectHostMemoryChannels(c,4,34,channels,bits,error))&&
          channels==connected&&bits==34+llvm::Log2_64_Ceil(connected),"F1 one/two/three/four channel allocation");
      c->setAttr("goldengate.hostMemoryAddressBits",b.getI32IntegerAttr(bits));
      c->setAttr("goldengate.hostMemoryChannels",b.getI32IntegerAttr(4));
      c->setAttr("goldengate.hostMemoryConnectedChannels",b.getI32IntegerAttr(channels));
      c->setAttr("goldengate.hostMemoryChannelAddressBits",b.getI32IntegerAttr(34));
      goldengate::HostMemoryPlatformGeometry geometry;
      require(succeeded(goldengate::getHostMemoryPlatformGeometry(c,geometry,error))&&geometry.connectedChannels==connected,error);
    }
    unsigned rejects=0;
    for(StringRef field:{"goldengate.hostMemoryChannels","goldengate.hostMemoryConnectedChannels","goldengate.hostMemoryChannelAddressBits","goldengate.hostMemoryIDBits"})
      for(auto value:SmallVector<Attribute>{b.getStringAttr("2"),b.getBoolAttr(true),b.getI64IntegerAttr(0),b.getI64IntegerAttr(-1),
          b.getIntegerAttr(b.getIntegerType(128),APInt(128,2)),b.getI64IntegerAttr(63)}) {
        auto root=fixture(ctx,{{base,4095}});auto c=*root->getOps<CircuitOp>().begin();
        c->setAttr("goldengate.hostMemoryAddressBits",b.getI64IntegerAttr(31));c->setAttr(field,value);
        goldengate::HostMemoryPlatformGeometry result;auto saved=result;
        require(failed(goldengate::getHostMemoryPlatformGeometry(c,result,error))&&!error.empty(),"malformed physical geometry accepted");
        require(result.channels==saved.channels&&result.addressBits==saved.addressBits&&result.idBits==saved.idBits,"geometry output changed on rejection");++rejects;
      }
    for(auto [physical,width]:std::vector<std::pair<unsigned,unsigned>>{{0,31},{3,31},{5,31},{2,29},{2,62},{2,std::numeric_limits<unsigned>::max()}}) {
      auto root=fixture(ctx,{{base,4095}});auto c=*root->getOps<CircuitOp>().begin();unsigned channels=91,bits=92;
      require(failed(goldengate::selectHostMemoryChannels(c,physical,width,channels,bits,error))&&channels==91&&bits==92,"malformed selector geometry accepted or changed outputs");++rejects;
    }
    for(unsigned physical:{1u,2u,4u}) {
      auto root=fixture(ctx,{{base,4095}});auto c=*root->getOps<CircuitOp>().begin();
      c->setAttr("goldengate.hostMemoryEnabled",b.getBoolAttr(false));
      c->setAttr("goldengate.hostMemoryChannels",b.getI64IntegerAttr(physical));
      c->setAttr("goldengate.hostMemoryConnectedChannels",b.getI64IntegerAttr(0));
      c->setAttr("goldengate.hostMemoryAddressBits",b.getI64IntegerAttr(34));
      c->setAttr("goldengate.hostMemoryChannelAddressBits",b.getI64IntegerAttr(34));
      goldengate::HostMemoryPlatformGeometry geometry;
      require(failed(goldengate::getHostMemoryPlatformGeometry(c,geometry,error)),
              "disabled memory silently dropped a retained FASED constructor");
      c->setAttr("rawAnnotations",b.getArrayAttr({}));
      require(succeeded(goldengate::getHostMemoryPlatformGeometry(c,geometry,error))&&
          geometry.channels==physical&&geometry.connectedChannels==0&&geometry.addressBits==34,
          "memoryless geometry must preserve physical ports with zero logical channels");
      c->setAttr("goldengate.hostMemoryEnabled",b.getStringAttr("false"));
      require(failed(goldengate::getHostMemoryPlatformGeometry(c,geometry,error)),
              "untyped memory selection accepted");
      c->setAttr("goldengate.hostMemoryEnabled",b.getBoolAttr(false));
      b.setInsertionPointToEnd(c.getBodyBlock());
      b.create<FModuleOp>(c.getLoc(),b.getStringAttr("GGLoadMemWriter"),
          ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});
      require(failed(goldengate::getHostMemoryPlatformGeometry(c,geometry,error)),
              "disabled memory retained orphan LoadMem hardware");
    }
    llvm::outs()<<"Host platform geometry: nine small/exact/overcapacity/high-base/holey allocations, memoryless physical ports and "<<rejects<<" malformed geometry rejections passed\n";
    return 0;
  } catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

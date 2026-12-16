// See LICENSE for license details.
#include "goldengate/FASEDGeometry.h"
#include "goldengate/FASEDModelStage.h"
#include "goldengate/FASEDRequestLimits.h"
#include "goldengate/HostMemoryAllocation.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/OwningOpRef.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool ok, const std::string &why) { if (!ok) throw std::runtime_error(why); }
std::string dump(Operation *op) { std::string s;llvm::raw_string_ostream out(s);op->print(out);return s; }
DictionaryAttr replace(DictionaryAttr value, StringRef name, Attribute item) {
  NamedAttrList fields(value);if(item)fields.set(name,item);else fields.erase(name);
  return fields.getDictionary(value.getContext());
}
}
int main(int argc,char **argv) {
  try {
    require(argc==2,"expected actual original BaseConfig oracle");
    auto buffer=llvm::MemoryBuffer::getFile(argv[1]);require(bool(buffer),"missing source oracle");
    auto parsed=llvm::json::parse((*buffer)->getBuffer());require(bool(parsed),"invalid source oracle");
    auto *rows=parsed->getAsArray();require(rows&&rows->size()==40,"incomplete source oracle");
    MLIRContext context;context.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();Builder b(&context);
    unsigned cases=0,negatives=0;
    for(auto &value:*rows)for(bool explicitNull:{false,true})for(bool mapped:{false,true}) {
      auto *row=value.getAsObject();require(row,"invalid source case");
      auto root=parseSourceString<ModuleOp>("module { firrtl.circuit \"Defaults\" { firrtl.module @Defaults() {} } }",&context);
      require(bool(root),"fixture parse failed");auto circuit=*root->getOps<CircuitOp>().begin();
      unsigned bits=*row->getInteger("addr_bits"),capacity=*row->getInteger("capacity");
      circuit->setAttr("goldengate.fasedBaseCapacity",b.getI32IntegerAttr(capacity));
      NamedAttrList fields;
      fields.set("class",b.getStringAttr("firesim.lib.bridges.CompleteConfig"));
      fields.set("axi4Widths",b.getDictionaryAttr({b.getNamedAttr("addrBits",b.getI32IntegerAttr(bits)),
        b.getNamedAttr("dataBits",b.getI32IntegerAttr(64)),b.getNamedAttr("idBits",b.getI32IntegerAttr(4))}));
      if(*row->getString("edge")!="none") {
        NamedAttrList edge;
        edge.set("maxReadTransfer",b.getI32IntegerAttr(8));edge.set("maxWriteTransfer",b.getI32IntegerAttr(16));
        edge.set("address",b.getArrayAttr({b.getDictionaryAttr({b.getNamedAttr("base",b.getI64IntegerAttr(0)),
          b.getNamedAttr("mask",b.getI64IntegerAttr((uint64_t(1)<<bits)-1))})}));
        for(auto pair:{std::pair<StringRef,StringRef>{"id_reuse","idReuse"},{"max_flight","maxFlight"}}) {
          if(auto number=row->getInteger(pair.first))edge.set(pair.second,b.getI64IntegerAttr(*number));
          else if(explicitNull)edge.set(pair.second,b.getUnitAttr());
        }
        fields.set("axi4Edge",edge.getDictionary(&context));
      } else if(explicitNull)fields.set("axi4Edge",b.getUnitAttr());
      if(explicitNull)fields.set("memoryRegionName",b.getUnitAttr());
      auto key=fields.getDictionary(&context);
      auto annotation=b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("firesim.lib.bridgeutils.BridgeIOAnnotation")),
        b.getNamedAttr("widgetClass",b.getStringAttr("midas.models.FASEDMemoryTimingModel")),
        b.getNamedAttr("widgetConstructorKey",key)});
      circuit->setAttr("rawAnnotations",b.getArrayAttr({annotation}));
      if(mapped) {
        OpBuilder builder(&context);builder.setInsertionPointToEnd(circuit.getBodyBlock());
        auto engine=builder.create<FModuleOp>(circuit.getLoc(),b.getStringAttr("GGFASEDTokenEngine"),
          ConventionAttr::get(&context,Convention::Internal),ArrayRef<PortInfo>{});
        engine->setAttr("goldengate.bridgeConstructor",key);
      }
      auto before=dump(*root);auto original=key;
      auto g=goldengate::getFASEDGeometryFromConstructor(key,capacity);
      auto global=goldengate::getFASEDGeometry(circuit);
      goldengate::FASEDModelStage stage(0,1,false,false,"Before","After");auto local=stage.geometry(circuit);
      require(goldengate::validFASEDGeometry(g)&&g.readBeats==*row->getInteger("read_beats")&&
        g.writeBeats==*row->getInteger("write_beats")&&g.idReuse==*row->getInteger("read_per_id")&&
        goldengate::getFASEDEffectiveCapacity(circuit,g)==*row->getInteger("max_reads")&&
        global.readBeats==g.readBeats&&global.idReuse==g.idReuse&&global.maxFlight==g.maxFlight&&
        local.readBeats==g.readBeats&&local.idReuse==g.idReuse&&local.maxFlight==g.maxFlight,
        "source geometry or mapped/staged capacity defaults differ");
      unsigned limit=0,width=0;std::string error;
      require(succeeded(goldengate::getFASEDRequestLimitProfile(circuit,key,limit,width,error))&&
        limit==*row->getInteger("max_reads")&&width==llvm::Log2_64_Ceil(limit+1),
        "source request admission defaults differ");
      goldengate::HostMemoryAllocation allocation;
      require(succeeded(goldengate::getHostMemoryAllocation(circuit,std::max(12u,bits),allocation,error)),error);
      auto *sets=row->getArray("address");require(sets&&sets->size()==1,"unexpected original aperture");
      auto *set=(*sets)[0].getAsObject();uint64_t mask=std::stoull(set->getString("mask")->str());
      require(allocation.constructors.size()==1&&allocation.constructors[0]==original&&allocation.regions.size()==1&&
        allocation.regions[0].name=="FASEDMemoryTimingModel_0"&&allocation.regions[0].virtualBase==0&&
        allocation.regions[0].virtualBound==mask&&allocation.regions[0].requestedBytes==mask+1&&
        allocation.totalBytes==std::max(uint64_t(4096),mask+1)&&dump(*root)==before&&key==original,
        "source aperture/name differs or default resolution changed retained metadata");
      require(goldengate::getFASEDMemoryRegionName(key,3)=="FASEDMemoryTimingModel_3",
        "automatic memory name did not retain constructor ordinal");
      if(bits==32) {
        goldengate::HostMemoryAllocation rejected;rejected.totalBytes=123;
        require(failed(goldengate::getHostMemoryAllocation(circuit,30,rejected,error))&&
          rejected.totalBytes==123&&rejected.regions.empty()&&dump(*root)==before,
          "full default aperture was shrunk or capacity rejection partially published");++negatives;
      }
      for(Attribute bad:SmallVector<Attribute>{b.getBoolAttr(true),b.getStringAttr("invalid"),b.getArrayAttr({})}) {
        auto invalid=replace(key,"axi4Edge",bad);
        require(!goldengate::validFASEDGeometry(goldengate::getFASEDGeometryFromConstructor(invalid,capacity)),
          "malformed optional edge was treated as None");++negatives;
      }
      if(*row->getString("edge")=="flight-one")
        require(g.idReuse==capacity&&limit==1,"per-ID defaults were incorrectly capped by total maxFlight");
      ++cases;
    }
    // A legacy incomplete fixture is not a serialized CompleteConfig. Preserve
    // its original strict allocator and historical standalone geometry defaults.
    auto legacy=b.getDictionaryAttr({});auto g=goldengate::getFASEDGeometryFromConstructor(legacy);
    require(g.readBeats==8&&g.writeBeats==8&&g.idReuse==1&&g.maxFlight==10&&
      !goldengate::getFASEDEffectiveEdge(legacy)&&!goldengate::getFASEDMemoryRegionName(legacy,0),
      "classless fixture silently acquired source defaults");
    llvm::outs()<<"FASED optional edges: "<<cases<<" mapped/raw/null variants match40 original source cases; "
      <<negatives<<" malformed/capacity negatives; retained constructors and legacy fixtures preserved\n";
    return 0;
  }catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

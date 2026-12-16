// See LICENSE for license details.
#include "goldengate/CospikeBoundary.h"
#include "goldengate/CospikeConfig.h"
#include "goldengate/AnnotationClasses.h"
#include "goldengate/TargetUtils.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool ok, llvm::StringRef why) { if (!ok) throw std::runtime_error(why.str()); }
std::string dump(Operation *op) { std::string text; llvm::raw_string_ostream stream(text); op->print(stream); return text; }
FModuleOp named(CircuitOp circuit, llvm::StringRef name) {
  for (auto m : circuit.getOps<FModuleOp>()) if (m.getName() == name) return m;
  throw std::runtime_error("missing module");
}
OwningOpRef<ModuleOp> fixture(MLIRContext &ctx, unsigned bridges=1, unsigned retire=3, unsigned fault=0, bool hasWdata=true) {
  auto root=parseSourceString<ModuleOp>(R"(module { firrtl.circuit "CospikeInput" {
    firrtl.module @CospikeInput() {}
  } })",&ctx);
  require(bool(root),"fixture parse");auto circuit=*root->getOps<CircuitOp>().begin();
  (*circuit.getOps<FModuleOp>().begin()).erase();
  OpBuilder b(circuit.getBodyBlock(),circuit.getBodyBlock()->begin());
  auto str=[&](llvm::StringRef n,llvm::StringRef v){return b.getNamedAttr(n,b.getStringAttr(v));};
  auto dict=[&](std::initializer_list<NamedAttribute> entries){return b.getDictionaryAttr(entries);};
  auto widths=dict({b.getNamedAttr("retireWidth",b.getI64IntegerAttr(retire)),b.getNamedAttr("iaddrWidth",b.getI64IntegerAttr(40)),
    b.getNamedAttr("insnWidth",b.getI64IntegerAttr(32)),b.getNamedAttr("causeWidth",b.getI64IntegerAttr(64)),
    b.getNamedAttr("tvalWidth",b.getI64IntegerAttr(40)),b.getNamedAttr("wdataWidth",hasWdata?Attribute(b.getI64IntegerAttr(64)):Attribute(b.getUnitAttr()))});
  auto key=dict({str("class","firechip.bridgeinterfaces.CospikeBridgeParams"),b.getNamedAttr("widths",widths),
    b.getNamedAttr("hartid",b.getI64IntegerAttr(0)),b.getNamedAttr("cfg",dict({str("isa","rv64gc")}))});
  goldengate::CospikeConfig config;require(config.parse(key),"fixture constructor");
  auto uint=[&](unsigned w){return UIntType::get(&ctx,w,false);};
  SmallVector<PortInfo> ports{{b.getStringAttr("hostClock"),ClockType::get(&ctx),Direction::In},
    {b.getStringAttr(fault==10?"missingReset":"hostReset"),uint(1),Direction::In},
    {b.getStringAttr("otherClock"),ClockType::get(&ctx),Direction::In},
    {b.getStringAttr("other"),uint(8),Direction::Out}};
  SmallVector<Attribute> annotations;
  for(unsigned bridge=0;bridge<bridges;++bridge) {
    NamedAttrList mapping;
    for(unsigned j=0;j<config.names.size();++j) {
      auto name="token_"+std::to_string(bridge)+"_"+std::to_string(j);
      auto token=BundleType::get(&ctx,{{b.getStringAttr("ready"),!(fault==8&&j==0),uint(1)},
        {b.getStringAttr("valid"),false,uint(1)},{b.getStringAttr("bits"),false,uint(config.widths[j]+(fault==7&&j==0?1:0))}});
      ports.push_back({b.getStringAttr(name),token,fault==9&&j==0?Direction::In:Direction::Out});
      std::string global="cosim_"+std::to_string(bridge)+"_"+config.names[j];
      mapping.set(config.names[j],b.getStringAttr(global));
      std::string clock="~CospikeInput|CospikeInput>";
      clock+=fault==3?"other":fault==4&&j==1?"otherClock":"hostClock";
      if(fault==6&&bridge==1&&j==0)name="token_0_0";
      annotations.push_back(dict({str("class",goldengate::AnnotationClasses::ChannelConnection),str("globalName",global),
        b.getNamedAttr("channelInfo",dict({str("class",goldengate::AnnotationClasses::PipeChannel),b.getNamedAttr("latency",b.getI64IntegerAttr(fault==1&&j==0?2:1))})),
        str("clock",clock),b.getNamedAttr("sources",b.getArrayAttr({b.getStringAttr("~CospikeInput|CospikeInput>"+name+(fault==2&&j==0?".valid":".bits"))}))}));
    }
    if(fault==5)mapping.erase(config.names.front());
    annotations.push_back(dict({str("class",goldengate::AnnotationClasses::BridgeIO),
      str("widgetClass","firechip.goldengateimplementations.CospikeBridgeModule"),
      str("target","~CospikeInput|CospikeInput>cosim"),b.getNamedAttr("widgetConstructorKey",key),
      b.getNamedAttr("channelMapping",mapping.getDictionary(&ctx))}));
  }
  if(fault==11)ports.push_back({b.getStringAttr("cospike_stream"),uint(1),Direction::Out});
  auto module=b.create<FModuleOp>(circuit.getLoc(),b.getStringAttr("CospikeInput"),ConventionAttr::get(&ctx,Convention::Internal),ports);
  b.setInsertionPointToStart(module.getBodyBlock());
  b.create<StrictConnectOp>(circuit.getLoc(),module.getArgument(3),b.create<ConstantOp>(circuit.getLoc(),uint(8),APInt(8,42)));
  b.setInsertionPointToEnd(circuit.getBodyBlock());
  if(fault==12)b.create<FModuleOp>(circuit.getLoc(),b.getStringAttr("GGCospikeTokenEngine"),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});
  annotations.push_back(dict({str("class","test.Nested"),b.getNamedAttr("values",b.getArrayAttr({dict({str("copied","~CospikeInput|CospikeInput>other"),str("consumed","~CospikeInput|CospikeInput>token_0_0.bits")})}))}));
  circuit->setAttr("rawAnnotations",b.getArrayAttr(annotations));
  require(succeeded(verify(*root)),"invalid fixture");return root;
}
void positive(MLIRContext &ctx,unsigned bridges,unsigned retire,bool hasWdata=true) {
  auto root=fixture(ctx,bridges,retire,0,hasWdata);auto circuit=*root->getOps<CircuitOp>().begin();
  auto inner=named(circuit,"CospikeInput");auto before=dump(inner.getOperation());
  auto original=circuit->getAttrOfType<ArrayAttr>("rawAnnotations");std::string error;
  require(succeeded(goldengate::attachCospikeTokenEngines(circuit,"CospikeInput","GGCospikeTokenWrapper",error)),error);
  require(succeeded(verify(*root)),"invalid attached Cospike IR");
  require(dump(inner.getOperation())==before,"original target boundary changed");
  auto wrapper=named(circuit,"GGCospikeTokenWrapper");
  require(wrapper.getNumPorts()==4+bridges,"consumed tokens leaked or copied ports lost");
  auto annotations=circuit->getAttrOfType<ArrayAttr>("rawAnnotations");require(annotations.size()==original.size(),"annotation count changed");
  unsigned bridgeCount=0,channels=0;
  for(auto a:annotations) {
    auto row=cast<DictionaryAttr>(a);auto cls=row.getAs<StringAttr>("class");
    if(cls==goldengate::AnnotationClasses::BridgeIO) {
      auto target=goldengate::resolveAnnotationTarget(circuit,row.getAs<StringAttr>("target").getValue(),error);
      require(target&&target->port&&target->module.getModuleName().starts_with("GGCospikeTokenEngine"),"bridge identity missing");
      ++bridgeCount;
    } else if(cls==goldengate::AnnotationClasses::ChannelConnection) {
      auto sources=row.getAs<ArrayAttr>("sources"),sinks=row.getAs<ArrayAttr>("sinks");
      require(sources.size()==1&&sinks.size()==1,"channel endpoint closure differs");
      auto source=goldengate::resolveAnnotationTarget(circuit,cast<StringAttr>(sources[0]).getValue(),error);
      auto sink=goldengate::resolveAnnotationTarget(circuit,cast<StringAttr>(sinks[0]).getValue(),error);
      require(source&&source->module==inner&&sink&&sink->module.getModuleName().starts_with("GGCospikeTokenEngine"),"consumed channel identity lost");
      require(goldengate::isScalarClockAnnotationTarget(circuit,row.getAs<StringAttr>("clock").getValue()),"channel clock identity lost");
      ++channels;
    }
  }
  require(bridgeCount==bridges&&channels==bridges*(retire*(hasWdata?9:8)+2),"constructor/channel count changed");
  auto nested=cast<DictionaryAttr>(cast<ArrayAttr>(cast<DictionaryAttr>(annotations[annotations.size()-1]).get("values"))[0]);
  require(nested.getAs<StringAttr>("copied")=="~GGCospikeTokenWrapper|GGCospikeTokenWrapper>other"&&
    nested.getAs<StringAttr>("consumed")=="~GGCospikeTokenWrapper|CospikeInput>token_0_0.bits","nested target transfer differs");
}
}
int main() {
  try {
    MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();
    positive(ctx,1,3);positive(ctx,2,5);positive(ctx,3,9);positive(ctx,2,5,false);
    for(unsigned fault=1;fault<=12;++fault) {
      auto root=fixture(ctx,fault==6?2:1,3,fault);auto circuit=*root->getOps<CircuitOp>().begin();
      auto before=dump(root->getOperation());std::string error;
      require(failed(goldengate::attachCospikeTokenEngines(circuit,"CospikeInput","GGCospikeTokenWrapper",error)),"bad boundary accepted");
      require(before==dump(root->getOperation()),"boundary rejection mutated original IR");
    }
    llvm::outs()<<"PASS four Cospike boundary/optional-data cases and twelve atomic protocol/clock/identity rejections\n";
    return 0;
  }catch(const std::exception &error){llvm::errs()<<"FAIL "<<error.what()<<'\n';return 1;}
}

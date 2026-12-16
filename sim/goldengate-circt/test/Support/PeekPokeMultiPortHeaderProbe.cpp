// See LICENSE for license details.
// Validate publication against the actual pre-normalization production graph.
#include "goldengate/PeekPokeHeader.h"
#include "goldengate/AnnotationClasses.h"
#include "goldengate/FIRRTLModuleEquivalence.h"
#include "../../lib/Support/FIRRTLDriverRoutes.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/FormatVariadic.h"
#include "llvm/Support/raw_ostream.h"
#include <stdexcept>
using namespace mlir;using namespace circt::firrtl;
static void check(bool value,const std::string &why){if(!value)throw std::runtime_error(why);}
static std::string dump(Operation *op){std::string s;llvm::raw_string_ostream out(s);op->print(out,OpPrintingFlags().useLocalScope().assumeVerified());return s;}
int main(int argc,char **argv) {try {
  check(argc==3,"usage production.mlir proof.json");
  MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();OpBuilder b(&ctx);
  auto root=parseSourceFile<ModuleOp>(argv[1],&ctx);check(bool(root),"parse actual production graph");
  auto circuit=*root->getOps<CircuitOp>().begin();std::string error;
  check(circuit.getName()=="F1Shim","expected complete CPU physical boundary");
  OwningOpRef<CircuitOp> positive(cast<CircuitOp>(circuit->clone()));
  check(succeeded(goldengate::preparePeekPokeHeader(*positive,error)),error);
  goldengate::detail::DriverRoutes original(circuit),published(*positive);
  unsigned preserved=0;
  for(auto m:circuit.getOps<FModuleOp>()) {
    check(goldengate::haveEquivalentFIRRTLModuleDefinitions(published.find(m.getName()),m),"header changed hardware");++preserved;
  }
  auto beforeRows=circuit->getAttrOfType<ArrayAttr>("rawAnnotations"),afterRows=positive->getOperation()->getAttrOfType<ArrayAttr>("rawAnnotations");
  check(beforeRows.size()==afterRows.size(),"header changed annotation count");unsigned outputChanges=0;
  for(auto [i,a]:llvm::enumerate(beforeRows))if(a!=afterRows[i]) {
    auto row=dyn_cast<DictionaryAttr>(afterRows[i]);
    check(row&&row.getAs<StringAttr>("fileSuffix")==".const.h"&&row.getAs<BoolAttr>("goldengate.peekPokeHeader").getValue(),"header modified non-output metadata");++outputChanges;
  }
  check(outputChanges==1,"header did not append exactly one output");
  const StringRef names[]{"GGPeekPokeCycleEngine","GGPeekPokeMMIOBank","GGPeekPokeStepQueue","GGPeekPokeMCRFile"};
  llvm::json::Array rejected;
  for(unsigned mode=0;mode<28;++mode) {
    OwningOpRef<CircuitOp> copy(cast<CircuitOp>(circuit->clone()));auto c=*copy;
    goldengate::detail::DriverRoutes routes(c);bool changed=false;
    if(mode<4) {
      auto owner=routes.find(names[mode]);
      for(auto wire:owner.getOps<StrictConnectOp>()) {
        auto type=dyn_cast<UIntType>(wire.getSrc().getType());if(!type||!type.getWidth())continue;
        b.setInsertionPoint(wire);wire->setOperand(1,b.create<ConstantOp>(wire.getLoc(),type,llvm::APInt(*type.getWidth(),0)));changed=true;break;
      }
    }
    if(mode>=4&&mode<16) {
      unsigned item=(mode-4)%8,which=item/2,lane=item%2;
      SmallVector<InstanceOp> path;check(routes.path(routes.find(names[which]),path)&&!path.empty(),"missing original live path");
      auto instance=path.back();auto owner=instance->getParentOfType<FModuleOp>();
      for(auto wire:owner.getOps<StrictConnectOp>())if(wire.getDest()==instance.getResult(lane)) {
        if(mode<12)wire.erase();else {b.setInsertionPoint(wire);b.clone(*wire.getOperation());}
        changed=true;break;
      }
    }
    if(mode==16) {
      auto owner=routes.find("GGPeekPokeCycleWrapper");
      for(auto wire:owner.getOps<ConnectOp>()) {
        auto dest=wire.getDest().getDefiningOp<SubfieldOp>(),src=wire.getSrc().getDefiningOp<SubfieldOp>();
        if(!dest&&!src)continue;wire.erase();changed=true;break;
      }
    }
    if(mode==17) {
      auto owner=routes.find("GGPeekPokeMMIOWrapper");
      for(auto wire:owner.getOps<ConnectOp>()) {
        auto result=dyn_cast<OpResult>(wire.getDest());auto instance=result?dyn_cast<InstanceOp>(result.getOwner()):InstanceOp{};
        if(instance&&instance.getModuleName()=="GGPeekPokeMMIOBank"&&result.getResultNumber()==2){wire.erase();changed=true;break;}
      }
    }
    if(mode==18) {
      SmallVector<InstanceOp> path;check(routes.path(routes.find(names[3]),path)&&!path.empty(),"adapter path");
      auto instance=path.back();auto owner=instance->getParentOfType<FModuleOp>();
      for(auto wire:owner.getOps<ConnectOp>())if(wire.getDest()==instance.getResult(3)){wire.erase();changed=true;break;}
    }
    if(mode==19) {
      auto writes=routes.find("GGControlWidgetWriteWrapper");
      for(auto wire:writes.getOps<ConnectOp>()) {
        auto ref=getFieldRefFromValue(wire.getSrc());auto argument=dyn_cast<BlockArgument>(ref.getValue());
        if(argument&&writes.getPortName(argument.getArgNumber())=="peekPokeBridge_ctrl"){wire.erase();changed=true;break;}
      }
    }
    if(mode>=20&&mode<=25) {
      auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(raw.begin(),raw.end());StringAttr global;
      for(auto &a:rows)if(auto row=dyn_cast<DictionaryAttr>(a);row&&row.getAs<StringAttr>("class")==goldengate::AnnotationClasses::BridgeIO&&
          row.getAs<StringAttr>("widgetClass")=="midas.widgets.PeekPokeBridgeModule") {
        auto mapping=row.getAs<DictionaryAttr>("channelMapping");global=cast<StringAttr>(mapping.begin()->getValue());NamedAttrList altered(row);
        if(mode==20) {NamedAttrList key(row.getAs<DictionaryAttr>("widgetConstructorKey"));key.set("maxChannelDecoupling",b.getI64IntegerAttr(17));altered.set("widgetConstructorKey",key.getDictionary(&ctx));changed=true;}
        if(mode==23) {NamedAttrList map(mapping);map.set(mapping.begin()->getName(),b.getStringAttr("nonexistent-channel"));altered.set("channelMapping",map.getDictionary(&ctx));changed=true;}
        if(mode==25) {altered.set("target",b.getStringAttr("~F1Shim|GGPeekPokeCycleEngine>control"));changed=true;}
        a=altered.getDictionary(&ctx);
      }
      for(auto &a:rows)if(auto row=dyn_cast<DictionaryAttr>(a);row&&row.getAs<StringAttr>("class")==goldengate::AnnotationClasses::ChannelConnection&&
          (mode==22||row.getAs<StringAttr>("globalName")==global)) {
        NamedAttrList altered(row);
        if(mode==21) {altered.erase("clock");changed=true;}
        if(mode==22) {altered.set("clock",b.getStringAttr("~F1Shim|GGPeekPokeCycleEngine>reset"));changed=true;}
        if(mode==24) {auto endpoints=row.getAs<ArrayAttr>("sources");auto s=cast<StringAttr>(endpoints[0]).getValue();check(s.ends_with(".bits"),"source payload spelling");altered.set("sources",b.getArrayAttr({b.getStringAttr(s.drop_back(5).str()+".valid")}));changed=true;}
        a=altered.getDictionary(&ctx);
      }
      c->setAttr("rawAnnotations",b.getArrayAttr(rows));
    }
    if(mode==26) {
      auto bank=routes.find(names[1]);auto regs=bank->getAttrOfType<ArrayAttr>("goldengate.mmioRegisters");SmallVector<Attribute> out(regs.begin(),regs.end());
      NamedAttrList row(cast<DictionaryAttr>(out[5]));row.set("offset",b.getI32IntegerAttr(24));out[5]=row.getDictionary(&ctx);bank->setAttr("goldengate.mmioRegisters",b.getArrayAttr(out));changed=true;
    }
    if(mode==27) {
      auto top=routes.find(c.getName());b.setInsertionPointToEnd(top.getBodyBlock());b.create<InstanceOp>(top.getLoc(),routes.find(names[0]),"duplicatePeekPoke");changed=true;
    }
    check(changed,"mutation did not change graph: "+std::to_string(mode));
    auto before=dump(c);error.clear();
    check(failed(goldengate::preparePeekPokeHeader(c,error)),"accepted mutation "+std::to_string(mode));
    check(!error.empty()&&dump(c)==before,"failed header mutated graph: "+std::to_string(mode));
    rejected.push_back(llvm::json::Object{{"mutation",mode},{"reason",error}});
    llvm::outs()<<"PeekPoke actual publication mutation "<<mode<<" rejected\n";llvm::outs().flush();
  }
  std::error_code ec;llvm::raw_fd_ostream out(argv[2],ec);check(!ec,"proof output");
  out<<llvm::formatv("{0:2}",llvm::json::Value(llvm::json::Object{{"passed",true},{"publicationCases",1},
      {"moduleBodiesPreserved",preserved},{"atomicNegatives",28},{"reasons",std::move(rejected)}}))<<'\n';
  llvm::outs()<<"PeekPoke actual complete publication and 28 atomic rejections passed\n";return 0;
}catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}}

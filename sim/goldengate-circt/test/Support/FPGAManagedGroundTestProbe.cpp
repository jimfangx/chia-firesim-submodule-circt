#include "goldengate/FPGAManagedDriverHeader.h"
#include "goldengate/RetainedAnnotationLiterals.h"
#include "goldengate/AnnotationClasses.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/FormatVariadic.h"
#include "llvm/Support/raw_ostream.h"
#include <map>
#include <set>
#include <stdexcept>
using namespace mlir;using namespace circt::firrtl;
static void check(bool x,const std::string &s){if(!x)throw std::runtime_error(s);}
static FModuleOp find(CircuitOp c,StringRef n){for(auto m:c.getOps<FModuleOp>())if(m.getName()==n)return m;return {};}
static std::string dump(Operation *op){std::string s;llvm::raw_string_ostream out(s);op->print(out,OpPrintingFlags().useLocalScope().assumeVerified());return s;}
static std::pair<FModuleOp,FModuleOp> owners(CircuitOp c){FModuleOp control,engine;for(auto m:c.getOps<FModuleOp>()){if(m->hasAttr("goldengate.fpgaManagedControlRouting"))control=m;if(m->hasAttr("goldengate.fpgaManagedStreamEngine"))engine=m;}return {control,engine};}
int main(int argc,char **argv){try{
 check(argc==3,"usage production.mlir proof.json");MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();OpBuilder b(&ctx);auto root=parseSourceFile<ModuleOp>(argv[1],&ctx);check(bool(root),"parse production graph");auto c=*root->getOps<CircuitOp>().begin();auto fpga=find(c,"FPGATop"),vitis=find(c,"VitisShim");check(bool(fpga)&&bool(vitis),"actual complete production shells required");
 std::string boundary;for(auto instance:fpga.getOps<InstanceOp>())if(instance.getName()=="sim"){check(boundary.empty(),"ambiguous platform source");boundary=instance.getModuleName().str();}check(!boundary.empty(),"missing real pre-shell boundary");
 vitis.erase();fpga.erase();auto old="~"+c.getName().str(),next="~"+boundary;
 std::function<Attribute(Attribute)> retarget=[&](Attribute attr)->Attribute{
  if(auto s=dyn_cast<StringAttr>(attr)){auto v=s.getValue();if(v==old)return b.getStringAttr(next);if(v.consume_front(old+"|"))return b.getStringAttr(next+"|"+v.str());return attr;}
  if(auto a=dyn_cast<ArrayAttr>(attr)){SmallVector<Attribute> out;for(auto v:a)out.push_back(retarget(v));return b.getArrayAttr(out);}
  if(auto d=dyn_cast<DictionaryAttr>(attr)){NamedAttrList out;for(auto v:d)out.set(v.getName(),goldengate::isRetainedAnnotationLiteral(v.getName().getValue())?v.getValue():retarget(v.getValue()));return out.getDictionary(&ctx);}return attr;};
 SmallVector<Attribute> rows;const std::set<std::string> owned{".const.h",".const.vh",".partition.const.h",".peer2peer.const.yaml"};
 for(auto attr:c->getAttrOfType<ArrayAttr>("rawAnnotations")){
  auto d=dyn_cast<DictionaryAttr>(attr);auto suffix=d?d.getAs<StringAttr>("fileSuffix"):StringAttr{};if(suffix&&owned.count(suffix.getValue().str()))continue;
  auto cls=d?d.getAs<StringAttr>("class"):StringAttr{};
  if(cls==goldengate::AnnotationClasses::HostClock||cls==goldengate::AnnotationClasses::HostReset) {
   bool clock=cls==goldengate::AnnotationClasses::HostClock;
   check(d.getAs<StringAttr>("target").getValue()==old+"|FPGATop>"+(clock?"clock":"reset"),"unexpected actual physical host identity");
   NamedAttrList restored(d);restored.set("target",b.getStringAttr(next+"|"+boundary+">"+(clock?"hostClock":"hostReset")));rows.push_back(restored.getDictionary(&ctx));continue;
  }
  auto target=d?d.getAs<StringAttr>("target"):StringAttr{};if(target&&(target.getValue().contains("|FPGATop>")||target.getValue().contains("|VitisShim>")))continue;
  rows.push_back(retarget(attr));
 }
 c.setName(boundary);c->setAttr("rawAnnotations",b.getArrayAttr(rows));check(succeeded(verify(c)),"restored pre-shell graph invalid");

 std::map<std::string,std::string> hardware;for(auto m:c.getOps<FModuleOp>())hardware[m.getName().str()]=dump(m);
 auto isGround=[&](DictionaryAttr row){auto cls=row?row.getAs<StringAttr>("widgetClass"):StringAttr{};return cls&&cls=="firechip.goldengateimplementations.GroundTestBridgeModule";};
 std::string error;OwningOpRef<CircuitOp> positive(cast<CircuitOp>(c->clone()));auto [control,engine]=owners(*positive);
 check(succeeded(goldengate::prepareFPGAManagedDriverHeaders(*positive,boundary,control,engine,"~Literal|Original>GroundTest",error)),error);
 for(auto m:positive->getOps<FModuleOp>())check(hardware.at(m.getName().str())==dump(m),"publication changed hardware");
 DictionaryAttr published;
 for(auto a:positive->getOperation()->getAttrOfType<ArrayAttr>("rawAnnotations"))if(auto row=dyn_cast<DictionaryAttr>(a))if(auto suffix=row.getAs<StringAttr>("fileSuffix");suffix&&suffix==".const.h")published=row;
 auto meta=published?published.getAs<DictionaryAttr>("goldengate.fpgaManagedDriverHeader"):DictionaryAttr{};
 auto driverless=meta?meta.getAs<ArrayAttr>("driverlessWidgets"):ArrayAttr{};
 check(driverless&&driverless.size()==1&&driverless[0]==b.getStringAttr("GroundTestBridgeModule_0"),"missing source-proven driverless widget identity");
 check(meta.getAs<StringAttr>("name")=="~Literal|Original>GroundTest","lost literal original target identity");
 unsigned negatives=0;llvm::json::Array reasons;
 for(unsigned mode=0;mode<12;++mode) {
  llvm::outs()<<"GroundTest publication mutation "<<mode<<"\n";llvm::outs().flush();
  OwningOpRef<CircuitOp> copy(cast<CircuitOp>(c->clone()));auto cc=*copy;auto [ctrl,eng]=owners(cc);auto bank=find(cc,"GGGroundTestBridge"),adapter=find(cc,"GGGroundTestMCRFile");bool changed=false;
  if(mode==0||mode==1||mode==2||mode==6) {
   auto owner=mode==6?adapter:bank;
   for(auto wire:owner.getOps<StrictConnectOp>()) {
    auto sub=wire.getDest().getDefiningOp<SubfieldOp>();
    bool selected=mode==0?bool(wire.getDest().getDefiningOp<RegResetOp>()):mode==1?bool(wire.getDest().getDefiningOp<RegOp>()):mode==2?bool(sub)&&sub.getFieldName()=="ready":bool(wire.getSrc().getDefiningOp<ConstantOp>());
    auto type=dyn_cast<UIntType>(wire.getSrc().getType());if(!selected||!type||!type.getWidth())continue;
    b.setInsertionPoint(wire);wire->setOperand(1,b.create<ConstantOp>(wire.getLoc(),type,APInt(*type.getWidth(),mode==6?1:0)));changed=true;break;
   }
  }
  if(mode==3){auto regs=bank->getAttrOfType<ArrayAttr>("goldengate.mmioRegisters");NamedAttrList row(cast<DictionaryAttr>(regs[0]));row.set("writeable",b.getBoolAttr(false));bank->setAttr("goldengate.mmioRegisters",b.getArrayAttr({row.getDictionary(&ctx)}));changed=true;}
  if(mode==4||mode==11)cc.walk([&](InstanceOp instance){if(changed||instance.getModuleName()!=bank.getName())return;auto parent=instance->getParentOfType<FModuleOp>();
   if(mode==4)for(auto wire:parent.getOps<StrictConnectOp>())if(wire.getDest()==instance.getResult(1)){b.setInsertionPoint(wire);wire->setOperand(1,b.create<ConstantOp>(wire.getLoc(),UIntType::get(&ctx,1),APInt(1,0)));changed=true;break;}
   if(mode==11){b.setInsertionPointToEnd(parent.getBodyBlock());Value v=b.create<SubfieldOp>(parent.getLoc(),instance.getResult(2),"success");v=b.create<SubfieldOp>(parent.getLoc(),v,"bits");b.create<StrictConnectOp>(parent.getLoc(),v,b.create<ConstantOp>(parent.getLoc(),UIntType::get(&ctx,1),APInt(1,0)));changed=true;}
  });
  if(mode==5){auto top=find(cc,boundary);b.setInsertionPointToEnd(top.getBodyBlock());b.create<InstanceOp>(top.getLoc(),bank,"duplicateGroundTest");changed=true;}
  if(mode>=7&&mode<=10) {
   auto a=cc->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(a.begin(),a.end());StringAttr global;
   for(auto &attr:rows)if(auto row=dyn_cast<DictionaryAttr>(attr);isGround(row)){
    global=row.getAs<DictionaryAttr>("channelMapping").getAs<StringAttr>("success");
    if(mode==10){NamedAttrList altered(row);altered.set("widgetConstructorKey",b.getDictionaryAttr({}));attr=altered.getDictionary(&ctx);changed=true;}
   }
   for(auto &attr:rows)if(auto row=dyn_cast<DictionaryAttr>(attr);global&&row&&row.getAs<StringAttr>("globalName")==global){NamedAttrList altered(row);
    if(mode==7){NamedAttrList info(row.getAs<DictionaryAttr>("channelInfo"));info.set("latency",b.getI32IntegerAttr(0));altered.set("channelInfo",info.getDictionary(&ctx));changed=true;}
    if(mode==8||mode==9){auto side=mode==8?"sources":"sinks";auto original=cast<StringAttr>(row.getAs<ArrayAttr>(side)[0]).getValue();check(original.ends_with(".bits"),"unexpected success field");altered.set(side,b.getArrayAttr({b.getStringAttr(original.drop_back(5).str()+".valid")}));changed=true;}
    attr=altered.getDictionary(&ctx);
   }
   cc->setAttr("rawAnnotations",b.getArrayAttr(rows));
  }
  check(changed,"GroundTest mutation did not change its graph");auto before=dump(cc);error.clear();check(failed(goldengate::prepareFPGAManagedDriverHeaders(cc,boundary,ctrl,eng,"Target",error)),"accepted GroundTest publication mutation "+std::to_string(mode));check(dump(cc)==before,"failed GroundTest publication modified its input");reasons.push_back(llvm::json::Object{{"mutation",mode},{"reason",error}});++negatives;
 }
 std::error_code ec;llvm::raw_fd_ostream out(argv[2],ec);check(!ec,"proof output");out<<llvm::formatv("{0:2}",llvm::json::Value(llvm::json::Object{{"passed",true},{"driverlessWidgets",1},{"publicationCases",1},{"atomicNegatives",negatives},{"moduleBodiesPreserved",int64_t(hardware.size())},{"reasons",std::move(reasons)}}))<<'\n';llvm::outs()<<"GroundTest complete native publication and "<<negatives<<" atomic rejections passed\n";
}catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}}

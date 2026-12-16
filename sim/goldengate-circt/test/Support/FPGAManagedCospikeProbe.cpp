// See LICENSE for license details.
// Component fixtures extend an existing complete ECC post-FAME boundary with
// source-shaped Cospike trace channels. These are host-composition tests, not
// original Chipyard target matrix cells or runtime cosimulation results.
#include "goldengate/CospikeConfig.h"
#include "goldengate/CospikeControl.h"
#include "goldengate/FPGAManagedBridgeCatalog.h"
#include "goldengate/FPGAManagedCospikeHeader.h"
#include "goldengate/FPGAManagedDriverHeader.h"
#include "goldengate/FPGAManagedControl.h"
#include "goldengate/VitisSimulator.h"
#include "goldengate/RetainedAnnotationLiterals.h"
#include "goldengate/AnnotationClasses.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/FormatVariadic.h"
#include "llvm/Support/Signals.h"
#include "llvm/Support/raw_ostream.h"
#include <map>
#include <set>
#include <stdexcept>
using namespace mlir;using namespace circt::firrtl;
static void check(bool ok,const std::string &why){if(!ok)throw std::runtime_error(why);}
static FModuleOp find(CircuitOp c,StringRef name){for(auto m:c.getOps<FModuleOp>())if(m.getName()==name)return m;return {};}
static std::string dump(Operation *op){std::string s;llvm::raw_string_ostream out(s);op->print(out,OpPrintingFlags().useLocalScope().assumeVerified());return s;}
static std::pair<FModuleOp,FModuleOp> owners(CircuitOp c){FModuleOp control,engine;for(auto m:c.getOps<FModuleOp>()){if(m->hasAttr("goldengate.fpgaManagedControlRouting"))control=m;if(m->hasAttr("goldengate.fpgaManagedStreamEngine"))engine=m;}return {control,engine};}
static unsigned occurrences(StringRef text,StringRef needle){unsigned count=0;while(true){auto i=text.find(needle);if(i==StringRef::npos)return count;text=text.drop_front(i+needle.size());++count;}}
static void appendCospike(CircuitOp c,unsigned count){
  auto *ctx=c.getContext();OpBuilder b(ctx);auto top=find(c,c.getName());check(bool(top),"missing original post-FAME root");
  auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(raw.begin(),raw.end());
  auto integer=[&](StringRef n,int64_t v){return b.getNamedAttr(n,b.getI64IntegerAttr(v));};
  auto string=[&](StringRef n,StringRef v){return b.getNamedAttr(n,b.getStringAttr(v));};
  auto u=[&](unsigned w){return UIntType::get(ctx,w);};
  for(unsigned ordinal=0;ordinal<count;++ordinal){
    auto widths=b.getDictionaryAttr({integer("retireWidth",3),integer("iaddrWidth",40),integer("insnWidth",32),integer("wdataWidth",64),integer("causeWidth",64),integer("tvalWidth",40)});
    auto cfg=b.getDictionaryAttr({string("isa","rv64gc"),string("priv","MSU"),integer("pmpregions",8),integer("maxpglevels",3),integer("nharts",count),integer("mem0_base",0),integer("mem0_size",0),string("bootrom","0"),b.getNamedAttr("has_dtm",b.getBoolAttr(false))});
    auto key=b.getDictionaryAttr({string("class","firechip.bridgeinterfaces.CospikeBridgeParams"),integer("hartid",ordinal),b.getNamedAttr("widths",widths),b.getNamedAttr("cfg",cfg)});
    goldengate::CospikeConfig config;check(config.parse(key),"fixture constructor");NamedAttrList mapping;
    for(auto [i,name]:llvm::enumerate(config.names)){
      auto port="cospike_"+std::to_string(ordinal)+"_"+std::to_string(i),global="fixture_cosim_"+std::to_string(ordinal)+"_"+name;
      auto token=BundleType::get(ctx,{{b.getStringAttr("ready"),true,u(1)},{b.getStringAttr("valid"),false,u(1)},{b.getStringAttr("bits"),false,u(config.widths[i])}});
      unsigned index=top.getNumPorts();top.insertPorts({{index,{b.getStringAttr(port),token,Direction::Out}}});
      b.setInsertionPointToEnd(top.getBodyBlock());auto valid=b.create<SubfieldOp>(c.getLoc(),top.getArgument(index),"valid"),bits=b.create<SubfieldOp>(c.getLoc(),top.getArgument(index),"bits");
      b.create<StrictConnectOp>(c.getLoc(),valid,b.create<ConstantOp>(c.getLoc(),u(1),APInt(1,1)));
      b.create<StrictConnectOp>(c.getLoc(),bits,b.create<ConstantOp>(c.getLoc(),u(config.widths[i]),APInt(config.widths[i],0)));
      auto target="~"+c.getName().str()+"|"+top.getName().str()+">";mapping.set(name,b.getStringAttr(global));
      rows.push_back(b.getDictionaryAttr({string("class",goldengate::AnnotationClasses::ChannelConnection),string("globalName",global),string("clock",target+"hostClock"),b.getNamedAttr("channelInfo",b.getDictionaryAttr({string("class",goldengate::AnnotationClasses::PipeChannel),integer("latency",1)})),b.getNamedAttr("sources",b.getArrayAttr({b.getStringAttr(target+port+".bits")}))}));
    }
    rows.push_back(b.getDictionaryAttr({string("class",goldengate::AnnotationClasses::BridgeIO),string("widgetClass","firechip.goldengateimplementations.CospikeBridgeModule"),string("target","~"+c.getName().str()+"|"+top.getName().str()+">fixtureCosim"),b.getNamedAttr("widgetConstructorKey",key),b.getNamedAttr("channelMapping",mapping.getDictionary(ctx))}));
  }
  if(count==2){
    auto firstPrint=llvm::find_if(rows,[&](Attribute a){auto row=cast<DictionaryAttr>(a);auto widget=row.getAs<StringAttr>("widgetClass");return widget&&widget==goldengate::AnnotationClasses::PrintBridgeModule;});
    auto firstCospike=llvm::find_if(rows,[&](Attribute a){auto row=cast<DictionaryAttr>(a);auto widget=row.getAs<StringAttr>("widgetClass");return widget&&widget=="firechip.goldengateimplementations.CospikeBridgeModule";});
    check(firstPrint!=rows.end()&&firstCospike!=rows.end()&&firstPrint<firstCospike,"real Print/Cospike fixture order");
    auto bridge=*firstCospike;auto position=firstPrint-rows.begin();rows.erase(firstCospike);rows.insert(rows.begin()+position,bridge);
  }
  c->setAttr("rawAnnotations",b.getArrayAttr(rows));
}
static void restore(CircuitOp c){
  auto fpga=find(c,"FPGATop"),vitis=find(c,"VitisShim");check(bool(fpga)&&bool(vitis),"complete physical fixture shells missing");
  std::string boundary;for(auto i:fpga.getOps<InstanceOp>())if(i.getName()=="sim")boundary=i.getModuleName().str();check(!boundary.empty(),"missing actual pre-shell boundary");
  auto old="~"+c.getName().str(),next="~"+boundary;OpBuilder b(c.getContext());vitis.erase();fpga.erase();
  std::function<Attribute(Attribute)> retarget=[&](Attribute a)->Attribute{
    if(auto s=dyn_cast<StringAttr>(a)){auto v=s.getValue();
      if(v==old+"|FPGATop>clock")return b.getStringAttr(next+"|"+boundary+">hostClock");
      if(v==old+"|FPGATop>reset")return b.getStringAttr(next+"|"+boundary+">hostReset");
      if(v==old)return b.getStringAttr(next);if(v.consume_front(old+"|"))return b.getStringAttr(next+"|"+v.str());return a;}
    if(auto arr=dyn_cast<ArrayAttr>(a)){SmallVector<Attribute> r;for(auto v:arr)r.push_back(retarget(v));return b.getArrayAttr(r);}
    if(auto d=dyn_cast<DictionaryAttr>(a)){NamedAttrList r;for(auto v:d)r.set(v.getName(),goldengate::isRetainedAnnotationLiteral(v.getName().getValue())?v.getValue():retarget(v.getValue()));return r.getDictionary(c.getContext());}return a;
  };
  SmallVector<Attribute> rows;std::set<std::string> owned{".const.h",".const.vh",".partition.const.h",".peer2peer.const.yaml"};
  for(auto a:c->getAttrOfType<ArrayAttr>("rawAnnotations")){
    auto d=cast<DictionaryAttr>(a);auto suffix=d.getAs<StringAttr>("fileSuffix");if(suffix&&owned.count(suffix.getValue().str()))continue;
    auto cls=d.getAs<StringAttr>("class");
    if(cls==goldengate::AnnotationClasses::HostClock||cls==goldengate::AnnotationClasses::HostReset){bool clock=cls==goldengate::AnnotationClasses::HostClock;NamedAttrList r(d);r.set("target",b.getStringAttr(next+"|"+boundary+">"+(clock?"hostClock":"hostReset")));rows.push_back(r.getDictionary(c.getContext()));continue;}
    auto target=d.getAs<StringAttr>("target");if(target&&(target.getValue().contains("|FPGATop>")||target.getValue().contains("|VitisShim>")))continue;
    rows.push_back(retarget(a));
  }
  c.setName(boundary);c->setAttr("rawAnnotations",b.getArrayAttr(rows));check(succeeded(verify(c)),"restored fixture invalid");
}
int main(int argc,char **argv){llvm::sys::PrintStackTraceOnErrorSignal(argv[0]);try{
 check(argc==3,"usage original-post-FAME-ECC.mlir proof.json");MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();OpBuilder b(&ctx);llvm::json::Array reasons;unsigned negatives=0,positives=0;
 for(unsigned count:{1u,2u}){
  auto root=parseSourceFile<ModuleOp>(argv[1],&ctx);check(bool(root),"original ECC source parse");auto c=*root->getOps<CircuitOp>().begin();appendCospike(c,count);check(succeeded(verify(*root)),"extended component fixture invalid");
  std::map<std::string,std::string> original;for(auto m:c.getOps<FModuleOp>())original[m.getName().str()]=dump(m);
  std::string error;check(succeeded(goldengate::assembleVitisSimulator(c,"CospikeComponentFixture",error)),error);check(succeeded(verify(*root)),"complete Vitis fixture invalid");
  for(auto &[name,body]:original)check(find(c,name)&&dump(find(c,name))==body,"composition changed original module "+name);
  restore(c);auto [control,transport]=owners(c);std::string fragment;
  auto before=dump(c);check(succeeded(goldengate::prepareFPGAManagedCospikeHeader(c,control,transport,fragment,error)),error);check(dump(c)==before&&occurrences(fragment,"new cospike_t(")==count,"raw FPGA Cospike ABI or read-only emission differs");
  FModuleOp source;for(auto m:c.getOps<FModuleOp>())if(auto info=m->getAttrOfType<DictionaryAttr>("goldengate.fpgaManagedStreamBinding"))source=find(c,info.getAs<StringAttr>("sourceModule").getValue());check(bool(source),"missing selected raw source boundary");
  SmallVector<goldengate::FPGAManagedBridgeSource> sources;check(succeeded(goldengate::deriveFPGAManagedBridgeSources(c,sources,error,source.getName())),error);check(sources.size()>count,"fixture must combine real Print and Cospike producers");
  for(auto s:sources)check(s.parameters.depth==6144&&s.parameters.widthBytes==64,"source geometry changed");
  if(count==2)check(sources.front().parameters.name=="COSPIKEBRIDGEMODULE_0_to_cpu_stream"&&sources.back().parameters.name=="COSPIKEBRIDGEMODULE_1_to_cpu_stream","Cospike/Print/Cospike source order changed");
  else check(sources.back().parameters.name=="COSPIKEBRIDGEMODULE_0_to_cpu_stream","Print/Cospike source order changed");
  OwningOpRef<CircuitOp> positive(cast<CircuitOp>(c->clone()));auto [pc,pe]=owners(*positive);check(succeeded(goldengate::prepareFPGAManagedDriverHeaders(*positive,positive->getName(),pc,pe,"CospikeComponentFixture",error)),error);
  DictionaryAttr output;for(auto a:positive->getOperation()->getAttrOfType<ArrayAttr>("rawAnnotations")){auto row=cast<DictionaryAttr>(a);auto suffix=row.getAs<StringAttr>("fileSuffix");if(suffix&&suffix==".const.h")output=row;}
  auto registry=output.getAs<DictionaryAttr>("goldengate.fpgaManagedDriverHeader");check(!registry.get("streamOnlyWidgets"),"Cospike incorrectly marked as lacking an allocated control endpoint");
  unsigned registered=0;for(auto a:registry.getAs<ArrayAttr>("widgets"))registered+=cast<StringAttr>(a).getValue().starts_with("CospikeBridgeModule_");
  check(registered==count,"missing allocated empty Cospike control widgets");
  SmallVector<goldengate::CospikeControlEntry> emptyControls;check(succeeded(goldengate::discoverCospikeControls(c,emptyControls,error))&&emptyControls.size()==count,error);
  SmallVector<goldengate::ControlMMIOWidget> widgets;SmallVector<goldengate::ControlMMIORegion> regions;
  check(succeeded(goldengate::allocateFPGAManagedControlMMIORegions(c,transport,12,widgets,regions,error)),error);
  unsigned emptyRegions=0;for(auto w:widgets)if(w.name.starts_with("CospikeBridgeModule_")){check(w.registerCount==0&&w.customSize==2,"wrong source empty control register count or size");++emptyRegions;}
  check(emptyRegions==count,"missing two-byte source control allocation");
  check(occurrences(output.getAs<StringAttr>("body").getValue(),"new cospike_t(")==count,"complete publication omitted Cospike constructors");++positives;
  std::error_code headerError;llvm::raw_fd_ostream headerOut(std::string(argv[2])+".case"+std::to_string(count)+".const.h",headerError);check(!headerError,"component SDK header output");headerOut<<output.getAs<StringAttr>("body").getValue();headerOut.close();
  if(count==1)continue;
  for(unsigned mode=0;mode<20;++mode){
    OwningOpRef<CircuitOp> copy(cast<CircuitOp>(c->clone()));auto cc=*copy;auto [ctrl,eng]=owners(cc);auto producer=find(cc,"GGCospikeTokenEngine_1"),wrapper=find(cc,"GGCospikeTokenWrapper");bool changed=false;
    if(mode==0)for(auto reg:producer.getOps<RegResetOp>()){auto t=cast<UIntType>(reg.getResetValue().getType());b.setInsertionPoint(reg);reg->setOperand(2,b.create<ConstantOp>(reg.getLoc(),t,APInt(*t.getWidth(),1)));changed=true;break;}
    if(mode==1||mode==2)for(auto connect:wrapper.getOps<StrictConnectOp>())if(auto field=connect.getDest().getDefiningOp<SubfieldOp>()){if(field.getFieldName()!=(mode==1?"hValid":"ready"))continue;b.setInsertionPoint(connect);connect->setOperand(1,b.create<ConstantOp>(connect.getLoc(),UIntType::get(&ctx,1),APInt(1,mode==2)));changed=true;break;}
    if(mode==3||mode==4||mode==8||mode==9||mode==11){auto raw=cc->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows;
      for(auto a:raw){auto row=cast<DictionaryAttr>(a);auto global=row.getAs<StringAttr>("globalName"),widget=row.getAs<StringAttr>("widgetClass");NamedAttrList altered(row);
        if(!changed&&global&&global.getValue().starts_with("fixture_cosim_1_")){
          if(mode==3){NamedAttrList info(row.getAs<DictionaryAttr>("channelInfo"));info.set("latency",b.getI64IntegerAttr(0));altered.set("channelInfo",info.getDictionary(&ctx));changed=true;}
          if(mode==4){auto target=row.getAs<StringAttr>("clock").getValue().str();auto at=target.rfind("hostClock");check(at!=std::string::npos,"source clock mutation");target.replace(at,9,"hostReset");altered.set("clock",b.getStringAttr(target));changed=true;}
        }
        if(!changed&&widget&&widget=="firechip.goldengateimplementations.CospikeBridgeModule"){
          if(mode==8){altered.set("target",b.getStringAttr("~"+cc.getName().str()+"|GGCospikeTokenEngine_1>hPort"));changed=true;}
          if(mode==9){changed=true;continue;}
          if(mode==11){NamedAttrList key(row.getAs<DictionaryAttr>("widgetConstructorKey"));key.set("hartid",b.getI64IntegerAttr(19));altered.set("widgetConstructorKey",key.getDictionary(&ctx));changed=true;}
        }rows.push_back(altered.getDictionary(&ctx));
      }cc->setAttr("rawAnnotations",b.getArrayAttr(rows));}
    if(mode==5||mode==12||mode==13)cc.walk([&](InstanceOp i){if(changed||i.getModuleName()!=producer.getName())return;auto parent=i->getParentOfType<FModuleOp>();
      if(mode==5||mode==13)for(auto connect:parent.getOps<StrictConnectOp>())if(connect.getDest()==i.getResult(mode==13?1:0)){b.setInsertionPoint(connect);Value zero=b.create<ConstantOp>(connect.getLoc(),UIntType::get(&ctx,1),APInt(1,0));if(mode==5)zero=b.create<AsClockPrimOp>(connect.getLoc(),zero);connect->setOperand(1,zero);changed=true;break;}
      if(mode==12){b.setInsertionPointToEnd(parent.getBodyBlock());Value v=b.create<SubfieldOp>(parent.getLoc(),i.getResult(2),"hBits");v=b.create<SubfieldOp>(parent.getLoc(),v,"tiletrace_trace_time");b.create<StrictConnectOp>(parent.getLoc(),v,b.create<ConstantOp>(parent.getLoc(),UIntType::get(&ctx,64),APInt(64,0)));changed=true;}
    });
    if(mode==6){auto info=eng->getAttrOfType<DictionaryAttr>("goldengate.fpgaManagedStreamEngine");NamedAttrList altered(info);SmallVector<Attribute> sources(info.getAs<ArrayAttr>("sources").begin(),info.getAs<ArrayAttr>("sources").end());NamedAttrList s(cast<DictionaryAttr>(sources.back()));s.set("name",b.getStringAttr("wrong_stream"));sources.back()=s.getDictionary(&ctx);altered.set("sources",b.getArrayAttr(sources));eng->setAttr("goldengate.fpgaManagedStreamEngine",altered.getDictionary(&ctx));changed=true;}
    if(mode==7){auto stream=find(cc,"GGFPGAManagedStreamEngineStream0");for(auto reg:stream.getOps<RegResetOp>()){auto t=cast<UIntType>(reg.getResetValue().getType());b.setInsertionPoint(reg);reg->setOperand(2,b.create<ConstantOp>(reg.getLoc(),t,APInt(*t.getWidth(),1)));changed=true;break;}}
    if(mode==10){auto top=find(cc,cc.getName());b.setInsertionPointToEnd(top.getBodyBlock());b.create<InstanceOp>(top.getLoc(),producer,"duplicateCospike");changed=true;}
    if(mode==14){auto adapter=find(cc,"GGCospikeMCRFile_1");for(auto reg:adapter.getOps<RegResetOp>()){auto t=cast<UIntType>(reg.getResetValue().getType());b.setInsertionPoint(reg);reg->setOperand(2,b.create<ConstantOp>(reg.getLoc(),t,APInt(*t.getWidth(),1)));changed=true;break;}}
    if(mode==15){auto adapter=find(cc,"GGCospikeMCRFile_1");adapter->setAttr("goldengate.mmioRegisters",b.getArrayAttr({b.getDictionaryAttr({})}));changed=true;}
    if(mode==16||mode==17||mode==18){auto adapter=find(cc,"GGCospikeMCRFile_1");cc.walk([&](InstanceOp i){if(changed||i.getModuleName()!=adapter.getName())return;auto parent=i->getParentOfType<FModuleOp>();
      if(mode==18){b.setInsertionPointToEnd(parent.getBodyBlock());b.create<InstanceOp>(parent.getLoc(),adapter,"duplicateEmptyCospike");changed=true;return;}
      for(auto connect:parent.getOps<StrictConnectOp>())if(connect.getDest()==i.getResult(mode==16?0:1)){b.setInsertionPoint(connect);Value zero=b.create<ConstantOp>(connect.getLoc(),UIntType::get(&ctx,1),APInt(1,0));if(mode==16)zero=b.create<AsClockPrimOp>(connect.getLoc(),zero);connect->setOperand(1,zero);changed=true;break;}
    });}
    if(mode==19){auto wrapper=find(cc,"GGCospikeControlWrapper");for(auto connect:wrapper.getOps<ConnectOp>())if(auto result=dyn_cast<OpResult>(connect.getDest()))if(auto i=dyn_cast<InstanceOp>(result.getOwner()))if(i.getModuleName()=="GGCospikeMCRFile_1"&&result.getResultNumber()==2){auto first=wrapper.getArgument(wrapper.getNumPorts()-2);connect->setOperand(1,first);changed=true;break;}}
    check(changed,"mutation did not change its intended graph "+std::to_string(mode));before=dump(cc);fragment="sentinel";error.clear();check(failed(goldengate::prepareFPGAManagedCospikeHeader(cc,ctrl,eng,fragment,error)),"accepted Cospike mutation "+std::to_string(mode));check(fragment=="sentinel"&&dump(cc)==before,"failed Cospike fragment publication mutated caller");
    check(failed(goldengate::prepareFPGAManagedDriverHeaders(cc,cc.getName(),ctrl,eng,"Target",error)),"complete driver accepted Cospike mutation");check(dump(cc)==before,"failed complete driver publication mutated caller");reasons.push_back(llvm::json::Object{{"mutation",mode},{"reason",error}});++negatives;
  }
 }
 std::error_code ec;llvm::raw_fd_ostream out(argv[2],ec);check(!ec,"proof output");out<<llvm::formatv("{0:2}",llvm::json::Value(llvm::json::Object{{"passed",true},{"positive_complete_Vitis_components",positives},{"atomic_negative_cases",negatives},{"real_Print_Cospike_interleaving",true},{"original_module_bodies_preserved",true},{"reasons",std::move(reasons)}}))<<'\n';llvm::outs()<<"PASS original-shaped raw FPGA Cospike/Print composition, SDK ABI, original zero-register two-byte controls and "<<negatives<<" atomic rejections\n";
}catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}}

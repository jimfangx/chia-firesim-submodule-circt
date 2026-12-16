// See LICENSE for license details.
#include "goldengate/CospikeDriverHeader.h"
#include "goldengate/CospikeBoundary.h"
#include "goldengate/CospikeConfig.h"
#include "goldengate/CospikeControl.h"
#include "goldengate/RetainedAnnotationLiterals.h"
#include <functional>
#include <set>
#include "goldengate/CospikeStreams.h"
#include "goldengate/CPUStreamRead.h"
#include "goldengate/EmptyCPUStreamWrite.h"
#include "goldengate/AnnotationClasses.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Support/Signals.h"
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
static void require(bool ok,StringRef text){if(!ok)throw std::runtime_error(text.str());}
static void require(bool ok,std::string &text){if(!ok)throw std::runtime_error(text);}
static std::string dump(Operation *op){std::string result;llvm::raw_string_ostream out(result);op->print(out);return result;}
static FModuleOp named(CircuitOp c,StringRef name){for(auto m:c.getOps<FModuleOp>())if(m.getName()==name)return m;throw std::runtime_error("missing module");}
// A typed routing fixture exercises the live-route validator independently of
// the production dispatch algorithms, whose complete target replay is separate.
static void bindControlFixture(CircuitOp c,unsigned bridges) {
  OpBuilder b(c.getContext());auto loc=c.getLoc();auto *ctx=c.getContext();std::string error;
  SmallVector<goldengate::CospikeControlEntry> entries;
  require(succeeded(goldengate::discoverCospikeControls(c,entries,error)),error);
  auto inner=named(c,c.getName());
  for(auto entry:entries)require(succeeded(goldengate::validateCospikeControlInput(c,inner,entry,error)),error);
  auto u=[&](unsigned n){return UIntType::get(ctx,n);};
  auto typeField=[&](Type t,StringRef n)->Type{for(auto e:cast<BundleType>(t).getElements())if(e.name==n)return e.type;throw std::runtime_error("fixture field");};
  auto field=[&](Value v,StringRef n)->Value{return b.create<SubfieldOp>(loc,v,n);};
  auto portIndex=[&](FModuleOp m,StringRef n)->unsigned{for(auto [i,p]:llvm::enumerate(m.getPorts()))if(p.name==n)return i;throw std::runtime_error("fixture port "+n.str());};
  auto create=[&](StringRef name,ArrayRef<PortInfo> ports){b.setInsertionPointToEnd(c.getBodyBlock());return b.create<FModuleOp>(loc,b.getStringAttr(name),ConventionAttr::get(ctx,Convention::Internal),ports);};
  auto port=[&](SmallVectorImpl<PortInfo>&out,std::string n,Type t,Direction d){out.push_back({b.getStringAttr(n),t,d});};
  auto nasti=entries[0].adapter.getPortType(2);
  SmallVector<PortInfo> wp,rp,bp,rrp,outerPorts;
  std::set<std::string> controlNames;for(auto entry:entries)controlNames.insert(entry.portName.getValue().str());
  for(auto p:inner.getPorts())if(!controlNames.count(p.name.getValue().str()))outerPorts.push_back(p);
  for(StringRef ch:{"aw","w"})for(auto f:cast<BundleType>(typeField(typeField(nasti,ch),"bits")).getElements()) {
    bool dispatched=ch=="aw"?(f.name=="addr"||f.name=="len"||f.name=="id"):(f.name=="data"||f.name=="last");
    if(!dispatched)port(outerPorts,"ctrl_write_dispatch_master_"+ch.str()+"_bits_"+f.name.str(),f.type,Direction::In);
  }
  SmallVector<Attribute> regions,bindings;
  for(unsigned i=0;i<bridges;++i) {
    auto entry=entries[i];auto slave=b.getI32IntegerAttr(i);
    regions.push_back(b.getDictionaryAttr({b.getNamedAttr("name",entry.widgetName),b.getNamedAttr("start",b.getI64IntegerAttr(i*2)),b.getNamedAttr("size",b.getI64IntegerAttr(2)),b.getNamedAttr("slave",slave)}));
    bindings.push_back(b.getDictionaryAttr({b.getNamedAttr("name",entry.widgetName),b.getNamedAttr("port",entry.portName),b.getNamedAttr("slave",slave)}));
    for(StringRef ch:{"aw","w"}) {
      auto prefix="slave_"+std::to_string(i)+"_"+ch.str();port(wp,prefix+"_valid",u(1),Direction::Out);port(wp,prefix+"_ready",u(1),Direction::In);
      for(auto f:cast<BundleType>(typeField(typeField(nasti,ch),"bits")).getElements()) {
        bool dispatched=ch=="aw"?(f.name=="addr"||f.name=="len"||f.name=="id"):(f.name=="data"||f.name=="last");
        if(dispatched)port(wp,prefix+"_bits_"+f.name.str(),f.type,Direction::Out);
      }
    }
    port(rp,"slave_"+std::to_string(i)+"_ar",typeField(nasti,"ar"),Direction::Out);
    for(StringRef ch:{"b","r"}) {
      auto &ports=ch=="b"?bp:rrp;auto prefix="in_"+std::to_string(i)+"_";
      port(ports,prefix+"valid",u(1),Direction::In);port(ports,prefix+"ready",u(1),Direction::Out);
      for(auto f:cast<BundleType>(typeField(typeField(nasti,ch),"bits")).getElements())port(ports,prefix+"bits_"+f.name.str(),f.type,Direction::In);
    }
  }
  auto decoder=create("GGControlAddressDecode",{});decoder->setAttr("goldengate.controlRegions",b.getArrayAttr(regions));
  auto writes=create("GGControlWriteDispatch",wp),reads=create("GGControlReadDispatch",rp),bresp=create("GGControlWriteArbiter",bp),rresp=create("GGControlReadArbiter",rrp);
  auto wrapper=create("GGControlWidgetWriteWrapper",outerPorts);wrapper->setAttr("goldengate.controlWriteBindings",b.getArrayAttr(bindings));
  b.setInsertionPointToStart(wrapper.getBodyBlock());auto sim=b.create<InstanceOp>(loc,inner,"sim");
  b.create<InstanceOp>(loc,decoder,"decode");auto wi=b.create<InstanceOp>(loc,writes,"writes"),ri=b.create<InstanceOp>(loc,reads,"reads"),bi=b.create<InstanceOp>(loc,bresp,"bresp"),rri=b.create<InstanceOp>(loc,rresp,"rresp");
  for(auto [i,p]:llvm::enumerate(inner.getPorts()))if(!controlNames.count(p.name.getValue().str())) {
    auto v=wrapper.getArgument(portIndex(wrapper,p.name));b.create<ConnectOp>(loc,p.direction==Direction::In?sim.getResult(i):v,p.direction==Direction::In?v:sim.getResult(i));
  }
  auto connect=[&](Value d,Value s){b.create<StrictConnectOp>(loc,d,s);};
  for(unsigned i=0;i<bridges;++i) {
    auto ctrl=sim.getResult(portIndex(inner,entries[i].portName));
    for(StringRef ch:{"aw","w"}) {
      auto channel=field(ctrl,ch),bits=field(channel,"bits");auto prefix="slave_"+std::to_string(i)+"_"+ch.str();
      connect(field(channel,"valid"),wi.getResult(portIndex(writes,prefix+"_valid")));connect(wi.getResult(portIndex(writes,prefix+"_ready")),field(channel,"ready"));
      for(auto f:cast<BundleType>(bits.getType()).getElements()) {
        bool dispatched=ch=="aw"?(f.name=="addr"||f.name=="len"||f.name=="id"):(f.name=="data"||f.name=="last");
        auto source=dispatched?wi.getResult(portIndex(writes,prefix+"_bits_"+f.name.str())):wrapper.getArgument(portIndex(wrapper,"ctrl_write_dispatch_master_"+ch.str()+"_bits_"+f.name.str()));
        connect(field(bits,f.name),source);
      }
    }
    b.create<ConnectOp>(loc,field(ctrl,"ar"),ri.getResult(portIndex(reads,"slave_"+std::to_string(i)+"_ar")));
    for(StringRef ch:{"b","r"}) {
      auto helper=ch=="b"?bresp:rresp;auto instance=ch=="b"?bi:rri;auto channel=field(ctrl,ch),bits=field(channel,"bits");auto prefix="in_"+std::to_string(i)+"_";
      connect(instance.getResult(portIndex(helper,prefix+"valid")),field(channel,"valid"));connect(field(channel,"ready"),instance.getResult(portIndex(helper,prefix+"ready")));
      for(auto f:cast<BundleType>(bits.getType()).getElements())connect(instance.getResult(portIndex(helper,prefix+"bits_"+f.name.str())),field(bits,f.name));
    }
  }
  auto outer=create("GGControlReadDispatchWrapper",outerPorts);outer->setAttr("goldengate.controlReadBindings",b.getArrayAttr(bindings));b.setInsertionPointToStart(outer.getBodyBlock());auto instance=b.create<InstanceOp>(loc,wrapper,"sim");
  for(auto [i,p]:llvm::enumerate(outerPorts))b.create<ConnectOp>(loc,p.direction==Direction::In?instance.getResult(i):outer.getArgument(i),p.direction==Direction::In?outer.getArgument(i):instance.getResult(i));
  auto old="~"+c.getName().str(),next="~"+outer.getName().str();
  std::function<Attribute(Attribute)> retarget=[&](Attribute a)->Attribute{
    if(auto s=dyn_cast<StringAttr>(a)){auto v=s.getValue();if(v==old)return b.getStringAttr(next);if(v.consume_front(old+"|"))return b.getStringAttr(next+"|"+v.str());return a;}
    if(auto arr=dyn_cast<ArrayAttr>(a)){SmallVector<Attribute> out;for(auto v:arr)out.push_back(retarget(v));return b.getArrayAttr(out);}
    if(auto d=dyn_cast<DictionaryAttr>(a)){NamedAttrList out;for(auto v:d)out.set(v.getName(),goldengate::isRetainedAnnotationLiteral(v.getName().getValue())?v.getValue():retarget(v.getValue()));return out.getDictionary(ctx);}return a;
  };
  c->setAttr("rawAnnotations",retarget(c->getAttr("rawAnnotations")));c.setName(outer.getName());
}

static OwningOpRef<ModuleOp> fixture(MLIRContext &ctx,unsigned bridges) {
  auto root=parseSourceString<ModuleOp>(R"(module { firrtl.circuit "HeaderInput" { firrtl.module @HeaderInput() {} } })",&ctx);
  require(bool(root),"fixture parse");auto c=*root->getOps<CircuitOp>().begin();(*c.getOps<FModuleOp>().begin()).erase();
  OpBuilder b(&ctx);auto u=[&](unsigned width){return UIntType::get(&ctx,width);};
  auto integer=[&](StringRef n,int64_t v){return b.getNamedAttr(n,b.getI64IntegerAttr(v));};
  auto string=[&](StringRef n,StringRef v){return b.getNamedAttr(n,b.getStringAttr(v));};
  auto widths=b.getDictionaryAttr({integer("retireWidth",3),integer("iaddrWidth",40),integer("insnWidth",32),integer("wdataWidth",64),integer("causeWidth",64),integer("tvalWidth",40)});
  SmallVector<PortInfo> ports{{b.getStringAttr("hostClock"),ClockType::get(&ctx),Direction::In},{b.getStringAttr("hostReset"),u(1),Direction::In}};
  SmallVector<Attribute> annotations;SmallVector<unsigned> dataWidths;
  for(unsigned bridge=0;bridge<bridges;++bridge) {
    auto cfg=b.getDictionaryAttr({string("isa","rv64gc"),string("priv","MSU"),integer("pmpregions",8),integer("maxpglevels",3),
        integer("nharts",bridges),integer("mem0_base",0x80000000),integer("mem0_size",int64_t(1)<<34),string("bootrom","0"),b.getNamedAttr("has_dtm",b.getBoolAttr(false))});
    auto key=b.getDictionaryAttr({string("class","firechip.bridgeinterfaces.CospikeBridgeParams"),integer("hartid",bridge),b.getNamedAttr("widths",widths),b.getNamedAttr("cfg",cfg)});
    goldengate::CospikeConfig config;require(config.parse(key),"fixture config");NamedAttrList mapping;
    for(unsigned j=0;j<config.names.size();++j) {
      std::string name="token_"+std::to_string(bridge)+"_"+std::to_string(j),global="cosim_"+std::to_string(bridge)+"_"+config.names[j];
      auto token=BundleType::get(&ctx,{{b.getStringAttr("ready"),true,u(1)},{b.getStringAttr("valid"),false,u(1)},{b.getStringAttr("bits"),false,u(config.widths[j])}});
      ports.push_back({b.getStringAttr(name),token,Direction::Out});dataWidths.push_back(config.widths[j]);mapping.set(config.names[j],b.getStringAttr(global));
      annotations.push_back(b.getDictionaryAttr({string("class",goldengate::AnnotationClasses::ChannelConnection),string("globalName",global),
          string("clock","~HeaderInput|HeaderInput>hostClock"),b.getNamedAttr("channelInfo",b.getDictionaryAttr({string("class",goldengate::AnnotationClasses::PipeChannel),integer("latency",1)})),
          b.getNamedAttr("sources",b.getArrayAttr({b.getStringAttr("~HeaderInput|HeaderInput>"+name+".bits")}))}));
    }
    annotations.push_back(b.getDictionaryAttr({string("class",goldengate::AnnotationClasses::BridgeIO),string("widgetClass","firechip.goldengateimplementations.CospikeBridgeModule"),
        string("target","~HeaderInput|HeaderInput>cosim"),b.getNamedAttr("widgetConstructorKey",key),b.getNamedAttr("channelMapping",mapping.getDictionary(&ctx))}));
  }
  b.setInsertionPointToEnd(c.getBodyBlock());auto source=b.create<FModuleOp>(c.getLoc(),b.getStringAttr("HeaderInput"),ConventionAttr::get(&ctx,Convention::Internal),ports);
  b.setInsertionPointToStart(source.getBodyBlock());
  for(unsigned i=0;i<dataWidths.size();++i) {
    Value token=source.getArgument(i+2);auto valid=b.create<SubfieldOp>(c.getLoc(),token,"valid"),bits=b.create<SubfieldOp>(c.getLoc(),token,"bits");
    b.create<StrictConnectOp>(c.getLoc(),valid,b.create<ConstantOp>(c.getLoc(),u(1),APInt(1,1)));
    b.create<StrictConnectOp>(c.getLoc(),bits,b.create<ConstantOp>(c.getLoc(),u(dataWidths[i]),APInt(dataWidths[i],0)));
  }
  c->setAttr("rawAnnotations",b.getArrayAttr(annotations));std::string error;
  require(succeeded(goldengate::attachCospikeTokenEngines(c,"HeaderInput","GGCospikeTokenWrapper",error)),error);
  require(succeeded(goldengate::attachCospikeStreamQueues(c,c.getName(),"GGCospikeStreamQueueWrapper",error)),error);
  SmallVector<goldengate::CPUStreamSourcePort> sources,sinks;SmallVector<goldengate::CPUStreamCountPort> counts;
  require(succeeded(goldengate::deriveCPUStreamPorts(c,sources,sinks,counts,error)),error);
  require(succeeded(goldengate::addCPUStreamRead(c,sources,error)),error);
  require(succeeded(goldengate::addCPUStreamCountBank(c,counts,error)),error);
  require(succeeded(goldengate::materializeEmptyCPUStreamWrite(c,c.getName(),"HeaderTop",error)),error);
  require(succeeded(goldengate::attachCospikeControls(c,25,12,error)),error);
  bindControlFixture(c,bridges);
  auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> final(raw.begin(),raw.end());
  final.push_back(b.getDictionaryAttr({string("class",goldengate::AnnotationClasses::OutputFile),string("fileSuffix",".const.h"),string("body","// base\n")}));
  c->setAttr("rawAnnotations",b.getArrayAttr(final));require(succeeded(verify(*root)),"invalid header fixture");return root;
}
int main(int argc,char **argv){llvm::sys::PrintStackTraceOnErrorSignal(argv[0]);try {
  MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();std::string error;
  for(unsigned count:{1u,2u}) {
    auto root=fixture(ctx,count);auto c=*root->getOps<CircuitOp>().begin();
    auto sourceBody=dump(named(c,"HeaderInput"));
    require(succeeded(goldengate::prepareCospikeDriverHeader(c,error)),error);
    require(dump(named(c,"HeaderInput"))==sourceBody,"header changed original target");
    auto before=dump(*root);require(failed(goldengate::prepareCospikeDriverHeader(c,error))&&before==dump(*root),"duplicate header was not atomic");
  }
  for(unsigned fault=0;fault<17;++fault) {
    auto root=fixture(ctx,2);auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
    auto engine=named(c,"GGCospikeTokenEngine_1"),queue=named(c,"GGCospikeStreamQueue6144_1"),transport=named(c,"GGCPUStreamRead");
    if(fault==0)for(auto reg:engine.getOps<RegResetOp>()) {b.setInsertionPoint(reg);reg->setOperand(2,b.create<ConstantOp>(c.getLoc(),cast<UIntType>(reg.getResetValue().getType()),APInt(2,1)));break;}
    if(fault==1)for(auto memory:queue.getOps<MemOp>())memory->setAttr("depth",b.getI64IntegerAttr(6143));
    if(fault==2) {
      auto wrapper=named(c,"GGCospikeTokenWrapper");
      for(auto connect:wrapper.getOps<StrictConnectOp>())if(auto field=connect.getDest().getDefiningOp<SubfieldOp>())if(field.getFieldName()=="hValid") {
        b.setInsertionPoint(connect);connect->setOperand(1,b.create<ConstantOp>(c.getLoc(),UIntType::get(&ctx,1),APInt(1,0)));break;
      }
    }
    if(fault==3) {
      auto wrapper=named(c,"GGCospikeTokenWrapper");
      for(auto connect:wrapper.getOps<StrictConnectOp>())if(auto field=connect.getDest().getDefiningOp<SubfieldOp>())if(field.getFieldName()=="ready") {
        b.setInsertionPoint(connect);connect->setOperand(1,b.create<ConstantOp>(c.getLoc(),UIntType::get(&ctx,1),APInt(1,1)));break;
      }
    }
    if(fault==4) {
      auto catalog=transport->getAttrOfType<ArrayAttr>("goldengate.sourceStreams");SmallVector<Attribute> rows(catalog.begin(),catalog.end());
      NamedAttrList changed(cast<DictionaryAttr>(rows[1]));changed.set("index",b.getI64IntegerAttr(0));rows[1]=changed.getDictionary(&ctx);
      transport->setAttr("goldengate.sourceStreams",b.getArrayAttr(rows));
    }
    if(fault==5) {
      auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(raw.begin(),raw.end());
      for(auto &attr:rows){auto row=cast<DictionaryAttr>(attr);auto widget=row.getAs<StringAttr>("widgetClass");if(widget&&widget=="firechip.goldengateimplementations.CospikeBridgeModule") {
        NamedAttrList changed(row);changed.set("target",b.getStringAttr("~HeaderTop|GGCospikeTokenEngine_1>hPort"));attr=changed.getDictionary(&ctx);break;
      }}c->setAttr("rawAnnotations",b.getArrayAttr(rows));
    }
    if(fault==6) {
      auto wrapper=named(c,"GGCospikeStreamQueueWrapper");
      for(auto connect:wrapper.getOps<ConnectOp>())if(auto result=dyn_cast<OpResult>(connect.getDest()))if(auto instance=dyn_cast<InstanceOp>(result.getOwner()))
        if(instance.getModuleName()=="GGCospikeStreamQueue6144_1"&&result.getResultNumber()==2) {connect->setOperand(1,instance.getResult(3));break;}
    }
    if(fault==7)named(c,"GGCospikeMCRFile_1")->setAttr("goldengate.mmioRegisters",b.getArrayAttr({b.getDictionaryAttr({})}));
    if(fault==8){auto decoder=named(c,"GGControlAddressDecode");auto a=decoder->getAttrOfType<ArrayAttr>("goldengate.controlRegions");SmallVector<Attribute> rows(a.begin(),a.end());NamedAttrList row(cast<DictionaryAttr>(rows[1]));row.set("size",b.getI64IntegerAttr(4));rows[1]=row.getDictionary(&ctx);decoder->setAttr("goldengate.controlRegions",b.getArrayAttr(rows));}
    if(fault==9){auto wrapper=named(c,"GGCospikeControlWrapper");for(auto connect:wrapper.getOps<StrictConnectOp>())if(auto result=dyn_cast<OpResult>(connect.getDest()))if(auto i=dyn_cast<InstanceOp>(result.getOwner()))if(i.getModuleName()=="GGCospikeMCRFile_1"&&result.getResultNumber()==1){b.setInsertionPoint(connect);connect->setOperand(1,b.create<ConstantOp>(c.getLoc(),UIntType::get(&ctx,1),APInt(1,0)));break;}}
    if(fault>=10&&fault<=14){auto wrapper=named(c,"GGControlWidgetWriteWrapper");StringRef channel=fault==10?"aw":fault==11?"w":fault==12?"ar":fault==13?"b":"r";bool changed=false;
      wrapper.walk([&](Operation *op){if(changed||!isa<ConnectOp,StrictConnectOp>(op))return;auto src=op->getOperand(1).getDefiningOp<SubfieldOp>();auto srcParent=src?src.getInput().getDefiningOp<SubfieldOp>():SubfieldOp{};
        if(src&&src.getFieldName()=="ready"&&srcParent&&srcParent.getFieldName()==channel){op->erase();changed=true;return;}
        auto f=op->getOperand(0).getDefiningOp<SubfieldOp>();if(!f)return;
        if(fault==12&&f.getFieldName()==channel){op->erase();changed=true;return;}
        auto parent=f.getInput().getDefiningOp<SubfieldOp>();if(f.getFieldName()=="ready"&&parent&&parent.getFieldName()==channel){op->erase();changed=true;return;}
      });require(changed,"route fault did not change fixture");}
    if(fault==15){auto wrapper=named(c,"GGControlReadDispatchWrapper");auto a=wrapper->getAttrOfType<ArrayAttr>("goldengate.controlReadBindings");SmallVector<Attribute> rows(a.begin(),a.end());rows.pop_back();wrapper->setAttr("goldengate.controlReadBindings",b.getArrayAttr(rows));}
    if(fault==16){auto wrapper=named(c,"GGCospikeControlWrapper");b.setInsertionPointToEnd(wrapper.getBodyBlock());b.create<InstanceOp>(c.getLoc(),named(c,"GGCospikeMCRFile_1"),"duplicateEmptyCospike");}
    auto before=dump(*root);require(failed(goldengate::prepareCospikeDriverHeader(c,error)),"bad Cospike hardware/identity accepted");
    require(before==dump(*root),"rejected Cospike header mutated IR or published a partial constructor");
  }
  llvm::outs()<<"PASS live Cospike driver publication for one/two bridges and seventeen atomic hardware/binding/allocation/control-route rejections\n";return 0;
}catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}}

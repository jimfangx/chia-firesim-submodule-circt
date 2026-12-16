// See LICENSE for license details.
#include "goldengate/DMIBridge.h"
#include "goldengate/AnnotationClasses.h"
#include "goldengate/TargetUtils.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/ADT/APSInt.h"
#include <map>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
using namespace goldengate;
namespace {
void require(bool v,const std::string &why){if(!v)throw std::runtime_error(why);}
std::string print(Operation *op){std::string s;llvm::raw_string_ostream out(s);op->print(out);return s;}
FModuleOp named(CircuitOp c,StringRef n){for(auto m:c.getOps<FModuleOp>())if(m.getName()==n)return m;throw std::runtime_error("missing module "+n.str());}
OwningOpRef<ModuleOp> fixture(MLIRContext &ctx,unsigned count,unsigned width) {
  auto root=parseSourceString<ModuleOp>("module { firrtl.circuit \"Seed\" { firrtl.module @Seed() {} } }",&ctx);auto c=*root->getOps<CircuitOp>().begin();
  OpBuilder b(&ctx);auto u=[&](unsigned w){return UIntType::get(&ctx,w);};
  auto bundle=[&](std::initializer_list<BundleType::BundleElement> f){return BundleType::get(&ctx,f);};
  auto token=[&](FIRRTLBaseType p){return bundle({{b.getStringAttr("ready"),true,u(1)},{b.getStringAttr("valid"),false,u(1)},{b.getStringAttr("bits"),false,p}});};
  auto req=bundle({{b.getStringAttr("op"),false,u(2)},{b.getStringAttr("data"),false,u(32)},{b.getStringAttr("addr"),false,u(width)}});
  auto resp=bundle({{b.getStringAttr("resp"),false,u(2)},{b.getStringAttr("data"),false,u(32)}});
  auto forward=[&](FIRRTLBaseType p){return token(bundle({{b.getStringAttr("valid"),false,u(1)},{b.getStringAttr("bits"),false,p}}));};
  SmallVector<PortInfo> ports{{b.getStringAttr("hostClock"),ClockType::get(&ctx),Direction::In},{b.getStringAttr("hostReset"),u(1),Direction::In}};
  SmallVector<Attribute> raw;
  const SmallVector<StringRef> paths[]{{"bits"},{"bits.bits.resp","bits.bits.data","bits.valid"},{"bits"},
    {"bits.bits.op","bits.bits.data","bits.bits.addr","bits.valid"},{"bits"}};
  const StringRef local[]{"debug_req_rev","debug_resp_fwd","reset","debug_req_fwd","debug_resp_rev"};
  for(unsigned i=0;i<count;++i) {
    NamedAttrList mapping;
    for(unsigned j=0;j<5;++j) {
      auto name="dmi"+std::to_string(i)+"_token"+std::to_string(j);mapping.set(local[j],b.getStringAttr(name));
      ports.push_back({b.getStringAttr(name),j==1?forward(resp):j==3?forward(req):token(u(1)),j<3?Direction::Out:Direction::In});
    }
    auto key=b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("firechip.bridgeinterfaces.DMIBridgeParams")),
      b.getNamedAttr("addrBits",b.getI32IntegerAttr(width)),b.getNamedAttr("memoryRegionNameOpt",b.getStringAttr("~Seed|Seed>literal"))});
    raw.push_back(b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr(AnnotationClasses::BridgeIO)),
      b.getNamedAttr("widgetClass",b.getStringAttr("firechip.goldengateimplementations.DMIBridgeModule")),
      b.getNamedAttr("target",b.getStringAttr("~Seed|Seed>ep"+std::to_string(i))),
      b.getNamedAttr("widgetConstructorKey",key),b.getNamedAttr("channelMapping",mapping.getDictionary(&ctx))}));
    auto target=[&](unsigned j,StringRef suffix){return b.getStringAttr("~Seed|Seed>dmi"+std::to_string(i)+"_token"+std::to_string(j)+"."+suffix.str());};
    for(unsigned j=0;j<5;++j) {
      NamedAttrList info;info.set("class",b.getStringAttr(j==2?AnnotationClasses::PipeChannel:j==1||j==3?AnnotationClasses::DecoupledForwardChannel:AnnotationClasses::DecoupledReverseChannel));
      if(j==2)info.set("latency",b.getI32IntegerAttr(1));
      if(j==1||j==3){info.set(j==1?"validSource":"validSink",target(j,"bits.valid"));info.set(j==1?"readySink":"readySource",target(j==1?4:0,"bits"));}
      SmallVector<Attribute> endpoints;for(auto p:paths[j])endpoints.push_back(target(j,p));
      raw.push_back(b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr(AnnotationClasses::ChannelConnection)),
        b.getNamedAttr("globalName",b.getStringAttr("dmi"+std::to_string(i)+"_token"+std::to_string(j))),
        b.getNamedAttr("clock",b.getStringAttr("~Seed|Seed>hostClock")),b.getNamedAttr("channelInfo",info.getDictionary(&ctx)),
        b.getNamedAttr(j<3?"sources":"sinks",b.getArrayAttr(endpoints))}));
    }
  }
  (*c.getOps<FModuleOp>().begin()).erase();
  b.setInsertionPointToEnd(c.getBodyBlock());b.create<FModuleOp>(c.getLoc(),c.getNameAttr(),ConventionAttr::get(&ctx,Convention::Internal),ports);
  c->setAttr("rawAnnotations",b.getArrayAttr(raw));return root;
}
struct Evaluator {
  std::map<std::string,Value> drivers;std::map<std::string,uint64_t> inputs;
  std::string key(Value v) {
    if(auto f=v.getDefiningOp<SubfieldOp>())return key(f.getInput())+"."+f.getFieldName().str();
    return std::to_string(reinterpret_cast<uintptr_t>(v.getAsOpaquePointer()));
  }
  Evaluator(FModuleOp m){for(auto &op:*m.getBodyBlock())if(isa<ConnectOp,StrictConnectOp>(op))require(drivers.emplace(key(op.getOperand(0)),op.getOperand(1)).second,"duplicate wrapper driver");}
  uint64_t eval(Value v) {
    auto k=key(v);if(inputs.count(k))return inputs.at(k);if(drivers.count(k))return eval(drivers.at(k));
    if(auto c=v.getDefiningOp<ConstantOp>())return c.getValue().getZExtValue();
    if(auto a=v.getDefiningOp<AndPrimOp>())return eval(a.getLhs())&eval(a.getRhs());
    throw std::runtime_error("missing gate input "+k);
  }
  uint64_t output(Value v,StringRef suffix){return eval(drivers.at(key(v)+suffix.str()));}
};
void gates(CircuitOp c,unsigned count,unsigned width) {
  for(unsigned i=0;i<count;++i) {
    auto wrapper=named(c,indexedDMIName("GGDMIBridgeWrapper",i));InstanceOp sim,dmi;
    for(auto instance:wrapper.getOps<InstanceOp>()){if(instance.getName()=="sim")sim=instance;else if(instance.getName()=="dmi")dmi=instance;}
    require(bool(sim)&&bool(dmi),"DMI wrapper lost instances");auto inner=named(c,sim.getModuleName());unsigned ports[5];
    for(unsigned j=0;j<5;++j)for(unsigned p=0;p<inner.getNumPorts();++p)if(inner.getPortName(p)=="dmi"+std::to_string(i)+"_token"+std::to_string(j))ports[j]=p;
    Evaluator e(wrapper);
    for(unsigned mask=0;mask<128;++mask) {
      e.inputs.clear();for(unsigned j=0;j<5;++j)e.inputs[e.key(sim.getResult(ports[j]))+(j<3?".valid":".ready")]=bool(mask&(1<<j));
      e.inputs[e.key(dmi.getResult(2))+".toHost.hReady"]=bool(mask&32);
      e.inputs[e.key(dmi.getResult(2))+".fromHost.hValid"]=bool(mask&64);
      require(e.output(dmi.getResult(2),".toHost.hValid")==((mask&7)==7),"DMI all-input token gate differs");
      require(e.output(dmi.getResult(2),".fromHost.hReady")==((mask&24)==24),"DMI all-output token gate differs");
      for(unsigned j=0;j<5;++j) {
        unsigned group=j<3?7:24,others=group&~(1<<j);bool expected=bool(mask&(j<3?32:64))&&((mask&others)==others);
        require(e.output(sim.getResult(ports[j]),j<3?".ready":".valid")==expected,"DMI exclude-own-channel gate differs");
      }
    }
    // Original HostPortIOConnectChannels2Port forwards data even when its
    // token is stalled. Exercise every request/response field in both channel
    // payload orders, including upper data bits and a zero-width address.
    const uint32_t data[]{0,1,0x7fffffff,0x80000000,0xffffffff,0xa59bc37d};
    for(unsigned trial=0;trial<6;++trial) {
      e.inputs.clear();auto h=e.key(dmi.getResult(2));
      uint64_t addr=data[trial]&(width==32?UINT32_MAX:width?((uint64_t(1)<<width)-1):0);
      auto req=[&](StringRef suffix,uint64_t value){e.inputs[h+".hBits.debug.req"+suffix.str()]=value;};
      auto incoming=[&](unsigned port,StringRef suffix,uint64_t value){e.inputs[e.key(sim.getResult(ports[port]))+suffix.str()]=value;};
      req(".valid",trial&1);req(".bits.addr",addr);req(".bits.data",data[trial]);req(".bits.op",trial%4);
      e.inputs[h+".hBits.debug.resp.ready"]=(trial+1)&1;
      incoming(0,".bits",trial&1);incoming(2,".bits",(trial>>1)&1);
      incoming(1,".bits.valid",(trial+1)&1);incoming(1,".bits.bits.data",data[5-trial]);incoming(1,".bits.bits.resp",(trial+1)%4);
      require(e.output(sim.getResult(ports[3]),".bits.valid")==uint64_t(trial&1)&&
        e.output(sim.getResult(ports[3]),".bits.bits.addr")==addr&&
        e.output(sim.getResult(ports[3]),".bits.bits.data")==data[trial]&&
        e.output(sim.getResult(ports[3]),".bits.bits.op")==trial%4,"DMI request channel changed a payload field");
      require(e.output(sim.getResult(ports[4]),".bits")==uint64_t((trial+1)&1)&&
        e.output(dmi.getResult(2),".hBits.debug.req.ready")==uint64_t(trial&1)&&
        e.output(dmi.getResult(2),".hBits.reset")==uint64_t((trial>>1)&1),"DMI reverse or reset channel changed its raw payload");
      require(e.output(dmi.getResult(2),".hBits.debug.resp.valid")==uint64_t((trial+1)&1)&&
        e.output(dmi.getResult(2),".hBits.debug.resp.bits.data")==data[5-trial]&&
        e.output(dmi.getResult(2),".hBits.debug.resp.bits.resp")==uint64_t((trial+1)%4),"DMI response channel changed a payload field");
    }
  }
}
}
int main() {
  try {
    MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();std::string error;OpBuilder b(&ctx);
    for(unsigned count:{1u,2u,4u})for(unsigned width:{0u,1u,7u,12u,32u}) {
      auto root=fixture(ctx,count,width);auto c=*root->getOps<CircuitOp>().begin();
      SmallVector<DictionaryAttr> keys;for(auto a:c->getAttrOfType<ArrayAttr>("rawAnnotations"))if(auto d=dyn_cast<DictionaryAttr>(a))if(auto k=d.getAs<DictionaryAttr>("widgetConstructorKey"))keys.push_back(k);
      auto top=named(c,"Seed");auto before=print(top);auto raw=c->getAttr("rawAnnotations");SmallVector<FModuleOp> hosts;
      require(succeeded(materializeDMIBridgeHosts(c,25,12,hosts,error)),error);
      require(print(top)==before&&c->getAttr("rawAnnotations")==raw&&c.getName()=="Seed","DMI early materialization changed active boundary");
      require(succeeded(attachDMIBridgeHosts(c,hosts,error)),error);require(succeeded(verify(*root)),"invalid DMI attachment IR");gates(c,count,width);
      unsigned i=0;for(auto a:c->getAttrOfType<ArrayAttr>("rawAnnotations")) {
        auto d=cast<DictionaryAttr>(a);if(auto k=d.getAs<DictionaryAttr>("widgetConstructorKey"))require(k==keys[i++],"DMI retargeting changed opaque constructor contents");
        if(d.getAs<StringAttr>("class")==AnnotationClasses::ChannelConnection)require(d.getAs<ArrayAttr>("sources")&&d.getAs<ArrayAttr>("sinks"),"DMI did not close both ends of channel");
      }
      auto unchanged=print(*root);require(failed(attachDMIBridgeHosts(c,hosts,error))&&print(*root)==unchanged,"repeated DMI binding mutated IR");
    }
    for(unsigned bad=0;bad<8;++bad) {
      auto root=fixture(ctx,4,7);auto c=*root->getOps<CircuitOp>().begin();SmallVector<FModuleOp> hosts;
      require(succeeded(materializeDMIBridgeHosts(c,25,12,hosts,error)),error);
      auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(raw.begin(),raw.end());
      if(bad<6) {
        unsigned at=bad==0||bad==1||bad==2?18:bad==3?21:bad==4?21:22;NamedAttrList d(cast<DictionaryAttr>(rows[at]));
        if(bad==0){auto key=cast<DictionaryAttr>(d.get("widgetConstructorKey"));NamedAttrList k(key);k.set("addrBits",b.getI32IntegerAttr(33));d.set("widgetConstructorKey",k.getDictionary(&ctx));}
        if(bad==1)d.set("channelMapping",cast<DictionaryAttr>(rows[0]).get("channelMapping"));
        if(bad==2)d.erase("channelMapping");
        if(bad==3)d.set("clock",b.getStringAttr("otherClock"));
        if(bad==4){NamedAttrList info(cast<DictionaryAttr>(d.get("channelInfo")));info.set("latency",b.getI32IntegerAttr(0));d.set("channelInfo",info.getDictionary(&ctx));}
        if(bad==5){auto values=cast<ArrayAttr>(d.get("sinks"));SmallVector<Attribute> duplicate(values.begin(),values.end());duplicate[0]=duplicate[1];d.set("sinks",b.getArrayAttr(duplicate));}
        rows[at]=d.getDictionary(&ctx);c->setAttr("rawAnnotations",b.getArrayAttr(rows));
      }
      if(bad==6)std::swap(hosts[2],hosts[3]);
      if(bad==7){b.setInsertionPointToEnd(c.getBodyBlock());b.create<FModuleOp>(c.getLoc(),b.getStringAttr("GGDMIBridgeWrapper_3"),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});}
      auto before=print(*root);require(failed(attachDMIBridgeHosts(c,hosts,error))&&!error.empty()&&print(*root)==before,"late invalid DMI binding was not atomic");
    }
    auto root=fixture(ctx,4,7);auto c=*root->getOps<CircuitOp>().begin();auto rows=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> raw(rows.begin(),rows.end());
    NamedAttrList row(cast<DictionaryAttr>(raw[18])),key(cast<DictionaryAttr>(row.get("widgetConstructorKey")));key.set("addrBits",b.getI32IntegerAttr(33));row.set("widgetConstructorKey",key.getDictionary(&ctx));raw[18]=row.getDictionary(&ctx);c->setAttr("rawAnnotations",b.getArrayAttr(raw));
    SmallVector<FModuleOp> sentinel{named(c,"Seed")};auto before=print(*root);
    require(failed(materializeDMIBridgeHosts(c,25,12,sentinel,error))&&sentinel.size()==1&&sentinel[0].getName()=="Seed"&&print(*root)==before,"late invalid DMI materialization was not atomic");
    llvm::outs()<<"DMI 1/2/4-instance bindings, widths 0/1/7/12/32, exhaustive token gates, literals and atomic rejection passed\n";return 0;
  }catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

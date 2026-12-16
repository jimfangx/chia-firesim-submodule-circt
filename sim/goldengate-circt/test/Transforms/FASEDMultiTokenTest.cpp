// See LICENSE for license details.
#define main legacyFASEDTokenTestMain
#include "FASEDTokenEngineTest.cpp"
#undef main
#include "goldengate/FASEDGeometry.h"
#include "goldengate/FASEDHostOutstanding.h"
#include <set>
#include "goldengate/FASEDRequestLimits.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/FormatVariadic.h"

static OwningOpRef<ModuleOp> multipleFASED(MLIRContext &ctx, unsigned count,
    bool normalized, bool selected, bool varied) {
  auto root=fixture(ctx,normalized,selected);auto c=*root->getOps<CircuitOp>().begin();
  auto top=named(c,c.getName());OpBuilder b(&ctx);SmallVector<PortInfo> ports;
  ports.push_back(top.getPorts()[0]);ports.push_back(top.getPorts()[1]);
  SmallVector<Attribute> raw;Attribute extra;
  for(unsigned i=0;i<count;++i) {
    auto part=fixture(ctx,normalized,selected,false,varied?32+i%5:35,false,
        varied && i%2?128:64,varied && i%2?7:4);
    auto source=*part->getOps<CircuitOp>().begin();auto sourceTop=named(source,source.getName());
    for(unsigned j=0;j<11;++j) {
      auto p=sourceTop.getPorts()[2+j];p.name=b.getStringAttr("model"+std::to_string(i)+"_token"+std::to_string(j));ports.push_back(p);
    }
    std::function<Attribute(Attribute)> rewrite=[&](Attribute attr)->Attribute {
      if(auto s=dyn_cast<StringAttr>(attr)) {
        auto text=s.getValue().str();
        auto replace=[&](const std::string &a,const std::string &v){size_t p=0;while((p=text.find(a,p))!=std::string::npos){text.replace(p,a.size(),v);p+=v.size();}};
        replace(">token",">model"+std::to_string(i)+"_token");replace("ep_0","ep_"+std::to_string(i));
        if(text=="sameClock")text="clock_"+std::to_string(i);
        return b.getStringAttr(text);
      }
      if(auto a=dyn_cast<ArrayAttr>(attr)){SmallVector<Attribute> xs;for(auto x:a)xs.push_back(rewrite(x));return b.getArrayAttr(xs);}
      if(auto d=dyn_cast<DictionaryAttr>(attr)){NamedAttrList xs;for(auto x:d)xs.set(x.getName(),rewrite(x.getValue()));return xs.getDictionary(&ctx);}
      return attr;
    };
    auto annotations=source->getAttrOfType<ArrayAttr>("rawAnnotations");
    for(unsigned j=0;j<12;++j) {
      auto value=rewrite(annotations[j]);
      if(!j) {
        NamedAttrList bridge(cast<DictionaryAttr>(value));NamedAttrList key(cast<DictionaryAttr>(bridge.get("widgetConstructorKey")));
        const unsigned flights[]{1,3,10,17,33,2,8,16};
        key.set("axi4Edge",b.getDictionaryAttr({b.getNamedAttr("maxFlight",b.getI64IntegerAttr(flights[i%8]))}));
        bridge.set("widgetConstructorKey",key.getDictionary(&ctx));value=bridge.getDictionary(&ctx);
      }
      raw.push_back(value);
    }
    extra=annotations[12];
  }
  ports.push_back(top.getPorts().back());top.erase();
  b.setInsertionPointToStart(c.getBodyBlock());b.create<FModuleOp>(c.getLoc(),b.getStringAttr(c.getName()),ConventionAttr::get(&ctx,Convention::Internal),ports);
  raw.push_back(extra);c->setAttr("rawAnnotations",b.getArrayAttr(raw));return root;
}
static std::string snapshot(Operation *op){std::string text;llvm::raw_string_ostream os(text);op->print(os);return os.str();}
static void requirePass(LogicalResult result,const std::string &error) {require(succeeded(result),error);}
static void checkHostClockReset(FModuleOp owner,InstanceOp instance) {
  for(unsigned channel=0;channel<2;++channel) {
    StringRef name=channel?"hostReset":"hostClock";Value expected;
    for(unsigned i=0;i<owner.getNumPorts();++i)if(owner.getPortName(i)==name)expected=owner.getArgument(i);
    require(bool(expected),"missing common host control");unsigned drivers=0;
    for(auto &op:*owner.getBodyBlock()) {
      if(auto c=dyn_cast<StrictConnectOp>(op))if(c.getDest()==instance.getResult(channel)){require(c.getSrc()==expected,"host clock/reset crosses model boundary");++drivers;}
      if(auto c=dyn_cast<ConnectOp>(op))if(c.getDest()==instance.getResult(channel)){require(c.getSrc()==expected,"host clock/reset crosses model boundary");++drivers;}
    }
    require(drivers==1,"host clock/reset needs one driver");
  }
}
static Attribute importConstructor(const llvm::json::Value &value,OpBuilder &b) {
  if(auto x=value.getAsBoolean())return b.getBoolAttr(*x);
  if(auto x=value.getAsInteger())return b.getI64IntegerAttr(*x);
  if(auto x=value.getAsString())return b.getStringAttr(*x);
  if(value.getAsNull())return b.getUnitAttr();
  if(auto x=value.getAsArray()){SmallVector<Attribute> xs;for(auto &v:*x)xs.push_back(importConstructor(v,b));return b.getArrayAttr(xs);}
  if(auto x=value.getAsObject()){NamedAttrList xs;for(auto &v:*x)xs.set(v.first,importConstructor(v.second,b));return xs.getDictionary(b.getContext());}
  throw std::runtime_error("unsupported constructor JSON value");
}
static std::string canonicalModule(FModuleOp module) {
  auto *copy=module->clone();auto *ctx=module.getContext();auto unknown=UnknownLoc::get(ctx);
  copy->setAttr("sym_name",StringAttr::get(ctx,"CanonicalFASED"));copy->removeAttr("goldengate.fasedModelIndex");
  // Parsing supplies source locations and the default empty parameter table.
  // Normalize those representation details; retain all hardware attributes,
  // constructor data, types, operations, operands and nonempty parameters.
  copy->setAttr("portLocations",ArrayAttr::get(ctx,SmallVector<Attribute>(module.getNumPorts(),unknown)));
  if(!copy->hasAttr("parameters"))copy->setAttr("parameters",ArrayAttr::get(ctx,{}));
  copy->walk([&](Operation *op){op->setLoc(unknown);for(auto &region:op->getRegions())for(auto &block:region)for(auto arg:block.getArguments())arg.setLoc(unknown);});
  auto text=snapshot(copy);copy->destroy();return text;
}
static std::string fieldPath(StringRef spelling,StringRef port) {
  auto path=spelling.split('>').second;require(path.consume_front(port),"payload root port differs");
  if(!path.empty())require(path.consume_front("."),"unsupported payload target");return path.str();
}
static void checkProduction(MLIRContext &ctx,const char *annotationFile,const char *irFile,const char *outputFile) {
  auto input=llvm::MemoryBuffer::getFile(annotationFile);require(bool(input),"source annotations missing");
  auto json=llvm::json::parse((*input)->getBuffer());require(bool(json) && json->getAsArray(),"source annotation JSON array");
  OpBuilder b(&ctx);SmallVector<DictionaryAttr> expected;
  for(auto &value:*json->getAsArray())if(auto row=value.getAsObject())
    if(auto widget=row->getString("widgetClass");widget && *widget=="midas.models.FASEDMemoryTimingModel") {
      auto *key=row->get("widgetConstructorKey");require(key,"source constructor missing");expected.push_back(cast<DictionaryAttr>(importConstructor(*key,b)));
    }
  auto root=parseSourceFile<ModuleOp>(irFile,&ctx);require(bool(root) && succeeded(verify(*root)),"production snapshot invalid");
  auto c=*root->getOps<CircuitOp>().begin();std::string error;unsigned count;
  requirePass(goldengate::getFASEDModelCount(c,count,error),error);require(expected.size()==count,"source constructor count changed");
  auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<DictionaryAttr> bridges;std::map<std::string,DictionaryAttr> channels;
  for(auto value:raw)if(auto row=dyn_cast<DictionaryAttr>(value)) {
    if(row.getAs<StringAttr>("class")==goldengate::AnnotationClasses::BridgeIO && row.getAs<StringAttr>("widgetClass")=="midas.models.FASEDMemoryTimingModel")bridges.push_back(row);
    if(row.getAs<StringAttr>("class")==goldengate::AnnotationClasses::ChannelConnection)channels.emplace(row.getAs<StringAttr>("globalName").getValue().str(),row);
  }
  auto family=[](StringRef name,StringRef base){return name==base || name.starts_with(base.str()+"_");};
  std::string tokenBase=c.getName().starts_with("GGSelectedPrint")?"GGSelectedPrintFASEDTokenWrapper":"GGFASEDTokenWrapper";
  std::string counterBase=c.getName().starts_with("GGSelectedPrint")?"GGSelectedPrintFASEDHostOutstandingWrapper":"GGFASEDHostOutstandingWrapper";
  auto first=named(c,count>1?tokenBase+"_0":tokenBase);std::string predecessor;
  for(auto inst:first.getOps<InstanceOp>())if(inst.getName()=="sim")predecessor=inst.getModuleName().str();require(!predecessor.empty(),"token predecessor missing");
  std::map<std::string,FModuleOp> definitions;for(auto m:c.getOps<FModuleOp>())definitions.emplace(m.getName().str(),m);
  auto liveCount=[&](FModuleOp target) {
    std::map<Operation*,unsigned> memo;std::set<Operation*> active;
    std::function<unsigned(FModuleOp)> visit=[&](FModuleOp m){
      if(auto it=memo.find(m.getOperation());it!=memo.end())return it->second;
      require(active.insert(m.getOperation()).second,"recursive production hierarchy");unsigned n=m==target;
      for(auto inst:m.getOps<InstanceOp>())if(auto it=definitions.find(inst.getModuleName().str());it!=definitions.end())n=std::min(2u,n+visit(it->second));
      active.erase(m.getOperation());memo[m.getOperation()]=n;return n;
    };
    return visit(named(c,c.getName()));
  };
  llvm::json::Array models;std::vector<bool> used(expected.size());unsigned payloads=0,gateCases=0;
  const StringRef locals[]{"axi4_aw_fwd","axi4_w_fwd","axi4_b_rev","axi4_ar_fwd","axi4_r_rev","reset","axi4_aw_rev","axi4_w_rev","axi4_b_fwd","axi4_ar_rev","axi4_r_fwd"};
  for(unsigned index=0;index<count;++index) {
    auto engine=named(c,goldengate::indexedFASEDName("GGFASEDTokenEngine",index));auto counter=named(c,goldengate::indexedFASEDName("GGFASEDHostOutstanding",index));
    require(liveCount(engine)==1 && liveCount(counter)==1,"model helpers need unique live instance paths");
    auto key=engine->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor");unsigned sourceIndex=0;
    while(sourceIndex<expected.size() && (used[sourceIndex] || expected[sourceIndex]!=key))++sourceIndex;
    require(sourceIndex<expected.size(),"original constructor changed");used[sourceIndex]=true;
    auto staging=OwningOpRef<ModuleOp>(cast<ModuleOp>(root->clone()));auto sc=*staging->getOps<CircuitOp>().begin();
    for(auto m:llvm::make_early_inc_range(sc.getOps<FModuleOp>()))
      if(family(m.getName(),"GGFASEDTokenEngine") || family(m.getName(),"GGFASEDHostOutstanding") || family(m.getName(),tokenBase) || family(m.getName(),counterBase))m.erase();
    auto mapping=bridges[index].getAs<DictionaryAttr>("channelMapping");std::set<std::string> globals;
    for(auto member:mapping)globals.insert(cast<StringAttr>(member.getValue()).getValue().str());
    std::function<Attribute(Attribute)> retarget=[&](Attribute value)->Attribute {
      if(auto str=dyn_cast<StringAttr>(value)){auto text=str.getValue();if(text.consume_front("~"+c.getName().str()+"|")) {
          auto targetModule=text.take_front(text.find('>'));
          // Later models' untouched token ports were copied through earlier
          // token wrappers. Restore their identical names on the predecessor.
          if(family(targetModule,tokenBase) || family(targetModule,counterBase))
            return b.getStringAttr("~"+predecessor+"|"+predecessor+text.drop_front(targetModule.size()).str());
          return b.getStringAttr("~"+predecessor+"|"+text.str());
        }return value;}
      if(auto array=dyn_cast<ArrayAttr>(value)){SmallVector<Attribute> xs;for(auto a:array)xs.push_back(retarget(a));return b.getArrayAttr(xs);}
      if(auto dict=dyn_cast<DictionaryAttr>(value)){NamedAttrList xs;for(auto a:dict)xs.set(a.getName(),retarget(a.getValue()));return xs.getDictionary(&ctx);}return value;
    };
    SmallVector<Attribute> selected{retarget(bridges[index])};
    for(auto &entry:channels)if(globals.count(entry.first)) {
      NamedAttrList row(cast<DictionaryAttr>(retarget(entry.second)));
      auto from=entry.second.getAs<ArrayAttr>("sources");bool engineSource=from && !from.empty() && cast<StringAttr>(from[0]).getValue().contains("|"+engine.getName().str()+">");
      row.set(engineSource?"sources":"sinks",b.getArrayAttr({}));selected.push_back(row.getDictionary(&ctx));
    }
    require(selected.size()==12,"missing selected channels");sc->setAttr("rawAnnotations",b.getArrayAttr(selected));sc.setName(predecessor);
    requirePass(goldengate::addFASEDTokenEngine(sc,error),error);requirePass(goldengate::addFASEDHostOutstanding(sc,error),error);
    auto actualToken=canonicalModule(engine),replayToken=canonicalModule(named(sc,"GGFASEDTokenEngine"));
    if(actualToken!=replayToken) {
      std::error_code ec1,ec2;llvm::raw_fd_ostream left(std::string(outputFile)+".actual-token.mlir",ec1),right(std::string(outputFile)+".replay-token.mlir",ec2);
      require(!ec1&&!ec2,"token mismatch diagnostic output");left<<actualToken;right<<replayToken;
    }
    require(actualToken==replayToken,"production token body differs from isolated constructor replay");
    require(canonicalModule(counter)==canonicalModule(named(sc,"GGFASEDHostOutstanding")),"production host counter body differs from isolated constructor replay");
    auto owner=named(c,index+1==count?tokenBase:tokenBase+"_"+std::to_string(index));Interpreter wired(owner);InstanceOp inner,widget;
    for(auto inst:owner.getOps<InstanceOp>())if(inst.getName()=="sim")inner=inst;else widget=inst;
    require(bool(inner)&&bool(widget) && widget.getModuleName()==engine.getName(),"wrong token engine instance");checkHostClockReset(owner,widget);
    auto innerDef=named(c,inner.getModuleName());unsigned tokenPorts[11];
    for(unsigned j=0;j<11;++j) {
      auto channel=channels.at(mapping.getAs<StringAttr>(locals[j]).getValue().str());auto ends=channel.getAs<ArrayAttr>(j<6?"sources":"sinks");
      auto target=goldengate::resolveAnnotationTarget(c,cast<StringAttr>(ends[0]).getValue(),error);
      require(target && target->port && target->module==innerDef,"token channel reaches the wrong predecessor");tokenPorts[j]=*target->port;
      auto other=channel.getAs<ArrayAttr>(j<6?"sinks":"sources");require(other.size()==ends.size(),"payload count changed");
      for(unsigned k=0;k<ends.size();++k) {
        auto path=fieldPath(cast<StringAttr>(ends[k]).getValue(),innerDef.getPortName(tokenPorts[j]));auto ep=fieldPath(cast<StringAttr>(other[k]).getValue(),"hPort");
        Value from=j<6?inner.getResult(tokenPorts[j]):widget.getResult(2),to=j<6?widget.getResult(2):inner.getResult(tokenPorts[j]);auto fromPath=j<6?path:ep,toPath=j<6?ep:path;
        auto type=cast<FIRRTLBaseType>(innerDef.getPortType(tokenPorts[j]));SmallVector<StringRef> fields;StringRef(path).split(fields,'.');
        for(auto field:fields)type=cast<BundleType>(type).getElement(field)->type;
        unsigned width=*cast<UIntType>(type).getWidth();
        for(unsigned trial=0;trial<3;++trial) {
          APInt value=trial==0?APInt::getAllOnes(width):trial==1?APInt(width,0):APInt(width,0x65a9d237e8f10bc4ULL);
          if(trial==2 && width>64)value.setBit(width-1);
          wired.memo.clear();wired.memo[wired.key(from)+"."+fromPath]=value;
          require(wired.output(to,toPath,width)==value,"production payload route differs");
        }
        ++payloads;
      }
    }
    for(unsigned flags=0;flags<8192;++flags) {
      wired.memo.clear();auto flag=[&](unsigned j){return bool(flags&(1u<<j));};
      wired.put(widget.getResult(2),"toHost.hReady",flag(11));wired.put(widget.getResult(2),"fromHost.hValid",flag(12));
      bool allValid=true,allReady=true;
      for(unsigned j=0;j<11;++j){wired.put(inner.getResult(tokenPorts[j]),j<6?"valid":"ready",flag(j));if(j<6)allValid&=flag(j);else allReady&=flag(j);}
      require(wired.output(widget.getResult(2),"toHost.hValid").getZExtValue()==allValid,"production valid gate differs");require(wired.output(widget.getResult(2),"fromHost.hReady").getZExtValue()==allReady,"production ready gate differs");
      for(unsigned j=0;j<11;++j){bool gate=flag(j<6?11:12);for(unsigned k=j<6?0:6;k<(j<6?6:11);++k)if(k!=j)gate&=flag(k);require(wired.output(inner.getResult(tokenPorts[j]),j<6?"ready":"valid").getZExtValue()==gate,"production predicate must exclude its own channel");}++gateCases;
    }
    auto counterOwner=named(c,index+1==count?counterBase:counterBase+"_"+std::to_string(index));Interpreter linked(counterOwner);InstanceOp parent,state;
    for(auto inst:counterOwner.getOps<InstanceOp>())if(inst.getName()=="sim")parent=inst;else state=inst;
    require(bool(parent)&&bool(state) && state.getModuleName()==counter.getName(),"counter instance ownership differs");checkHostClockReset(counterOwner,state);
    auto port=[&](FModuleOp m,StringRef name){for(unsigned j=0;j<m.getNumPorts();++j)if(m.getPortName(j)==name)return j;throw std::runtime_error("missing production counter port");};
    auto parentModule=named(c,parent.getModuleName());auto readiness=parent.getResult(port(parentModule,goldengate::indexedFASEDName("fased_readiness",index)));
    auto egress=counterOwner.getArgument(port(counterOwner,goldengate::indexedFASEDName("fased_egress_readiness",index)));
    auto transactions=counterOwner.getArgument(port(counterOwner,goldengate::indexedFASEDName("fased_host_transactions",index)));
    for(unsigned flags=0;flags<16;++flags) {
      linked.memo.clear();auto flag=[&](unsigned j){return bool(flags&(1u<<j));};
      linked.put(state.getResult(3),"",flag(2));linked.put(state.getResult(4),"",flag(3));linked.put(egress,"readValid",flag(0));linked.put(egress,"writeValid",flag(1));
      require(linked.output(readiness,"readValid").getZExtValue()==flag(0) && linked.output(readiness,"writeValid").getZExtValue()==flag(1) && linked.output(readiness,"hostMemIdle").getZExtValue()==flag(2),"production counter readiness route differs");
      for(StringRef input:{"arReady","arValid","rReady","rValid","rLast","awReady","awValid","bReady","bValid"}) {linked.put(transactions,input,flag(0));require(linked.output(state.getResult(2),input).getZExtValue()==flag(0),"production counter handshake route differs");}
      auto idle=counterOwner.getArgument(port(counterOwner,goldengate::indexedFASEDName("fased_host_mem_idle",index)));auto inflight=counterOwner.getArgument(port(counterOwner,goldengate::indexedFASEDName("fased_host_read_inflight",index)));
      require(linked.output(idle,"").getZExtValue()==flag(2) && linked.output(inflight,"").getZExtValue()==flag(3),"production counter result route differs");
    }
    unsigned limit,width;requirePass(goldengate::getFASEDRequestLimitProfile(c,key,limit,width,error),error);
    auto widths=key.getAs<DictionaryAttr>("axi4Widths");models.push_back(llvm::json::Object{{"index",index},{"source_constructor_ordinal",sourceIndex},{"data_bits",widths.getAs<IntegerAttr>("dataBits").getInt()},{"address_bits",widths.getAs<IntegerAttr>("addrBits").getInt()},{"id_bits",widths.getAs<IntegerAttr>("idBits").getInt()},{"capacity",limit},{"counter_bits",width},{"exact_single_model_token_and_counter_body_match",true},{"unique_live_helper_paths",true},{"counter_wrapper_routes_verified",true},{"host_clock_reset_routes_verified",true}});
  }
  std::error_code ec;llvm::raw_fd_ostream output(outputFile,ec);require(!ec,"production report output");output<<llvm::formatv("{0:2}",llvm::json::Value(llvm::json::Object{{"passed",true},{"models",std::move(models)},{"payload_routes",payloads},{"wrapper_gate_cases",gateCases}}))<<'\n';
}

static void exportNative(CircuitOp c,unsigned count) {
  OpBuilder b(c.getContext());auto loc=c.getLoc();auto u=[&](unsigned n){return UIntType::get(c.getContext(),n,false);};
  SmallVector<PortInfo> ports{{b.getStringAttr("clock"),ClockType::get(c.getContext()),Direction::In},{b.getStringAttr("reset"),u(1),Direction::In}};
  SmallVector<FModuleOp> engines,counters;std::set<Operation*> keep;
  for(unsigned i=0;i<count;++i) {
    auto engine=named(c,goldengate::indexedFASEDName("GGFASEDTokenEngine",i));auto counter=named(c,goldengate::indexedFASEDName("GGFASEDHostOutstanding",i));
    engines.push_back(engine);counters.push_back(counter);keep.insert(engine.getOperation());keep.insert(counter.getOperation());
    auto port=[&](StringRef name,Type type,Direction direction){ports.push_back({b.getStringAttr(name.str()+"_"+std::to_string(i)),type,direction});};
    port("hPort",engine.getPortType(2),Direction::In);port("timing",engine.getPortType(3),Direction::Out);port("ingress",engine.getPortType(4),Direction::Out);
    auto readiness=BundleType::get(c.getContext(),{{b.getStringAttr("readValid"),false,u(1)},{b.getStringAttr("writeValid"),false,u(1)}});
    port("readiness",readiness,Direction::In);port("transactions",counter.getPortType(2),Direction::In);
    for(StringRef n:{"targetFire","ingressReset","egressReset","modelReset","hostMemIdle","hostReadInflight"})port(n,u(1),Direction::Out);
    port("readCount",counter.getPortType(5),Direction::Out);port("writeCount",counter.getPortType(6),Direction::Out);
  }
  b.setInsertionPointToEnd(c.getBodyBlock());auto top=b.create<FModuleOp>(loc,b.getStringAttr("MultiFASEDTokenCounterNative"),ConventionAttr::get(c.getContext(),Convention::Internal),ports);keep.insert(top.getOperation());
  b.setInsertionPointToStart(top.getBodyBlock());auto connect=[&](Value d,Value s){b.create<ConnectOp>(loc,d,s);};auto field=[&](Value v,StringRef n)->Value{return b.create<SubfieldOp>(loc,v,n);};
  for(unsigned i=0;i<count;++i) {
    auto engine=b.create<InstanceOp>(loc,engines[i],"engine"+std::to_string(i));auto counter=b.create<InstanceOp>(loc,counters[i],"counter"+std::to_string(i));
    unsigned base=2+13*i;auto arg=[&](unsigned j){return top.getArgument(base+j);};
    for(auto inst:{engine,counter}){connect(inst.getResult(0),top.getArgument(0));connect(inst.getResult(1),top.getArgument(1));}
    connect(engine.getResult(2),arg(0));connect(arg(1),engine.getResult(3));connect(arg(2),engine.getResult(4));
    for(StringRef n:{"readValid","writeValid"})connect(field(engine.getResult(5),n),field(arg(3),n));
    connect(field(engine.getResult(5),"hostMemIdle"),counter.getResult(3));connect(counter.getResult(2),arg(4));
    for(unsigned j=0;j<4;++j)connect(arg(5+j),engine.getResult(6+j));
    for(unsigned j=0;j<4;++j)connect(arg(9+j),counter.getResult(3+j));
  }
  for(auto m:llvm::make_early_inc_range(c.getOps<FModuleOp>()))if(!keep.count(m.getOperation()))m.erase();
  c.setName("MultiFASEDTokenCounterNative");c->setAttr("rawAnnotations",b.getArrayAttr({}));
}
#ifndef GOLDENGATE_MULTI_TOKEN_FIXTURE_ONLY
int main(int argc,char **argv) {

  try {
    MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();std::string error;
    if(argc==5 && StringRef(argv[1])=="--check-production") {checkProduction(ctx,argv[2],argv[3],argv[4]);return 0;}
    if(argc==4) {
      unsigned count=std::stoul(argv[2]),base=std::stoul(argv[3]);require(count>0 && count<=8 && (base==16 || base==32),"export parameters");
      auto root=multipleFASED(ctx,count,true,false,true);auto c=*root->getOps<CircuitOp>().begin();c->setAttr("goldengate.fasedBaseCapacity",IntegerAttr::get(IntegerType::get(&ctx,64),base));
      requirePass(goldengate::addFASEDTokenEngine(c,error),error);requirePass(goldengate::addFASEDHostOutstanding(c,error),error);exportNative(c,count);
      require(succeeded(verify(*root)),"invalid token/counter export");std::error_code ec;llvm::raw_fd_ostream out(argv[1],ec);require(!ec,"export output path");root->print(out);out<<'\n';return 0;
    }
    require(argc==1,"expected no args or output.mlir count baseCapacity");
    for(unsigned count:{2u,4u,8u})
      goldengate::test::selectedBoundaryChecks(ctx,
          [&](){return multipleFASED(ctx,count,true,false,true);},
          [](CircuitOp c,std::string &e){return goldengate::addFASEDTokenEngine(c,e);},
          [](CircuitOp c,llvm::StringRef n,std::string &e){return goldengate::attachFASEDTokenEngine(c,n,e);},
          goldengate::indexedFASEDName("GGFASEDTokenEngine",count-1));
    unsigned models=0,cases=0,counterCases=0;
    std::mt19937_64 rng(0xc45969ed);
    for(unsigned n:{1u,2u,3u,4u,8u})for(bool normalized:{false,true})for(bool selected:{false,true})for(bool varied:{false,true})for(unsigned base:{16u,32u}) {
      auto root=multipleFASED(ctx,n,normalized,selected,varied);auto c=*root->getOps<CircuitOp>().begin();
      c->setAttr("goldengate.fasedBaseCapacity",IntegerAttr::get(IntegerType::get(&ctx,64),base));
      auto original=named(c,c.getName());auto originalBody=snapshot(original.getOperation());auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");
      requirePass(goldengate::addFASEDTokenEngine(c,error),error);require(succeeded(verify(*root)),"invalid multi FASED IR");
      require(snapshot(original.getOperation())==originalBody,"original target changed");
      auto top=named(c,c.getName());auto updated=c->getAttrOfType<ArrayAttr>("rawAnnotations");require(updated.size()==raw.size(),"annotation loss");
      for(unsigned i=0;i<n;++i) {
        auto e=named(c,goldengate::indexedFASEDName("GGFASEDTokenEngine",i));
        auto before=cast<DictionaryAttr>(raw[12*i]);auto after=cast<DictionaryAttr>(updated[12*i]);
        require(e->getAttr("goldengate.bridgeConstructor")==before.get("widgetConstructorKey"),"constructor mismatch");
        auto target=goldengate::resolveAnnotationTarget(c,after.getAs<StringAttr>("target").getValue(),error);
        require(target && target->module==e && target->port && *target->port==2,"wrong engine endpoint");
        for(unsigned j=0;j<11;++j) {
          auto channel=cast<DictionaryAttr>(updated[12*i+j+1]);require(channel.get("clock")==cast<DictionaryAttr>(raw[12*i+j+1]).get("clock"),"target clock changed");
          for(auto attr:channel.getAs<ArrayAttr>(j<6?"sinks":"sources")) {
            auto t=goldengate::resolveAnnotationTarget(c,cast<StringAttr>(attr).getValue(),error);require(t && t->module==e,"cross-model channel transfer");
          }
        }
        for(StringRef base:{"fased_timing","fased_ingress","fased_readiness","fased_tfire","fased_ingress_reset","fased_egress_reset","fased_model_reset"}) {
          unsigned matches=0;for(auto p:top.getPorts())matches+=p.name==goldengate::indexedFASEDName(base,i);require(matches==1,"lost independent boundary");
        }
        Interpreter sim(e);
        for(unsigned bits=0;bits<256;++bits) {
          sim.memo.clear();
          bool valid=bits&1,ready=bits&2,capacity=bits&4,write=bits&8,read=bits&16,tr=bits&32,idle=bits&64,reset=bits&128;
          sim.put(e.getArgument(2),"toHost.hValid",valid);sim.put(e.getArgument(2),"fromHost.hReady",ready);sim.put(e.getArgument(2),"hBits.reset",tr);
          sim.put(e.getArgument(4),"hReady",capacity);sim.put(e.getArgument(5),"writeValid",write);sim.put(e.getArgument(5),"readValid",read);sim.put(e.getArgument(5),"hostMemIdle",idle);sim.put(e.getArgument(1),"",reset);
          bool offer=valid&&ready&&write&&read&&(!tr||idle),fire=offer&&capacity;
          require(sim.output(e.getArgument(6),"").getZExtValue()==fire,"target-fire equation");
          require(sim.output(e.getArgument(7),"").getZExtValue()==(reset||(tr&&offer)),"ingress reset equation");
          require(sim.output(e.getArgument(8),"").getZExtValue()==(reset||(tr&&fire)),"egress reset equation");
          require(sim.output(e.getArgument(9),"").getZExtValue()==tr,"model reset equation");++cases;
        }
        ++models;
      }
      requirePass(goldengate::addFASEDHostOutstanding(c,error),error);
      require(succeeded(verify(*root)),"invalid independent host-counter graph");
      const unsigned flights[]{1,3,10,17,33,2,8,16};
      for(unsigned i=0;i<n;++i) {
        auto helper=named(c,goldengate::indexedFASEDName("GGFASEDHostOutstanding",i));
        Interpreter sim(helper);SmallVector<Value> state;for(auto r:helper.getOps<RegResetOp>())state.push_back(r.getResult());
        require(state.size()==2,"independent counter state missing");
        unsigned limit=std::min(base,flights[i%8]),width=llvm::Log2_64_Ceil(limit+1),mask=(1u<<width)-1;
        require(sim.width(state[0])==width && sim.width(state[1])==width,"per-model counter capacity conflated");
        const StringRef inputs[]{"arReady","arValid","rReady","rValid","rLast","awReady","awValid","bReady","bValid"};
        for(unsigned trial=0;trial<400;++trial) {
          unsigned reads=rng()&mask,writes=rng()&mask,flags=rng()&1023;
          sim.memo.clear();sim.state[state[0]]=APInt(width,reads);sim.state[state[1]]=APInt(width,writes);
          auto flag=[&](unsigned b){return (flags>>b)&1;};sim.put(sim.arg(1),"",flag(9));
          for(unsigned j=0;j<9;++j)sim.put(sim.arg(2),inputs[j],flag(j));
          require(sim.output(sim.arg(3),"").getZExtValue()==(!reads&&!writes),"per-model idle state");
          require(sim.output(sim.arg(4),"").getZExtValue()==bool(reads),"per-model read inflight");
          auto next=[&](unsigned value,bool inc,bool dec){return flag(9)?0u:inc==dec?value:inc&&value<limit?value+1:dec&&value?value-1:value;};
          sim.edge();require(sim.state[state[0]].getZExtValue()==next(reads,flag(0)&&flag(1),flag(2)&&flag(3)&&flag(4)),"read count differs");
          require(sim.state[state[1]].getZExtValue()==next(writes,flag(5)&&flag(6),flag(7)&&flag(8)),"write count differs");++counterCases;
        }
        std::string phase=selected?"GGSelectedPrintFASEDHostOutstandingWrapper":"GGFASEDHostOutstandingWrapper";
        if(i+1<n)phase+="_"+std::to_string(i);auto owner=named(c,phase);Interpreter wired(owner);
        InstanceOp inner,counter;for(auto inst:owner.getOps<InstanceOp>())if(inst.getName()=="sim")inner=inst;else counter=inst;
        require(bool(inner)&&bool(counter),"counter wrapper instances missing");
        auto port=[&](FModuleOp m,StringRef name){for(unsigned j=0;j<m.getNumPorts();++j)if(m.getPortName(j)==name)return j;throw std::runtime_error("counter wrapper port missing");};
        auto predecessor=named(c,inner.getModuleName());
        auto readiness=inner.getResult(port(predecessor,goldengate::indexedFASEDName("fased_readiness",i)));
        auto egress=owner.getArgument(port(owner,goldengate::indexedFASEDName("fased_egress_readiness",i)));
        auto transactions=owner.getArgument(port(owner,goldengate::indexedFASEDName("fased_host_transactions",i)));
        for(unsigned trial=0;trial<8;++trial) {
          wired.memo.clear();wired.put(counter.getResult(3),"",trial&1);wired.put(counter.getResult(4),"",bool(trial&2));
          wired.put(egress,"readValid",trial&1);wired.put(egress,"writeValid",bool(trial&2));
          require(wired.output(readiness,"readValid").getZExtValue()==(trial&1),"cross-model read readiness");
          require(wired.output(readiness,"writeValid").getZExtValue()==bool(trial&2),"cross-model write readiness");
          require(wired.output(readiness,"hostMemIdle").getZExtValue()==(trial&1),"cross-model host idle");
          for(auto input:inputs){wired.put(transactions,input,trial&1);require(wired.output(counter.getResult(2),input).getZExtValue()==(trial&1),"cross-model host transaction");}
        }
      }
    }
    for(unsigned bad=0;bad<7;++bad) {
      auto root=multipleFASED(ctx,4,true,false,false);auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
      auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(raw.begin(),raw.end());
      if(bad<2){NamedAttrList d(cast<DictionaryAttr>(rows[36]));if(!bad)d.erase("widgetConstructorKey");else d.set("channelMapping",cast<DictionaryAttr>(rows[0]).get("channelMapping"));rows[36]=d.getDictionary(&ctx);}
      if(bad==2 || bad==3){unsigned j=bad==2?1:5;NamedAttrList d(cast<DictionaryAttr>(rows[37+j]));if(bad==2)d.set("clock",b.getStringAttr("different"));else {NamedAttrList info(cast<DictionaryAttr>(d.get("channelInfo")));info.set("latency",b.getIntegerAttr(b.getIntegerType(128),1));d.set("channelInfo",info.getDictionary(&ctx));}rows[37+j]=d.getDictionary(&ctx);}
      if(bad==4){b.setInsertionPointToEnd(c.getBodyBlock());b.create<FModuleOp>(c.getLoc(),b.getStringAttr("GGFASEDTokenEngine_3"),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});}
      if(bad>=5){NamedAttrList d(cast<DictionaryAttr>(rows[36]));NamedAttrList key(cast<DictionaryAttr>(d.get("widgetConstructorKey")));NamedAttrList widths(cast<DictionaryAttr>(key.get("axi4Widths")));widths.set(bad==5?"idBits":"addrBits",bad==5?Attribute(b.getIntegerAttr(b.getIntegerType(128),4)):Attribute(b.getBoolAttr(true)));key.set("axi4Widths",widths.getDictionary(&ctx));d.set("widgetConstructorKey",key.getDictionary(&ctx));rows[36]=d.getDictionary(&ctx);}
      c->setAttr("rawAnnotations",b.getArrayAttr(rows));auto before=snapshot(*root);
      require(failed(goldengate::addFASEDTokenEngine(c,error)) && !error.empty() && snapshot(*root)==before,"late multi-model preflight mutated IR");
      error.clear();
      require(failed(goldengate::attachFASEDTokenEngine(c,c.getName(),error)) &&
          !error.empty() && snapshot(*root)==before,
          "late selected multi-model preflight mutated IR");
    }
    for(unsigned bad=0;bad<4;++bad) {
      auto root=multipleFASED(ctx,4,true,false,false);auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
      requirePass(goldengate::addFASEDTokenEngine(c,error),error);auto last=named(c,"GGFASEDTokenEngine_3");
      if(bad<2) {
        NamedAttrList key(last->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor"));
        key.set("axi4Edge",bad==0?b.getDictionaryAttr({}):b.getDictionaryAttr({b.getNamedAttr("maxFlight",b.getIntegerAttr(b.getIntegerType(128),1))}));
        last->setAttr("goldengate.bridgeConstructor",key.getDictionary(&ctx));
        auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(raw.begin(),raw.end());NamedAttrList row(cast<DictionaryAttr>(rows[36]));row.set("widgetConstructorKey",key.getDictionary(&ctx));rows[36]=row.getDictionary(&ctx);c->setAttr("rawAnnotations",b.getArrayAttr(rows));
      }
      if(bad==2){b.setInsertionPointToEnd(c.getBodyBlock());b.create<FModuleOp>(c.getLoc(),b.getStringAttr("GGFASEDHostOutstanding_3"),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});}
      if(bad==3)last->setAttr("goldengate.fasedModelIndex",b.getBoolAttr(true));
      auto before=snapshot(*root);require(failed(goldengate::addFASEDHostOutstanding(c,error)) && !error.empty() && snapshot(*root)==before,"late host-counter rejection mutated IR");
    }
    llvm::outs()<<"Multi FASED token/counters: 80 combinations, "<<models<<" engines, "<<cases<<" gate cases, "<<counterCases<<" counter cases, eleven atomic rejections passed\n";return 0;
  }catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

#endif

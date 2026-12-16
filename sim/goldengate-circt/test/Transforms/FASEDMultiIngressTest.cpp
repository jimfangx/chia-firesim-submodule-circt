// See LICENSE for license details.
#define GOLDENGATE_MULTI_TOKEN_FIXTURE_ONLY
#include "FASEDMultiTokenTest.cpp"
#include "goldengate/FASEDIngressAWQueue.h"
#include "goldengate/FASEDIngressWQueue.h"
#include "goldengate/FASEDIngressARQueue.h"
#include "goldengate/FASEDIngressCredits.h"
#include "goldengate/FASEDIngressOrder.h"
#include "goldengate/FASEDIngressIssue.h"
#include "goldengate/FASEDIngressDeadlock.h"

static constexpr unsigned burstBeats[]{1,3,8,17,4,2,16,5};
using Stage=LogicalResult(*)(CircuitOp,std::string &);
static Stage stages[]{goldengate::addFASEDTokenEngine,goldengate::addFASEDHostOutstanding,
  goldengate::addFASEDIngressAWQueue,goldengate::addFASEDIngressWQueue,
  goldengate::addFASEDIngressARQueue,goldengate::addFASEDIngressCredits,
  goldengate::addFASEDIngressOrder,goldengate::addFASEDIngressIssue,
  goldengate::addFASEDIngressDeadlock};
static OwningOpRef<ModuleOp> ingressFixture(MLIRContext &ctx,unsigned count,bool selected,unsigned base) {
  auto root=multipleFASED(ctx,count,true,selected,true);auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
  auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(raw.begin(),raw.end());
  for(unsigned i=0;i<count;++i) {
    NamedAttrList row(cast<DictionaryAttr>(rows[12*i])),key(cast<DictionaryAttr>(row.get("widgetConstructorKey")));
    NamedAttrList edge(cast<DictionaryAttr>(key.get("axi4Edge")));edge.set("maxWriteTransfer",b.getI64IntegerAttr(burstBeats[i%8]));
    edge.set("maxReadTransfer",b.getI64IntegerAttr(8));key.set("axi4Edge",edge.getDictionary(&ctx));
    row.set("widgetConstructorKey",key.getDictionary(&ctx));rows[12*i]=row.getDictionary(&ctx);
  }
  c->setAttr("rawAnnotations",b.getArrayAttr(rows));c->setAttr("goldengate.fasedBaseCapacity",b.getI64IntegerAttr(base));return root;
}
static unsigned portNumber(FModuleOp m,StringRef name) {
  for(unsigned i=0;i<m.getNumPorts();++i)if(m.getPortName(i)==name)return i;
  throw std::runtime_error("missing port "+name.str()+" on "+m.getName().str());
}
static void exportIngress(CircuitOp c,unsigned count) {
  auto *ctx=c.getContext();OpBuilder b(ctx);auto loc=c.getLoc();auto bit=UIntType::get(ctx,1,false);
  SmallVector<PortInfo> ports{{b.getStringAttr("clock"),ClockType::get(ctx),Direction::In},{b.getStringAttr("reset"),bit,Direction::In}};
  SmallVector<SmallVector<FModuleOp>> models;std::set<Operation*> keep;
  for(unsigned i=0;i<count;++i) {
    auto n=[&](StringRef base){return goldengate::indexedFASEDName(base,i);};
    unsigned limit,width;std::string error;auto engine=named(c,n("GGFASEDTokenEngine"));
    requirePass(goldengate::getFASEDRequestLimitProfile(c,engine->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor"),limit,width,error),error);
    SmallVector<FModuleOp> defs{named(c,n("GGFASEDIngressAW")),named(c,n("GGFASEDIngressWQueue"+std::to_string(2*burstBeats[i%8]))),
      named(c,n("GGFASEDIngressARQueue4")),named(c,n("GGFASEDIngressCredits")),named(c,n("GGFASEDIngressOrder"+std::to_string(2*limit))),named(c,n("GGFASEDIngressIssue"))};
    models.push_back(defs);for(auto m:defs)keep.insert(m.getOperation());
    keep.insert(named(c,n("GGFASEDIngressAWQueue"+std::to_string(limit))).getOperation());
    keep.insert(named(c,n("GGFASEDIngressDeadlock")).getOperation());
    auto port=[&](StringRef name,Type type,Direction dir){ports.push_back({b.getStringAttr(name.str()+"_"+std::to_string(i)),type,dir});};
    port("ingress",defs[0].getPortType(2),Direction::In);port("requests",defs[5].getPortType(11),Direction::Out);
    for(StringRef name:{"relaxed","hostMemIdle","hostReadInflight","queueReset"})port(name,bit,Direction::In);
  }
  b.setInsertionPointToEnd(c.getBodyBlock());auto top=b.create<FModuleOp>(loc,b.getStringAttr("MultiFASEDIngressNative"),ConventionAttr::get(ctx,Convention::Internal),ports);keep.insert(top.getOperation());
  b.setInsertionPointToStart(top.getBodyBlock());
  auto connect=[&](Value d,Value s){b.create<ConnectOp>(loc,d,s);};auto field=[&](Value v,StringRef n)->Value{return b.create<SubfieldOp>(loc,v,n);};
  auto both=[&](Value a,Value z)->Value{return b.create<AndPrimOp>(loc,a,z);};
  auto fire=[&](Value v)->Value{return both(field(v,"valid"),field(v,"ready"));};
  for(unsigned i=0;i<count;++i) {
    SmallVector<InstanceOp> inst;for(auto m:models[i])inst.push_back(b.create<InstanceOp>(loc,m,m.getName()));
    auto aw=inst[0],w=inst[1],ar=inst[2],credits=inst[3],order=inst[4],issue=inst[5];
    auto arg=[&](unsigned j){return top.getArgument(2+6*i+j);};
    for(auto x:inst){connect(x.getResult(0),top.getArgument(0));connect(x.getResult(1),arg(5));}
    connect(aw.getResult(2),arg(0));connect(w.getResult(2),aw.getResult(4));connect(ar.getResult(2),aw.getResult(5));
    connect(credits.getResult(2),arg(2));connect(credits.getResult(3),aw.getResult(6));connect(credits.getResult(4),w.getResult(4));
    connect(credits.getResult(5),fire(aw.getResult(3)));connect(credits.getResult(6),both(fire(w.getResult(3)),field(field(w.getResult(3),"bits"),"last")));
    connect(order.getResult(2),ar.getResult(4));connect(order.getResult(3),field(credits.getResult(7),"writeReqDone"));
    connect(issue.getResult(2),arg(2));connect(issue.getResult(3),arg(3));connect(issue.getResult(4),arg(4));
    connect(issue.getResult(5),field(credits.getResult(7),"awEmpty"));connect(issue.getResult(6),field(credits.getResult(7),"wEmpty"));
    auto issueOrder=issue.getResult(7);connect(field(issueOrder,"valid"),order.getResult(7));connect(field(issueOrder,"bits"),order.getResult(8));connect(order.getResult(4),field(issueOrder,"ready"));
    connect(issue.getResult(8),aw.getResult(3));connect(issue.getResult(9),w.getResult(3));connect(issue.getResult(10),ar.getResult(3));connect(arg(1),issue.getResult(11));
    auto context=aw.getResult(aw.getNumResults()-1);connect(field(context,"relaxed"),arg(2));
    for(StringRef n:{"awEmpty","wEmpty"})connect(field(context,n),field(credits.getResult(7),n));connect(field(context,"orderValid"),order.getResult(7));
  }
  for(auto m:llvm::make_early_inc_range(c.getOps<FModuleOp>()))if(!keep.count(m.getOperation()))m.erase();
  c.setName("MultiFASEDIngressNative");c->setAttr("rawAnnotations",b.getArrayAttr({}));
}

static std::string normalizeModelName(StringRef name,unsigned index) {
  if(!index)return name.str();auto suffix="_"+std::to_string(index);
  if((name.starts_with("GGFASEDIngress")||name.starts_with("fased_"))&&name.ends_with(suffix))return name.drop_back(suffix.size()).str();return name.str();
}
static std::string canonicalIngress(FModuleOp module,unsigned index) {
  auto copy=cast<FModuleOp>(module->clone());OpBuilder b(module.getContext());
  std::function<Attribute(Attribute)> rewrite=[&](Attribute a)->Attribute {
    if(auto v=dyn_cast<StringAttr>(a))return b.getStringAttr(normalizeModelName(v.getValue(),index));
    if(auto v=dyn_cast<FlatSymbolRefAttr>(a))return FlatSymbolRefAttr::get(module.getContext(),normalizeModelName(v.getValue(),index));
    if(auto v=dyn_cast<ArrayAttr>(a)){SmallVector<Attribute> xs;for(auto x:v)xs.push_back(rewrite(x));return b.getArrayAttr(xs);}return a;
  };
  copy->walk([&](Operation *op){NamedAttrList attrs;for(auto a:op->getAttrs())attrs.set(a.getName(),rewrite(a.getValue()));op->setAttrs(attrs.getDictionary(module.getContext()));});
  auto text=canonicalModule(copy);copy.erase();return text;
}
static std::multiset<std::string> helperConnections(CircuitOp c,FModuleOp owner,unsigned index,bool includeAll=false) {
  auto portLabel=[&](StringRef name){
    if(index&&name.starts_with("fased_")&&!name.ends_with("_"+std::to_string(index)))return "foreign."+name.str();return normalizeModelName(name,index);
  };
  std::function<std::string(Value)> label=[&](Value value)->std::string {
    if(auto arg=dyn_cast<BlockArgument>(value))return "port."+portLabel(owner.getPortName(arg.getArgNumber()));
    if(auto f=value.getDefiningOp<SubfieldOp>())return label(f.getInput())+"."+f.getFieldName().str();
    if(auto instance=value.getDefiningOp<InstanceOp>()) {
      auto result=cast<OpResult>(value);auto def=named(c,instance.getModuleName());
      return (instance.getName()=="sim"?"sim.":"helper.")+portLabel(def.getPortName(result.getResultNumber()));
    }
    if(auto *op=value.getDefiningOp()) {
      std::string text=op->getName().getStringRef().str();llvm::raw_string_ostream os(text);op->getAttrDictionary().print(os);os<<"(";for(auto operand:op->getOperands())os<<label(operand)<<",";os<<")";return os.str();
    }
    throw std::runtime_error("unexpected wrapper connection expression");
  };
  std::multiset<std::string> result;
  for(auto &op:*owner.getBodyBlock()) {
    Value dest,source;if(auto x=dyn_cast<ConnectOp>(op)){dest=x.getDest();source=x.getSrc();}else if(auto x=dyn_cast<StrictConnectOp>(op)){dest=x.getDest();source=x.getSrc();}else continue;
    auto d=label(dest),v=label(source);
    std::function<void(Type,std::string,bool)> leaves=[&](Type type,std::string path,bool flip) {
      if(auto bundle=dyn_cast<BundleType>(type)){for(auto e:bundle.getElements())leaves(e.type,path+"."+e.name.getValue().str(),flip^e.isFlip);return;}
      if(auto vector=dyn_cast<FVectorType>(type)){for(unsigned i=0;i<vector.getNumElements();++i)leaves(vector.getElementType(),path+"["+std::to_string(i)+"]",flip);return;}
      auto dest=d+path,source=v+path;if(flip)std::swap(dest,source);
      if(includeAll||StringRef(dest).starts_with("helper.")||StringRef(source).starts_with("helper.")||(owner.getName().contains("FASEDIngressIssueWrapper")&&(StringRef(dest).starts_with("sim.fased_host_transactions.")||StringRef(source).starts_with("sim.fased_host_transactions."))))result.insert(dest+" <- "+source);
    };leaves(dest.getType(),"",false);
  }return result;
}

static void checkDeadlockContext(CircuitOp c,unsigned index) {
  auto gates=named(c,goldengate::indexedFASEDName("GGFASEDIngressAW",index));std::map<std::string,FModuleOp> defs;for(auto m:c.getOps<FModuleOp>())defs.emplace(m.getName().str(),m);
  std::map<Operation*,unsigned> memo;std::set<Operation*> active;
  std::function<unsigned(FModuleOp)> count=[&](FModuleOp m){if(auto it=memo.find(m.getOperation());it!=memo.end())return it->second;require(active.insert(m.getOperation()).second,"recursive ingress hierarchy");unsigned result=m==gates;for(auto inst:m.getOps<InstanceOp>())if(auto it=defs.find(inst.getModuleName().str());it!=defs.end())result=std::min(2u,result+count(it->second));active.erase(m.getOperation());memo[m.getOperation()]=result;return result;};
  auto parent=named(c,c.getName());require(count(parent)==1,"ingress gates need one live path");bool root=true;
  const auto context=goldengate::indexedFASEDName("fased_ingress_deadlock_context",index);
  while(parent!=gates) {
    InstanceOp next;for(auto inst:parent.getOps<InstanceOp>())if(auto it=defs.find(inst.getModuleName().str());it!=defs.end()&&count(it->second)){require(!next,"ambiguous live ingress path");next=inst;}
    require(bool(next),"broken live ingress path");auto child=defs.at(next.getModuleName().str());auto input=portNumber(child,context);auto type=cast<BundleType>(child.getPortType(input));auto connections=helperConnections(c,parent,index,true);
    const auto prefix=next.getName()=="sim"?"sim.":"helper.";
    for(StringRef field:{"relaxed","awEmpty","wEmpty","orderValid"}) {
      if(!type.getElement(field))continue;std::string source;
      if(field=="orderValid") {
        bool parentHasOrder=false;
        for(auto p:parent.getPorts())if(p.name==context)parentHasOrder=bool(cast<BundleType>(p.type).getElement("orderValid"));
        source=parentHasOrder?"port.fased_ingress_deadlock_context.orderValid":std::string(prefix)+"fased_ingress_order.valid";
      } else source=root?(field=="relaxed"?"port.fased_ingress_relaxed":"port.fased_ingress_credits."+field.str()):"port.fased_ingress_deadlock_context."+field.str();
      require(connections.count(std::string(prefix)+"fased_ingress_deadlock_context."+field.str()+" <- "+source)==1,"cross-model or missing deadlock context driver");
    }
    parent=child;root=false;
  }
  for(StringRef base:{"GGFASEDIngressAW","GGFASEDIngressCredits","GGFASEDIngressIssue","GGFASEDIngressDeadlock"}) {
    auto target=named(c,goldengate::indexedFASEDName(base,index));memo.clear();
    std::function<unsigned(FModuleOp)> uses=[&](FModuleOp m){if(auto it=memo.find(m.getOperation());it!=memo.end())return it->second;require(active.insert(m.getOperation()).second,"recursive helper path");unsigned result=m==target;for(auto inst:m.getOps<InstanceOp>())if(auto it=defs.find(inst.getModuleName().str());it!=defs.end())result=std::min(2u,result+uses(it->second));active.erase(m.getOperation());memo[m.getOperation()]=result;return result;};require(uses(named(c,c.getName()))==1,"ingress helper needs unique live path");
  }
}
static unsigned checkIngressReplay(CircuitOp c,unsigned index,unsigned count) {
  auto key=named(c,goldengate::indexedFASEDName("GGFASEDTokenEngine",index))->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor");
  auto geometry=goldengate::getFASEDGeometryFromConstructor(key);auto *ctx=c.getContext();OpBuilder b(ctx);bool selected=c.getName().starts_with("GGSelectedPrint");
  auto root=fixture(*ctx,true,selected,false,geometry.addrBits,false,geometry.dataBits,geometry.idBits);auto single=*root->getOps<CircuitOp>().begin();
  auto raw=single->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(raw.begin(),raw.end());NamedAttrList row(cast<DictionaryAttr>(rows[0]));row.set("widgetConstructorKey",key);rows[0]=row.getDictionary(ctx);single->setAttr("rawAnnotations",b.getArrayAttr(rows));
  single->setAttr("goldengate.fasedBaseCapacity",c->getAttr("goldengate.fasedBaseCapacity"));std::string error;
  for(auto stage:stages)requirePass(stage(single,error),error);require(succeeded(verify(*root)),"invalid isolated ingress replay");
  unsigned limit,width;requirePass(goldengate::getFASEDRequestLimitProfile(c,key,limit,width,error),error);
  SmallVector<std::string> helpers{"GGFASEDIngressAWQueue"+std::to_string(limit),"GGFASEDIngressAW","GGFASEDIngressWQueue"+std::to_string(2*geometry.writeBeats),"GGFASEDIngressARQueue4","GGFASEDIngressCredits","GGFASEDIngressOrder"+std::to_string(2*limit),"GGFASEDIngressIssue","GGFASEDIngressDeadlock"};
  for(auto &name:helpers) {
    auto actual=canonicalIngress(named(c,goldengate::indexedFASEDName(name,index)),index),expected=canonicalIngress(named(single,name),0);
    if(actual!=expected){std::error_code ec;llvm::raw_fd_ostream out("/tmp/multi-fased-ingress-replay-mismatch.mlir",ec);if(!ec)out<<"// actual\n"<<actual<<"\n// expected\n"<<expected;}
    require(actual==expected,"isolated ingress helper differs: "+name);
  }
  for(StringRef name:{"AW","WQueue","ARQueue","Credits","Order","Issue"}) {
    auto base="GG"+std::string(selected?"SelectedPrint":"")+"FASEDIngress"+name.str()+"Wrapper";
    auto owner=named(c,index+1==count?base:base+"_"+std::to_string(index));
    auto actual=helperConnections(c,owner,index),expected=helperConnections(single,named(single,base),0);
    if(actual!=expected){std::error_code ec;llvm::raw_fd_ostream out("/tmp/multi-fased-ingress-routes.txt",ec);if(!ec){out<<"actual\n";for(auto &v:actual)out<<v<<'\n';out<<"expected\n";for(auto &v:expected)out<<v<<'\n';}}
    require(actual==expected,"isolated ingress wrapper routes differ: "+name.str());
  }return helpers.size();
}
static std::string snapshotAttr(Attribute attr){std::string text;llvm::raw_string_ostream os(text);attr.print(os);return os.str();}
static void checkIngressProduction(MLIRContext &ctx,const char *annotationFile,const char *irFile,const char *outputFile) {
  auto source=llvm::MemoryBuffer::getFile(annotationFile);require(bool(source),"source annotation input");auto json=llvm::json::parse((*source)->getBuffer());require(bool(json)&&json->getAsArray(),"source annotations array");
  OpBuilder b(&ctx);std::multiset<std::string> expected;
  for(auto &v:*json->getAsArray())if(auto row=v.getAsObject())if(auto widget=row->getString("widgetClass");widget&&*widget=="midas.models.FASEDMemoryTimingModel")expected.insert(snapshotAttr(importConstructor(*row->get("widgetConstructorKey"),b)));
  auto root=parseSourceFile<ModuleOp>(irFile,&ctx);require(bool(root)&&succeeded(verify(*root)),"production ingress snapshot invalid");auto c=*root->getOps<CircuitOp>().begin();unsigned count;std::string error;requirePass(goldengate::getFASEDModelCount(c,count,error),error);unsigned matched=0;
  for(unsigned i=0;i<count;++i){auto key=named(c,goldengate::indexedFASEDName("GGFASEDTokenEngine",i))->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor");auto it=expected.find(snapshotAttr(key));require(it!=expected.end(),"source constructor changed");expected.erase(it);matched+=checkIngressReplay(c,i,count);checkDeadlockContext(c,i);}
  require(expected.empty(),"source models disappeared");std::error_code ec;llvm::raw_fd_ostream out(outputFile,ec);require(!ec,"production ingress report output");out<<llvm::formatv("{0:2}",llvm::json::Value(llvm::json::Object{{"passed",true},{"models",count},{"exact_helper_body_matches",matched},{"wrapper_route_matches",6*count},{"source_constructors_preserved",true}}))<<'\n';
}
#ifndef GOLDENGATE_MULTI_INGRESS_FIXTURE_ONLY
int main(int argc,char **argv) {
  try {
    MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();std::string error;
    if(argc==5&&StringRef(argv[1])=="--check-production"){checkIngressProduction(ctx,argv[2],argv[3],argv[4]);return 0;}
    if(argc==4) {
      unsigned count=std::stoul(argv[2]),base=std::stoul(argv[3]);require(count>=2&&count<=8&&(base==16||base==32),"export parameters");
      auto root=ingressFixture(ctx,count,false,base);auto c=*root->getOps<CircuitOp>().begin();
      for(auto stage:stages){requirePass(stage(c,error),error);require(succeeded(verify(*root)),"invalid ingress stage IR");}
      exportIngress(c,count);require(succeeded(verify(*root)),"invalid ingress export");std::error_code ec;llvm::raw_fd_ostream out(argv[1],ec);require(!ec,"export output");root->print(out);out<<'\n';return 0;
    }
    require(argc==1,"expected no args or output.mlir count base");unsigned combinations=0,models=0,rejections=0;
    for(unsigned count:{1u,2u,3u,4u,8u})for(bool selected:{false,true})for(unsigned base:{16u,32u}) {
      auto root=ingressFixture(ctx,count,selected,base);auto c=*root->getOps<CircuitOp>().begin();
      auto original=named(c,c.getName());auto originalText=snapshot(original);auto annotations=c->getAttrOfType<ArrayAttr>("rawAnnotations");
      for(auto stage:stages){requirePass(stage(c,error),error);require(succeeded(verify(*root)),"invalid combined ingress stage");}
      require(snapshot(original)==originalText,"ingress modified original target");auto raw=c->getAttrOfType<ArrayAttr>("rawAnnotations");require(raw.size()==annotations.size(),"ingress lost annotations");
      for(unsigned i=0;i<count;++i) {
        auto n=[&](StringRef base){return goldengate::indexedFASEDName(base,i);};
        require(named(c,n("GGFASEDTokenEngine"))->getAttr("goldengate.bridgeConstructor")==cast<DictionaryAttr>(annotations[12*i]).get("widgetConstructorKey"),"ingress changed constructor");
        auto gates=named(c,n("GGFASEDIngressAW"));require(gates.getPortName(gates.getNumPorts()-1)==n("fased_ingress_deadlock_context"),"deadlock context missing");
        auto issue=named(c,n("GGFASEDIngressIssue"));auto geom=goldengate::getFASEDGeometryFromConstructor(cast<DictionaryAttr>(annotations[12*i]).getAs<DictionaryAttr>("widgetConstructorKey"));
        auto address=cast<BundleType>(cast<BundleType>(issue.getPortType(8)).getElement("bits")->type);require(address.getElement("id")->type==UIntType::get(&ctx,geom.idBits,false),"ingress lost ID width");
        require(named(c,n("GGFASEDIngressDeadlock")).getOps<AssertOp>().begin()!=named(c,n("GGFASEDIngressDeadlock")).getOps<AssertOp>().end(),"deadlock assertions missing");checkIngressReplay(c,i,count);checkDeadlockContext(c,i);++models;
      }++combinations;
    }
    for(unsigned rejectStage=2;rejectStage<9;++rejectStage) {
      auto root=ingressFixture(ctx,4,false,32);auto c=*root->getOps<CircuitOp>().begin();for(unsigned j=0;j<rejectStage;++j)requirePass(stages[j](c,error),error);
      auto top=named(c,c.getName());unsigned p=top.getNumPorts();
      for(unsigned j=0;j<top.getNumPorts();++j)if(top.getPortName(j)=="fased_ingress_reset_3")p=j;
      require(p<top.getNumPorts(),"late invalid boundary missing");auto names=llvm::to_vector(top.getPortNames());names[p]=StringAttr::get(&ctx,"broken_reset_3");top.setPortNames(names);
      if(rejectStage==8){OpBuilder b(&ctx);b.setInsertionPointToEnd(c.getBodyBlock());b.create<FModuleOp>(c.getLoc(),b.getStringAttr("GGFASEDIngressDeadlock_3"),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});}
      auto before=snapshot(*root);
      require(failed(stages[rejectStage](c,error))&&!error.empty()&&snapshot(*root)==before,"late ingress preflight changed IR");++rejections;
    }
    llvm::outs()<<"Multi FASED ingress: "<<combinations<<" combinations, "<<models<<" models, "<<rejections<<" atomic rejections passed\n";return 0;
  }catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

#endif

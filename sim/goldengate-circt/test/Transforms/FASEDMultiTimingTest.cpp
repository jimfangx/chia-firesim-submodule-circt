// See LICENSE for license details.
#define GOLDENGATE_MULTI_EGRESS_FIXTURE_ONLY
#include "FASEDMultiEgressTest.cpp"
#include "goldengate/FASEDTimingCycle.h"
#include "goldengate/FASEDReadLatency.h"
#include "goldengate/FASEDWriteLatency.h"
#include "goldengate/FASEDTimingAWQueue.h"
#include "goldengate/FASEDWritePairing.h"
#include "goldengate/FASEDWriteRetirement.h"
#include "goldengate/FASEDWriteAdmission.h"
#include "goldengate/FASEDReadAdmission.h"
#include "goldengate/FASEDModelStage.h"
static Stage timingStages[]{goldengate::addFASEDTimingCycle,goldengate::addFASEDReadLatency,
  goldengate::addFASEDWriteLatency,goldengate::addFASEDTimingAWQueue,
  goldengate::addFASEDWritePairing,goldengate::bindFASEDWriteRetirement,
  goldengate::bindFASEDWriteAdmission,goldengate::bindFASEDReadAdmission};
static constexpr const char *timingStems[]{"TimingCycle","ReadLatency","WriteLatency","TimingAWQueue","WritePairing","WriteRetirement","WriteAdmission","ReadAdmission"};
static constexpr const char *timingHelpers[]{"GGFASEDTimingCycle","GGFASEDReadLatency10","GGFASEDWriteLatency10","GGFASEDTimingAWQueue10","GGFASEDWritePairing","GGFASEDReadAdmission"};
static void constructTiming(CircuitOp c,std::string &error,unsigned through=8) {
  constructEgress(c,error);
  for(unsigned i=0;i<through;++i)requirePass(timingStages[i](c,error),error);
}
static std::string timingWrapper(CircuitOp c,StringRef stem,unsigned index,unsigned count) {
  auto base="GG"+std::string(c.getName().starts_with("GGSelectedPrint")?"SelectedPrint":"")+"FASED"+stem.str()+"Wrapper";
  return index+1==count?base:base+"_"+std::to_string(index);
}
// Follow the actual observation drivers through every intervening model wrapper.
// This independently verifies the feedback closed by the retirement builders.
static unsigned checkObservation(CircuitOp c,unsigned index,unsigned count,bool read) {
  auto top=named(c,timingWrapper(c,read?"ReadAdmission":"WriteRetirement",index,count));
  InstanceOp sim;for(auto i:top.getOps<InstanceOp>())if(i.getInstanceName()=="sim")sim=i;
  require(bool(sim),"missing timing sim");
  auto module=named(c,sim.getModuleName());
  auto observation=goldengate::indexedFASEDName(read?"fased_accepted_r_last_fire":"fased_accepted_b_fire",index);
  unsigned port=portNumber(module,observation),hops=0;
  if(read){InstanceOp counter;for(auto i:top.getOps<InstanceOp>())if(i.getInstanceName()=="counter")counter=i;require(bool(counter),"read admission counter missing");bool wired=false;for(auto conn:top.getOps<StrictConnectOp>())wired|=conn.getDest()==counter.getResult(4)&&conn.getSrc()==sim.getResult(port);require(wired,"read retirement bound to another model");}
  else {bool wired=false;for(auto conn:top.getOps<StrictConnectOp>())wired|=conn.getDest()==sim.getResult(portNumber(module,goldengate::indexedFASEDName("fased_target_b_fire",index)))&&conn.getSrc()==sim.getResult(port);require(wired,"write retirement bound to another model");}
  while(true){++hops;require(module.getPortName(port)==observation,"feedback selected another model observation");
    Value out=module.getArgument(port),source;
    for(auto &op:*module.getBodyBlock())if(isa<ConnectOp,StrictConnectOp>(op)&&op.getOperand(0)==out){require(!source,"duplicate feedback driver");source=op.getOperand(1);}
    require(bool(source),"missing feedback driver");
    if(auto result=dyn_cast<OpResult>(source))if(auto child=dyn_cast<InstanceOp>(result.getOwner())){require(child.getInstanceName()=="sim","feedback did not follow sim");module=named(c,child.getModuleName());port=result.getResultNumber();continue;}
    require(module.getName()==timingWrapper(c,"ResponseReleaser",index,count),"feedback terminates on another model");
    std::set<std::string> leaves;std::function<void(Value,std::string)> visit=[&](Value value,std::string path){
      if(auto f=value.getDefiningOp<SubfieldOp>()){visit(f.getInput(),"."+f.getFieldName().str()+path);return;}
      if(auto r=dyn_cast<OpResult>(value))if(auto inst=dyn_cast<InstanceOp>(r.getOwner())){require(inst.getModuleName()==goldengate::indexedFASEDName("GGFASEDResponseReleaser",index),"feedback uses foreign releaser");leaves.insert(inst.getPortNameStr(r.getResultNumber()).str()+path);return;}
      auto *op=value.getDefiningOp();require(op&&isa<AndPrimOp>(op)&&path.empty(),"feedback must be handshake conjunction");for(auto operand:op->getOperands())visit(operand,"");
    };visit(source,"");
    require(leaves==(read?std::set<std::string>{"r.ready","r.valid","r.bits.last"}:std::set<std::string>{"b.ready","b.valid"}),"wrong response fields observed");break;
  }return hops;
}
static unsigned checkTimingReplay(CircuitOp c,unsigned index,unsigned count) {
  auto key=named(c,goldengate::indexedFASEDName("GGFASEDTokenEngine",index))->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor");auto geometry=goldengate::getFASEDGeometryFromConstructor(key);auto *ctx=c.getContext();OpBuilder b(ctx);bool selected=c.getName().starts_with("GGSelectedPrint");
  auto root=fixture(*ctx,true,selected,false,geometry.addrBits,false,geometry.dataBits,geometry.idBits);auto single=*root->getOps<CircuitOp>().begin();auto raw=single->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> rows(raw.begin(),raw.end());NamedAttrList row(cast<DictionaryAttr>(rows[0]));row.set("widgetConstructorKey",key);rows[0]=row.getDictionary(ctx);single->setAttr("rawAnnotations",b.getArrayAttr(rows));single->setAttr("goldengate.fasedBaseCapacity",c->getAttr("goldengate.fasedBaseCapacity"));std::string error;constructTiming(single,error);require(succeeded(verify(*root)),"invalid isolated timing");
  for(auto name:timingHelpers)require(canonicalEgress(named(c,goldengate::indexedFASEDName(name,index)),index)==canonicalEgress(named(single,name),0),"timing helper replay differs: "+std::string(name));
  std::map<std::string,FModuleOp> defs;for(auto m:c.getOps<FModuleOp>())defs.emplace(m.getName().str(),m);
  for(auto name:timingHelpers){auto symbol=goldengate::indexedFASEDName(name,index);std::map<std::string,unsigned> memo;std::set<std::string> active;
    std::function<unsigned(std::string)> visit=[&](std::string name){if(auto it=memo.find(name);it!=memo.end())return it->second;require(active.insert(name).second,"recursive timing hierarchy");unsigned paths=name==symbol;for(auto inst:defs.at(name).getOps<InstanceOp>())if(defs.count(inst.getModuleName().str()))paths=std::min(2u,paths+visit(inst.getModuleName().str()));active.erase(name);memo[name]=paths;return paths;};require(visit(c.getName().str())==1,"timing helper needs exactly one live path");
  }
  for(auto stem:timingStems){auto owner=named(c,timingWrapper(c,stem,index,count)),expected=named(single,timingWrapper(single,stem,0,1));require(helperConnections(c,owner,index)==helperConnections(single,expected,0),"timing wrapper helper connections differ: "+std::string(stem));std::vector<std::string> actualRefs,expectedRefs;for(auto inst:owner.getOps<InstanceOp>())if(inst.getInstanceName()!="sim")actualRefs.push_back(normalizeEgressName(inst.getModuleName(),index));for(auto inst:expected.getOps<InstanceOp>())if(inst.getInstanceName()!="sim")expectedRefs.push_back(inst.getModuleName().str());require(actualRefs==expectedRefs,"timing wrapper references another model helper");}
  checkObservation(c,index,count,false);checkObservation(c,index,count,true);return 6;
}
// Export the exact compiled helper bodies with explicit request/egress cuts.
// Full wrapper feedback is checked independently above and on original targets.
static void exportTiming(CircuitOp c,unsigned count) {
  auto *ctx=c.getContext();OpBuilder b(ctx);auto loc=c.getLoc();auto bit=UIntType::get(ctx,1,false);auto u=[&](unsigned n){return UIntType::get(ctx,n,false);};
  SmallVector<PortInfo> ports{{b.getStringAttr("clock"),ClockType::get(ctx),Direction::In},{b.getStringAttr("reset"),bit,Direction::In}};std::vector<std::vector<FModuleOp>> models;std::set<Operation*> keep;
  for(unsigned i=0;i<count;++i){auto n=[&](StringRef s){return goldengate::indexedFASEDName(s,i);};std::vector<FModuleOp> defs;for(auto name:timingHelpers)defs.push_back(named(c,n(name)));defs.push_back(named(c,n("GGFASEDResponseReleaser")));for(auto def:defs)keep.insert(def.getOperation());models.push_back(defs);
    auto owner=named(c,timingWrapper(c,"ReadLatency",i,count));auto requests=owner.getPortType(portNumber(owner,n("fased_timing_requests")));
    auto port=[&](StringRef name,Type type,Direction dir){ports.push_back({b.getStringAttr(name.str()+"_"+std::to_string(i)),type,dir});};
    port("requests",requests,Direction::In);port("targetRead",defs[6].getPortType(4),Direction::Out);port("targetWrite",defs[6].getPortType(3),Direction::Out);port("egressReq",defs[6].getPortType(5),Direction::Out);port("egressResp",defs[6].getPortType(6),Direction::In);port("readMax",defs[5].getPortType(5),Direction::In);port("writeMax",defs[4].getPortType(6),Direction::In);port("readLatency",u(32),Direction::In);port("writeLatency",u(32),Direction::In);port("cycle",u(64),Direction::Out);port("pendingReads",defs[5].getPortType(7),Direction::Out);port("pendingWrites",defs[4].getPortType(8),Direction::Out);port("fire",bit,Direction::In);port("modelReset",bit,Direction::In);
  }
  b.setInsertionPointToEnd(c.getBodyBlock());auto top=b.create<FModuleOp>(loc,b.getStringAttr("MultiFASEDTimingNative"),ConventionAttr::get(ctx,Convention::Internal),ports);keep.insert(top.getOperation());b.setInsertionPointToStart(top.getBodyBlock());
  auto connect=[&](Value d,Value s){b.create<ConnectOp>(loc,d,s);};auto f=[&](Value v,StringRef n)->Value{return b.create<SubfieldOp>(loc,v,n);};auto both=[&](Value a,Value z)->Value{return b.create<AndPrimOp>(loc,a,z);};auto accepted=[&](Value v)->Value{return both(f(v,"ready"),f(v,"valid"));};
  for(unsigned i=0;i<count;++i){std::vector<InstanceOp> inst;for(auto def:models[i])inst.push_back(b.create<InstanceOp>(loc,def,def.getName()));auto timer=inst[0],rd=inst[1],wr=inst[2],awq=inst[3],pair=inst[4],admit=inst[5],release=inst[6];auto arg=[&](unsigned j){return top.getArgument(2+14*i+j);};for(auto x:inst){connect(x.getResult(0),top.getArgument(0));connect(x.getResult(1),arg(13));connect(x.getResult(2),arg(12));}
    connect(timer.getResult(4),arg(7));connect(timer.getResult(5),arg(8));connect(arg(9),timer.getResult(3));for(auto x:{rd,wr})connect(x.getResult(3),timer.getResult(3));
    Value req=arg(0),ar=f(req,"ar"),aw=f(req,"aw"),w=f(req,"w"),r=release.getResult(4),wb=release.getResult(3);
    connect(arg(1),r);connect(arg(2),wb);connect(arg(3),release.getResult(5));connect(release.getResult(6),arg(4));connect(admit.getResult(3),f(ar,"valid"));connect(admit.getResult(4),both(accepted(r),f(f(r,"bits"),"last")));connect(admit.getResult(5),arg(5));connect(f(ar,"ready"),admit.getResult(6));connect(arg(10),admit.getResult(7));
    connect(pair.getResult(3),accepted(aw));connect(pair.getResult(4),both(accepted(w),f(f(w,"bits"),"last")));connect(pair.getResult(5),accepted(wb));connect(pair.getResult(6),arg(6));connect(arg(11),pair.getResult(8));for(StringRef n:{"aw","w"})connect(f(f(req,n),"ready"),b.create<NotPrimOp>(loc,f(pair.getResult(8),n=="aw"?"awFull":"wFull")));
    auto enqr=rd.getResult(4),enqw=wr.getResult(4),enqa=awq.getResult(3),deqa=awq.getResult(4);connect(f(enqr,"valid"),accepted(ar));connect(f(f(enqr,"bits"),"releaseCycle"),timer.getResult(6));for(StringRef n:{"id","len"})connect(f(f(enqr,"bits"),n),f(f(ar,"bits"),n));
    connect(f(enqa,"valid"),accepted(aw));connect(f(f(enqa,"bits"),"id"),f(f(aw,"bits"),"id"));connect(f(deqa,"ready"),pair.getResult(7));connect(f(enqw,"valid"),pair.getResult(7));connect(f(f(enqw,"bits"),"id"),f(f(deqa,"bits"),"id"));connect(f(f(enqw,"bits"),"releaseCycle"),timer.getResult(7));connect(release.getResult(7),rd.getResult(5));connect(release.getResult(8),wr.getResult(5));
  }
  for(auto m:llvm::make_early_inc_range(c.getOps<FModuleOp>()))if(!keep.count(m.getOperation()))m.erase();c.setName("MultiFASEDTimingNative");c->setAttr("rawAnnotations",b.getArrayAttr({}));
}
static void checkTimingProduction(MLIRContext &ctx,const char *annotations,const char *input,const char *output) {
 auto data=llvm::MemoryBuffer::getFile(annotations);require(bool(data),"timing source annotations");auto json=llvm::json::parse((*data)->getBuffer());require(bool(json)&&json->getAsArray(),"timing annotations array");OpBuilder b(&ctx);std::multiset<std::string> expected;
 for(auto &a:*json->getAsArray())if(auto row=a.getAsObject())if(auto widget=row->getString("widgetClass");widget&&*widget=="midas.models.FASEDMemoryTimingModel")expected.insert(snapshotAttr(importConstructor(*row->get("widgetConstructorKey"),b)));
 auto root=parseSourceFile<ModuleOp>(input,&ctx);require(bool(root)&&succeeded(verify(*root)),"production timing snapshot invalid");auto c=*root->getOps<CircuitOp>().begin();require(c.getName().ends_with("FASEDReadAdmissionWrapper"),"expected complete timing boundary");unsigned count;std::string error;requirePass(goldengate::getFASEDModelCount(c,count,error),error);unsigned helpers=0;
 for(unsigned i=0;i<count;++i){auto key=named(c,goldengate::indexedFASEDName("GGFASEDTokenEngine",i))->getAttrOfType<DictionaryAttr>("goldengate.bridgeConstructor");auto it=expected.find(snapshotAttr(key));require(it!=expected.end(),"timing changed source constructor");expected.erase(it);helpers+=checkTimingReplay(c,i,count);}
 require(expected.empty(),"timing lost source models");std::error_code ec;llvm::raw_fd_ostream out(output,ec);require(!ec,"timing production report");out<<llvm::formatv("{0:2}",llvm::json::Value(llvm::json::Object{{"passed",true},{"model_count",count},{"exact_helper_body_matches",helpers},{"wrapper_route_matches",8*count},{"response_feedback_paths",2*count},{"unique_live_helper_paths",helpers},{"source_constructors_preserved",true}}))<<'\n';
}
#ifndef GOLDENGATE_MULTI_TIMING_FIXTURE_ONLY
int main(int argc,char **argv) {
 try{MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect,circt::chirrtl::CHIRRTLDialect,circt::comb::CombDialect,circt::sv::SVDialect>();std::string error;
  if(argc==5&&StringRef(argv[1])=="--check-production"){checkTimingProduction(ctx,argv[2],argv[3],argv[4]);return 0;}
  if(argc==4){unsigned count=std::stoul(argv[2]),base=std::stoul(argv[3]);require(count>=2&&count<=8&&(base==16||base==32),"timing export parameters");auto root=egressFixture(ctx,count,false,base);auto c=*root->getOps<CircuitOp>().begin();constructTiming(c,error);for(unsigned i=0;i<count;++i)checkTimingReplay(c,i,count);exportTiming(c,count);require(succeeded(verify(*root)),"invalid timing export");std::error_code ec;llvm::raw_fd_ostream out(argv[1],ec);require(!ec,"timing export file");root->print(out);out<<'\n';out.close();auto before=snapshot(*root);std::string rtl=argv[1];if(StringRef(rtl).ends_with(".mlir"))rtl.resize(rtl.size()-5);rtl+=".sv";requirePass(goldengate::emitSimulatorRTL(*root,argv[1],rtl,error,rtl+".origins.json"),error);require(snapshot(*root)==before,"timing RTL emitter mutated source IR");return 0;}
  require(argc==1,"expected no args or output.mlir count base");unsigned models=0,helpers=0,rejects=0;
  for(unsigned count:{1u,2u,3u,4u,8u})for(bool selected:{false,true})for(unsigned base:{16u,32u}){auto root=egressFixture(ctx,count,selected,base);auto c=*root->getOps<CircuitOp>().begin();auto target=named(c,c.getName());auto before=snapshot(target);constructTiming(c,error);require(succeeded(verify(*root)),"invalid multi-model timing");require(snapshot(target)==before,"timing changed original target");for(unsigned i=0;i<count;++i){helpers+=checkTimingReplay(c,i,count);++models;}}
  for(unsigned stage=0;stage<8;++stage){auto root=egressFixture(ctx,4,false,32);auto c=*root->getOps<CircuitOp>().begin();constructTiming(c,error,stage);auto top=named(c,c.getName());auto names=llvm::to_vector(top.getPortNames());auto boundary=goldengate::indexedFASEDName(stage==5?"fased_target_b_fire":stage==6?"fased_pending_writes":"fased_model_reset",3);names[portNumber(top,boundary)]=StringAttr::get(&ctx,"broken_late_model_boundary");top.setPortNames(names);auto before=snapshot(*root);require(failed(timingStages[stage](c,error))&&!error.empty()&&snapshot(*root)==before,"late timing rejection mutated IR");++rejects;}
  for(unsigned stage:{5u,7u}){auto root=egressFixture(ctx,4,false,16);auto c=*root->getOps<CircuitOp>().begin();constructTiming(c,error,stage);auto top=named(c,c.getName());auto victim=named(c,timingWrapper(c,"ResponseReleaser",3,4));OpBuilder b(top.getBodyBlock(),top.getBodyBlock()->end());b.create<InstanceOp>(c.getLoc(),victim,"shared_late_releaser");auto before=snapshot(*root);require(failed(timingStages[stage](c,error))&&!error.empty()&&snapshot(*root)==before,"shared late-model response path mutated IR");++rejects;}
  {auto root=egressFixture(ctx,4,false,16);auto c=*root->getOps<CircuitOp>().begin();constructTiming(c,error);auto before=snapshot(*root);require(failed(goldengate::attachFASEDRequestLimits(c,FModuleOp(),error))&&!error.empty()&&snapshot(*root)==before,"missing MMIO bank mutated multiple models");++rejects;c.setName("wrong_MMIO_boundary");before=snapshot(*root);require(failed(goldengate::addFASEDRequestLimits(c,error))&&!error.empty()&&snapshot(*root)==before,"wrong MMIO predecessor mutated multiple models");++rejects;}
  llvm::outs()<<"Multi FASED timing: 20 combinations, "<<models<<" models, "<<helpers<<" exact helper replays, "<<rejects<<" atomic rejections passed\n";return 0;
 }catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

#endif

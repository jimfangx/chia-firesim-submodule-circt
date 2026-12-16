#include "goldengate/FPGAManagedControlRouting.h"
#include "goldengate/FPGAManagedStreamEngine.h"
#include "goldengate/FPGAManagedStreamFabric.h"
#include "goldengate/RegisterBankAXI.h"
#include "goldengate/AnnotationClasses.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/raw_ostream.h"
#include <fstream>
#include <map>
#include <stdexcept>
using namespace mlir;using namespace circt::firrtl;
static void check(bool ok,std::string why){if(!ok)throw std::runtime_error(why);}
static std::string dump(Operation *op){std::string s;llvm::raw_string_ostream out(s);op->print(out,OpPrintingFlags().useLocalScope().assumeVerified());return s;}
static FModuleOp find(CircuitOp c,StringRef name){for(auto m:c.getOps<FModuleOp>())if(m.getName()==name)return m;return {};}
static void save(StringRef name,StringRef body){std::error_code ec;llvm::raw_fd_ostream out(name,ec);check(!ec,ec.message());out<<body;}
struct Fixture{OwningOpRef<ModuleOp> root;CircuitOp c;FModuleOp engine,router;SmallVector<goldengate::ControlWidgetPort> bindings;SmallVector<goldengate::ControlMMIORegion> regions;};
static Fixture fixture(MLIRContext &ctx,unsigned address,unsigned ids,const std::vector<std::pair<std::string,unsigned>> &banks,const std::vector<std::pair<std::string,unsigned>> &sources){
  Fixture f;OpBuilder b(&ctx);auto loc=UnknownLoc::get(&ctx);f.root=ModuleOp::create(loc);b.setInsertionPointToStart(f.root->getBody());f.c=b.create<CircuitOp>(loc,b.getStringAttr("NativeSource"));
  f.c->setAttr("rawAnnotations",b.getArrayAttr({b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr(goldengate::AnnotationClasses::OutputFile)),b.getNamedAttr("fileSuffix",b.getStringAttr(".const.h")),b.getNamedAttr("body",b.getStringAttr(""))})}));
  auto u=[&](unsigned w){return UIntType::get(&ctx,w);};auto token=[&](unsigned w){return BundleType::get(&ctx,{{b.getStringAttr("ready"),true,u(1)},{b.getStringAttr("valid"),false,u(1)},{b.getStringAttr("bits"),false,u(w)}});};
  std::string error;SmallVector<FModuleOp> hosts;SmallVector<goldengate::ControlMMIOWidget> widgets;
  for(auto [i,entry]:llvm::enumerate(banks)){
    auto [name,words]=entry;auto vec=FVectorType::get(token(32),words);auto mcr=BundleType::get(&ctx,{{b.getStringAttr("read"),false,vec},{b.getStringAttr("write"),true,vec},{b.getStringAttr("wstrb"),true,u(4)}});
    b.setInsertionPointToEnd(f.c.getBodyBlock());auto bank=b.create<FModuleOp>(loc,b.getStringAttr("ReferenceBank"+std::to_string(i)),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{{b.getStringAttr("hostClock"),ClockType::get(&ctx),Direction::In},{b.getStringAttr("hostReset"),u(1),Direction::In},{b.getStringAttr("mcr"),mcr,Direction::Out}});
    SmallVector<Attribute> registers;for(unsigned j=0;j<words;++j)registers.push_back(b.getDictionaryAttr({b.getNamedAttr("name",b.getStringAttr("word"+std::to_string(j))),b.getNamedAttr("offset",b.getI32IntegerAttr(4*j)),b.getNamedAttr("readable",b.getBoolAttr(true)),b.getNamedAttr("writeable",b.getBoolAttr(true))}));bank->setAttr("goldengate.mmioRegisters",b.getArrayAttr(registers));
    b.setInsertionPointToStart(bank.getBodyBlock());auto field=[&](Value v,StringRef name)->Value{return b.create<SubfieldOp>(loc,v,name);};
    for(unsigned j=0;j<words;++j){auto reg=b.create<RegResetOp>(loc,u(32),bank.getArgument(0),bank.getArgument(1),b.create<ConstantOp>(loc,u(32),APInt(32,0)),"word"+std::to_string(j)).getResult();auto rd=b.create<SubindexOp>(loc,field(bank.getArgument(2),"read"),j).getResult(),wr=b.create<SubindexOp>(loc,field(bank.getArgument(2),"write"),j).getResult();auto one=b.create<ConstantOp>(loc,u(1),APInt(1,1)).getResult();b.create<StrictConnectOp>(loc,field(rd,"valid"),one);b.create<StrictConnectOp>(loc,field(rd,"bits"),reg);b.create<StrictConnectOp>(loc,field(wr,"ready"),one);b.create<StrictConnectOp>(loc,reg,b.create<MuxPrimOp>(loc,field(wr,"valid"),field(wr,"bits"),reg));}
    FModuleOp host;check(succeeded(goldengate::materializeRegisterBankAXI(f.c,bank,address,ids,"ReferenceBankHost"+std::to_string(i),"ReferenceBankMCR"+std::to_string(i),host,error)),error);hosts.push_back(host);
    auto stableName=b.getStringAttr(name);goldengate::ControlMMIOWidget widget;std::string bankName=bank.getName().str(),mcrName="ReferenceBankMCR"+std::to_string(i);
    check(succeeded(goldengate::deriveControlMMIOWidget(f.c,stableName.getValue(),mcrName,{bankName},widget,error)),error);check(widget.registerCount==words,"real register count differs");widgets.push_back(widget);f.bindings.push_back({name,"bank_ctrl_"+std::to_string(i)});
  }
  SmallVector<PortInfo> ports{{b.getStringAttr("hostClock"),ClockType::get(&ctx),Direction::In},{b.getStringAttr("hostReset"),u(1),Direction::In}};
  for(unsigned i=0;i<sources.size();++i){ports.push_back({b.getStringAttr("inject_"+std::to_string(i)),token(512),Direction::In});ports.push_back({b.getStringAttr("source_"+std::to_string(i)),token(512),Direction::Out});}
  for(auto [i,host]:llvm::enumerate(hosts))ports.push_back({b.getStringAttr("bank_ctrl_"+std::to_string(i)),host.getPortType(2),Direction::In});
  b.setInsertionPointToEnd(f.c.getBodyBlock());auto source=b.create<FModuleOp>(loc,b.getStringAttr("NativeSource"),ConventionAttr::get(&ctx,Convention::Internal),ports);b.setInsertionPointToStart(source.getBodyBlock());
  for(unsigned i=0;i<sources.size();++i)b.create<ConnectOp>(loc,source.getArgument(3+2*i),source.getArgument(2+2*i));
  for(auto [i,host]:llvm::enumerate(hosts)){auto instance=b.create<InstanceOp>(loc,host,"bank"+std::to_string(i));b.create<StrictConnectOp>(loc,instance.getResult(0),source.getArgument(0));b.create<StrictConnectOp>(loc,instance.getResult(1),source.getArgument(1));b.create<ConnectOp>(loc,instance.getResult(2),source.getArgument(2+2*sources.size()+i));}
  goldengate::FPGAManagedStreamEngineParameters p;p.moduleName="NativeFPGAStreams";p.controlAddressBits=address;p.controlIDBits=ids;SmallVector<std::string> storage;for(auto [i,s]:llvm::enumerate(sources)){p.sources.push_back({s.first,s.second,64});storage.push_back("source_"+std::to_string(i));}
  check(succeeded(goldengate::materializeFPGAManagedStreamEngine(f.c,p,f.engine,error)),error);SmallVector<StringRef> sourcePorts;for(auto &name:storage)sourcePorts.push_back(name);
  check(succeeded(goldengate::attachFPGAManagedStreamEngine(f.c,f.engine,sourcePorts,error)),error);check(succeeded(goldengate::attachFPGAManagedStreamFabric(f.c,f.engine,{"NativeFabric",unsigned(sources.size()),22,4},error)),error);
  goldengate::ControlMMIOWidget widget;check(succeeded(goldengate::deriveControlMMIOWidget(f.c,"FPGAManagedStreamEngine_0","NativeFPGAStreamsMCRFile",{"NativeFPGAStreamsBank"},widget,error)),error);widgets.push_back(widget);f.bindings.push_back({"FPGAManagedStreamEngine_0","fpga_stream_ctrl"});
  check(succeeded(goldengate::allocateControlMMIORegions(address,widgets,f.regions,error)),error);check(succeeded(goldengate::materializeFPGAManagedControlRouter(f.c,{"NativeControlRouter",address,ids},f.regions,f.router,error)),error);check(succeeded(verify(*f.root)),"fixture FIRRTL invalid");return f;
}
int main(int argc,char **argv){try{
  check(argc==1||argc==6,"usage: [output-prefix addr-bits id-bits registration-tsv sources-tsv]");MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();
  std::vector<std::pair<std::string,unsigned>> banks,sources;unsigned address=12,ids=1;
  if(argc==6){address=std::stoul(argv[2]);ids=std::stoul(argv[3]);for(auto [filename,rows]:{std::pair<const char *,std::vector<std::pair<std::string,unsigned>> *>{argv[4],&banks},{argv[5],&sources}}){std::ifstream input(filename);check(bool(input),"missing registration/source data");std::string name;unsigned n;while(input>>name>>n)rows->push_back({name,n});}}
  else{banks={{"SmallBank_0",3},{"OtherBank_0",6}};sources={{"source0",65},{"source1",128}};}
  auto f=fixture(ctx,address,ids,banks,sources);std::string error;goldengate::FPGAManagedControlRoutingOptions options;options.wrapperName="NativeRoutingWrapper";options.masterPort="ctrl";unsigned negatives=0;
  if(argc==1){
    auto reject=[&](StringRef label,ArrayRef<goldengate::ControlWidgetPort> bindings,goldengate::FPGAManagedControlRoutingOptions p){auto before=dump(*f.root);auto out=f.engine;error.clear();check(failed(goldengate::attachFPGAManagedControlRouter(f.c,f.router,bindings,p,out,error))&&!error.empty()&&out==f.engine&&dump(*f.root)==before,label.str()+" must reject atomically");++negatives;};
    reject("missing widget",ArrayRef<goldengate::ControlWidgetPort>(f.bindings).drop_back(),options);
    auto changed=f.bindings;changed[1].port=changed[0].port;reject("duplicate port",changed,options);changed=f.bindings;changed[1].widget=changed[0].widget;reject("duplicate widget",changed,options);changed=f.bindings;changed[0].widget="unknown";reject("unknown widget",changed,options);changed=f.bindings;changed[0].port="missing";reject("missing port",changed,options);changed=f.bindings;changed[0].port="inject_0";reject("wrong full type",changed,options);
    auto bad=options;bad.masterPort="hostClock";reject("master collision",f.bindings,bad);bad=options;bad.wrapperName=f.c.getName().str();reject("wrapper collision",f.bindings,bad);
    auto top=find(f.c,f.c.getName());auto names=top->getAttr("portNames");auto array=top.getPortNames();SmallVector<Attribute> renamed(array.begin(),array.end());renamed[1]=StringAttr::get(&ctx,"badReset");top->setAttr("portNames",ArrayAttr::get(&ctx,renamed));reject("source reset",f.bindings,options);top->setAttr("portNames",names);
    // A type-correct reset-derived router clock must fail full definition validation.
    auto endpoint=*f.router.getOps<InstanceOp>().begin();StrictConnectOp clockConnect;for(auto op:f.router.getOps<StrictConnectOp>())if(op.getDest()==endpoint.getResult(0))clockConnect=op;check(bool(clockConnect),"router endpoint clock not found");auto old=clockConnect.getSrc();OpBuilder b(clockConnect);auto wrong=b.create<AsClockPrimOp>(f.c.getLoc(),f.router.getArgument(1));clockConnect->setOperand(1,wrong.getResult());reject("router clock changed",f.bindings,options);clockConnect->setOperand(1,old);wrong.erase();
  }
  OpBuilder b(&ctx);auto raw=f.c->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> annotations(raw.begin(),raw.end());std::string literal="~"+f.c.getName().str()+"|"+f.c.getName().str()+">hostClock";auto payload=b.getDictionaryAttr({b.getNamedAttr("format",b.getStringAttr(literal)),b.getNamedAttr("name",b.getStringAttr(literal))}),clock=b.getDictionaryAttr({b.getNamedAttr("name",b.getStringAttr(literal))});
  annotations.push_back(b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("test.TargetAndLiterals")),b.getNamedAttr("target",b.getStringAttr(literal)),b.getNamedAttr("widgetConstructorKey",payload),b.getNamedAttr("clockInfo",clock),b.getNamedAttr("channelMapping",clock),b.getNamedAttr("globalName",b.getStringAttr(literal)),b.getNamedAttr("body",b.getStringAttr(literal))}));f.c->setAttr("rawAnnotations",b.getArrayAttr(annotations));
  std::map<std::string,std::string> originals;for(auto m:f.c.getOps<FModuleOp>())originals[m.getName().str()]=dump(m);
  FModuleOp wrapper;auto reversed=f.bindings;std::reverse(reversed.begin(),reversed.end());check(succeeded(goldengate::attachFPGAManagedControlRouter(f.c,f.router,reversed,options,wrapper,error)),error);check(succeeded(goldengate::validateFPGAManagedControlRouting(f.c,wrapper,true,error)),error);
  for(auto m:f.c.getOps<FModuleOp>())if(auto it=originals.find(m.getName().str());it!=originals.end()){check(it->second==dump(m),"original module changed "+m.getName().str());originals.erase(it);}check(originals.empty(),"original module omitted");
  auto after=f.c->getAttrOfType<ArrayAttr>("rawAnnotations");auto row=cast<DictionaryAttr>(after[after.size()-1]);check(row.getAs<DictionaryAttr>("widgetConstructorKey")==payload&&row.getAs<DictionaryAttr>("clockInfo")==clock&&row.getAs<DictionaryAttr>("channelMapping")==clock&&row.getAs<StringAttr>("globalName").getValue()==literal&&row.getAs<StringAttr>("body").getValue()==literal&&row.getAs<StringAttr>("target").getValue()=="~NativeRoutingWrapper|NativeRoutingWrapper>hostClock","target transfer changed constructor/clock/channel/header literals");
  if(argc==1){
    auto before=dump(*f.root);FModuleOp out=f.engine;check(failed(goldengate::attachFPGAManagedControlRouter(f.c,f.router,f.bindings,options,out,error))&&out==f.engine&&dump(*f.root)==before,"repeat binding must reject atomically");++negatives;
    auto sim=*wrapper.getOps<InstanceOp>().begin();auto route=*std::next(wrapper.getOps<InstanceOp>().begin());b.setInsertionPointToEnd(wrapper.getBodyBlock());auto duplicate=b.create<ConnectOp>(f.c.getLoc(),sim.getResult(0),wrapper.getArgument(0));before=dump(*f.root);check(failed(goldengate::validateFPGAManagedControlRouting(f.c,wrapper,true,error))&&dump(*f.root)==before,"duplicate actual clock connect must reject read-only");duplicate.erase();++negatives;
    auto saved=wrapper->getAttr("goldengate.fpgaManagedControlRouting");wrapper->removeAttr("goldengate.fpgaManagedControlRouting");before=dump(*f.root);check(failed(goldengate::validateFPGAManagedControlRouting(f.c,wrapper,true,error))&&dump(*f.root)==before,"missing binding metadata must reject read-only");wrapper->setAttr("goldengate.fpgaManagedControlRouting",saved);++negatives;
    auto previousTop=f.c.getNameAttr();
    for(bool extraRouter:{false,true}){
      b.setInsertionPointToEnd(f.c.getBodyBlock());auto fork=b.create<FModuleOp>(f.c.getLoc(),b.getStringAttr("Fork"),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});b.setInsertionPointToStart(fork.getBodyBlock());b.create<InstanceOp>(f.c.getLoc(),wrapper,"first");b.create<InstanceOp>(f.c.getLoc(),extraRouter?f.router:wrapper,"second");f.c.setName("Fork");before=dump(*f.root);
      check(failed(goldengate::validateFPGAManagedControlRouting(f.c,wrapper,true,error))&&dump(*f.root)==before,extraRouter?"extra live router must reject read-only":"duplicate live wrapper must reject read-only");++negatives;f.c.setNameAttr(previousTop);fork.erase();
    }
    auto partial=fixture(ctx,12,1,banks,sources);auto p=options;p.allowUnbound=true;FModuleOp host;check(succeeded(goldengate::attachFPGAManagedControlRouter(partial.c,partial.router,ArrayRef<goldengate::ControlWidgetPort>(partial.bindings).take_back(),p,host,error)),error);check(succeeded(goldengate::validateFPGAManagedControlRouting(partial.c,host,false,error)),error);before=dump(*partial.root);check(failed(goldengate::validateFPGAManagedControlRouting(partial.c,host,true,error))&&dump(*partial.root)==before,"partial path cannot authorize complete driver emission");++negatives;
    check(succeeded(verify(*f.root))&&succeeded(verify(*partial.root)),"final complete/partial IR invalid");
    // Driver generation consumes saved IR too. Parsing adds default attributes
    // omitted by module builders, while all actual definitions must still match.
    for(auto original:{f.root.get(),partial.root.get()}){
      auto parsed=parseSourceString<ModuleOp>(dump(original),&ctx);check(bool(parsed),"routing serialization did not parse");
      auto circuit=*parsed->getOps<CircuitOp>().begin();auto host=find(circuit,"NativeRoutingWrapper");auto before=dump(*parsed);
      auto valid=goldengate::validateFPGAManagedControlRouting(circuit,host,original==f.root.get(),error);check(succeeded(valid),"serialized routing: "+error);
      goldengate::FPGAManagedStreamEngineParameters parameters;valid=goldengate::validateFPGAManagedStreamEngineBinding(circuit,find(circuit,"NativeFPGAStreams"),parameters,error);check(succeeded(valid),"serialized engine: "+error);
      check(dump(*parsed)==before,"round-trip validation modified its input");
    }
    llvm::outs()<<"{\"passed\":true,\"atomic_negatives\":"<<negatives<<",\"literal_and_module_preservation\":true,\"complete_and_explicit_partial\":true,\"serialization_round_trips\":2}\n";return 0;
  }
  check(succeeded(verify(*f.root)),"routed fixture IR invalid");std::string prefix=argv[1];save(prefix+".mlir",dump(*f.root));std::string map;llvm::raw_string_ostream stream(map);for(auto r:f.regions)stream<<r.name<<'\t'<<r.start<<'\t'<<r.size<<'\n';stream.flush();save(prefix+".regions.tsv",map);std::string header;for(auto r:f.regions)if(r.name=="FPGAManagedStreamEngine_0")check(succeeded(goldengate::prepareFPGAManagedStreamHeader(f.c,f.engine,r,0,header,error)),error);save(prefix+".engine.const.h",header);return 0;
}catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}}

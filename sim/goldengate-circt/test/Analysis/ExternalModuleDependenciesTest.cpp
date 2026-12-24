// See LICENSE for license details.
#include "goldengate/ExternalModuleDependencies.h"
#include "goldengate/CombDependencyAnalysis.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Verifier.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/FormatVariadic.h"
#include "llvm/Support/SHA256.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/ADT/StringExtras.h"
#include <fstream>
#include <set>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool value, const std::string &message) { if (!value) throw std::runtime_error(message); }
std::string dump(Operation *op) { std::string text; llvm::raw_string_ostream out(text);op->print(out);return text; }
auto handles(Operation *root) { std::vector<Operation *> result;root->walk([&](Operation *op){result.push_back(op);});return result; }
std::vector<goldengate::LocalChannelDependency> analyze(FModuleOp model) {
  SmallVector<goldengate::ModelPortGroup> groups;
  for (auto [i, port] : llvm::enumerate(model.getPorts()))
    groups.push_back({port.getName().str(),model,port.direction,std::nullopt,{unsigned(i)}});
  SmallVector<goldengate::ModelChannelBinding> bindings;
  for(auto [i,group]:llvm::enumerate(groups))bindings.push_back({group.name,&group,{}, {unsigned(i)}});
  return goldengate::analyzeLocalChannelDependencies(model,bindings);
}
void expect(FModuleOp model,StringRef output,std::set<std::string> expected) {
  auto rows=analyze(model);auto row=llvm::find_if(rows,[&](auto &r){return r.outputChannel==output;});
  require(row!=rows.end()&&row->unresolvedPorts.empty()&&row->unresolvedCauses.empty(),"unresolved contracted output "+output.str());
  require(std::set<std::string>(row->inputChannels.begin(),row->inputChannels.end())==expected,"wrong contracted dependencies "+output.str());
}
void write(StringRef path,StringRef text) {std::ofstream stream(path.str());stream<<text.str();require(bool(stream),"cannot write fixture");}
void writeJSON(StringRef path,const llvm::json::Value &value) {std::string text;llvm::raw_string_ostream out(text);out<<llvm::formatv("{0:2}",value)<<'\n';write(path,text);}
}
int main(int argc,char **argv) {
 try {
  require(argc==2,"expected output directory");std::string directory=argv[1];require(!llvm::sys::fs::create_directories(directory),"output directory");
  auto source=directory+"/Opaque.sv",contractPath=directory+"/contracts.json";
  std::string rtl="module Opaque #(parameter FLAG=7)(input clock,rst,input[7:0] a,b,output[9:0] payload,output[7:0] y,output[3:0] zero);assign payload={b,rst,clock};assign y=a;assign zero=0;endmodule\n";
  write(source,rtl);llvm::SHA256 hash;hash.update(rtl);auto digest=llvm::toHex(hash.final(),true);
  MLIRContext context;context.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();
  auto root=parseSourceString<ModuleOp>(R"mlir(module {
   firrtl.circuit "Model" {
    firrtl.extmodule @Opaque<FLAG: ui32 = 7>(in clock: !firrtl.clock, in rst: !firrtl.uint<1>, in a: !firrtl.uint<8>, in b: !firrtl.uint<8>, out payload: !firrtl.uint<10>, out y: !firrtl.uint<8>, out zero: !firrtl.uint<4>) attributes {defname = "Opaque"}
    firrtl.module @Model(in %clock: !firrtl.clock, in %rst: !firrtl.uint<1>, in %a: !firrtl.uint<8>, in %b: !firrtl.uint<8>, out %high: !firrtl.uint<8>, out %whole: !firrtl.uint<10>, out %clockBit: !firrtl.uint<1>, out %resetBit: !firrtl.uint<1>, out %direct: !firrtl.uint<8>, out %constant: !firrtl.uint<4>, out %nested: !firrtl.uint<4>) {
     %ic, %ir, %ia, %ib, %payload, %y, %zero = firrtl.instance core @Opaque(in clock: !firrtl.clock, in rst: !firrtl.uint<1>, in a: !firrtl.uint<8>, in b: !firrtl.uint<8>, out payload: !firrtl.uint<10>, out y: !firrtl.uint<8>, out zero: !firrtl.uint<4>)
     firrtl.strictconnect %ic, %clock : !firrtl.clock
     firrtl.strictconnect %ir, %rst : !firrtl.uint<1>
     firrtl.strictconnect %ia, %a : !firrtl.uint<8>
     firrtl.strictconnect %ib, %b : !firrtl.uint<8>
     %alias = firrtl.node %payload : !firrtl.uint<10>
     %wire = firrtl.wire : !firrtl.uint<10>
     firrtl.strictconnect %wire, %alias : !firrtl.uint<10>
     %data = firrtl.bits %wire 9 to 2 : (!firrtl.uint<10>) -> !firrtl.uint<8>
     %clk = firrtl.bits %payload 0 to 0 : (!firrtl.uint<10>) -> !firrtl.uint<1>
     %reset = firrtl.bits %wire 1 to 1 : (!firrtl.uint<10>) -> !firrtl.uint<1>
     %part = firrtl.bits %wire 9 to 4 : (!firrtl.uint<10>) -> !firrtl.uint<6>
     %subpart = firrtl.bits %part 3 to 0 : (!firrtl.uint<6>) -> !firrtl.uint<4>
     firrtl.strictconnect %high, %data : !firrtl.uint<8>
     firrtl.strictconnect %clockBit, %clk : !firrtl.uint<1>
     firrtl.strictconnect %resetBit, %reset : !firrtl.uint<1>
     firrtl.strictconnect %whole, %payload : !firrtl.uint<10>
     firrtl.strictconnect %direct, %y : !firrtl.uint<8>
     firrtl.strictconnect %constant, %zero : !firrtl.uint<4>
     firrtl.strictconnect %nested, %subpart : !firrtl.uint<4>
    }
   }
  })mlir",&context);
  require(bool(root)&&succeeded(verify(*root)),"invalid external dependency fixture");
  auto circuit=*root->getOps<CircuitOp>().begin();auto external=*circuit.getOps<FExtModuleOp>().begin();auto model=*circuit.getOps<FModuleOp>().begin();Builder b(&context);
  circuit->setAttr("rawAnnotations",b.getArrayAttr({b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("firrtl.transforms.BlackBoxPathAnno")),b.getNamedAttr("target",b.getStringAttr("Model.Opaque")),b.getNamedAttr("path",b.getStringAttr(source))})}));
  for (auto defname : {"Opaque", "CVA6CoreBlackbox"}) {
    external->setAttr("defname",b.getStringAttr(defname));
    auto before=dump(root.get());std::string error;
    require(succeeded(goldengate::installKnownExternalDependencyContracts(circuit,error))&&dump(root.get())==before,"known catalogue changed an unknown source/signature");
  }
  external->setAttr("defname",b.getStringAttr("Opaque"));
  for(auto &row:analyze(model))require(!row.unresolvedCauses.empty(),"unannotated external became a state cut");
  llvm::json::Array ports;
  for(auto port:external.getPorts())ports.push_back(llvm::json::Object{{"name",port.getName()},{"direction",port.direction==Direction::In?"input":"output"},{"type",isa<ClockType>(port.type)?"Clock":"UInt"},{"width",int64_t(*goldengate::externalDependencyWidth(port.type))}});
  auto range=[](int64_t lo,int64_t width,llvm::json::Array inputs){return llvm::json::Object{{"lo",lo},{"width",width},{"inputs",std::move(inputs)}};};
  llvm::json::Value base=llvm::json::Object{{"schema",1},{"modules",llvm::json::Array{
      llvm::json::Object{{"defname","Opaque"},{"source_sha256",digest},{"ports",std::move(ports)},
        {"parameters",llvm::json::Array{llvm::json::Object{{"name","FLAG"},{"value","7"},{"firrtl_type","ui32"}}}},
        {"outputs",llvm::json::Array{
          llvm::json::Object{{"port","payload"},{"ranges",llvm::json::Array{range(0,1,llvm::json::Array{"clock"}),range(1,1,llvm::json::Array{"rst"}),range(2,8,llvm::json::Array{"b"})}}},
          llvm::json::Object{{"port","y"},{"ranges",llvm::json::Array{range(0,8,llvm::json::Array{"a"})}}},
          llvm::json::Object{{"port","zero"},{"ranges",llvm::json::Array{range(0,4,llvm::json::Array{})}}}}}}
    }}};
  unsigned negatives=0;
  for(unsigned bad=0;bad<16;++bad) {
    auto value=base;auto &records=*value.getAsObject()->getArray("modules");auto &record=*records[0].getAsObject();auto &ranges=*(*record.getArray("outputs"))[0].getAsObject()->getArray("ranges");
    if(bad==0)(*ranges[1].getAsObject())["lo"]=0;
    if(bad==1)(*ranges[0].getAsObject())["width"]=0;
    if(bad==2)(*ranges[0].getAsObject())["lo"]=true;
    if(bad==3)ranges[0].getAsObject()->getArray("inputs")->push_back("clock");
    if(bad==4)record.getArray("outputs")->pop_back();
    if(bad==5)(*(*record.getArray("parameters"))[0].getAsObject())["value"]="8";
    if(bad==6)(*(*record.getArray("ports"))[0].getAsObject())["width"]=8;
    if(bad==7)record["source_sha256"]=std::string(64,'0');
    if(bad==8){auto duplicate=records[0];records.push_back(std::move(duplicate));}
    if(bad==9){auto later=records[0];(*later.getAsObject())["defname"]="Missing";records.push_back(std::move(later));}
    if(bad==10)(*ranges[2].getAsObject())["width"]=7;
    if(bad==11)write(source,rtl+"// changed resource\n");
    if(bad==12)(*(*record.getArray("parameters"))[0].getAsObject())["firrtl_type"]="ui64";
    auto annotations=circuit->getAttr("rawAnnotations");
    if(bad==14)circuit->setAttr("rawAnnotations",b.getArrayAttr({b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("firrtl.transforms.BlackBoxPathAnno")),b.getNamedAttr("target",b.getStringAttr("Other.Opaque")),b.getNamedAttr("path",b.getStringAttr(source))})}));
    if (bad == 15)
      record["parameter_variants"] = llvm::json::Array{llvm::json::Array{
          llvm::json::Object{{"name", "FLAG"}, {"value", "8"}, {"firrtl_type", "ui32"}}}};
    writeJSON(contractPath,value);if(bad==13)write(contractPath,"{malformed JSON");
    auto before=dump(root.get());auto oldHandles=handles(root.get());std::string error;
    require(failed(goldengate::installExternalDependencyContracts(circuit,contractPath,error))&&!error.empty(),"malformed external contract accepted");
    require(before==dump(root.get())&&oldHandles==handles(root.get()),"failed external contract changed original IR");write(source,rtl);circuit->setAttr("rawAnnotations",annotations);++negatives;
  }
  writeJSON(contractPath,base);std::string error;
  auto original=dump(root.get());
  require(succeeded(goldengate::installExternalDependencyContracts(circuit,contractPath,error)),error);
  auto installed=external->removeAttr(goldengate::externalDependencyAttribute);
  require(dump(root.get())==original,"installing a contract changed hardware or other metadata");
  external->setAttr(goldengate::externalDependencyAttribute,installed);
  root=parseSourceString<ModuleOp>(dump(root.get()),&context);
  require(bool(root)&&succeeded(verify(*root)),"contract serialization failed");
  circuit=*root->getOps<CircuitOp>().begin();external=*circuit.getOps<FExtModuleOp>().begin();model=*circuit.getOps<FModuleOp>().begin();
  expect(model,"high",{"b"});expect(model,"whole",{"clock","rst","b"});expect(model,"clockBit",{"clock"});expect(model,"resetBit",{"rst"});expect(model,"direct",{"a"});
  expect(model,"constant",{});expect(model,"nested",{"b"});
  auto before=dump(root.get());auto oldHandles=handles(root.get());
  require(failed(goldengate::installExternalDependencyContracts(circuit,contractPath,error))&&before==dump(root.get())&&oldHandles==handles(root.get()),"repeated external contract changed IR");
  auto saved=external->getAttr(goldengate::externalDependencyAttribute);NamedAttrList broken(cast<DictionaryAttr>(saved));broken.set("signature",b.getDictionaryAttr({}));external->setAttr(goldengate::externalDependencyAttribute,broken.getDictionary(&context));
  for(auto &row:analyze(model))require(!row.unresolvedCauses.empty(),"stale external signature became a no-path assertion");
  external->setAttr(goldengate::externalDependencyAttribute,saved);
  require(succeeded(verify(*root)),"external contract installation changed hardware validity");
  unsigned inlinePositives=0,inlineNegatives=0;
  for (unsigned kind=0;kind<8;++kind) {
    auto fixture=parseSourceString<ModuleOp>(original,&context);
    auto c=*fixture->getOps<CircuitOp>().begin();
    auto inlineAnno=[&](StringRef target,StringRef text,StringRef name="Opaque.sv") {
      return b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("firrtl.transforms.BlackBoxInlineAnno")),
        b.getNamedAttr("target",b.getStringAttr(target)),b.getNamedAttr("name",b.getStringAttr(name)),
        b.getNamedAttr("text",b.getStringAttr(text))});
    };
    SmallVector<Attribute> annotations{inlineAnno(kind==2?"Other.Opaque":"Model.Opaque",kind==1?rtl+"// changed\n":rtl)};
    if(kind==3)annotations.push_back(c->getAttrOfType<ArrayAttr>("rawAnnotations")[0]);
    if(kind==4)annotations.push_back(inlineAnno("Model.Opaque",rtl+"// conflicting\n"));
    if(kind==5){NamedAttrList broken(cast<DictionaryAttr>(annotations[0]));broken.erase("text");annotations[0]=broken.getDictionary(&context);}
    if(kind==6)annotations[0]=inlineAnno("Model.Opaque",rtl,"");
    if(kind==7)annotations.push_back(annotations[0]);
    c->setAttr("rawAnnotations",b.getArrayAttr(annotations));
    auto before=dump(fixture.get());auto oldHandles=handles(fixture.get());
    std::string why;auto result=goldengate::installExternalDependencyContracts(c,contractPath,why);
    if(kind==0||kind==7) {
      require(succeeded(result),"valid inline source rejected: "+why);
      auto m=*c.getOps<FModuleOp>().begin();expect(m,"high",{"b"});expect(m,"constant",{});
      ++inlinePositives;
    } else {
      require(failed(result)&&!why.empty()&&before==dump(fixture.get())&&oldHandles==handles(fixture.get()),"invalid inline source changed IR");
      ++inlineNegatives;
    }
  }
  // A top file alone cannot identify logic implemented by helper files. The
  // contract binds the exact complete file set; relocations and annotation
  // order are immaterial, but a changed, missing or extra helper must reject
  // atomically without publishing a partial contract.
  auto helper = directory + "/Helper.sv";
  std::string helperRTL = "module Helper(input a,output y);assign y=a;endmodule\n";
  auto sha = [](StringRef text) {
    llvm::SHA256 h; h.update(text); return llvm::toHex(h.final(),true);
  };
  auto fileSet = [&](bool onlyTop = false) {
    llvm::json::Array files;
    if (!onlyTop) files.push_back(llvm::json::Object{{"name","Helper.sv"},{"sha256",sha(helperRTL)}});
    files.push_back(llvm::json::Object{{"name","Opaque.sv"},{"sha256",sha(rtl)}});
    return files;
  };
  auto aggregate = [&](bool onlyTop = false) {
    std::string text;
    if (!onlyTop) { text += "Helper.sv"; text += '\0'; text += sha(helperRTL); text += '\n'; }
    text += "Opaque.sv"; text += '\0'; text += sha(rtl); text += '\n';
    return sha(text);
  };
  auto pathAnno = [&](StringRef path) {
    return b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("firrtl.transforms.BlackBoxPathAnno")),
      b.getNamedAttr("target",b.getStringAttr("Model.Opaque")),b.getNamedAttr("path",b.getStringAttr(path))});
  };
  auto textAnno = [&](StringRef name, StringRef text) {
    return b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("firrtl.transforms.BlackBoxInlineAnno")),
      b.getNamedAttr("target",b.getStringAttr("Model.Opaque")),b.getNamedAttr("name",b.getStringAttr(name)),
      b.getNamedAttr("text",b.getStringAttr(text))});
  };
  unsigned fileSetPositives=0,fileSetNegatives=0;
  for (unsigned kind=0;kind<23;++kind) {
    write(source,rtl);write(helper,helperRTL);
    auto fixture=parseSourceString<ModuleOp>(original,&context);
    auto c=*fixture->getOps<CircuitOp>().begin();
    auto value=base;auto &r=*(*value.getAsObject()->getArray("modules"))[0].getAsObject();
    r["source_files"]=fileSet();r["source_sha256"]=aggregate();
    SmallVector<Attribute> annotations{pathAnno(helper),pathAnno(source)};
    if(kind==1)write(helper,helperRTL+"// changed helper\n");
    if(kind==2)annotations.erase(annotations.begin());
    if(kind==3){write(directory+"/Extra.sv",helperRTL);annotations.push_back(pathAnno(directory+"/Extra.sv"));}
    if(kind==4){require(!llvm::sys::fs::create_directories(directory+"/other"),"extra directory");write(directory+"/other/Helper.sv",helperRTL);annotations.push_back(pathAnno(directory+"/other/Helper.sv"));}
    if(kind==5){r["source_files"]=fileSet(true);r["source_sha256"]=aggregate(true);}
    if(kind==6){auto &files=*r.getArray("source_files");auto duplicate=files[0];files.push_back(std::move(duplicate));}
    if(kind==7)r["source_files"]=true;
    if(kind==8)r["source_files"]=llvm::json::Array{};
    if(kind==9)(*(*r.getArray("source_files"))[0].getAsObject())["sha256"]=std::string(64,'z');
    if(kind==10)r["source_sha256"]=std::string(64,'0');
    if(kind==11)annotations[0]=textAnno("Helper.sv",helperRTL);
    if(kind==12)annotations.push_back(textAnno("Helper.sv",helperRTL));
    if(kind==13)annotations={textAnno("Opaque.sv",rtl),textAnno("Helper.sv",helperRTL)};
    if(kind==14)annotations[0]=pathAnno(directory+"/not-present/Helper.sv");
    if(kind==15){r["source_files"]=fileSet(true);r["source_sha256"]=aggregate(true);annotations.erase(annotations.begin());}
    if(kind==16)(*(*r.getArray("source_files"))[0].getAsObject())["name"]="../Helper.sv";
    if(kind==17)(*(*r.getArray("source_files"))[0].getAsObject())["name"]="Helper\n.sv";
    if(kind==18)(*r.getArray("source_files"))[0].getAsObject()->erase("sha256");
    if(kind==19)r.erase("source_files");
    if(kind==20)write(source,rtl+"// changed top\n");
    if(kind==21){write(directory+"/Renamed.sv",helperRTL);annotations[0]=pathAnno(directory+"/Renamed.sv");}
    if(kind==22){auto &files=*r.getArray("source_files");std::swap(files[0],files[1]);}
    c->setAttr("rawAnnotations",b.getArrayAttr(annotations));writeJSON(contractPath,value);
    auto before=dump(fixture.get());auto oldHandles=handles(fixture.get());std::string why;
    auto result=goldengate::installExternalDependencyContracts(c,contractPath,why);
    if(kind==0||kind==11||kind==13||kind==15||kind==22) {
      require(succeeded(result),"valid complete source set rejected: "+why);
      auto m=*c.getOps<FModuleOp>().begin();expect(m,"high",{"b"});expect(m,"whole",{"clock","rst","b"});expect(m,"direct",{"a"});
      auto e=*c.getOps<FExtModuleOp>().begin();e->removeAttr(goldengate::externalDependencyAttribute);
      require(before==dump(fixture.get())&&oldHandles==handles(fixture.get()),"source set installation changed hardware");++fileSetPositives;
    } else {
      require(failed(result)&&!why.empty()&&before==dump(fixture.get())&&oldHandles==handles(fixture.get()),"invalid source set accepted or changed IR: "+std::to_string(kind));++fileSetNegatives;
    }
  }
  write(source,rtl);write(helper,helperRTL);
  llvm::SmallString<256> inputs(llvm::sys::path::parent_path(__FILE__));
  llvm::sys::path::append(inputs,"Inputs");
  auto read=[&](StringRef name) {
    llvm::SmallString<256> path(inputs);llvm::sys::path::append(path,name);
    auto buffer=llvm::MemoryBuffer::getFile(path);require(bool(buffer),"missing RoCC source fixture");
    return (*buffer)->getBuffer().str();
  };
  auto roccIR=read("RoccBlackBox.mlir"),roccRTL=read("RoccBlackBox.v");
  unsigned knownPositives=0,knownNegatives=0;
  for(unsigned kind=0;kind<5;++kind) {
    auto ir=roccIR;
    if(kind==2){auto at=ir.find("xLen: ui32 = 64");require(at!=std::string::npos,"missing RoCC parameter");ir.replace(at,std::string("xLen: ui32 = 64").size(),"xLen: ui32 = 65");}
    auto fixture=parseSourceString<ModuleOp>(ir,&context);
    require(bool(fixture)&&succeeded(verify(*fixture)),"invalid original RoCC signature fixture");
    auto c=*fixture->getOps<CircuitOp>().begin();auto e=*c.getOps<FExtModuleOp>().begin();auto m=*c.getOps<FModuleOp>().begin();
    if(kind==3)e->setAttr("defname",b.getStringAttr("OtherBlackBox"));
    auto annotation=b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("firrtl.transforms.BlackBoxInlineAnno")),
      b.getNamedAttr("target",b.getStringAttr(kind==4?"Other.RoccBlackBox":"Model.RoccBlackBox")),
      b.getNamedAttr("name",b.getStringAttr("RoccBlackBox.v")),
      b.getNamedAttr("text",b.getStringAttr(kind==1?roccRTL+"// changed\n":roccRTL))});
    c->setAttr("rawAnnotations",b.getArrayAttr({annotation}));
    auto before=dump(fixture.get());std::string why;
    require(succeeded(goldengate::installKnownExternalDependencyContracts(c,why)),why);
    if(kind==0) {
      require(e->hasAttr(goldengate::externalDependencyAttribute),"known inline RoCC contract missing");
      for(auto port:m.getPorts())if(port.direction==Direction::Out)expect(m,port.getName(),{});
      auto installed=e->removeAttr(goldengate::externalDependencyAttribute);
      require(before==dump(fixture.get()),"known inline contract changed hardware");
      e->setAttr(goldengate::externalDependencyAttribute,installed);
      auto once=dump(fixture.get());
      require(succeeded(goldengate::installKnownExternalDependencyContracts(c,why))&&once==dump(fixture.get()),"known catalogue repeat is not idempotent");
      ++knownPositives;
    } else {
      require(before==dump(fixture.get()),"unknown inline signature/source received a contract");
      for(auto &row:analyze(m))require(!row.unresolvedCauses.empty(),"unknown RoCC output became a state cut");
      ++knownNegatives;
    }
  }
  llvm::outs()<<"External dependencies: selected bits, identity wires, complete words, source/signature binding, "<<negatives<<" atomic negatives and repeat rejection; "
    <<inlinePositives<<" inline positives, "<<inlineNegatives<<" inline atomic negatives, "
    <<knownPositives<<" original RoCC catalogue positive, "<<knownNegatives<<" conservative catalogue rejections; "
    <<fileSetPositives<<" complete-source-set positives, "<<fileSetNegatives<<" atomic source-set rejections passed\n";return 0;
 }catch(const std::exception &error){llvm::errs()<<error.what()<<'\n';return 1;}
}

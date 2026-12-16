// See LICENSE for license details.
#include "goldengate/CospikeHeader.h"
#include "mlir/IR/Builders.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/raw_ostream.h"
#include <stdexcept>
using namespace mlir;
static void require(bool ok, llvm::StringRef text) { if(!ok)throw std::runtime_error(text.str()); }
static DictionaryAttr fixture(OpBuilder &b,unsigned variant=0) {
  auto integer=[&](llvm::StringRef name,int64_t value){return b.getNamedAttr(name,b.getI64IntegerAttr(value));};
  auto string=[&](llvm::StringRef name,llvm::StringRef value){return b.getNamedAttr(name,b.getStringAttr(value));};
  auto widths=b.getDictionaryAttr({integer("retireWidth",variant?5:3),integer("iaddrWidth",variant==2?8:variant?39:40),
      integer("insnWidth",variant==2?8:variant?31:32),integer("causeWidth",variant==2?8:variant?63:64),integer("tvalWidth",variant==2?8:variant?39:40),
      b.getNamedAttr("wdataWidth",variant?Attribute(b.getUnitAttr()):Attribute(b.getI64IntegerAttr(64)))});
  NamedAttrList cfg({string("isa",variant==1?"rv64gc_zicsr":"rv64gc"),string("priv","MSU"),
      integer("pmpregions",variant==1?16:variant==2?0:8),integer("maxpglevels",variant==1?4:variant==2?2:3),
      integer("nharts",variant==1?8:variant==2?2:1),string("bootrom",variant==1?"-1 0 1 23":variant==2?"1 2 3\n4 5 6":"0"),
      integer("mem0_base",variant==2?0x40000000:0x80000000),integer("mem0_size",int64_t(1)<<(variant==2?32:34)),
      b.getNamedAttr("has_dtm",b.getBoolAttr(false))});
  if(variant==1)for(auto entry:{std::pair<llvm::StringRef,int64_t>{"mem1_base",int64_t(1)<<34},{"mem1_size",int64_t(1)<<20},
      {"mem2_base",int64_t(1)<<35},{"mem2_size",int64_t(1)<<24}})cfg.set(entry.first,b.getI64IntegerAttr(entry.second));
  return b.getDictionaryAttr({string("class","firechip.bridgeinterfaces.CospikeBridgeParams"),
      b.getNamedAttr("widths",widths),integer("hartid",variant==1?7:variant==2?1:0),b.getNamedAttr("cfg",cfg.getDictionary(b.getContext()))});
}
int main(int argc,char **argv) {
  try {
    MLIRContext ctx;OpBuilder b(&ctx);std::string snippet,error;
    if(argc==4&&llvm::StringRef(argv[1])=="--emit") {
      auto key=fixture(b,std::stoul(argv[3]));
      auto result=goldengate::renderCospikeConstructor(key,0,0,snippet,error);require(succeeded(result),error);
      std::error_code ec;llvm::raw_fd_ostream out(argv[2],ec);require(!ec,"cannot emit header");out<<snippet;return 0;
    }
    require(argc==1,"expected --emit output.h variant");
    for(unsigned variant:{0u,1u,2u}) {
      auto result=goldengate::renderCospikeConstructor(fixture(b,variant),3,7,snippet,error);require(succeeded(result),error);
      require(snippet.find("new cospike_t(")!=std::string::npos&&snippet.find("  3,\n  args,")!=std::string::npos&&
          snippet.find("  7,\n  6144")!=std::string::npos,"Cospike identity/allocation ABI changed");
    }
    auto good=fixture(b);SmallVector<DictionaryAttr> bad;
    for(auto field:{"isa","priv","bootrom","pmpregions","maxpglevels","nharts","has_dtm","mem0_base","mem0_size"}) {
      NamedAttrList cfg(good.getAs<DictionaryAttr>("cfg"));cfg.erase(field);NamedAttrList key(good);key.set("cfg",cfg.getDictionary(&ctx));bad.push_back(key.getDictionary(&ctx));
    }
    NamedAttrList wrong(good);wrong.set("hartid",b.getStringAttr("invalid"));bad.push_back(wrong.getDictionary(&ctx));
    for(auto key:bad) {
      snippet="preserve";require(failed(goldengate::renderCospikeConstructor(key,0,0,snippet,error)),"invalid Cospike cfg accepted");
      require(snippet=="preserve","invalid Cospike cfg changed previous snippet");
    }
    NamedAttrList cfg(good.getAs<DictionaryAttr>("cfg"));cfg.set("bootrom",b.getStringAttr("quote\"slash\\newline\n"));
    NamedAttrList escaped(good);escaped.set("cfg",cfg.getDictionary(&ctx));
    require(succeeded(goldengate::renderCospikeConstructor(escaped.getDictionary(&ctx),0,0,snippet,error)),"escaping rejected");
    require(snippet.find("quote\\\"slash\\\\newline\\012")!=std::string::npos,"C++ bytes not escaped");
    llvm::outs()<<"PASS three Cospike constructor layouts, stream/widget allocation, C++ escaping and ten atomic cfg rejections\n";return 0;
  }catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

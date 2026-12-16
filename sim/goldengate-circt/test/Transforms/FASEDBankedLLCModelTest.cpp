// See LICENSE for license details.
#include "goldengate/FASEDLLCModel.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool good,const std::string &message){if(!good)throw std::runtime_error(message);}
std::string dump(Operation *op){std::string s;llvm::raw_string_ostream out(s);op->print(out);return s;}
OwningOpRef<ModuleOp> fixture(MLIRContext &ctx,unsigned addr=35,unsigned ids=4){
  auto root=parseSourceString<ModuleOp>("module { firrtl.circuit \"Top\" { firrtl.module @Top() {} } }",&ctx);
  auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
  c->setAttr("rawAnnotations",b.getArrayAttr({b.getDictionaryAttr({
    b.getNamedAttr("widgetClass",b.getStringAttr("midas.models.FASEDMemoryTimingModel")),
    b.getNamedAttr("widgetConstructorKey",b.getDictionaryAttr({
      b.getNamedAttr("axi4Widths",b.getDictionaryAttr({
        b.getNamedAttr("addrBits",b.getI64IntegerAttr(addr)),
        b.getNamedAttr("dataBits",b.getI64IntegerAttr(64)),
        b.getNamedAttr("idBits",b.getI64IntegerAttr(ids))}))}))})}));return root;
}
void check(MLIRContext &ctx,unsigned banks,unsigned sets,unsigned addr,unsigned ids,StringRef output={}){
  auto root=fixture(ctx,addr,ids);auto c=*root->getOps<CircuitOp>().begin();auto original=*c.getOps<FModuleOp>().begin();
  auto saved=dump(original);FModuleOp model;std::string error;
  require(succeeded(goldengate::materializeFASEDBankedLLCModel(c,banks,sets,model,error)),error);
  require(succeeded(verify(*root)),"invalid banked LLC IR");
  require(dump(original)==saved&&original->getParentOp()==c.getOperation(),"bank construction changed an existing module or its identity");
  unsigned children=0,metadata=0;
  for(auto instance:model.getOps<InstanceOp>()){
    require(instance.getName().starts_with("llc_bank_"),"unexpected bank instance");++children;
  }
  c.walk([&](MemOp memory){if(memory.getName()=="md_array"){
    require(memory.getDepth()==sets,"bank metadata set count differs from constructor");++metadata;
  }});
  require(children==banks&&metadata==banks,"banks share or omit metadata/controller state");
  require((*c.getOps<FModuleOp>().begin()).getName()=="Top","original module order changed");
  auto before=dump(*root);auto sentinel=original;
  require(failed(goldengate::materializeFASEDBankedLLCModel(c,banks,sets,sentinel,error))&&
          dump(*root)==before&&sentinel==original,"repeat attachment was accepted or changed the circuit/result");
  if(!output.empty()){
    c.setName(model.getName());c->removeAttr("rawAnnotations");std::error_code ec;llvm::raw_fd_ostream out(output,ec);require(!ec,"cannot write native banked LLC");root->print(out);
  }
}
} // namespace
int main(int argc,char **argv){
 try{
  MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();
  if(argc==7&&StringRef(argv[1])=="--export"){
    check(ctx,std::stoul(argv[3]),std::stoul(argv[4]),std::stoul(argv[5]),std::stoul(argv[6]),argv[2]);return 0;
  }
  require(argc==1,"usage: test [--export output banks sets addrBits idBits]");
  check(ctx,2,2048,35,4);check(ctx,4,1024,40,5);
  { // A multi-model private construction selects this engine, not raw widths.
    auto root=fixture(ctx,35,4);auto c=*root->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
    auto selected=fixture(ctx,40,5);auto source=*selected->getOps<CircuitOp>().begin();
    auto row=cast<DictionaryAttr>(source->getAttrOfType<ArrayAttr>("rawAnnotations")[0]);
    b.setInsertionPointToEnd(c.getBodyBlock());
    auto engine=b.create<FModuleOp>(c.getLoc(),b.getStringAttr("GGFASEDTokenEngine"),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});
    engine->setAttr("goldengate.bridgeConstructor",row.getAs<DictionaryAttr>("widgetConstructorKey"));
    auto before=dump(engine);FModuleOp result;std::string error;
    require(succeeded(goldengate::materializeFASEDBankedLLCModel(c,4,1024,result,error)),error);
    require(succeeded(verify(*root))&&dump(engine)==before,"selected engine changed or invalid model geometry");
    for(auto p:result.getPorts())if(p.name=="arAddr"||p.name=="awAddr"||p.name=="arId"||p.name=="awId")
      require(*cast<UIntType>(p.type).getWidth()==(p.name=="arAddr"||p.name=="awAddr"?40u:5u),"bank lost selected constructor geometry");
  }
  for(unsigned bad=0;bad<11;++bad){
    auto root=fixture(ctx);auto c=*root->getOps<CircuitOp>().begin();auto original=*c.getOps<FModuleOp>().begin();
    unsigned banks=2,sets=2048;OpBuilder b(&ctx);
    if(bad==0)banks=0;if(bad==1)banks=1;if(bad==2)banks=3;if(bad==3)banks=4;
    if(bad==4)sets=3;if(bad==5)sets=8192;
    if(bad>=6){
      const char *names[]{"GGFASEDLLCModel","GGFASEDLLCModel_Bank1","GGFASEDLLCMetadata_Bank1","GGFASEDLLCMSHRTable_Bank1","GGFASEDLLCMetadata_Bank0"};
      b.setInsertionPointToEnd(c.getBodyBlock());b.create<FModuleOp>(c.getLoc(),b.getStringAttr(names[bad-6]),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});
    }
    auto before=dump(*root);auto result=original;std::string error;
    require(failed(goldengate::materializeFASEDBankedLLCModel(c,banks,sets,result,error))&&!error.empty()&&
            result==original&&dump(*root)==before,"invalid geometry or occupied bank namespace did not reject atomically");
  }
  llvm::outs()<<"Banked LLC: independent two/four-bank state, exact metadata capacities, original module identity, two repeated and11 atomic invalid cases passed\n";
  return 0;
 }catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

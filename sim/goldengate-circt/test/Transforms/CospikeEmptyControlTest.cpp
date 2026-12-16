// See LICENSE for license details.
#include "goldengate/CospikeControl.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "llvm/Support/raw_ostream.h"
#include <stdexcept>
using namespace mlir;using namespace circt::firrtl;
static void check(bool ok,const std::string &why){if(!ok)throw std::runtime_error(why);}
int main(int argc,char **argv){try{
 MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();OpBuilder b(&ctx);auto loc=b.getUnknownLoc();std::string error;
 if(argc==5&&StringRef(argv[1])=="--emit"){
  OwningOpRef<FModuleOp> adapter;check(succeeded(goldengate::buildCospikeEmptyControl(ctx,loc,std::stoul(argv[3]),std::stoul(argv[4]),"EmptyCospikeControl",0,adapter,error)),error);
  OwningOpRef<ModuleOp> root=ModuleOp::create(loc);b.setInsertionPointToStart(root->getBody());auto c=b.create<CircuitOp>(loc,b.getStringAttr("EmptyCospikeControl"));c.getBodyBlock()->getOperations().push_back(adapter.release());check(succeeded(verify(*root)),"export IR invalid");std::error_code ec;llvm::raw_fd_ostream out(argv[2],ec);check(!ec,"export path");root->print(out);out<<'\n';return 0;
 }
 check(argc==1,"usage [--emit out.mlir addressBits idBits]");
 for(auto geometry:{std::pair<unsigned,unsigned>{25,12},{12,1},{13,1},{32,12}}){
  OwningOpRef<FModuleOp> adapter;check(succeeded(goldengate::buildCospikeEmptyControl(ctx,loc,geometry.first,geometry.second,"EmptyCospikeControl",3,adapter,error)),error);
  auto meta=(*adapter)->getAttrOfType<DictionaryAttr>("goldengate.cospikeEmptyControl");check(meta.getAs<IntegerAttr>("registerCount").getInt()==0&&meta.getAs<IntegerAttr>("regionBytes").getInt()==2&&meta.getAs<IntegerAttr>("widgetIndex").getInt()==3,"source empty-widget geometry differs");
  auto mcr=cast<BundleType>(adapter->getPortType(3));check(cast<FVectorType>(mcr.getElement("read")->type).getNumElements()==0&&cast<FVectorType>(mcr.getElement("write")->type).getNumElements()==0,"invented software registers");
  unsigned invalids=0;for(auto op:adapter->getOps<InvalidValueOp>())++invalids;check(invalids==3,"source empty-Vec observations are not preserved");
  check(adapter->getOps<MemOp>().empty(),"empty widget has memory");unsigned flags=0;for(auto reg:adapter->getOps<RegResetOp>())++flags;check(flags==4,"source request flags omitted");
 }
 for(unsigned fault=0;fault<6;++fault){OwningOpRef<FModuleOp> sentinel;check(succeeded(goldengate::buildCospikeEmptyControl(ctx,loc,25,12,"Sentinel",0,sentinel,error)),error);auto original=sentinel.get();
  unsigned address=fault==0?0:fault==1?2:fault==2?64:25,id=fault==3?0:12;std::string name=fault==4?"":fault==5?std::string("x\0y",3):"Bad";
  check(failed(goldengate::buildCospikeEmptyControl(ctx,loc,address,id,name,0,sentinel,error))&&sentinel.get()==original&&!error.empty(),"invalid empty-control construction accepted or mutated output");}
 llvm::outs()<<"PASS source empty Cospike control geometry, zero registers, request state, invalid observations and six atomic rejections\n";
}catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}}

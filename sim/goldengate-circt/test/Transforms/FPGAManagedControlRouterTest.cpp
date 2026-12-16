#include "goldengate/FPGAManagedControlRouter.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "llvm/Support/raw_ostream.h"
#include <stdexcept>
using namespace mlir;using namespace circt::firrtl;
static void check(bool ok,std::string why){if(!ok)throw std::runtime_error(why);}
static std::string dump(Operation *op){std::string s;llvm::raw_string_ostream out(s);op->print(out,OpPrintingFlags().useLocalScope().assumeVerified());return s;}
int main(){try{
 MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();OpBuilder b(&ctx);auto loc=UnknownLoc::get(&ctx);
 auto root=OwningOpRef<ModuleOp>(ModuleOp::create(loc));b.setInsertionPointToStart(root->getBody());auto c=b.create<CircuitOp>(loc,b.getStringAttr("Harness"));
 b.setInsertionPointToEnd(c.getBodyBlock());auto sentinel=b.create<FModuleOp>(loc,b.getStringAttr("Harness"),ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});
 c->setAttr("rawAnnotations",b.getArrayAttr({}));unsigned negatives=0;
 const goldengate::ControlMMIORegion good[]{{"one",64,64},{"two",192,64}};
 auto reject=[&](StringRef label,goldengate::FPGAManagedControlRouterOptions p,ArrayRef<goldengate::ControlMMIORegion> regions){
  auto before=dump(*root);auto out=sentinel;std::string error;
  check(failed(goldengate::materializeFPGAManagedControlRouter(c,p,regions,out,error))&&!error.empty()&&out==sentinel&&dump(*root)==before,label.str()+" must reject atomically");++negatives;
 };
 for(auto p:{goldengate::FPGAManagedControlRouterOptions{"",12,1},{"R",0,1},{"R",65,1},{"R",12,0},{"R",12,31}})reject("options",p,good);
 reject("empty",{"R",12,1},{});
 reject("source-int-product-overflow",{"Overflow",12,30},good);
 for(auto bad: {goldengate::ControlMMIORegion{"",64,64},{"bad",64,0},{"bad",64,12},{"bad",65,64},{"bad",4096,64}})reject("region",{"R",12,1},{bad});
 const goldengate::ControlMMIORegion duplicate[]{{"one",64,64},{"one",192,64}},overlap[]{{"one",64,64},{"two",64,64}};
 reject("duplicate",{"R",12,1},duplicate);reject("overlap",{"R",12,1},overlap);
 FModuleOp out;std::string error;
 check(succeeded(goldengate::materializeFPGAManagedControlRouter(c,{"Good",12,1},good,out,error))&&succeeded(verify(*root)),error);
 reject("name-collision",{"Good",12,1},good);reject("helper-name-collision",{"GoodError",12,1},good);
 // Both extremes of the supported unsigned 64-bit address space remain
 // representable and must not be rejected through signed bound arithmetic.
 const goldengate::ControlMMIORegion extremes[]{{"low",0,1},{"high",UINT64_MAX,1}};
 check(succeeded(goldengate::materializeFPGAManagedControlRouter(c,{"Extreme",64,12},extremes,out,error))&&succeeded(verify(*root)),error);
 llvm::outs()<<"{\"passed\":true,\"atomic_negatives\":"<<negatives<<",\"unsigned_64bit_extremes\":true}\n";return 0;
}catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}}

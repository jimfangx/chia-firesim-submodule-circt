// See LICENSE for license details.
#include "goldengate/FPGAManagedStream.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/raw_ostream.h"
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
static void require(bool ok,std::string message) {
  if(!ok)throw std::runtime_error(message);
}
static std::string dump(Operation *op) {
  std::string s;llvm::raw_string_ostream out(s);op->print(out);return s;
}
int main(int argc,char **argv) {
  try {
    require(argc==1||argc==4,"usage: FPGAManagedStreamTest [output.mlir buffer-depth p2p]");
    MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>();
    auto fixture=[&](){
      auto root=parseSourceString<ModuleOp>("module { firrtl.circuit \"FPGAStream\" { firrtl.module @FPGAStream() {} } }",&ctx);
      if(root) { auto c=*root->getOps<CircuitOp>().begin();auto dummy=*c.getOps<FModuleOp>().begin();dummy.erase(); }
      return root;
    };
    auto root=fixture();require(bool(root),"parse");auto circuit=*root->getOps<CircuitOp>().begin();
    std::string error;FModuleOp result;
    goldengate::FPGAManagedStreamParameters params{"FPGAStream",128,false};
    if(argc==4){params.bufferDepth=std::stoul(argv[2]);params.peerToPeer=std::stoi(argv[3]);}
    require(succeeded(goldengate::materializeFPGAManagedStream(circuit,params,result,error)),error);
    require(succeeded(verify(*root)),"native FIRRTL verification");
    std::string before=dump(*root);auto saved=result;
    require(failed(goldengate::materializeFPGAManagedStream(circuit,params,result,error))&&!error.empty()&&result==saved&&dump(*root)==before,"repeat installation must reject atomically");
    if(argc==4) {
      std::error_code ec;llvm::raw_fd_ostream out(argv[1],ec);require(!ec,"open output");root->print(out);out<<'\n';return 0;
    }
    unsigned negatives=0;
    for(auto p: {goldengate::FPGAManagedStreamParameters{"",128,false},
        {"bad",0,false},{"bad",64,false},{"bad",1,true},{"bad",(1u<<24)+1,false}}) {
      auto f=fixture();auto c=*f->getOps<CircuitOp>().begin();std::string before=dump(*f);FModuleOp sentinel=saved;
      require(failed(goldengate::materializeFPGAManagedStream(c,p,sentinel,error))&&!error.empty()&&sentinel==saved&&dump(*f)==before,"invalid geometry must reject atomically");negatives++;
    }
    for(bool p2p:{false,true}) {
      SmallVector<unsigned> depths=p2p?SmallVector<unsigned>{2,3,5,8,257}:SmallVector<unsigned>{65,128,129,257,6144};
      for(unsigned depth:depths) {
      auto f=fixture();auto c=*f->getOps<CircuitOp>().begin();FModuleOp m;
      require(succeeded(goldengate::materializeFPGAManagedStream(c,{"FPGAStream",depth,p2p},m,error)),error);
      require(succeeded(verify(*f)),"power-of-two and non-power-of-two source geometry");
      }
    }
    llvm::outs()<<"FPGA-managed stream:10 geometries, repeat and "<<negatives<<" atomic negatives passed\n";return 0;
  } catch(const std::exception &e) {llvm::errs()<<e.what()<<'\n';return 1;}
}

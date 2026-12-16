// See LICENSE for license details.
#include "goldengate/FASEDReadBuffer.h"
#include "goldengate/FASEDReadScheduler.h"
#include "goldengate/SimulatorRTL.h"
#include "circt/Dialect/FIRRTL/CHIRRTLDialect.h"
#include "circt/Dialect/Comb/CombDialect.h"
#include "circt/Dialect/SV/SVDialect.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Support/MathExtras.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Path.h"
#include <map>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
namespace {
void require(bool v,StringRef s){if(!v)throw std::runtime_error(s.str());}
std::string dump(Operation *op){std::string s;llvm::raw_string_ostream os(s);op->print(os);return s;}
OwningOpRef<ModuleOp> make(MLIRContext &ctx,unsigned capacity,unsigned dataBits=64,unsigned beats=8,unsigned reuse=64) {
  auto root=parseSourceString<ModuleOp>(R"(module {
    firrtl.circuit "GGFASEDIngressIssueWrapper" {
      firrtl.module @GGFASEDTokenEngine() {}
      firrtl.module @GGFASEDIngressIssueWrapper(in %hostClock: !firrtl.clock,
        in %reset: !firrtl.uint<1>, in %fire: !firrtl.uint<1>,
        out %fased_egress_reset: !firrtl.uint<1>, out %fased_tfire: !firrtl.uint<1>,
        in %fased_egress_readiness: !firrtl.bundle<readValid: uint<1>, writeValid: uint<1>>,
        in %fased_host_responses: !firrtl.bundle<rReady: uint<1>, rValid: uint<1>, rLast: uint<1>, bReady: uint<1>, bValid: uint<1>>) {
        firrtl.strictconnect %fased_egress_reset, %reset : !firrtl.uint<1>
        firrtl.strictconnect %fased_tfire, %fire : !firrtl.uint<1>
      }
    }
  })",&ctx);
  require(bool(root),"fixture parse failed");OpBuilder b(&ctx);
  auto circuit=*root->getOps<CircuitOp>().begin();
  auto engine=*circuit.getOps<FModuleOp>().begin();
  engine->setAttr("goldengate.bridgeConstructor",b.getDictionaryAttr({
      b.getNamedAttr("memoryRegionName",b.getStringAttr("MainMemory_1")),
      b.getNamedAttr("axi4Widths",b.getDictionaryAttr({
          b.getNamedAttr("addrBits",b.getI64IntegerAttr(33)),
          b.getNamedAttr("dataBits",b.getI64IntegerAttr(dataBits)),
          b.getNamedAttr("idBits",b.getI64IntegerAttr(4))})),
      b.getNamedAttr("axi4Edge",b.getDictionaryAttr({
          b.getNamedAttr("idReuse",b.getI64IntegerAttr(reuse)),
          b.getNamedAttr("maxFlight",b.getI64IntegerAttr(capacity)),
          b.getNamedAttr("maxReadTransfer",b.getI64IntegerAttr(beats)),
          b.getNamedAttr("maxWriteTransfer",b.getI64IntegerAttr(beats))}))}));
  circuit->setAttr("rawAnnotations",b.getArrayAttr({}));
  circuit->setAttr("goldengate.fasedBaseCapacity",b.getI32IntegerAttr(capacity));
  return root;
}
void apply(OwningOpRef<ModuleOp> &root,unsigned capacity,unsigned beats) {
  auto circuit=*root->getOps<CircuitOp>().begin();std::string error;
  require(succeeded(goldengate::addFASEDReadBuffer(circuit,error)),error);
  require(succeeded(verify(*root)),"translated read buffer IR invalid");
  unsigned memories=0,allocators=0;
  for(auto m:circuit.getOps<FModuleOp>()) {
    allocators+=m.getName()=="GGFASEDReadIDTranslation";
    for(auto memory:m.getOps<MemOp>()) {
      ++memories;require(memory.getDepth()==capacity*llvm::PowerOf2Ceil(beats),"physical RAM size differs");
      require(bool(memory->getAttrOfType<DictionaryAttr>("goldengate.fasedReadBufferMemory")),
              "translated RAM lacks checked physical geometry");
    }
  }
  require(memories==1&&allocators==1,"translation helper inventory differs");
  std::map<std::string,std::string> before;
  for(auto m:circuit.getOps<FModuleOp>())before.emplace(m.getName().str(),dump(m));
  require(succeeded(goldengate::addFASEDReadScheduler(circuit,error)),error);
  require(succeeded(verify(*root)),"translated read scheduler IR invalid");
  for(auto m:circuit.getOps<FModuleOp>()) {
    if(auto it=before.find(m.getName().str());it!=before.end())
      require(it->second==dump(m),"scheduler changed existing module state or wiring");
    if(m.getName()==circuit.getName())for(auto port:m.getPorts())
      require(port.name!="fased_read_translation"&&port.name!="fased_read_buffer_address",
              "physical translation interface escaped final wrapper");
  }
  auto stable=dump(*root);
  require(failed(goldengate::addFASEDReadScheduler(circuit,error))&&stable==dump(*root),
          "repeated scheduler mapping mutated IR");
}
void negatives(MLIRContext &ctx) {
  OpBuilder b(&ctx);
  for(unsigned mode=0;mode<5;++mode) {
    auto root=make(ctx,3);auto circuit=*root->getOps<CircuitOp>().begin();
    std::string error;
    if(mode==0) {
      b.setInsertionPointToEnd(circuit.getBodyBlock());
      b.create<FModuleOp>(circuit.getLoc(),b.getStringAttr("GGFASEDReadIDTranslation"),
          ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});
    } else {
      require(succeeded(goldengate::addFASEDReadBuffer(circuit,error)),error);
      FModuleOp top;
      for(auto m:circuit.getOps<FModuleOp>())if(m.getName()==circuit.getName())top=m;
      unsigned index=0;
      for(auto [i,p]:llvm::enumerate(top.getPorts()))
        if(p.name=="fased_read_translation")index=i;
      if(mode==1) {
        auto names=llvm::to_vector(top.getPortNames());names[index]=b.getStringAttr("missing_translation");
        top.setPortNames(names);
      } else if(mode==2) {
        auto types=llvm::to_vector(top.getPortTypes());types[index]=TypeAttr::get(UIntType::get(&ctx,1));
        top.setPortTypes(types);
      } else if(mode==3) {
        SmallVector<bool> dirs;
        for(auto p:top.getPorts())dirs.push_back(p.direction==Direction::Out);
        dirs[index]=true;top.setPortDirections(dirs);
      } else {
        b.setInsertionPointToEnd(circuit.getBodyBlock());
        b.create<FModuleOp>(circuit.getLoc(),b.getStringAttr("GGFASEDReadScheduler"),
            ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});
      }
    }
    auto before=dump(*root);
    require(failed(mode==0?goldengate::addFASEDReadBuffer(circuit,error):
                          goldengate::addFASEDReadScheduler(circuit,error)),
            "malformed translation boundary/helper accepted");
    require(before==dump(*root),"rejected translation mapping mutated IR");
  }
}
void originNegatives(MLIRContext &ctx) {
  OpBuilder b(&ctx);llvm::SmallString<128> directory;
  require(!llvm::sys::fs::createUniqueDirectory("/tmp/goldengate-read-origins",directory),
          "cannot create temporary origin-test directory");
  for(unsigned mode=0;mode<8;++mode) {
    auto root=make(ctx,3);apply(root,3,8);
    MemOp memory;root->walk([&](MemOp m){memory=m;});
    SmallVector<NamedAttribute> fields{
        b.getNamedAttr("physicalQueues",b.getI64IntegerAttr(3)),
        b.getNamedAttr("entries",b.getI64IntegerAttr(8))};
    if(mode==0)fields.clear();
    if(mode==1)fields.push_back(b.getNamedAttr("extra",b.getUnitAttr()));
    if(mode==2)fields[0]=b.getNamedAttr("physicalQueues",b.getI64IntegerAttr(-3));
    if(mode==3)fields[1]=b.getNamedAttr("entries",b.getI64IntegerAttr(3));
    if(mode==4)fields[0]=b.getNamedAttr("physicalQueues",b.getI64IntegerAttr(2));
    if(mode==5)fields[1]=b.getNamedAttr("entries",b.getI64IntegerAttr(16));
    if(mode==7)fields[1]=b.getNamedAttr("entries",b.getStringAttr("8"));
    memory->setAttr("goldengate.fasedReadBufferMemory",
        mode==6?Attribute(b.getUnitAttr()):Attribute(b.getDictionaryAttr(fields)));
    auto before=dump(*root);std::string error;
    llvm::SmallString<128> output(directory);llvm::sys::path::append(output,"invalid.sv");
    require(failed(goldengate::emitSimulatorRTL(*root,"origin-negative.mlir",output,error)),
            "malformed translated memory origin accepted");
    require(before==dump(*root)&&!llvm::sys::fs::exists(output),
            "rejected memory origin mutated IR or published RTL");
  }
  require(!llvm::sys::fs::remove_directories(directory),"cannot remove origin-test directory");
}
}
int main(int argc,char **argv) {
  try {
    MLIRContext ctx;ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect,
        circt::chirrtl::CHIRRTLDialect,circt::comb::CombDialect,circt::sv::SVDialect>();
    if(argc>=3) {
      unsigned capacity=std::stoul(argv[2]),data=argc>3?std::stoul(argv[3]):64,
          beats=argc>4?std::stoul(argv[4]):8,reuse=argc>5?std::stoul(argv[5]):64;
      auto root=make(ctx,capacity,data,beats,reuse);apply(root,capacity,beats);
      std::error_code ec;llvm::raw_fd_ostream out(argv[1],ec);require(!ec,"cannot write translated model");
      root->print(out);out<<'\n';out.close();
      std::string error,sv=std::string(argv[1])+".sv",origins=std::string(argv[1])+".origins.json";
      auto before=dump(*root);
      require(succeeded(goldengate::emitSimulatorRTL(*root,argv[1],sv,error,origins)),error);
      require(before==dump(*root),"RTL emission changed the source IR");
      return 0;
    }
    for(unsigned n:{1u,2u,3u,5u,10u,16u,32u}) {
      auto root=make(ctx,n);apply(root,n,8);
    }
    negatives(ctx);
    originNegatives(ctx);
    llvm::outs()<<"FASED translated reads: seven capacities and thirteen atomic rejection cases passed\n";
    return 0;
  }catch(const std::exception &e){llvm::errs()<<e.what()<<'\n';return 1;}
}

// See LICENSE for license details.
#include "goldengate/FASEDControlBanks.h"
#include "goldengate/ControlAddressDecode.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/ADT/APSInt.h"
#include "llvm/Support/MathExtras.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include <set>
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
using namespace goldengate;
static void require(bool value, llvm::StringRef message) {
  if (!value) throw std::runtime_error(message.str());
}
static std::string dump(Operation *op) {
  std::string s; llvm::raw_string_ostream out(s); op->print(out); return s;
}
static OwningOpRef<ModuleOp> fixture(MLIRContext &ctx, unsigned count,
                                   llvm::StringRef profile, unsigned sizeBits=34) {
  auto root = parseSourceString<ModuleOp>("module { firrtl.circuit \"ControlBanks\" { firrtl.module @ControlBanks() {} } }", &ctx);
  auto circuit = *root->getOps<CircuitOp>().begin(); OpBuilder b(&ctx);
  if (profile == "lbp32") {
    circuit->setAttr("goldengate.fasedMemoryModel", b.getStringAttr("latency-pipe"));
    circuit->setAttr("goldengate.fasedBaseCapacity", b.getI32IntegerAttr(32));
  } else if (!profile.empty()) {
    circuit->setAttr("goldengate.fasedDRAMProfile", b.getStringAttr(profile));
    circuit->setAttr("goldengate.fasedDRAMSizeBits", b.getI32IntegerAttr(sizeBits));
    circuit->setAttr("goldengate.fasedBaseCapacity", b.getI32IntegerAttr(profile.starts_with("fcfs") ? 16 : 32));
  }
  SmallVector<Attribute> annotations;
  annotations.push_back(b.getDictionaryAttr({b.getNamedAttr("class", b.getStringAttr("test.Unrelated"))}));
  const unsigned flights[]{1, 3, 10, 244, 16, 31, 32, 64};
  for (unsigned i=0; i<count; ++i) {
    auto key=b.getDictionaryAttr({
      b.getNamedAttr("memoryRegionName", b.getStringAttr(i%2 ? "shared" : "private_"+std::to_string(i))),
      b.getNamedAttr("axi4Widths", b.getDictionaryAttr({
        b.getNamedAttr("dataBits", b.getI32IntegerAttr(8u<<(i%7))),
        b.getNamedAttr("addrBits", b.getI32IntegerAttr(32+i)),
        b.getNamedAttr("idBits", b.getI32IntegerAttr(4))})),
      b.getNamedAttr("axi4Edge", b.getDictionaryAttr({b.getNamedAttr("maxFlight", b.getI64IntegerAttr(flights[i]))}))});
    annotations.push_back(b.getDictionaryAttr({
      b.getNamedAttr("class", b.getStringAttr("firesim.lib.bridgeutils.BridgeIOAnnotation")),
      b.getNamedAttr("widgetClass", b.getStringAttr("midas.models.FASEDMemoryTimingModel")),
      b.getNamedAttr("widgetConstructorKey", key)}));
  }
  circuit->setAttr("rawAnnotations", b.getArrayAttr(annotations)); return root;
}
static Attribute jsonAttribute(const llvm::json::Value &value, OpBuilder &b) {
  if (auto x=value.getAsBoolean()) return b.getBoolAttr(*x);
  if (auto x=value.getAsInteger()) return b.getI64IntegerAttr(*x);
  if (auto x=value.getAsString()) return b.getStringAttr(*x);
  if (auto x=value.getAsArray()) {
    SmallVector<Attribute> values;for (auto &v:*x) values.push_back(jsonAttribute(v,b));return b.getArrayAttr(values);
  }
  if (auto x=value.getAsObject()) {
    NamedAttrList values;for (auto &v:*x) values.set(v.first,jsonAttribute(v.second,b));return values.getDictionary(b.getContext());
  }
  throw std::runtime_error("unsupported constructor JSON value");
}
int main(int argc, char **argv) {
  try {
    MLIRContext ctx; ctx.loadDialect<FIRRTLDialect, circt::hw::HWDialect>(); OpBuilder b(&ctx);
    // Export the current bank builder for original production constructors.
    // Comparing these modules to retained production IR distinguishes a later
    // validation-only change from a change in the generated control hardware.
    if(argc==6 && llvm::StringRef(argv[1])=="--emit-banks") {
      auto input=llvm::MemoryBuffer::getFile(argv[2]);require(bool(input),"annotation file");
      auto parsed=llvm::json::parse((*input)->getBuffer());require(bool(parsed) && parsed->getAsArray(),"annotation JSON array");
      auto root=fixture(ctx,1,llvm::StringRef(argv[4])=="default"?llvm::StringRef(""):llvm::StringRef(argv[4]),std::stoul(argv[5]));
      auto circuit=*root->getOps<CircuitOp>().begin();SmallVector<Attribute> constructors;
      for(auto &value:*parsed->getAsArray()) if(auto row=value.getAsObject())
        if(auto widget=row->getString("widgetClass"); widget && *widget=="midas.models.FASEDMemoryTimingModel") {
          auto key=row->get("widgetConstructorKey");require(key,"missing production constructor");
          constructors.push_back(b.getDictionaryAttr({
            b.getNamedAttr("class",b.getStringAttr("firesim.lib.bridgeutils.BridgeIOAnnotation")),
            b.getNamedAttr("widgetClass",b.getStringAttr(*widget)),
            b.getNamedAttr("widgetConstructorKey",jsonAttribute(*key,b))}));
        }
      require(!constructors.empty(),"no production FASED constructors");
      circuit->setAttr("rawAnnotations",b.getArrayAttr(constructors));SmallVector<FASEDControlBanks> banks;std::string error;
      require(succeeded(materializeFASEDControlBanks(circuit,banks,error)),error);require(succeeded(verify(*root)),"exported bank IR invalid");
      std::error_code ec;llvm::raw_fd_ostream out(argv[3],ec);require(!ec,"bank output file");root->print(out);out<<'\n';out.flush();require(!out.has_error(),"bank output write");return 0;
    }
    require(argc==1,"expected no arguments or --emit-banks input.json output.mlir profile sizeBits");
    unsigned cases=0, models=0, rejected=0;
    for (unsigned count : {1u,2u,4u,8u})
      for (llvm::StringRef profile : {llvm::StringRef(""), llvm::StringRef("lbp32"), llvm::StringRef("fcfs"),
           llvm::StringRef("fcfs-llc"), llvm::StringRef("frfcfs"), llvm::StringRef("frfcfs-llc")})
        for (unsigned size : {33u,34u,36u}) {
          if ((profile.empty() || profile=="lbp32") && size!=34) continue;
          auto root=fixture(ctx,count,profile,size); auto circuit=*root->getOps<CircuitOp>().begin();
          auto annotations=circuit->getAttr("rawAnnotations"); SmallVector<FASEDControlBanks> banks; std::string error;
          require(succeeded(materializeFASEDControlBanks(circuit,banks,error)),error);
          require(banks.size()==count && getFASEDControlModelCount(circuit)==count &&
                  circuit->getAttr("rawAnnotations")==annotations && succeeded(verify(*root)), "bank count, annotations or IR differ");
          bool dram=!profile.empty() && profile!="lbp32";
          SmallVector<ControlMMIOWidget> widgets; std::set<Operation*> states;
          const unsigned flights[]{1,3,10,244,16,31,32,64};
          for (unsigned i=0;i<count;++i) {
            auto &bank=banks[i]; SmallVector<std::string> names; SmallVector<llvm::StringRef> registers;
            for (auto module : {bank.dram,bank.latency,bank.requestLimits,bank.functionalModel,
                               bank.responseErrors,bank.statistics,bank.histograms}) if (module) {
              require(states.insert(module).second, "two models share a register module");
              require(succeeded(validateFASEDControlBankIdentity(circuit,module.getName(),i,count,error)),error);
              names.push_back(module.getName().str());
              if(count==1) require(!module->hasAttr("goldengate.fasedModelIndex") &&
                                  !module->hasAttr("goldengate.bridgeConstructor"), "single-model ABI changed");
            }
            for (const auto &name:names) registers.push_back(name);
            auto name=b.getStringAttr("FASEDMemoryTimingModel_"+std::to_string(i)); ControlMMIOWidget widget;
            require(succeeded(deriveControlMMIORegistry(circuit,name.getValue(),registers,widget,error)),error);
            unsigned expected=dram ? (profile.starts_with("fcfs") ? 58 : 60)+(profile.ends_with("llc") ? 8 : 0) : 21;
            require(widget.registerCount==expected, "FASED source register count differs"); widgets.push_back(widget);
            if(!dram) {
              unsigned regs=0,limit=std::min(profile=="lbp32"?32u:16u,flights[i]);
              for(auto reg:bank.requestLimits.getOps<RegResetOp>()) {
                auto initial=reg.getResetValue().getDefiningOp<ConstantOp>();
                require(initial && initial.getValue().getZExtValue()==limit, "request limit came from another constructor"); ++regs;
              }
              auto width=llvm::Log2_64_Ceil(limit+1);
              require(regs==2 && cast<UIntType>(cast<BundleType>(bank.requestLimits.getPortType(2)).getElement("write")->type).getWidth()==width,
                      "per-model admission width differs");
            }
          }
          SmallVector<ControlMMIORegion> regions; require(succeeded(allocateControlMMIORegions(25,widgets,regions,error)),error);
          require(regions.size()==count, "MMIO omitted a memory model");
          for(unsigned i=0;i<count;++i) require(regions[i].name==widgets[i].name && (!i || regions[i].start==regions[i-1].start+regions[i-1].size),
                                              "independent equal-size MMIO regions lost constructor order");
          // Swapping equal-shaped bank identities must not silently reassign a model.
          if(count>1) {
            auto module=dram ? banks.back().dram : banks.back().requestLimits;
            module->setAttr("goldengate.fasedModelIndex",b.getI32IntegerAttr(0));
            require(failed(validateFASEDControlBankIdentity(circuit,module.getName(),count-1,count,error)), "shared bank identity accepted");
          }
          ++cases; models+=count;
        }
    for (unsigned bad=0;bad<12;++bad) {
      auto root=fixture(ctx,4,""); auto circuit=*root->getOps<CircuitOp>().begin();
      auto raw=circuit->getAttrOfType<ArrayAttr>("rawAnnotations"); SmallVector<Attribute> rows(raw.begin(),raw.end());
      auto row=cast<DictionaryAttr>(rows.back()); NamedAttrList fields(row);
      auto key=row.getAs<DictionaryAttr>("widgetConstructorKey"); NamedAttrList keys(key);
      if(bad==0) fields.erase("widgetConstructorKey");
      if(bad==1) keys.set("axi4Edge",b.getDictionaryAttr({b.getNamedAttr("maxFlight",b.getI64IntegerAttr(0))}));
      if(bad==2) keys.set("axi4Widths",b.getDictionaryAttr({b.getNamedAttr("dataBits",b.getI32IntegerAttr(96))}));
      if(bad==1 || bad==2) fields.set("widgetConstructorKey",keys.getDictionary(&ctx));
      rows.back()=fields.getDictionary(&ctx);circuit->setAttr("rawAnnotations",b.getArrayAttr(rows));
      if(bad==3) circuit->setAttr("goldengate.fasedBaseCapacity",b.getStringAttr("16"));
      if(bad==6) circuit->setAttr("goldengate.fasedBaseCapacity",b.getIntegerAttr(b.getIntegerType(128),16));
      if(bad==7) circuit->setAttr("goldengate.fasedBaseCapacity",b.getBoolAttr(true));
      if(bad==8) circuit->setAttr("goldengate.fasedDRAMProfile",b.getI32IntegerAttr(1));
      if(bad==9) circuit->setAttr("goldengate.fasedDRAMProfile",b.getStringAttr("unknown"));
      if(bad==10 || bad==11) {
        circuit->setAttr("goldengate.fasedDRAMProfile",b.getStringAttr(bad==10?"fcfs":"frfcfs"));
        circuit->setAttr("goldengate.fasedBaseCapacity",b.getI32IntegerAttr(bad==10?32:16));
      }
      if(bad==4 || bad==5) {
        b.setInsertionPointToEnd(circuit.getBodyBlock());
        b.create<FModuleOp>(circuit.getLoc(),b.getStringAttr(bad==4?"GGFASEDRequestLimits_3":"GGFASEDHistograms_3"),
            ConventionAttr::get(&ctx,Convention::Internal),ArrayRef<PortInfo>{});
      }
      auto before=dump(*root); SmallVector<FASEDControlBanks> result(1); result.front().dram=*circuit.getOps<FModuleOp>().begin();
      auto sentinel=result.front().dram; std::string error;
      require(failed(materializeFASEDControlBanks(circuit,result,error)) && !error.empty() &&
              dump(*root)==before && result.size()==1 && result.front().dram==sentinel,
              "invalid later model/symbol conflict partially published banks");++rejected;
    }
    llvm::outs()<<cases<<" profiles/counts, "<<models<<" independent models, "<<rejected<<" atomic rejections passed\n";
    return 0;
  } catch (const std::exception &e) { llvm::errs()<<e.what()<<'\n';return 1; }
}

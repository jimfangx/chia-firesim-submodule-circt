// See LICENSE for license details.
#include "goldengate/HostMemoryAllocation.h"
#include "goldengate/HostMemoryGeometry.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/raw_ostream.h"
#include <stdexcept>
using namespace mlir;
using namespace circt::firrtl;
static void require(bool value, llvm::StringRef message) { if (!value) throw std::runtime_error(message.str()); }
static std::string dump(Operation *op) { std::string s; llvm::raw_string_ostream out(s); op->print(out); return s; }
static OwningOpRef<ModuleOp> fixture(MLIRContext &ctx, const llvm::json::Array &constructors) {
  auto root = parseSourceString<ModuleOp>("module { firrtl.circuit \"Allocation\" { firrtl.module @Allocation() {} } }", &ctx);
  auto circuit = *root->getOps<CircuitOp>().begin(); OpBuilder b(&ctx); SmallVector<Attribute> annotations;
  annotations.push_back(b.getDictionaryAttr({b.getNamedAttr("class", b.getStringAttr("test.UnrelatedAnnotation"))}));
  for (auto &value : constructors) {
    auto *input = value.getAsObject(); require(input, "input constructor");
    SmallVector<Attribute> sets;
    for (auto &set : *input->getArray("sets")) {
      auto *pair = set.getAsArray(); require(pair && pair->size() == 2, "address pair");
      sets.push_back(b.getDictionaryAttr({b.getNamedAttr("base", b.getI64IntegerAttr(*(*pair)[0].getAsInteger())),
                                        b.getNamedAttr("mask", b.getI64IntegerAttr(*(*pair)[1].getAsInteger()))}));
    }
    annotations.push_back(b.getDictionaryAttr({
      b.getNamedAttr("widgetClass", b.getStringAttr("midas.models.FASEDMemoryTimingModel")),
      b.getNamedAttr("widgetConstructorKey", b.getDictionaryAttr({
        b.getNamedAttr("memoryRegionName", b.getStringAttr(*input->getString("name"))),
        b.getNamedAttr("axi4Widths", b.getDictionaryAttr({b.getNamedAttr("addrBits", b.getI64IntegerAttr(*input->getInteger("bits")))})),
        b.getNamedAttr("axi4Edge", b.getDictionaryAttr({b.getNamedAttr("address", b.getArrayAttr(sets))}))}))}));
  }
  circuit->setAttr("rawAnnotations", b.getArrayAttr(annotations)); return root;
}
int main(int argc, char **argv) {
  try {
    require(argc == 2, "expected frozen source allocation oracle");
    auto buffer = llvm::MemoryBuffer::getFile(argv[1]); require(bool(buffer), "oracle file");
    auto parsed = llvm::json::parse((*buffer)->getBuffer()); require(bool(parsed), "oracle JSON");
    auto *cases = parsed->getAsArray(); require(cases, "oracle array");
    MLIRContext ctx; ctx.loadDialect<FIRRTLDialect, circt::hw::HWDialect>(); unsigned accepted = 0, rejected = 0;
    for (auto &value : *cases) {
      auto *row = value.getAsObject(); auto *input = row->getObject("input");
      auto &constructors = *input->getArray("constructors");
      auto root = fixture(ctx, constructors); auto circuit = *root->getOps<CircuitOp>().begin();
      auto before = dump(*root); goldengate::HostMemoryAllocation plan; plan.totalBytes = 123; std::string error;
      auto result = goldengate::getHostMemoryAllocation(circuit, *input->getInteger("host_bits"), plan, error);
      require(dump(*root) == before, "allocator changed IR");
      if (!*row->getBoolean("passed")) {
        require(failed(result) && !error.empty() && plan.totalBytes == 123 && plan.regions.empty(), "source rejection or output atomicity differs"); ++rejected; continue;
      }
      require(succeeded(result), error); ++accepted;
      require(plan.totalBytes == uint64_t(*row->getInteger("total_bytes")), "total allocation differs from actual FPGATop");
      uint64_t zeroFill = 0;
      require(succeeded(goldengate::getLoadMemZeroFillBytes(circuit,
                  *input->getInteger("host_bits"), zeroFill, error)) &&
              zeroFill == (constructors.empty() ? uint64_t(1) << *input->getInteger("host_bits") : plan.totalBytes),
              "LoadMem zero fill differs from source allocation");
      unsigned hostBits = *input->getInteger("host_bits");
      if (!constructors.empty() && hostBits >= 32) {
        unsigned connected = 0, aggregate = 0;
        unsigned channelBits = hostBits - 2;
        auto expected = unsigned((plan.totalBytes - 1) / (uint64_t(1) << channelBits)) + 1;
        require(succeeded(goldengate::selectHostMemoryChannels(circuit, 4, channelBits,
                    connected, aggregate, error)) && connected == expected &&
                aggregate == channelBits + llvm::Log2_64_Ceil(expected),
                "connected channels differ from combined source allocation");
      }
      auto *regions = row->getArray("regions"); require(plan.regions.size() == regions->size(), "region grouping differs");
      for (unsigned i = 0; i < regions->size(); ++i) {
        auto *expected = (*regions)[i].getAsObject(); const auto &region = plan.regions[i];
        require(region.name.getValue() == *expected->getString("name"), "size/name ordering differs");
        require(region.virtualBase == uint64_t(*expected->getInteger("virtual_base")) &&
                region.virtualBound == uint64_t(*expected->getInteger("virtual_bound")) &&
                region.requestedBytes == uint64_t(*expected->getInteger("requested_bytes")) &&
                region.allocatedBytes == uint64_t(*expected->getInteger("allocated_bytes")) &&
                region.hostBase == uint64_t(*expected->getInteger("host_base")) &&
                region.offset() == *expected->getInteger("offset"), "source region bounds/base/offset differ");
        for (auto constructor : region.constructors)
          require(plan.constructorRegions[constructor] == i &&
              region.name.getValue() == *constructors[constructor].getAsObject()->getString("name"), "constructor-to-region mapping differs");
      }
    }
    require(accepted && rejected, "missing positive or capacity-negative source coverage");
    // Reject malformed metadata on the final constructor without publishing a
    // partial plan or changing IR after earlier valid constructors were read.
    auto *shared = (*cases)[1].getAsObject()->getObject("input")->getArray("constructors");
    auto root = fixture(ctx, *shared); auto circuit = *root->getOps<CircuitOp>().begin(); OpBuilder b(&ctx);
    auto annotations = circuit->getAttrOfType<ArrayAttr>("rawAnnotations");
    auto row = cast<DictionaryAttr>(annotations[annotations.size() - 1]);
    auto key = row.getAs<DictionaryAttr>("widgetConstructorKey");
    auto replace = [&](DictionaryAttr original, llvm::StringRef field, Attribute value) {
      NamedAttrList attrs(original); if (value) attrs.set(field, value); else attrs.erase(field);
      return attrs.getDictionary(&ctx);
    };
    unsigned malformed = 0;
    auto reject = [&](DictionaryAttr bad, unsigned hostBits = 30) {
      SmallVector<Attribute> modified(annotations.begin(), annotations.end());
      modified.back() = replace(row, "widgetConstructorKey", bad);
      circuit->setAttr("rawAnnotations", b.getArrayAttr(modified));
      auto before = dump(*root); goldengate::HostMemoryAllocation result; result.totalBytes = 123;
      std::string error;
      require(failed(goldengate::getHostMemoryAllocation(circuit, hostBits, result, error)) &&
              !error.empty() && result.totalBytes == 123 && result.regions.empty() &&
              result.constructors.empty() && result.constructorRegions.empty() && dump(*root) == before,
              "malformed final constructor accepted or partially published");
      ++malformed;
    };
    reject(key, 0); reject(key, 63); reject(DictionaryAttr());
    for (Attribute bad : SmallVector<Attribute>{Attribute(), b.getStringAttr(""), b.getI64IntegerAttr(0),
            b.getStringAttr(llvm::StringRef("\xff", 1))}) reject(replace(key, "memoryRegionName", bad));
    auto widths = key.getAs<DictionaryAttr>("axi4Widths");
    for (Attribute bad : SmallVector<Attribute>{Attribute(), b.getBoolAttr(true), b.getStringAttr("32"),
            b.getI64IntegerAttr(0), b.getI64IntegerAttr(63), b.getIntegerAttr(b.getIntegerType(65), 32)})
      reject(replace(key, "axi4Widths", replace(widths, "addrBits", bad)));
    auto edge = key.getAs<DictionaryAttr>("axi4Edge");
    reject(replace(key, "axi4Edge", replace(edge, "address", b.getArrayAttr({}))));
    auto badSet = [&](Attribute base, Attribute mask) {
      auto set = b.getDictionaryAttr({b.getNamedAttr("base", base), b.getNamedAttr("mask", mask)});
      reject(replace(key, "axi4Edge", replace(edge, "address", b.getArrayAttr({set}))));
    };
    badSet(b.getI64IntegerAttr(-1), b.getI64IntegerAttr(0));
    badSet(b.getI64IntegerAttr(0), b.getI64IntegerAttr(-1));
    badSet(b.getI64IntegerAttr(1), b.getI64IntegerAttr(1));
    badSet(b.getI64IntegerAttr(uint64_t(1) << 32), b.getI64IntegerAttr(0));
    badSet(b.getI64IntegerAttr(0), b.getBoolAttr(false));
    llvm::outs() << "Actual FPGATop allocation: " << accepted << " accepted and " << rejected << " rejected cases match\n";
    llvm::outs() << malformed << " malformed metadata/host-width cases rejected atomically\n";
    return 0;
  } catch (const std::exception &e) { llvm::errs() << e.what() << '\n'; return 1; }
}

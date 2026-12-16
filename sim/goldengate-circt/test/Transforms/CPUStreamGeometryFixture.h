// See LICENSE for license details.
#pragma once
#include "circt/Dialect/FIRRTL/FIRRTLOps.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
// Standalone CPU stream fixtures use UInt16 only for transaction IDs.
inline void setCPUStreamTestIDBits(mlir::OwningOpRef<mlir::ModuleOp> &root,
                                   unsigned bits) {
  auto *ctx = root->getContext();
  if (bits != 16) {
    std::string text;
    llvm::raw_string_ostream out(text);
    root->print(out);
    out.flush();
    const std::string old = "uint<16>", next = "uint<" + std::to_string(bits) + ">";
    for (size_t pos = 0; (pos = text.find(old, pos)) != std::string::npos; pos += next.size())
      text.replace(pos, old.size(), next);
    root = mlir::parseSourceString<mlir::ModuleOp>(text, ctx);
  }
  auto circuit = *root->getOps<circt::firrtl::CircuitOp>().begin();
  mlir::OpBuilder b(ctx);
  circuit->setAttr("goldengate.cpuManagedIDBits", b.getI32IntegerAttr(bits));
}

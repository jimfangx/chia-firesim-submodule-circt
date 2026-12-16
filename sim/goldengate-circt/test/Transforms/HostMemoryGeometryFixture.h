// See LICENSE for license details.
#pragma once
#include "circt/Dialect/FIRRTL/FIRRTLOps.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
// Existing standalone host fixtures use UInt34. Resize their physical ports
// before running the transform, while retaining ordinary guest constructor data.
inline void setHostMemoryTestBits(mlir::OwningOpRef<mlir::ModuleOp> &root,
                                  unsigned bits, bool resizePorts=true) {
  auto *ctx=root->getContext();
  if(resizePorts&&bits!=34) {
    std::string text;llvm::raw_string_ostream out(text);root->print(out);out.flush();
    const std::string old="uint<34>",next="uint<"+std::to_string(bits)+">";
    for(size_t pos=0;(pos=text.find(old,pos))!=std::string::npos;pos+=next.size())text.replace(pos,old.size(),next);
    root=mlir::parseSourceString<mlir::ModuleOp>(text,ctx);
  }
  auto circuit=*root->getOps<circt::firrtl::CircuitOp>().begin();mlir::OpBuilder b(ctx);
  circuit->setAttr("goldengate.hostMemoryAddressBits",b.getI32IntegerAttr(bits));
}

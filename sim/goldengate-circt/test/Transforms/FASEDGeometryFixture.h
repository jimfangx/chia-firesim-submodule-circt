// See LICENSE for license details.
#pragma once
#include "circt/Dialect/FIRRTL/FIRRTLOps.h"
#include "mlir/IR/Builders.h"

// Supply the same constructor metadata used by production bridge extraction.
inline void setFASEDTestAddressWidth(circt::firrtl::CircuitOp circuit,
                                     unsigned addrBits) {
  mlir::OpBuilder b(circuit.getContext());
  circuit->setAttr("rawAnnotations", b.getArrayAttr({b.getDictionaryAttr({
      b.getNamedAttr("widgetClass", b.getStringAttr("midas.models.FASEDMemoryTimingModel")),
      b.getNamedAttr("widgetConstructorKey", b.getDictionaryAttr({
          b.getNamedAttr("axi4Widths", b.getDictionaryAttr({
              b.getNamedAttr("addrBits", b.getI64IntegerAttr(addrBits)),
              b.getNamedAttr("dataBits", b.getI64IntegerAttr(64))}))}))})}));
}

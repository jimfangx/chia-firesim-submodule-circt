// See LICENSE for license details.
#pragma once
#include "goldengate/FIRRTLModuleEquivalence.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "llvm/Support/raw_ostream.h"
#include <functional>
#include <stdexcept>

namespace goldengate::test {
template <typename Fixture, typename DefaultCall, typename SelectedCall>
void selectedBoundaryChecks(mlir::MLIRContext &ctx, Fixture make,
    DefaultCall legacy, SelectedCall selected, llvm::StringRef engineName) {
  using namespace mlir;
  using namespace circt::firrtl;
  auto check = [](bool ok, const std::string &why) {
    if (!ok) throw std::runtime_error(why);
  };
  auto dump = [](Operation *op) {
    std::string text; llvm::raw_string_ostream out(text);
    op->print(out, OpPrintingFlags().useLocalScope().assumeVerified()); return text;
  };
  auto baseline = make(), root = make();
  CircuitOp c = *root->template getOps<CircuitOp>().begin();
  CircuitOp base = *baseline->template getOps<CircuitOp>().begin();
  std::string error;
  auto result = legacy(base,error);
  check(succeeded(result), "legacy baseline: "+error);
  OpBuilder b(&ctx);
  auto oldName = c.getName().str(); auto newName = std::string("SelectedBoundary");
  FModuleOp top;
  for (auto m : c.template getOps<FModuleOp>()) if (m.getName()==oldName) top=m;
  check(bool(top), "selected fixture top is missing");
  top.setName(newName); c.setName(newName);
  std::string beforePrefix="~"+oldName, afterPrefix="~"+newName;
  std::function<Attribute(Attribute)> rename = [&](Attribute attr)->Attribute {
    if (auto s=dyn_cast<StringAttr>(attr)) {
      auto text=s.getValue();
      if (text.consume_front(beforePrefix)) {
        auto suffix=text.str();
        auto module="|"+oldName+">";
        if (llvm::StringRef(suffix).starts_with(module)) suffix.replace(0,module.size(),"|"+newName+">");
        return b.getStringAttr(afterPrefix+suffix);
      }
      return attr;
    }
    if (auto array=dyn_cast<ArrayAttr>(attr)) {
      SmallVector<Attribute> values; for (auto item:array) values.push_back(rename(item)); return b.getArrayAttr(values);
    }
    if (auto dict=dyn_cast<DictionaryAttr>(attr)) {
      NamedAttrList values; for (auto item:dict) values.set(item.getName(),rename(item.getValue())); return values.getDictionary(&ctx);
    }
    return attr;
  };
  auto raw=cast<ArrayAttr>(rename(c->getAttr("rawAnnotations")));
  std::string literal="~"+newName+"|"+newName+">hostClock";
  NamedAttrList marker;
  marker.set("class",b.getStringAttr("test.SelectedBoundaryLiterals")); marker.set("target",b.getStringAttr(literal));
  auto payload=b.getDictionaryAttr({b.getNamedAttr("name",b.getStringAttr(literal))});
  for (auto name:{"widgetConstructorKey","clockInfo","channelMapping"}) marker.set(name,payload);
  for (auto name:{"globalName","localName","channelName","body","format","name"}) marker.set(name,b.getStringAttr(literal));
  auto expected=marker.getDictionary(&ctx);
  SmallVector<Attribute> records(raw.begin(),raw.end()); records.push_back(expected);
  c->setAttr("rawAnnotations",b.getArrayAttr(records));
  auto unchanged=dump(*root);
  result=legacy(c,error);
  check(failed(result)&&dump(*root)==unchanged,"legacy API accepted or changed a different phase");
  for (llvm::StringRef bad:{"","wrong-boundary"}) {
    error.clear(); result=selected(c,bad,error);
    check(failed(result)&&!error.empty()&&dump(*root)==unchanged,"invalid selected boundary was not atomic");
  }
  result=selected(c,newName,error);
  check(succeeded(result),"selected construction: "+error);
  FModuleOp actualEngine,expectedEngine;
  for (auto m:c.template getOps<FModuleOp>()) if (m.getName()==engineName) actualEngine=m;
  for (auto m:base.template getOps<FModuleOp>()) if (m.getName()==engineName) expectedEngine=m;
  check(actualEngine&&expectedEngine&&haveEquivalentFIRRTLModuleDefinitions(actualEngine,expectedEngine),
        "selected construction changed complete engine/bank hardware");
  DictionaryAttr after;
  for (auto attr:c->getAttrOfType<ArrayAttr>("rawAnnotations")) {
    auto row=dyn_cast<DictionaryAttr>(attr); auto cls=row?row.getAs<StringAttr>("class"):StringAttr{};
    if (cls&&cls.getValue()=="test.SelectedBoundaryLiterals") after=row;
  }
  check(bool(after),"selected construction lost marker annotation");
  for (auto item:expected) if (item.getName().getValue()!="target")
    check(after.get(item.getName().getValue())==item.getValue(),"target transfer changed literal source data");
  auto target=after.getAs<StringAttr>("target");
  check(target&&target.getValue()=="~"+c.getName().str()+"|"+c.getName().str()+">hostClock",
        "selected construction did not transfer copied clock target");
  check(succeeded(verify(*root)),"selected construction produced invalid FIRRTL");
  llvm::outs()<<"PASS selected boundary "<<engineName<<": unchanged hardware, literal preservation, two atomic rejections\n";
}
} // namespace goldengate::test

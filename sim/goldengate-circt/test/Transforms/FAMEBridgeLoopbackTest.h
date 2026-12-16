// See LICENSE for license details.
// Included in FAMEPipeChannelTest's anonymous namespace.
std::string loopbackDump(Operation *op) {
  std::string text;
  llvm::raw_string_ostream stream(text);
  op->print(stream);
  return text;
}

DictionaryAttr rawLoopbackAnnotation(OpBuilder &b, StringRef name,
    StringRef side, ArrayRef<StringRef> ports, StringRef kind) {
  SmallVector<Attribute> targets;
  for (auto port : ports) targets.push_back(b.getStringAttr("~FAMETop|FAMETop>" + port));
  return b.getDictionaryAttr({
      b.getNamedAttr("class", b.getStringAttr(goldengate::AnnotationClasses::ChannelConnection)),
      b.getNamedAttr("globalName", b.getStringAttr(name)),
      b.getNamedAttr("channelInfo", b.getDictionaryAttr({
          b.getNamedAttr("class", b.getStringAttr(kind)),
          b.getNamedAttr("latency", b.getI64IntegerAttr(side == "sinks" ? 0 : 1))})),
      b.getNamedAttr(side, b.getArrayAttr(targets))});
}

OwningOpRef<ModuleOp> loopbackFixture(MLIRContext &ctx, StringRef type,
                                     bool multi, StringRef kind) {
  std::string signature = "in %ingress: !firrtl." + type.str() +
      ", out %egress: !firrtl." + type.str();
  std::string connects = "firrtl.strictconnect %egress, %ingress : !firrtl." + type.str();
  if (multi) {
    signature = "in %ingress_data: !firrtl.uint<8>, in %ingress_flag: !firrtl.sint<5>, "
        "out %egress_data: !firrtl.uint<8>, out %egress_flag: !firrtl.sint<5>";
    connects = "firrtl.strictconnect %egress_data, %ingress_data : !firrtl.uint<8> "
        "firrtl.strictconnect %egress_flag, %ingress_flag : !firrtl.sint<5>";
  }
  auto root = parseSourceString<ModuleOp>(
      "module { firrtl.circuit \"FAMETop\" { firrtl.module @FAMETop(" + signature +
      ") { " + connects + " } } }", &ctx);
  require(bool(root), "bridge loopback fixture parse failed");
  OpBuilder b(&ctx);
  SmallVector<StringRef> inputs = multi ? SmallVector<StringRef>{"ingress_flag", "ingress_data"}
                                      : SmallVector<StringRef>{"ingress"};
  SmallVector<StringRef> outputs = multi ? SmallVector<StringRef>{"egress_flag", "egress_data"}
                                       : SmallVector<StringRef>{"egress"};
  circuitOf(*root)->setAttr("rawAnnotations", b.getArrayAttr({
      rawLoopbackAnnotation(b, multi ? "ingress_fwd" : "incoming", "sinks", inputs, kind),
      rawLoopbackAnnotation(b, multi ? "egress_fwd" : "outgoing", "sources", outputs, kind),
      b.getDictionaryAttr({
        b.getNamedAttr("class", b.getStringAttr(goldengate::AnnotationClasses::BridgeIO)),
        b.getNamedAttr("target", b.getStringAttr("~FAMETop|FAMETop>egress")),
        b.getNamedAttr("widgetConstructorKey", b.getDictionaryAttr({
          b.getNamedAttr("literal", b.getStringAttr("~FAMETop|FAMETop>egress"))}))})}));
  return root;
}

void checkBridgeLoopbacks(MLIRContext &context, StringRef directory) {
  {
    auto root = fixture(context);
    auto before = loopbackDump(*root);
    std::string error;
    unsigned count = 99;
    require(succeeded(goldengate::channelizeFAMEBridgeLoopbacks(circuitOf(*root), count, error)) &&
                count == 0 && before == loopbackDump(*root), "existing model channels changed");
  }
  unsigned positive = 0;
  for (auto kind : {goldengate::AnnotationClasses::PipeChannel,
                    goldengate::AnnotationClasses::DecoupledForwardChannel,
                    goldengate::AnnotationClasses::DecoupledReverseChannel})
    for (auto spelling : {"uint<0>", "uint<1>", "sint<13>",
                          "vector<uint<5>, 3>", "bundle<a: uint<5>, b: sint<7>>", "multi"}) {
      bool multi = StringRef(spelling) == "multi";
      auto root = loopbackFixture(context, multi ? "uint<8>" : spelling, multi, kind);
      auto circuit = circuitOf(*root);
      auto top = moduleNamed(circuit, "FAMETop");
      OpBuilder b(&context);
      if (!multi) {
        top.setPortAnnotationsAttr(b.getArrayAttr({b.getArrayAttr({}), b.getArrayAttr({
            b.getDictionaryAttr({b.getNamedAttr("class", b.getStringAttr(
                goldengate::AnnotationClasses::DontTouch))})})}));
        top.setPortSymbolsAttr(1, circt::hw::InnerSymAttr::get(b.getStringAttr("payload_identity")));
      }
      std::string error;
      unsigned count = 99;
      require(succeeded(goldengate::channelizeFAMEBridgeLoopbacks(circuit, count, error)), error);
      require(count == 1 && top.getNumPorts() == 2 && succeeded(verify(*root)),
              "bridge loopback did not produce one complete valid interface");
      require(top.getPortName(0) == (multi ? "ingress_fwd_sink" : "incoming_sink") &&
                  top.getPortName(1) == (multi ? "egress_fwd_source" : "outgoing_source"),
              "bridge loopback names/order differ from SFC");
      auto inType = cast<BundleType>(top.getPortType(0));
      auto outType = cast<BundleType>(top.getPortType(1));
      require(inType == outType && inType.getElements()[0].isFlip &&
                  !inType.getElements()[1].isFlip && !inType.getElements()[2].isFlip,
              "bridge loopback handshake types differ");
      if (!multi) {
        auto symbol = top.getPortSymbolAttr(1);
        require(symbol && symbol.getProps()[0].getName() == "payload_identity" &&
                    symbol.getProps()[0].getFieldID() == inType.getFieldID(2),
                "loopback lost the payload identity");
        auto annotations = circuit->getAttrOfType<ArrayAttr>("rawAnnotations");
        Annotation opaque(annotations[2]);
        require(opaque.getMember<StringAttr>("target") == "~FAMETop|FAMETop>outgoing_source.bits" &&
            opaque.getMember<DictionaryAttr>("widgetConstructorKey").getAs<StringAttr>("literal") ==
                "~FAMETop|FAMETop>egress", "loopback rewrote opaque constructor payload");
      }
      // No state is introduced: original payload connects plus two handshake
      // connects must be the entire implementation, including aggregate shapes.
      unsigned connections = 0, registers = 0;
      top.walk([&](Operation *op) {
        connections += isa<ConnectOp, StrictConnectOp>(op);
        registers += isa<RegOp, RegResetOp, MemOp>(op);
      });
      require(connections == (multi ? 4u : 3u) && !registers,
              "loopback changed the payload wiring or introduced state");
      auto once = loopbackDump(*root);
      require(succeeded(goldengate::channelizeFAMEBridgeLoopbacks(circuit, count, error)) &&
                  count == 0 && once == loopbackDump(*root), "loopback channelization is not idempotent");
      if (!directory.empty() && kind == goldengate::AnnotationClasses::PipeChannel) {
        StringRef shape = multi ? "multi" : StringRef(spelling) == "uint<0>" ? "zero" :
            StringRef(spelling) == "uint<1>" ? "bit" : StringRef(spelling) == "sint<13>" ? "signed" :
            StringRef(spelling).starts_with("vector") ? "vector" : "nested";
        OwningOpRef<ModuleOp> copy(cast<ModuleOp>((*root)->clone()));
        auto copyCircuit = circuitOf(*copy);
        auto copyTop = moduleNamed(copyCircuit, "FAMETop");
        copyCircuit->removeAttr("rawAnnotations");
        SmallVector<Attribute> emptyAnnotations;
        for (unsigned i = 0; i < copyTop.getNumPorts(); ++i) {
          if (copyTop.getPortSymbolAttr(i)) copyTop.setPortSymbolsAttr(i, {});
          emptyAnnotations.push_back(b.getArrayAttr({}));
        }
        copyTop.setPortAnnotationsAttr(b.getArrayAttr(emptyAnnotations));
        require(succeeded(verify(*copy)), "RTL loopback export is invalid");
        require(!llvm::sys::fs::create_directories(directory), "cannot create loopback export directory");
        llvm::SmallString<256> path(directory);
        llvm::sys::path::append(path, "bridge-loopback-" + shape.str() + ".mlir");
        std::error_code error;
        llvm::raw_fd_ostream file(path, error);
        require(!error, "cannot write bridge loopback export");
        (*copy)->print(file);
        file << '\n';
      }
      ++positive;
    }
  for (unsigned rejection = 0; rejection < 7; ++rejection) {
    auto root = loopbackFixture(context, rejection == 0 ? "clock" : "uint<1>", false,
                                goldengate::AnnotationClasses::PipeChannel);
    auto circuit = circuitOf(*root);
    auto top = moduleNamed(circuit, "FAMETop");
    OpBuilder b(top.getBodyBlock(), top.getBodyBlock()->end());
    auto input = top.getBodyBlock()->getArgument(0), output = top.getBodyBlock()->getArgument(1);
    if (rejection == 1) b.create<ConnectOp>(top.getLoc(), output, input);
    if (rejection == 2) {
      auto wire = b.create<WireOp>(top.getLoc(), UIntType::get(&context, 1), "unexcised");
      b.create<ConnectOp>(top.getLoc(), wire.getResult(), input);
    }
    if (rejection == 3) top.insertPorts({{2, PortInfo(b.getStringAttr("incoming_sink"),
        UIntType::get(&context, 1), Direction::In)}});
    if (rejection == 4) top.setPortAnnotationsAttr(b.getArrayAttr({b.getArrayAttr({}),
        b.getArrayAttr({b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("unknown.Policy"))})})}));
    if (rejection == 5 || rejection == 6) {
      auto raw = circuit->getAttrOfType<ArrayAttr>("rawAnnotations");
      SmallVector<Attribute> changed;
      if (rejection == 6) changed.push_back(raw[0]);
      changed.push_back(raw[1]);
      if (rejection == 6) changed.push_back(raw[0]);
      circuit->setAttr("rawAnnotations", b.getArrayAttr(changed));
    }
    auto before = loopbackDump(*root);
    std::string error;
    unsigned count = 99;
    require(failed(goldengate::channelizeFAMEBridgeLoopbacks(circuit, count, error)) &&
                !error.empty() && count == 0 && before == loopbackDump(*root),
            "invalid bridge loopback mutated the circuit or was accepted");
  }
  llvm::outs() << "Bridge loopbacks: " << positive << " typed/kind cases, 7 atomic rejections passed\n";
}

// See LICENSE for license details.
#include "goldengate/CPUStreamRead.h"
#include "goldengate/CospikeStreams.h"
#include "goldengate/EmptyCPUStreamWrite.h"
#include "goldengate/CPUStreamQueue.h"
#include "goldengate/CPUStreamWrite.h"
#include "goldengate/NICCPUStreamQueues.h"
#include "circt/Dialect/HW/HWDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include <stdexcept>
#include <algorithm>
using namespace mlir;
using namespace circt::firrtl;
using goldengate::CPUStreamSourcePort;
using goldengate::CPUStreamCountPort;
static void require(bool ok, llvm::StringRef why) { if (!ok) throw std::runtime_error(why.str()); }
// Preserve the diagnostic reference while the predicate updates it. Converting
// to StringRef as another call argument can capture its earlier empty length.
static void require(bool ok, std::string &why) { if (!ok) throw std::runtime_error(why); }
static FModuleOp named(CircuitOp c, llvm::StringRef name) {
  for (auto m : c.getOps<FModuleOp>()) if (m.getName() == name) return m;
  throw std::runtime_error("missing module " + name.str());
}
static std::string dump(Operation *op) { std::string s; llvm::raw_string_ostream out(s); op->print(out); return s; }
static OwningOpRef<ModuleOp> fixture(MLIRContext &ctx, unsigned banks = 1, unsigned nics = 1) {
  auto root = parseSourceString<ModuleOp>(R"(module { firrtl.circuit "GGNICPacketAdaptersWrapper" {
    firrtl.module @GGNICPacketAdaptersWrapper(in %hostClock: !firrtl.clock, in %hostReset: !firrtl.uint<1>,
      in %nic_from_host_stream: !firrtl.bundle<ready flip: uint<1>, valid: uint<1>, bits: uint<512>>,
      out %nic_to_host_stream: !firrtl.bundle<ready flip: uint<1>, valid: uint<1>, bits: uint<512>>,
      out %tracerv_stream: !firrtl.bundle<ready flip: uint<1>, valid: uint<1>, bits: uint<512>>,
      out %tracerv_stream_count: !firrtl.uint<13>) {
    }
  } })", &ctx);
  require(bool(root), "parse"); auto c = *root->getOps<CircuitOp>().begin(); OpBuilder b(&ctx);
  auto top = named(c,c.getName());
  auto token = top.getPortType(4);
  for (unsigned i = 1; i < banks; ++i) {
    auto suffix = "_" + std::to_string(i);
    unsigned n = top.getNumPorts();
    top.insertPorts({{n, PortInfo(b.getStringAttr("tracerv_stream" + suffix), token, Direction::Out)},
        {n, PortInfo(b.getStringAttr("tracerv_stream_count" + suffix), UIntType::get(&ctx,13), Direction::Out)}});
  }
  if (nics > 1) {
    SmallVector<Attribute> names(top.getPortNames().begin(), top.getPortNames().end());
    names[2] = b.getStringAttr("nic0_from_host_stream");
    names[3] = b.getStringAttr("nic0_to_host_stream");
    top.setPortNames(names);
    for (unsigned widget = 1; widget < nics; ++widget) {
      unsigned n = top.getNumPorts(); auto prefix = "nic" + std::to_string(widget);
      top.insertPorts({{n, PortInfo(b.getStringAttr(prefix + "_from_host_stream"), token, Direction::In)},
          {n, PortInfo(b.getStringAttr(prefix + "_to_host_stream"), token, Direction::Out)}});
      b.setInsertionPointToEnd(top.getBodyBlock());
      b.create<ConnectOp>(c.getLoc(), top.getArgument(n+1), top.getArgument(n));
    }
  }
  b.setInsertionPointToEnd(top.getBodyBlock());
  b.create<ConnectOp>(c.getLoc(),top.getArgument(3),top.getArgument(2));
  for (unsigned i = 0; i < banks; ++i) {
    auto suffix = i ? "_" + std::to_string(i) : "";
    auto queue = goldengate::createCPUStreamQueue6144(c,"GGTracerVStreamQueue6144" + suffix);
    queue->setAttr("goldengate.streamParameters", b.getDictionaryAttr({
        b.getNamedAttr("name",b.getStringAttr("TRACERVBRIDGEMODULE_" + std::to_string(i) + "_to_cpu_stream")),
        b.getNamedAttr("depth",b.getI64IntegerAttr(6144)), b.getNamedAttr("widthBytes",b.getI64IntegerAttr(64)),
        b.getNamedAttr("index",b.getI64IntegerAttr(i))}));
    b.setInsertionPointToEnd(top.getBodyBlock());
    auto q = b.create<InstanceOp>(c.getLoc(),queue,"tracer_queue" + suffix);
    for (unsigned j=0;j<2;++j) b.create<StrictConnectOp>(c.getLoc(),q.getResult(j),top.getArgument(j));
    b.create<ConnectOp>(c.getLoc(),q.getResult(2),top.getArgument(2));
    unsigned port = 4 + 2*i;
    b.create<ConnectOp>(c.getLoc(),top.getArgument(port),q.getResult(3));
    b.create<StrictConnectOp>(c.getLoc(),top.getArgument(port+1),q.getResult(4));
  }
  SmallVector<Attribute> annotations, bindings;
  for (unsigned widget = 0; widget < nics; ++widget) {
    annotations.push_back(b.getDictionaryAttr({
        b.getNamedAttr("class",b.getStringAttr("firesim.lib.bridgeutils.BridgeIOAnnotation")),
        b.getNamedAttr("widgetClass",b.getStringAttr("firechip.goldengateimplementations.SimpleNICBridgeModule"))}));
    auto prefix = nics == 1 ? "nic" : "nic" + std::to_string(widget);
    bindings.push_back(b.getDictionaryAttr({b.getNamedAttr("widget", b.getI64IntegerAttr(widget)),
        b.getNamedAttr("fromHostStream", b.getStringAttr(prefix + "_from_host_stream")),
        b.getNamedAttr("toHostStream", b.getStringAttr(prefix + "_to_host_stream"))}));
  }
  for (unsigned i=0;i<banks;++i) annotations.push_back(b.getDictionaryAttr({
      b.getNamedAttr("class",b.getStringAttr("firesim.lib.bridgeutils.BridgeIOAnnotation")),
      b.getNamedAttr("widgetClass",b.getStringAttr("firechip.goldengateimplementations.TracerVBridgeModule"))}));
  c->setAttr("rawAnnotations",b.getArrayAttr(annotations));
  top->setAttr("goldengate.nicPacketBindings", b.getArrayAttr(bindings));
  std::string error; if (nics) require(succeeded(goldengate::addNICCPUStreamQueues(c,error)),error);
  // Exercise incoming and outgoing discovery across an additional wrapper.
  top = named(c,c.getName()); b.setInsertionPointToEnd(c.getBodyBlock());
  auto outer = b.create<FModuleOp>(c.getLoc(),b.getStringAttr("CatalogTop"),top.getConventionAttr(),top.getPorts());
  b.setInsertionPointToStart(outer.getBodyBlock()); auto sim = b.create<InstanceOp>(c.getLoc(),top,"sim");
  for (auto [i,p] : llvm::enumerate(top.getPorts()))
    b.create<ConnectOp>(c.getLoc(),p.direction==Direction::In ? sim.getResult(i) : outer.getArgument(i),
        p.direction==Direction::In ? outer.getArgument(i) : sim.getResult(i));
  c.setName("CatalogTop"); return root;
}
// Add real Cospike6144 queues above the existing mixed NIC/TracerV fixture.
static void addCospikes(CircuitOp circuit, unsigned number, bool buffered=true) {
  auto top=named(circuit,circuit.getName());auto *ctx=circuit.getContext();OpBuilder b(ctx);
  auto bit=UIntType::get(ctx,1),word=UIntType::get(ctx,512);
  auto token=BundleType::get(ctx,{{b.getStringAttr("ready"),true,bit},
      {b.getStringAttr("valid"),false,bit},{b.getStringAttr("bits"),false,word}});
  auto widths=b.getDictionaryAttr({b.getNamedAttr("retireWidth",b.getI64IntegerAttr(3)),
      b.getNamedAttr("iaddrWidth",b.getI64IntegerAttr(40)),b.getNamedAttr("insnWidth",b.getI64IntegerAttr(32)),
      b.getNamedAttr("causeWidth",b.getI64IntegerAttr(64)),b.getNamedAttr("tvalWidth",b.getI64IntegerAttr(40)),
      b.getNamedAttr("wdataWidth",b.getI64IntegerAttr(64))});
  auto raw=circuit->getAttrOfType<ArrayAttr>("rawAnnotations");SmallVector<Attribute> annotations(raw.begin(),raw.end());
  for(unsigned i=0;i<number;++i) {
    unsigned n=top.getNumPorts();std::string suffix=i?"_"+std::to_string(i):"";
    top.insertPorts({{n,PortInfo(b.getStringAttr("cospike_stream"+suffix),token,Direction::Out)}});
    auto key=b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("firechip.bridgeinterfaces.CospikeBridgeParams")),
        b.getNamedAttr("widths",widths),b.getNamedAttr("hartid",b.getI64IntegerAttr(i)),
        b.getNamedAttr("cfg",b.getDictionaryAttr({b.getNamedAttr("isa",b.getStringAttr("rv64gc"))}))});
    annotations.push_back(b.getDictionaryAttr({b.getNamedAttr("class",b.getStringAttr("firesim.lib.bridgeutils.BridgeIOAnnotation")),
        b.getNamedAttr("widgetClass",b.getStringAttr("firechip.goldengateimplementations.CospikeBridgeModule")),
        b.getNamedAttr("widgetConstructorKey",key)}));
  }
  circuit->setAttr("rawAnnotations",b.getArrayAttr(annotations));
  if(buffered) {
    std::string error;auto previous=circuit.getName().str();
    require(succeeded(goldengate::attachCospikeStreamQueues(circuit,previous,"GGCospikeBufferedCatalog",error)),error);
  }
}
static void cospikeCatalog(MLIRContext &ctx) {
  std::string error;
  for(unsigned number:{1u,2u,4u}) {
    auto root=fixture(ctx);auto circuit=*root->getOps<CircuitOp>().begin();addCospikes(circuit,number);
    SmallVector<CPUStreamSourcePort> sources,sinks;SmallVector<CPUStreamCountPort> counts;
    auto before=dump(root->getOperation());
    require(succeeded(goldengate::deriveCPUStreamPorts(circuit,sources,sinks,counts,error)),error);
    require(dump(root->getOperation())==before,"Cospike catalog mutated IR");
    require(sources.size()==2+number&&sinks.size()==1&&counts.size()==3+number,"Cospike source/sink sizes");
    for(unsigned i=0;i<number;++i) {
      auto expected="COSPIKEBRIDGEMODULE_"+std::to_string(i)+"_to_cpu_stream";
      require(sources[i+2].streamName==expected&&sources[i+2].depth==6144&&
          counts[i+2].streamName==expected&&counts[i+2].countBits==13,"Cospike queue descriptors differ");
    }
    require(counts.back().streamName==sinks[0].streamName&&counts.back().countBits==12,"incoming NIC count order changed");
    if(number==2) {
      // Actual source order Cospike0, TracerV0, Cospike1, NIC0. Family-local
      // queue numbers stay fixed while DMA/count indices follow this order.
      OpBuilder b(&ctx);auto raw=circuit->getAttrOfType<ArrayAttr>("rawAnnotations");
      require(raw.size()==4,"interleaving fixture annotations");
      circuit->setAttr("rawAnnotations",b.getArrayAttr({raw[2],raw[1],raw[3],raw[0]}));
      require(succeeded(goldengate::deriveCPUStreamPorts(circuit,sources,sinks,counts,error)),error);
      const char *names[]={"COSPIKEBRIDGEMODULE_0_to_cpu_stream","TRACERVBRIDGEMODULE_0_to_cpu_stream",
        "COSPIKEBRIDGEMODULE_1_to_cpu_stream","SIMPLENICBRIDGEMODULE_0_to_cpu_stream"};
      for(unsigned i=0;i<4;++i)require(sources[i].streamName==names[i]&&counts[i].streamName==names[i],"Cospike/NIC/TracerV interleaving changed");
    }
    require(succeeded(goldengate::addCPUStreamRead(circuit,sources,error)),error);
    require(succeeded(goldengate::addCPUStreamWrite(circuit,sinks,error)),error);
    require(succeeded(goldengate::addCPUStreamCountBank(circuit,counts,error)),error);
    require(succeeded(verify(*root)),"mixed Cospike read/write/count composition invalid");
  }
  for(unsigned number:{1u,2u}) {
    auto root=parseSourceString<ModuleOp>(R"(module { firrtl.circuit "CospikeSolo" {
      firrtl.module @CospikeSolo(in %hostClock: !firrtl.clock, in %hostReset: !firrtl.uint<1>) {}
    } })",&ctx);
    require(bool(root),"Cospike-only fixture parse");auto circuit=*root->getOps<CircuitOp>().begin();
    OpBuilder b(&ctx);circuit->setAttr("rawAnnotations",b.getArrayAttr({}));addCospikes(circuit,number);
    SmallVector<CPUStreamSourcePort> sources,sinks;SmallVector<CPUStreamCountPort> counts;
    require(succeeded(goldengate::deriveCPUStreamPorts(circuit,sources,sinks,counts,error)),error);
    require(sources.size()==number&&sinks.empty()&&counts.size()==number,"Cospike-only catalog differs");
    require(succeeded(goldengate::addCPUStreamRead(circuit,sources,error)),error);
    require(succeeded(goldengate::addCPUStreamCountBank(circuit,counts,error)),error);
    auto boundary=circuit.getName().str();
    require(succeeded(goldengate::materializeEmptyCPUStreamWrite(circuit,boundary,"GGCospikeSoloWriteWrapper",error)),error);
    require(succeeded(verify(*root)),"Cospike-only transport invalid");
  }
  for(unsigned fault=0;fault<5;++fault) {
    auto root=fixture(ctx);auto circuit=*root->getOps<CircuitOp>().begin();addCospikes(circuit,2,fault!=0);
    OpBuilder b(&ctx);
    if(fault==1) {
      auto queue=named(circuit,"GGCospikeStreamQueue6144");NamedAttrList fields(queue->getAttrOfType<DictionaryAttr>("goldengate.streamParameters"));
      fields.set("depth",b.getI64IntegerAttr(3072));queue->setAttr("goldengate.streamParameters",fields.getDictionary(&ctx));
    }
    if(fault==2) {
      auto raw=circuit->getAttrOfType<ArrayAttr>("rawAnnotations");circuit->setAttr("rawAnnotations",b.getArrayAttr({raw[0],raw[1]}));
    }
    if(fault==3) {
      auto top=named(circuit,circuit.getName());SmallVector<Attribute> names(top.getPortNames().begin(),top.getPortNames().end());
      for(auto &name:names)if(cast<StringAttr>(name).getValue()=="cospike_stream")name=b.getStringAttr("cospike_stream_0");
      top.setPortNames(names);
    }
    if(fault==4) {
      auto top=named(circuit,circuit.getName());Value a,bad;
      for(auto [i,p]:llvm::enumerate(top.getPorts())) {
        if(p.name=="cospike_stream_count")a=top.getArgument(i);
        if(p.name=="cospike_stream_count_1")bad=top.getArgument(i);
      }
      for(auto connect:top.getOps<StrictConnectOp>())if(connect.getDest()==bad)
        for(auto first:top.getOps<StrictConnectOp>())if(first.getDest()==a)connect->setOperand(1,first.getSrc());
    }
    SmallVector<CPUStreamSourcePort> sources{{"sentinel","sentinel",1}},sinks=sources;
    SmallVector<CPUStreamCountPort> counts{{"sentinel","sentinel",1}};
    auto before=dump(root->getOperation());
    require(failed(goldengate::deriveCPUStreamPorts(circuit,sources,sinks,counts,error)),"invalid Cospike stream catalog accepted");
    require(before==dump(root->getOperation())&&sources.size()==1&&sources[0].streamName=="sentinel"&&sinks.size()==1&&counts.size()==1,"Cospike catalog rejection changed state/results");
  }
  llvm::outs()<<"PASS Cospike6144 queues, mixed source order, duplex/count composition and five atomic catalog rejections\n";
}
int main(int argc, char **argv) {
  try {
    MLIRContext ctx; ctx.loadDialect<FIRRTLDialect,circt::hw::HWDialect>(); std::string error;
    cospikeCatalog(ctx);
    auto root=fixture(ctx); auto c=*root->getOps<CircuitOp>().begin();
    SmallVector<CPUStreamSourcePort> sources, sinks; SmallVector<CPUStreamCountPort> counts;
    auto before=dump(root->getOperation());
    require(succeeded(goldengate::deriveCPUStreamPorts(c,sources,sinks,counts,error)),error);
    require(dump(root->getOperation())==before,"catalog mutated IR");
    require(sources.size()==2 && sources[0].streamName=="SIMPLENICBRIDGEMODULE_0_to_cpu_stream" &&
      sources[0].portName=="nic_to_host_stream" && sources[0].depth==3072 &&
      sources[1].streamName=="TRACERVBRIDGEMODULE_0_to_cpu_stream" && sources[1].depth==6144 &&
      sinks.size()==1 && sinks[0].streamName=="SIMPLENICBRIDGEMODULE_0_from_cpu_stream" && sinks[0].depth==3072,
      "directional constructor order");
    require(counts.size()==3 && counts[0].streamName==sources[0].streamName && counts[0].countBits==12 &&
      counts[1].streamName==sources[1].streamName && counts[1].countBits==13 &&
      counts[2].streamName==sinks[0].streamName && counts[2].countBits==12,"source then sink counts");
    // All widget directions have distinct live queue paths. NIC sources precede
    // TracerV sources, then the count bank appends NIC sinks in widget order.
    for (unsigned traces : {1u,4u}) {
      auto multi=fixture(ctx,traces,2); auto mc=*multi->getOps<CircuitOp>().begin();
      SmallVector<CPUStreamSourcePort> ms,mk; SmallVector<CPUStreamCountPort> mr;
      auto saved=dump(multi->getOperation());
      require(succeeded(goldengate::deriveCPUStreamPorts(mc,ms,mk,mr,error)),error);
      require(dump(multi->getOperation())==saved && ms.size()==traces+2 && mk.size()==2 && mr.size()==traces+4,
          "two-widget catalog read-only/sizes");
      for(unsigned widget=0;widget<2;++widget) {
        auto prefix="SIMPLENICBRIDGEMODULE_"+std::to_string(widget);
        require(ms[widget].streamName==prefix+"_to_cpu_stream" &&
            mk[widget].streamName==prefix+"_from_cpu_stream" &&
            mr[widget].streamName==ms[widget].streamName &&
            mr[traces+2+widget].streamName==mk[widget].streamName,"two-widget source/sink/count order");
      }
      require(succeeded(goldengate::addCPUStreamRead(mc,ms,error)),error);
      require(succeeded(goldengate::addCPUStreamWrite(mc,mk,error)),error);
      require(succeeded(goldengate::addCPUStreamCountBank(mc,mr,error)),error);
      require(succeeded(verify(*multi)),"two-widget duplex/count composition");
      auto src=named(mc,"GGCPUStreamRead")->getAttrOfType<ArrayAttr>("goldengate.sourceStreams");
      auto sink=named(mc,"GGCPUStreamWrite")->getAttrOfType<ArrayAttr>("goldengate.sinkStreams");
      require(src.size()==traces+2 && sink.size()==2,"two-widget allocated streams");
      for(unsigned i=0;i<src.size();++i)
        require(cast<DictionaryAttr>(src[i]).getAs<IntegerAttr>("bufferBaseAddress").getInt()==int64_t(i)*524288,
            "two-widget read windows");
      for(unsigned i=0;i<sink.size();++i)
        require(cast<DictionaryAttr>(sink[i]).getAs<IntegerAttr>("bufferBaseAddress").getInt()==int64_t(i)*262144,
            "two-widget independent write windows");
    }
    // All six class interleavings of two NICs and two TracerVs preserve
    // SFC ListMap/filter order, including TracerV-before-NIC and N/T/N/T.
    std::vector<unsigned> order{0,0,1,1};
    do {
      auto mixed=fixture(ctx,2,2);auto mc=*mixed->getOps<CircuitOp>().begin();
      auto raw=mc->getAttrOfType<ArrayAttr>("rawAnnotations");OpBuilder b(&ctx);
      SmallVector<Attribute> reordered;unsigned nic=0,tracer=0;
      for(auto kind:order)reordered.push_back(raw[kind?2+tracer++:nic++]);
      mc->setAttr("rawAnnotations",b.getArrayAttr(reordered));
      SmallVector<CPUStreamSourcePort> ms,mk;SmallVector<CPUStreamCountPort> mr;
      auto saved=dump(mixed->getOperation());
      require(succeeded(goldengate::deriveCPUStreamPorts(mc,ms,mk,mr,error)),error);
      require(dump(mixed->getOperation())==saved && ms.size()==4 && mk.size()==2 && mr.size()==6,
          "interleaved catalog changed IR or cardinality");
      nic=0;tracer=0;
      for(unsigned i=0;i<order.size();++i) {
        auto expected=order[i]?"TRACERVBRIDGEMODULE_"+std::to_string(tracer++):
            "SIMPLENICBRIDGEMODULE_"+std::to_string(nic++);
        require(ms[i].streamName==expected+"_to_cpu_stream" && mr[i].streamName==ms[i].streamName,
            "annotation-ordered source/count allocation");
      }
      for(unsigned i=0;i<2;++i)require(mr[4+i].streamName==mk[i].streamName,"source then sink count order");
      require(succeeded(goldengate::addCPUStreamRead(mc,ms,error)),error);
      auto allocated=named(mc,"GGCPUStreamRead")->getAttrOfType<ArrayAttr>("goldengate.sourceStreams");
      for(unsigned i=0;i<4;++i)require(cast<DictionaryAttr>(allocated[i]).getAs<StringAttr>("name").getValue()==ms[i].streamName &&
          cast<DictionaryAttr>(allocated[i]).getAs<IntegerAttr>("bufferBaseAddress").getInt()==int64_t(i)*524288,
          "interleaved read window identities");
    } while(std::next_permutation(order.begin(),order.end()));
    // A retained constructor/live-queue mismatch must not publish any prefix.
    {
      auto bad=fixture(ctx,2,2);auto bc=*bad->getOps<CircuitOp>().begin();OpBuilder b(&ctx);
      auto raw=bc->getAttrOfType<ArrayAttr>("rawAnnotations");
      bc->setAttr("rawAnnotations",b.getArrayAttr(raw.getValue().drop_back()));auto saved=dump(bad->getOperation());
      require(failed(goldengate::deriveCPUStreamPorts(bc,sources,sinks,counts,error)) &&
          dump(bad->getOperation())==saved && sources.size()==2 && sinks.size()==1 && counts.size()==3,
          "constructor mismatch published partial catalog");
    }
    for (unsigned badMode=0;badMode<3;++badMode) {
      auto bad=fixture(ctx,1,2);auto bc=*bad->getOps<CircuitOp>().begin();
      auto queues=named(bc,"GGNICCPUStreamQueuesWrapper");InstanceOp first,last;
      for(auto inst:queues.getOps<InstanceOp>()) {
        if(inst.getName()=="SIMPLENICBRIDGEMODULE_0_to_cpu_stream_outgoingQueueIO_q") first=inst;
        if(inst.getName()=="SIMPLENICBRIDGEMODULE_1_to_cpu_stream_outgoingQueueIO_q") last=inst;
      }
      require(first&&last,"two-widget queue fixtures");OpBuilder b(&ctx);
      if(badMode==0) for(auto op:queues.getOps<StrictConnectOp>())
        if(op.getSrc()==last.getResult(4)) op->setOperand(1,first.getResult(4));
      if(badMode==1) {NamedAttrList attrs(last->getAttrOfType<DictionaryAttr>("goldengate.streamParameters"));
        attrs.set("name",b.getStringAttr("SIMPLENICBRIDGEMODULE_0_to_cpu_stream"));
        last->setAttr("goldengate.streamParameters",attrs.getDictionary(&ctx));}
      if(badMode==2) for(auto op:queues.getOps<ConnectOp>())
        if(op.getSrc()==last.getResult(3)) op->setOperand(1,first.getResult(3));
      auto saved=dump(bad->getOperation());
      require(failed(goldengate::deriveCPUStreamPorts(bc,sources,sinks,counts,error)) &&
          dump(bad->getOperation())==saved && sources.size()==2 && sinks.size()==1 && counts.size()==3,
          "late widget corruption published partial catalog");
    }
    for (unsigned mode=0;mode<4;++mode) {
      auto bad=fixture(ctx); auto bc=*bad->getOps<CircuitOp>().begin(); auto top=named(bc,"GGNICCPUStreamQueuesWrapper");
      InstanceOp incoming,outgoing;
      for (auto i:top.getOps<InstanceOp>()) { if(i.getName().contains("incomingQueue"))incoming=i; if(i.getName().contains("outgoingQueue"))outgoing=i; }
      OpBuilder b(&ctx);
      if(mode==0) for(auto op:top.getOps<StrictConnectOp>()) {
        if(op.getSrc()==outgoing.getResult(4)) op->setOperand(1,incoming.getResult(4));
      }
      if(mode==1) outgoing->removeAttr("goldengate.streamParameters");
      if(mode==2) { NamedAttrList attrs(outgoing->getAttrOfType<DictionaryAttr>("goldengate.streamParameters"));
        attrs.set("depth",b.getI64IntegerAttr(6144)); outgoing->setAttr("goldengate.streamParameters",attrs.getDictionary(&ctx)); }
      if(mode==3) { NamedAttrList attrs(incoming->getAttrOfType<DictionaryAttr>("goldengate.streamParameters"));
        attrs.set("direction",b.getStringAttr("toHostCPU")); incoming->setAttr("goldengate.streamParameters",attrs.getDictionary(&ctx)); }
      before=dump(bad->getOperation());
      require(failed(goldengate::deriveCPUStreamPorts(bc,sources,sinks,counts,error)) && dump(bad->getOperation())==before &&
        sources.size()==2 && sinks.size()==1 && counts.size()==3 && sources[0].depth==3072,"atomic malformed catalog rejection");
    }
    require(succeeded(goldengate::addCPUStreamRead(c,sources,error)),error);
    require(succeeded(goldengate::addCPUStreamCountBank(c,counts,error)),error);
    require(succeeded(verify(*root)),"invalid combined read/count IR");
    auto read=named(c,"GGCPUStreamRead"); auto streams=read->getAttrOfType<ArrayAttr>("goldengate.sourceStreams");
    require(read->getAttrOfType<IntegerAttr>("goldengate.streamAddressSpaceBits").getInt()==19 && streams.size()==2,"read window bits");
    for (unsigned i=0;i<2;++i) { auto d=cast<DictionaryAttr>(streams[i]);
      require(d.getAs<IntegerAttr>("index").getInt()==i && d.getAs<IntegerAttr>("bufferBaseAddress").getInt()==int64_t(i)*524288 &&
        d.getAs<StringAttr>("name").getValue()==sources[i].streamName,"read allocation"); }
    auto regs=named(c,"GGCPUStreamCountBank")->getAttrOfType<ArrayAttr>("goldengate.mmioRegisters");
    require(regs.size()==3,"count words");
    for(unsigned i=0;i<3;++i) require(cast<DictionaryAttr>(regs[i]).getAs<IntegerAttr>("offset").getInt()==4*i,"count offset");
    // Four independent queues, both alone and following a NIC constructor.
    for (bool nic : {false, true}) {
      auto quad = fixture(ctx,4,nic); auto qc = *quad->getOps<CircuitOp>().begin();
      SmallVector<CPUStreamSourcePort> qs, qk; SmallVector<CPUStreamCountPort> qr;
      before = dump(quad->getOperation());
      require(succeeded(goldengate::deriveCPUStreamPorts(qc,qs,qk,qr,error)),error);
      require(dump(quad->getOperation())==before && qs.size()==4+nic &&
          qk.size()==unsigned(nic) && qr.size()==4+2*nic,"quad catalog sizes/read-only");
      for(unsigned i=0;i<4;++i) require(qs[i+nic].streamName=="TRACERVBRIDGEMODULE_"+
          std::to_string(i)+"_to_cpu_stream" && qr[i+nic].streamName==qs[i+nic].streamName,
          "quad constructor/count order");
      require(succeeded(goldengate::addCPUStreamRead(qc,qs,error)),error);
      require(succeeded(goldengate::addCPUStreamCountBank(qc,qr,error)),error);
      require(succeeded(verify(*quad)),"quad read/count composition");
      auto allocations=named(qc,"GGCPUStreamRead")->getAttrOfType<ArrayAttr>("goldengate.sourceStreams");
      for(unsigned i=0;i<qs.size();++i) require(cast<DictionaryAttr>(allocations[i]).getAs<IntegerAttr>(
          "bufferBaseAddress").getInt()==int64_t(i)*524288,"quad read windows");
      auto words=named(qc,"GGCPUStreamCountBank")->getAttrOfType<ArrayAttr>("goldengate.mmioRegisters");
      for(unsigned i=0;i<qr.size();++i) require(cast<DictionaryAttr>(words[i]).getAs<IntegerAttr>(
          "offset").getInt()==4*i,"quad count offsets");
    }
    // A bad final bank must not publish the first three descriptors.
    for(unsigned mode=0;mode<13;++mode) {
      auto bad=fixture(ctx,4,false); auto bc=*bad->getOps<CircuitOp>().begin();
      auto inner=named(bc,"GGNICPacketAdaptersWrapper");
      auto queue=named(bc,"GGTracerVStreamQueue6144_3"); OpBuilder b(&ctx);
      if(mode<4) { NamedAttrList attrs(queue->getAttrOfType<DictionaryAttr>("goldengate.streamParameters"));
        if(mode==0) attrs.set("index",b.getI64IntegerAttr(2));
        if(mode==1) attrs.set("name",b.getStringAttr("TRACERVBRIDGEMODULE_2_to_cpu_stream"));
        if(mode==2) attrs.set("depth",b.getI64IntegerAttr(3072));
        if(mode==3) attrs.set("widthBytes",b.getI64IntegerAttr(32));
        queue->setAttr("goldengate.streamParameters",attrs.getDictionary(&ctx));
      }
      if(mode==4) { for(auto m:queue.getOps<MemOp>()) m->setAttr("depth",b.getI64IntegerAttr(3072)); }
      InstanceOp previous;
      for(auto inst:inner.getOps<InstanceOp>()) if(inst.getName()=="tracer_queue_2") previous=inst;
      for(auto op:llvm::make_early_inc_range(inner.getOps<StrictConnectOp>()))
        if(op.getDest()==inner.getArgument(11)) {
          if(mode==5) op->setOperand(1,previous.getResult(4));
          if(mode==6) op.erase();
          if(mode==7) { b.setInsertionPointAfter(op); b.create<StrictConnectOp>(bc.getLoc(),op.getDest(),op.getSrc()); }
        }
      if(mode==8) for(auto op:inner.getOps<ConnectOp>())
        if(op.getDest()==inner.getArgument(10)) op->setOperand(1,previous.getResult(3));
      if(mode>=9) {
        auto outer=named(bc,bc.getName()); unsigned n=outer.getNumPorts();
        auto suffix=mode==10 ? "_5" : mode==11 ? "_03" : "_4";
        auto type=mode==12 ? Type(UIntType::get(&ctx,1)) : outer.getPortType(4);
        outer.insertPorts({{n,PortInfo(b.getStringAttr(std::string("tracerv_stream")+suffix),type,Direction::Out)}});
        if(mode!=9) outer.insertPorts({{n+1,PortInfo(b.getStringAttr(std::string("tracerv_stream_count")+suffix),
            UIntType::get(&ctx,13),Direction::Out)}});
      }
      before=dump(bad->getOperation());
      require(failed(goldengate::deriveCPUStreamPorts(bc,sources,sinks,counts,error)) &&
          dump(bad->getOperation())==before && sources.size()==2 && sinks.size()==1 && counts.size()==3,
          "atomic malformed fourth bank rejection");
    }
    if(argc==2) { c->removeAttr("rawAnnotations"); std::error_code ec; llvm::raw_fd_ostream out(argv[1],ec); require(!ec,"dump"); root->print(out);out<<'\n'; }
    llvm::outs()<<"PASS live NIC/TracerV catalogs, four independent queues, 17 atomic rejects, read windows and count order\n";
    return 0;
  } catch(const std::exception &e) { llvm::errs()<<e.what()<<'\n';return 1; }
}

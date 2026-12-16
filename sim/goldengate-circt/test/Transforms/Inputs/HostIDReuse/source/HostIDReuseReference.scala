import chisel3._
import chisel3.stage.ChiselStage
import org.chipsalliance.cde.config.Parameters
import org.chipsalliance.diplomacy.lazymodule.{LazyModule, LazyModuleImp}
import freechips.rocketchip.diplomacy._
import freechips.rocketchip.amba.axi4._

// FPGATop's original buffer/indexer/yanker/buffer chain, with unmodified
// library implementations. This wrapper supplies only ports and parameters.
class HostIDReuseReference(ids: Seq[Int], flights: Seq[Int], channels: Int,
    addressBits: Int, physicalIDBits: Int, indexedIDBits: Int, cap: Int)
    (implicit p: Parameters) extends LazyModule {
  require(ids.nonEmpty && ids.size == flights.size)
  val load = AXI4MasterNode(Seq(AXI4MasterPortParameters(masters = Seq(
    AXI4MasterParameters(name = "Host LoadMem Unit", id = IdRange(0, 1))))))
  val targets = ids.zip(flights).zipWithIndex.map { case ((bits, flight), i) =>
    AXI4MasterNode(Seq(AXI4MasterPortParameters(masters = Seq(
      AXI4MasterParameters(name = s"fased-$i", id = IdRange(0, 1 << bits),
        aligned = true, maxFlight = Some(flight))))))
  }
  val xbar = AXI4Xbar()
  val memory = Seq.tabulate(channels) { i =>
    AXI4SlaveNode(Seq(AXI4SlavePortParameters(slaves = Seq(
      AXI4SlaveParameters(address = Seq(AddressSet(BigInt(i) << addressBits, (BigInt(1) << addressBits) - 1)),
        regionType = RegionType.UNCACHED, executable = false,
        supportsWrite = TransferSizes(1, 256), supportsRead = TransferSizes(1, 256),
        interleavedId = Some(0))), beatBytes = 8)))
  }
  memory.foreach { node =>
    node := AXI4Buffer() := AXI4UserYanker(Some(cap)) := AXI4IdIndexer(indexedIDBits) := AXI4Buffer() := xbar
  }
  xbar := load
  targets.foreach(node => xbar := node)
  lazy val module = new LazyModuleImp(this) {
    val loadmem = IO(Flipped(new AXI4Bundle(load.out.head._1.params)))
    load.out.head._1 <> loadmem
    targets.zipWithIndex.foreach { case (node, i) =>
      val port = IO(Flipped(new AXI4Bundle(node.out.head._1.params))).suggestName(s"target_$i")
      node.out.head._1 <> port
    }
    val mem = IO(Vec(channels, new AXI4Bundle(AXI4BundleParameters(
      addrBits = addressBits, dataBits = 64, idBits = physicalIDBits))))
    (mem zip memory.map(_.in.head._1)).foreach { case (io, bundle) =>
      require(bundle.params.idBits <= physicalIDBits)
      io <> bundle
    }
  }
}
object GenerateHostIDReuseReference extends App {
  require(args.length == 8, "output idsCSV flightsCSV channels addrBits physicalIDBits indexedIDBits cap")
  implicit val p: Parameters = Parameters.empty
  (new ChiselStage).emitVerilog(LazyModule(new HostIDReuseReference(
    args(1).split(",").map(_.toInt).toSeq, args(2).split(",").map(_.toInt).toSeq,
    args(3).toInt, args(4).toInt, args(5).toInt, args(6).toInt, args(7).toInt)).module,
    Array("--target-dir", args(0)))
}

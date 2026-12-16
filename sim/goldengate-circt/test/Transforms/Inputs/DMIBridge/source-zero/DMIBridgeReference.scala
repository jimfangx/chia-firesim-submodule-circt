import chisel3._
import chisel3.stage.ChiselStage
import org.chipsalliance.cde.config.Parameters
import freechips.rocketchip.diplomacy._
import firesim.lib.nasti.NastiParameters
import firechip.bridgeinterfaces.DMIBridgeParams
import firechip.goldengateimplementations.DMIBridgeModule
import midas.widgets._

// Expose the complete, unmodified original widget: both FIFOs, token scheduling,
// target reset, sampled/pulse registers, and the actual MCRFile AXI transport.
// Mixed widths exercise independent instances without changing their protocol.
class DMIBridgeReference(widths: Seq[Int], region: Option[String])(implicit p: Parameters)
    extends LazyModule {
  val bridges = widths.map(width => LazyModule(new DMIBridgeModule(DMIBridgeParams(region, width))))
  lazy val module = new LazyModuleImp(this) {
    bridges.zipWithIndex.foreach { case (bridge, i) =>
      val debug = IO(chiselTypeOf(bridge.module.hPort)).suggestName(s"debug_$i")
      val control = IO(chiselTypeOf(bridge.module.io)).suggestName(s"control_$i")
      bridge.module.hPort <> debug
      bridge.module.io <> control
    }
  }
}

object GenerateDMIBridgeReference extends App {
  require(args.length == 5, "output-dir widths-comma-separated ctrl-addr-bits region-or-none signed-memory-offset")
  val widths = args(1).split(",").toSeq.map(_.toInt)
  require(widths.nonEmpty && widths.forall(_ >= 0))
  val region = if (args(3) == "none") None else Some(args(3))
  implicit val p: Parameters = Parameters.empty.alterPartial {
    case CtrlNastiKey => NastiParameters(32, args(2).toInt, 12)
  }
  val dut = LazyModule(new DMIBridgeReference(widths, region))
  (new ChiselStage).emitVerilog(dut.module, Array("--target-dir", args(0)))
  val headers = new StringBuilder
  val schema = new StringBuilder("instance\taddr_bits\tname\tbyte_offset\n")
  dut.bridges.zipWithIndex.foreach { case (bridge, i) =>
    bridge.module.genHeader(BigInt(0x1000) + i * 64,
      region.map(_ -> BigInt(args(4))).toMap, headers)
    bridge.module.crRegistry.getAllRegs.foreach { case (name, address) =>
      schema.append(s"$i\t${widths(i)}\t$name\t$address\n")
    }
  }
  val output = java.nio.file.Paths.get(args(0))
  java.nio.file.Files.write(output.resolve("reference.const.h"), headers.toString.getBytes("UTF-8"))
  java.nio.file.Files.write(output.resolve("registers.tsv"), schema.toString.getBytes("UTF-8"))
}

import chisel3._
import chisel3.stage.ChiselStage
import org.chipsalliance.cde.config.Parameters
import freechips.rocketchip.diplomacy._
import freechips.rocketchip.amba.axi4._

// The exact FPGATop two-source crossbar and per-channel default buffer chain for F1 (four16GiB channels).
// Parameterize connected channels and the retained FASED idReuse bound.
class HostMemoryXbarReference(channels:Int,flight:Int)(implicit p:Parameters) extends LazyModule {
  val load=AXI4MasterNode(Seq(AXI4MasterPortParameters(masters=Seq(
    AXI4MasterParameters(name="Host LoadMem Unit",id=IdRange(0,1))))))
  val fased=AXI4MasterNode(Seq(AXI4MasterPortParameters(masters=Seq(
    AXI4MasterParameters(name="fased-memory-timing-model",id=IdRange(0,16),aligned=true,maxFlight=Some(flight))))))
  val xbar=AXI4Xbar()
  val memory=Seq.tabulate(channels){ i => AXI4SlaveNode(Seq(AXI4SlavePortParameters(
    slaves=Seq(AXI4SlaveParameters(address=Seq(AddressSet(BigInt(i)<<34,(BigInt(1)<<34)-1)),
      regionType=RegionType.UNCACHED,executable=false,supportsWrite=TransferSizes(1,256),
      supportsRead=TransferSizes(1,256),interleavedId=Some(0))),beatBytes=8))) }
  memory.foreach(n=>n := AXI4Buffer() := xbar)
  xbar := load
  xbar := fased
  lazy val module=new LazyModuleImp(this) {
    val loadmem=IO(Flipped(new AXI4Bundle(load.out.head._1.params))).suggestName("loadmem")
    val target=IO(Flipped(new AXI4Bundle(fased.out.head._1.params))).suggestName("target")
    val mem=IO(Vec(channels,new AXI4Bundle(AXI4BundleParameters(addrBits=34,dataBits=64,idBits=16)))).suggestName("mem")
    load.out.head._1 <> loadmem
    fased.out.head._1 <> target
    (mem zip memory.map(_.in.head._1)).foreach{case (io,bundle)=>io <> bundle}
    println("connected="+channels+" flight="+flight+" LoadMem="+loadmem.params+" FASED="+target.params)
  }
}
object GenerateF1Xbar extends App {
  implicit val p:Parameters=Parameters.empty
  val text=(new ChiselStage).emitChirrtl(LazyModule(new HostMemoryXbarReference(args(1).toInt,args(2).toInt)).module,
    Array("--target-dir",args(0)+"-stage"))
  java.nio.file.Files.write(java.nio.file.Paths.get(args(0)),text.getBytes(java.nio.charset.StandardCharsets.UTF_8))
}

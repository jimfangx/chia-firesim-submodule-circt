// See LICENSE for license details.
package midas.passes.fame

import firrtl._
import firrtl.annotations.ModuleTarget
import java.nio.file.{Files, Paths}

// Executes the original FAMETransform/FAMEChannelAnalysis on bridge paths with
// no model binding. Only fixture ports and channel annotations are supplied here.
object GenerateBridgeLoopbackReference extends App {
  val output = Paths.get(args(0))
  Files.createDirectories(output)
  val shape = args(1)
  val multi = shape == "multi"
  val spelling = shape match {
    case "zero" => "UInt<0>"
    case "bit" => "UInt<1>"
    case "signed" => "SInt<13>"
    case "vector" => "UInt<5>[3]"
    case "nested" => "{a: UInt<5>, b: SInt<7>}"
    case "multi" => "UInt<8>"
  }
  val ports = if (multi) """    input ingress_data : UInt<8>
    input ingress_flag : SInt<5>
    output egress_data : UInt<8>
    output egress_flag : SInt<5>
    egress_data <= ingress_data
    egress_flag <= ingress_flag
""" else s"""    input ingress : $spelling
    output egress : $spelling
    egress <= ingress
"""
  val text = """circuit FAMETop :
  module FAMETop :
    input hostClock : Clock
    input hostReset : UInt<1>
""" + ports
  val circuit = Parser.parse(text)
  val target = ModuleTarget("FAMETop", "FAMETop")
  val inputs = if (multi) Seq("ingress_flag", "ingress_data") else Seq("ingress")
  val outputs = if (multi) Seq("egress_flag", "egress_data") else Seq("egress")
  val inName = if (multi) "ingress_fwd" else "incoming"
  val outName = if (multi) "egress_fwd" else "outgoing"
  val annotations = Seq(
    FAMEHostClock(target.ref("hostClock")), FAMEHostReset(target.ref("hostReset")),
    FAMEChannelConnectionAnnotation(inName, PipeChannel(0), None, None, Some(inputs.map(target.ref))),
    FAMEChannelConnectionAnnotation(outName, PipeChannel(1), None, Some(outputs.map(target.ref)), None))
  val result = new FAMETransform().execute(CircuitState(circuit, LowForm, annotations))
  Files.write(output.resolve("reference.fir"), result.circuit.serialize.getBytes("UTF-8"))
  val renamed = result.annotations.flatMap(_.update(result.renames.get))
  Files.write(output.resolve("reference.anno.json"), firrtl.annotations.JsonProtocol.serialize(renamed).getBytes("UTF-8"))
  val verilog = new VerilogCompiler().compileAndEmit(result.copy(annotations = Seq.empty))
  Files.write(output.resolve("reference.v"), verilog.getEmittedCircuit.value.getBytes("UTF-8"))
}

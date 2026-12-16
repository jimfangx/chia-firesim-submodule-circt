The Vitis physical wrapper regression compares native assembly with the original
Scala shim body and AXI conversion helper. Captured inputs and source hashes
are in test/Inputs/VitisShim/provenance.json. The producer is
automation/config_matrix/reference/VitisShimReference.scala; it compiles the
current Vitis configuration and original clocking/converter sources with the
pinned upstream FPGATop identified in the provenance receipt.

The producer disables Diplomacy's inline hint on its root module. A node-free
reference root otherwise receives an inline annotation, which FIRRTL removes
without a parent to inline into. This changes an optimization hint only. Normal
FIRRTL dead-code elimination remains enabled. Complete reference RTL must
contain the physical shim and expected vendor instances before capture.

The cut makes FPGATop opaque so each response and outgoing request can vary
independently of a particular target. It removes empty automatic/QSFP ports,
normalizes the optional singleton memory vector to mem_0, and resolves the
abstract Reset type from its Boolean synchronizer driver. The shim/helper
statements remain those emitted by Chisel. Captured FIRRTL omits source location
strings. External modules use scalarized conventions to match vendor IP pins.

Four cases cover host memory absent/present and outgoing FPGA streams
absent/present. Tests compare pin sets, widths/directions, vendor IP
names/parameters/conventions, and exact IP-generation/platform collateral.
For each case, 2,048 directed/random input assignments compare driven pins and
the control read-last assertion's clock and failure condition. Coverage includes
reset polarity and MMCM-lock handling, both crossings' clocks/resets, AXI-Lite
constants, memory address relocation/cache override/responses, and inactive
FPGA endpoints. Unspecified payloads remain unspecified. Vendor outputs are
independent boundary inputs supplied with concrete vectors; this does not
model or prove the IP's internal CDC behavior.

CTest goldengate-vitis-shim also checks 140 rejection/repeated-assembly cases
for unchanged caller IR. An optional middle argument accepts a real assembled
native FPGATop graph and verifies that all original module bodies survive.
That large production graph remains an external integration artifact.

The helper is linked but is not yet selected by the compiler pipeline.
This regression does not establish a complete Vitis compile, driver
publication, runtime stream transport, or FPGA timing closure.

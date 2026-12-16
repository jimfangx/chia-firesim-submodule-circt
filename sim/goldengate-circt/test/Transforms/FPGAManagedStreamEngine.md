# Ordered FPGA-managed stream engine

`materializeFPGAManagedStreamEngine` collects configured outgoing bridge streams
into one register bank and one shared `Lib.scala` MCRFile transport. Each stream
retains its own complete controller, synchronous outgoing queue and metadata
queue. The engine accepts bridge word streams before CPU-managed stream queues
are inserted; composing those CPU queues first would change the source engine's
buffering. Source descriptors supply names, configured depths and 64-byte words
in constructor order. They are not sorted by name or capacity.

The engine exposes one `dma_N_*` interface per controller, before the Scala
engine's AXI4Buffer and AXI4Xbar. These are explicit component boundaries, not
physical platform interfaces. Cross-stream arbitration, physical ID indexing,
platform CDC and automatic production bridge discovery remain separate work.
In particular, this component does not enable Vitis in `compile-baseline`.

All generated modules are staged and verified before publication. Invalid
later source descriptors cannot leave earlier queues or controllers installed.
FPGA-sunk streams reject, matching the Scala source. Empty source and sink
lists materialize nothing, matching FPGATop's unused-engine omission.

## Attachment and driver allocation

`attachFPGAManagedStreamEngine` consumes caller-selected outgoing Decoupled512
ports on the active top, preserves other ports, connects the existing host
clock/reset, and exposes `fpga_stream_ctrl` and `fpga_stream_dma_N_*` ports.
Retained annotations on forwarded top ports transfer to the new top. Consumed
source ports retain their inner module identities.

The register bank allocates seven consecutive words per stream, in source
order. Its `goldengate.mmioRegisters` registry works with the existing control
allocator. Driver capacity is the configured depth rounded to a power of two,
multiplied by 64 bytes; it is independent of metadata FIFO capacity, which uses
the configured depth divided by page beats without rounding.

`prepareFPGAManagedStreamHeader` takes the real allocated region and widget
index. It verifies the complete generated controllers, queues, combined bank,
shared transport and source binding, and requires exactly one live path from
the circuit top to the engine. It checks region size, alignment, name and
address bounds before appending the sole `.const.h` annotation. A failed call
preserves IR, annotations and the caller's output string. Repeated constructor
emission rejects. Header generation changes no hardware.

## Verification

`goldengate-fpga-managed-stream-engine` exercises ordered normal/P2P banks,
source attachment, global allocation, driver generation and unused-engine
omission. Valid FIRRTL corruption cases exercise controller/FIFO reset state,
source swaps, transport handshakes, clock binding and false allocation metadata.
Other negatives cover missing live paths, bad regions, duplicate headers,
invalid later stream descriptors, unsupported incoming streams and reserved
external-module symbols. The final unit run includes 18 atomic rejection cases.

`.local/config-matrix/fpga-managed-engine/check-headers.py` compiles and executes
the original Scala and native constructor snippets using the actual
`bridges/fpga_managed_stream.h` declaration. It compares every descriptor field,
stream order and widget index for normal and P2P, single and three-stream cases.
The standalone Scala header oracle used an explicit base of `0x1000`; the
comparison extracts its local offsets and rebases them to the native control
allocator's real region. It does not claim a Vitis global mapping at `0x1000`.

`.local/config-matrix/fpga-managed-engine/check-engine-rtl-pressure.py` compares
the composed hardware to freshly compiled Scala-generated RTL. It retains the
original MCRFile, registers, controllers and queues and removes only the
source AXI4Buffer/AXI4Xbar at recorded per-stream boundaries. Its real MMIO
transactions program distinct host addresses and initialization for every
stream, fill normal CPU rings, request zero-credit flushes and return separate
credits. Independent causal AXI agents check data order, circular addresses,
burst lengths and acknowledgements while withholding B responses to exercise
metadata queue capacity. Source and native MMIO response timing, IDs and read
values are compared under response backpressure. These tests use two-state
Verilator startup and explicit resets; physical transport remains outside
their scope.

The verified three-stream runs cover 8,471 clocks, 245,659 comparisons, 1,413
ordered words and 279 acknowledged write bursts. Outstanding request counts
reach the exact configured metadata limits: 1/2/4 in normal mode and 3/5/8 in
P2P mode. Four source/native header comparisons cover eight ordered stream
descriptors using the real driver declaration. A later wrapper-symbol preflight
fix preserves 18 positive IR/header/allocation products byte for byte; its new
negative test rejects before mutation. Evidence is indexed by
`.local/config-matrix/fpga-managed-engine/verification.json`.

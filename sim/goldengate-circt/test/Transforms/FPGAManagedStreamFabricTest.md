# FPGA-managed stream AXI transport

`goldengate-fpga-managed-stream-fabric` checks construction and attachment of the
original FPGA-managed stream transport. Each source has an independent five-channel
AXI4Buffer of depth two. A shared AXI4Xbar feeds another depth-two buffer and an
AXI4IdIndexer with the physical ID width. Address width and physical ID width are
explicit inputs; data is 512 bits with 64 byte enables.

The crossbar preserves the original irrevocable round-robin arbitration, reversed
source ID allocation, depth-two flow-through AW ownership queue, and W ownership
through the last accepted beat. Read channels remain present even though stream
controllers do not issue reads. If logical IDs exceed physical IDs, the indexer
exposes `echo.extra_id` on AW/AR and requires it back on B/R, matching the original
indexer. It does not invent a response-tag FIFO or assume physical IDs are unique.

The unit test covers seven source/address/ID geometries, including 17 and 65
sources, physical ID width zero, empty omission, repeat construction, and atomic
rejection of invalid parameters. Normal and peer-to-peer engine fixtures bind
three real stream controllers, their shared MCRFile and a globally allocated
control region, attach the transport, and prepare driver constructors through the
resulting wrapper hierarchy.

The test executable can emit primitive FIRRTL with:

```
goldengate-fpga-managed-stream-fabric-test DIRECTORY SOURCES ADDRESS_BITS PHYSICAL_ID_BITS
```

A complete bound engine with physical transport and driver header annotations is
emitted with:

```
goldengate-fpga-managed-stream-fabric-test DIRECTORY COMMA_DEPTHS P2P ADDRESS_BITS PHYSICAL_ID_BITS
```

Independent source RTL comes from
`automation/config_matrix/reference/FPGAManagedFabricReference.scala` and
`FPGAManagedStreamsReference.scala`. These instantiate the original Scala
controllers and/or transport modules, rather than copying native equations.
Source/native runtime results, source/compiler hashes and traffic scope are
recorded separately under `.local/config-matrix/fpga-managed-fabric`.

The primitive comparisons drive held channel tokens, independently exercising all
five channels; they are not causal AXI transaction traces. The complete-engine
comparison retains the original transport and uses a causal physical AXI slave
plus MMIO to check source-tagged data, burst ownership, ring wraparound, delayed
responses and flushes. Runtime checks use explicit resets and two-state Verilator
startup. They do not establish arbitrary-initial-state or whole-platform
correctness. Production bridge catalog selection, platform clock crossings and
Vitis shell integration require separate evidence.

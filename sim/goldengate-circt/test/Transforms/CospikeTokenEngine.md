Cospike bridge components
=========================

`CospikeTokenEngine.cpp` implements the packet and token state machine from
`generators/firechip/goldengateimplementations/src/main/scala/CospikeBridge.scala`.
`CospikeBoundary.cpp` connects independent engines to the corresponding FAME
channels. Production compilation connects these engines to CPU-managed queues
or raw FPGA-managed sources, with the original driver ABI. Component tests and
whole-target/platform matrix results have separate receipts; a component pass
does not establish a passing target configuration or runtime cosimulation.
Production allocation also retains the original zero-register, two-byte control
endpoint and connects it to the selected CPU or FPGA control fabric.

The engine preserves the following source behavior:

* Each record carries the target-provided 64-bit timestamp. Instruction valid
  is masked by target reset; exception and cause remain observable.
* A valid instruction, exception or nonzero cause makes an arm eligible for
  streaming. Interrupt alone does not request a packet.
* Records contain timestamp, valid, PC, instruction, privilege, exception,
  interrupt, cause and optional writeback data in the source bit order. Fields
  round to bytes; PC sign-extends to its rounded width. The source's two strict
  packing requirements are checked before constructing IR.
* The counter sequences all required arms and resets after consuming a target
  token. An empty arm can advance the target only when the stream is ready,
  as required by the original `DecoupledHelper` predicates.
* There is one host-reset counter. Target reset masks instruction valid without
  resetting that counter. The source's constant `fromHost.hValid` is retained.

The boundary validates all constructors, latency-one source tokens, exact
payload widths, scalar target clock identities, unique channel endpoints and
helper names before mutation. Each bridge's channels must share its target
clock. It retains the original module bodies, copies unrelated ports and
transfers their nested annotation targets. A consumed token's source identity
stays on the original inner module; its sink points to the engine's HostPort.
Readiness excludes the particular channel's own valid predicate. Independent
512-bit `cospike_stream` ports expose the engines in annotation order.

Build and run the focused checks with:

```sh
cmake --build build --target goldengate-cospike-token-test goldengate-cospike-boundary-test --parallel 2
ctest --test-dir build -R '^goldengate-cospike-(token|boundary)$' --no-tests=error --output-on-failure -j 1
```

The token test checks seven layouts and ten atomic constructor/name rejections.
The boundary test checks four multiplicity/optional-data cases and twelve atomic
protocol, clock, width and identity rejections, including shared endpoints
between bridges.

`automation/config_matrix/reference/CospikeReference.scala` instantiates the
complete original host bridge. Compile it with the host-side Midas/Firechip
Scala 2.13 and Chisel 3.6 dependencies, together with the original Cospike and
trace interface sources and host implementation. `GenerateCospikeReference`
accepts an output FIRRTL path followed by retire width, PC width, instruction
width, cause width, trap-value width and optional writeback width (`-1` for
`None`). The native test exports the same shape with:

```sh
build/goldengate-cospike-token-test --emit native.mlir 3 40 32 64 40 64
firtool native.mlir --format=mlir --disable-all-randomization --strip-debug-info -o native.sv
```

After lowering the source reference to `source.sv`, run:

```sh
python3 test/Transforms/CospikeRTLTest.py --source-sv source.sv --native-sv native.sv --verilator /path/to/verilator --output replay
```

The replay compares every native HostPort output and stream bit against the
source on each cycle. It holds each input token through partial transfers,
varies stream backpressure and `fromHost.hReady`, pulses host reset, and
exercises target reset, exception-only, cause-only and interrupt-only inputs.
Four source comparisons passed 65,420 total cycles: the original three-wide
BOOM shape, five records packed two per beat, nine non-byte-aligned writeback
records, and five records packed four per beat. Queue storage, AXI transport,
driver ABI and whole-target/platform/option validation remain separate scopes.

Stream allocation and driver ABI
-------------------------------

`CospikeStreamQueue.cpp` buffers each producer using the existing native
6,144-entry FIFO implementation. `deriveCPUStreamPorts` resolves each payload
and occupancy through their live instance paths and preserves BridgeIO source
order across NIC, TracerV and Cospike families. Incoming NIC count words follow
all outgoing count words. The catalog tests cover three mixed multiplicities,
two Cospike-only cases, source-family interleaving, empty incoming streams and
five atomic rejection controls. Existing CPU read and TracerV FIFO checks also
pass with the shared discovery implementation.

`CospikeHeader.cpp` is a pure constructor renderer. It preserves the source
packing widths and full Spike configuration, including default zero extra
memory regions. Three comparisons against the real source `genHeader` compiled
both headers against `bridges/cospike.h` and captured identical values for all
22 scalar/string arguments. The source reference recompiles the current
`Widget.scala` and `CppGeneration.scala` as well as Cospike itself.

`automation/config_matrix/reference/SDKHeaderProbe.cc` follows the constructor
phases and mutable argument vector in SDK `entry.cc`; the original Cospike
constructor takes a mutable vector reference. Existing pinned probe fixtures
remain available for their original sweeps.

`CospikeValidation.cpp` checks the complete engine definition, constructor,
unique live host-clock/reset path and original FAME channel bindings. Payload,
valid and self-excluded ready checks stop at the exact original endpoints.
Both stream backends share this read-only validator. CPU driver publication
also checks complete queue definitions and their routes to the shared transport.
The live publication tests cover one/two bridges and seventeen atomic hardware,
binding, allocation and control-route rejections. The control allocator includes
Cospike's occupancy words in the shared stream bank and separately allocates each
source `genCRFile()` endpoint with zero software registers and a two-byte region.
CPU publication validates live AW/W/B/AR/R paths, including every metadata field,
against the exact constructor's endpoint and allocated slave.

The Vitis path consumes raw Cospike streams before CPU queue insertion. Its
catalog preserves source order across Print, TracerV and Cospike. It validates
the selected raw boundary without renaming the circuit, retaining resolvable
original channel and clock identities. `FPGAManagedCospikeHeader.cpp` checks the
stream allocation and live raw producer routes before emitting the original
driver constructors. It also checks the complete empty MCR definition, unique
host clock/reset, exact two-byte allocation and actual allocated control port.
The complete widget registry includes these empty endpoints; the original
constructor ABI still has no MMIO address arguments or register structure.

`test/Support/FPGAManagedCospikeProbe.cpp` links the production compiler objects
with its own entry point. It extends an existing ECC post-FAME component fixture
with source-shaped Cospike channels, preserves the existing module bodies through
complete Vitis host composition, and checks Print/Cospike and
Cospike/Print/Cospike order. Both complete headers compile against the real SDK.
Twenty stream/control faults must preserve both caller IR and output fragment.
These component fixtures are separate from original Chipyard matrix cells.
Whole-original-target, SDK, resource and full RTL consumer passes remain required
before recording successful target/platform cells. Platform memory-capacity
rejections require source-backed classification, without shrinking the target.

Empty control endpoint
----------------------

Fresh complete `Lib.scala` and `Widget.scala` elaboration confirms zero software
registers, a real empty MCR control endpoint, and a two-byte region because the
source `log2Up(0)` is one. Omitting the endpoint changes the source control map.
`CospikeEmptyControl.cpp` now builds the original empty transport while preserving
invalid empty-Vec observations, captured-request flags, IDs and readiness.
Its unit tests check four geometries and six atomic construction rejections.
`CospikeEmptyControlRTLTest.py` compares every lowered output against the complete
current source for CPU25/ID12 and Vitis12/ID1, including independent AW/W/AR,
response readiness and repeated reset. Both 64,000-cycle comparisons passed.
`CospikeControlAttachment.cpp` stages and attaches one independent endpoint per
original bridge without changing target or packet-engine definitions.
`CospikeControlBinding.cpp` regenerates complete endpoint definitions and checks
unique live paths, original host clock/reset and allocated control routing.
Both CPU and Vitis catalogs reserve custom two-byte regions with zero registers;
other empty-register registries retain their existing validation rules.

Full original target/platform cells require their own native, actual SDK,
resource and generated RTL receipts. Earlier stream-only native/SDK/RTL passes
precede this control integration and cannot establish the complete contract.

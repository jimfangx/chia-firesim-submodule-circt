The ordinary FPGA-managed publication entry point takes an explicitly selected,
fully allocated control/memory boundary, optional stream engine and the original target name.
It validates all widget identities in the actual catalog and rejects a missing
emitter rather than dropping a constructor. Existing constructor text is
accepted only as an exact regenerated engine-only fragment with its marker.
An absent or empty seed is also supported. Every graph/ABI check finishes on
private state before the single rawAnnotations update.
With no outgoing stream producers, only an absent or empty seed is accepted;
the output has no stream constructor or stream-publication marker. Geometry
comes from the actual validated control router and must match the complete
current allocation. An unselected engine, fabric or DMA endpoint rejects.

GroundTestBridgeModule overrides Scala `genHeader` with an empty body. Its
real allocated widget is recorded in `driverlessWidgets` within the complete
driver registry; the publisher emits no invented driver constructor. Accepting
that empty fragment still requires a canonical native bank, a matching
argument-free constructor, the original latency-one success channel, complete
payload/ready/valid forwarding, live host-clock/reset paths and its exact MCR
adapter and allocated control route. The fixed bank builder is shared with
read-only definition validation. Sticky success sampling remains independent
of valid, and the unreset readback shadow remains writable with write priority.
`FPGAManagedGroundTestProbe.cpp` consumes a real completed Vitis MLIR graph,
restores its pre-shell boundary, verifies complete publication and the explicit
driverless identity, then rejects twelve faults without changing the caller.
Those faults include changed sticky/shadow logic, disabled ready, read-only
metadata, reset disconnection, duplicate hosts, changed MCR transport, altered
channel latency or source/sink targets, a spurious constructor key and an extra
payload driver. The probe links the actual compiler objects with its own Main.

The generated driver header includes interface configuration, the stream
engine, every supported non-stream bridge and each Print/TracerV constructor.
Synthesized assertion and CSV AutoCounter hosts participate in the same global
allocation and publication. Their accepted transports are 25/32-bit addresses
with 12-bit IDs and Vitis 12-bit addresses with 1-bit IDs; mixed pairs fail.
Before emitting either driver, publication regenerates the complete native
host, bank and AXI adapter from retained constructors and compares definitions,
live host-clock/reset paths and the allocated control route. Binding retains
the pre-binding source identity in host metadata (and the CSV bank); reference
regeneration preserves that descriptive identity after checking agreement.
Executable definitions, constructor parameters and geometry compare exactly.
Print decoder factories are embedded under an include guard, so repeated
runtime phases need no extra decoder sidecar. Verilog/partition interface
headers and the ordinary empty peer map are published in the same operation.
Targets, channel/clock literals, original module bodies and unrelated
annotations remain unchanged.

The integration probes in the config-matrix evidence exercise control25/ID12
and Vitis12/ID1, physical memory counts1/2/4, and canonical-engine/absent/empty
header seeds. Ten successful cases and60 atomic rejection checks cover
conflicting outputs/markers, unsupported or removed bridge declarations,
altered MMIO routes, changed register read drivers, wrong memory geometry,
extra inputs/engines, malformed targets and repeated publication. Generated
headers typecheck against the real runtime in entry.cc's core, managed-stream,
then bridge constructor order. TargetConfig executables check geometry and
escaped literal names, including names resembling FIRRTL targets. These checks
do not execute the bridge drivers themselves.

The Vitis simulator entry point composes native bridge/control/memory passes
from the common active post-FAME boundary, publishes drivers, then adds the
ordinary shell and physical Vitis shim. The entire composition is staged before
committing its attributes/body. Compiler Main selects this path for
BaseVitisConfig and shares the existing host-clock, debug, hierarchy, XDC and RTL
tail with the CPU-managed path. DDR profiles use the native DDR timing/status
composition; LatencyPipe profiles retain their own register/timing stages.

Full CLI evidence must include actual retained widget/feature counts. A CSV
AutoCounter flag on a target without tagged events does not verify a CSV host.
The assertion and counter-binding suites cover all three supported control
geometries and preservation of literal strings resembling FIRRTL targets.
The engine-free probe in `FPGAManagedEngineFreeProbe.cpp` consumes a real
completed Vitis graph with no stream producers and one connected memory port.
It restores the pre-shell boundary by removing the two physical shells and
their published headers, then tests actual publication with 1/2/4 declared
physical memory ports and absent/empty seeds. The caller's executable module
definitions remain unchanged. Compile the probe against the actual compiler
objects, replacing the compiler Main object with this entry point; arguments
are the production MLIR snapshot and an output JSON path. The emitted headers
are also checked against the actual runtime SDK. Extra memory ports are generic
shell/interface tests; whole Vitis compilations use its actual single port.
Mutations cover leftover engines/fabrics, a spurious DMA endpoint, stale
constructors/markers and wrong router IDs, plus bank, adapter, clock/reset and
host reachability faults when the input contains assertion/counter hosts.
Whole configuration tests additionally cover memory present/absent crossed
with engine present/absent and printf synthesis adding a real engine back.
Additional bridge classes, large-source ID echoes, nonempty ILA probes,
and broader instrumentation combinations remain separate coverage obligations.
Passing selected whole Vitis cells does not complete the full
target/profile/platform matrix.

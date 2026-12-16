# Multiple FASED models: hardware stages and driver headers

The token and host-outstanding stages build independent components for every
retained FASED constructor. Each model keeps its own eleven channels, target
clock metadata, AXI geometry, qualified reset gates, readiness, request
handshakes, and counter state. Constructor order defines model identity.
Instance zero preserves existing names and the single-model output format.

`FASEDModels.h` validates complete, contiguous engine identities against retained
constructors. `FASEDGeometry.h` also exposes explicit constructor-based geometry;
the token stage uses each model's constructor instead of whichever constructor
was encountered last. It supports bounded address/data geometry and 1–16-bit
IDs at this stage. Subsequent functional stages still have narrower contracts.

Token construction validates every model before mutation, including channel
types and directions, leaf order, forward/reverse descriptors, one clock per
model, distinct consumed ports across models, integer attributes, and free
symbols. Different models may use different target clocks. Each host-counter
pair uses `min(baseCapacity, model.maxFlight)`, with base capacity 16 or 32.
Host clock/reset drive those counters; target reset and target firing do not
clear or gate outstanding host transactions.

The combined native test covers 1/2/3/4/8 models, flat and normalized channel
payloads, normal and selected-Print predecessors, heterogeneous address/data/ID
widths, both base capacities, and later invalid models rejected atomically.
The [source RTL references](Transforms/Inputs/MultiFASEDTokenCounters/README.md)
exercise original Scala counters and verbatim token/reset logic with explicit
timing/readiness cuts. They do not model the complete FASED pipeline.

Production audits use original QuadChannelRocket, MempressRocket, and both
multi-chiplet Rocket inputs. They check complete source constructor preservation,
unique live helper paths, exact helper replay for each original constructor,
every wrapper handshake combination, payload transport, and host clock/reset
connections. Representation-only normalization is documented in the reference
README. Selected receipts are indexed at the Chipyard root in
`.local/config-matrix/multi-fased-token/verification.json`.

The ingress stages also build independent AW/W/AR queues, credit counters,
transaction-order queues, issue state and deadlock assertions for every model.
Their address and data RAM packing retains the model's ID width. AW capacity
uses `min(baseCapacity, maxFlight)`, W capacity is twice `maxWriteTransfer`, and
AR capacity remains four as in the original source. Each stage preflights all
models before making any changes. Model zero keeps the legacy names and the
single-model output format.

The deadlock stage forwards each model's relaxed policy and credit status down
its unique instance path. It captures that model's order-valid signal at the
wrapper where the signal is available. Other models' contexts remain separate.
The original assertions remain enabled.

`goldengate-fased-multi-ingress` covers 20 configurations with 72 models,
including both selected-Print modes, both base capacities, varied geometry and
write lengths, and seven late-model atomic rejections. It compares every ingress
helper to isolated construction from the same constructor, compares wrapper
connections after expanding bundles into directed leaves, checks unique live
helper paths, and checks every deadlock-context driver.

The [complete ingress source references](Transforms/Inputs/MultiFASEDIngress/README.md)
recompile the original `IngressUnit.scala`, `Lib.scala`, `Widget.scala` and
`Util.scala` with a parameter-only wrapper. Four cases compare 96,000 cycles of
2/4/8 models, strict and relaxed ordering, independent stalls, resets, mixed
4/7-bit IDs and 64/128-bit payloads. The test tracks admitted requests and host
write completion so that the original assertions see valid host-idle status.
This is an isolated Scala compilation, not a full SBT build. Token, timing,
response and host-memory behavior are explicit test boundaries.

Build `goldengate-fased-multi-ingress-test` and run CTest with
`-R '^goldengate-(fased-multi-ingress|multi-fased-ingress-source-rtl)$'
and `--no-tests=error --output-on-failure`. Source RTL comparisons require
firtool and Verilator.

Independent read buffers, read schedulers and write acknowledgement units now
follow ingress for every model. Read storage uses the original virtual/physical
storage threshold with the model's actual ID width. Direct queues span every
virtual ID; translated queues have a separate per-model allocator and linked
lists. Read/write request IDs retain all their bits. Source `Int` storage
overflow is rejected before mutation, and memory depth uses 64-bit arithmetic.
Response release also supports per-model data/strobe/ID geometry. Small read
memories retain validated origin metadata through production RTL emission.

The combined egress test covers 20 configurations/72 models, 316 exact helper
replays, wrapper connections and unique live instance paths, nine late atomic
rejections, and production RTL emission for a one-bit-ID, two-word memory.
The [egress references](Transforms/Inputs/MultiFASEDEgress/README.md) compile the
complete original `ReadEgress`, `WriteEgress` and `AXI4Releaser`. Four cases
compare 96,000 cycles through the production RTL emitter with independent host
payload and timing-ID scoreboards. They cover direct seven-bit-ID storage at
the translation threshold, a single physical ID, non-power-of-two physical
capacities, single-entry physical queues, independent stalls and resets.

The egress comparison checks host readiness, response token validity and model
occupancy unconditionally. Occupied transaction IDs are checked even while
stalled. Read data/last and the dependent `nextRead.ready` are checked when the
read response token is valid. RAM read/write collisions can expose different
invalid payload bits in source simulation and the production emitter. Every
such raw ready difference requires `targetFire` low and unchanged read/write
model occupancy across the edge. All delivered transactions must independently
match the host words and timing plan. This preserves the token interface's
validity contract; it is not a formal initial-state/equivalence result.

LatencyPipe models also build independent target-cycle timers, read/write
latency queues, AW metadata queues, pending AW/W counters, read counters and
request admission. Queue packing uses each model's full ID width; capacities
are `min(baseCapacity, maxFlight)`. Runtime limits retain saturating-counter
semantics, including lowering a maximum below the current count without
clamping state. Model state, RAM writes, reset and assertions advance only on
that model's target firing. Raw ready and response metadata handoffs retain
the original combinational behavior while the clock is paused.

Write retirement observes the selected model's accepted target B response;
read retirement observes its accepted final R beat. These observations follow
the actual unique `sim` hierarchy through intervening model wrappers, rather
than assuming a fixed number of stages. All uses and boundaries are checked
for every model before any ports or instances are modified. Observation ports,
helper symbols and public boundaries remain distinct between models.

`goldengate-fased-multi-timing` covers 20 configurations/72 models, 432 exact
helper-body replays, all eight wrapper stages, unique live helper paths,
precise read/write retirement drivers, and twelve atomic negative cases.
The [timing references](Transforms/Inputs/MultiFASEDTiming/README.md) recompile
the complete original `TimingModel`, `SplitTransactionModel`, `LatencyPipe`
and `AXI4Releaser`. Four cases compare 96,000 cycles of the production-emitted
RTL, with independent requests, variable bursts, 4/7-bit IDs, target clocks,
stalls/resets, base capacities 16/32, runtime maxima, zero and large latencies.
An independent scoreboard checks request/metadata order, AW/W pairing and
release deadlines. All timing state and handshakes compare continuously;
egress metadata IDs compare when valid. There is no timing-state or handshake
exception for invalid RAM payloads. The native RTL combines exact compiled
helper bodies at explicit request/functional-egress boundaries; full wrapper
feedback is checked separately in the native unit and original-target probes.
This is isolated Scala compilation and simulation, not a full SBT assembly or
a complete multi-model FASED simulation.

LatencyPipe models now continue through nine MMIO/control stages: request
limits, latency registers, functional-model policy, response errors, statistics,
histograms, aggregate register lanes, MCRFile transport and catalog binding.
Each bank retains the selected constructor, geometry and register identity.
Split materialize/attach and combined add APIs preflight every model before
publishing any bank or changing the circuit. Control binding uses the allocated
catalog name and slave slot. Statistics observes each model's actual accepted
R beat through its unique response hierarchy.

`goldengate-fased-multi-mmio` covers 20 configurations/72 models, 504 exact
helper replays in each add/attach path, nine wrapper stages, aggregate register
routing, catalog selection, unique live paths and 39 atomic negative cases.
The [MMIO references](Transforms/Inputs/MultiFASEDMMIO/README.md) compile the
complete original timing, latency, Widget/MCRFile and FASED register source.
Four cases compare 96,000 cycles of production-emitted RTL against the original
Scala output. They exercise independent AXI control transactions and stalls,
all 21 register words, legal full-width programming, address aliases, invalid
reads/writes, independently paused target clocks, host-only and model-only
resets, error capture, counters and occupancy histograms. An independent
scoreboard checks timing and register readback. Read-only writes are excluded
from this comparison because the original source asserts on them. Native
legacy diagnostics for these writes remain covered separately.
Control response payloads compare while response valid is asserted; control
ready/valid and timing state compare continuously, including stalls.

The RTL comparison joins exact compiled helper bodies at explicit request,
functional-egress, host-response-event and control cuts. Production wrapper
routes, statistics observations and catalog binding are checked independently
in the unit test and original-target probes. This is an isolated Scala build,
not a complete SBT assembly or a full multi-model FASED simulation.

LatencyPipe models continue through four independent host transport stages:
NASTI master assembly and width conversion, address translation, read
deinterleaving and default AXI buffering. Each stage preflights every model
before mutation. Helpers retain full constructor ID widths and selected-model
capacities. Translation uses the common FPGATop region allocation, including
shared-region holes, nonzero host bases and high guest bases. Deinterleaver
storage uses physical 64-bit beat counts; a single physical beat retains the
original shared two-entry response buffer.

`goldengate-fased-multi-host` covers 30 configurations/108 models, 828 exact
helper replays and 16 atomic negative cases. The
[host references](Transforms/Inputs/MultiFASEDHost/README.md) recompile the
complete original deinterleaver, address translator and AXI buffer. Six cases
exercise 144,000 host clocks, comparing 143,928 non-reset cycles. They cover
1/2/4/8 models, full 1/3/4/7-bit IDs, independent stalls, resets with pending
traffic, interleaved responses and shared/distinct memory regions. Independent
causal scoreboards check all delivered transactions. Ready/valid compares
continuously outside reset; payloads compare while valid, including stalls.
Two cases use physical transport cuts after width conversion to exercise
constructor-dependent response depths. Four additional converter cases check
full-width IDs with an independent functional scoreboard. These converter
checks do not establish cycle equivalence of the original TL width chain.

Original target/profile probes retain all bridge and clock constructors.
The host-transport checkpoint checks 16 LatencyPipe models with 112 exact
helper comparisons, 64 pipeline routes and 624 NASTI/AXI leaves. The all-source
crossbar attachment continues beyond those transport stages. At that checkpoint,
FCFS/FRFCFS models stop before independent combined DDR timing attachment. These
pipeline checks describe the historical host-transport checkpoint. The later
header checkpoint below completes five original LatencyPipe compiler cases.
The optional physical host ID reuse pipeline, original TL width-chain
equivalence and independent DDR timing remain pending.

The native host crossbar accepts LoadMem plus all constructor-sized model
masters. Input order follows FPGATop's sorted memory regions and original bridge
order within each region. The original stable `assignRanges` allocation gives
each source a disjoint complete ID range. Independent AW/AR round-robin arbiters
retain stalled selections; flow queues reserve AW sources and destinations
until the last W beat. Per-ID destination counters preserve response ordering
across physical channels. Every physical channel retains all five default
two-entry buffers. Insufficient physical ID bits reject atomically instead of
aliasing sources; the optional host ID reuse pipeline remains pending.

`goldengate-host-memory-crossbar` checks 28 legacy and 21 multiple-source
geometries, including a 64-model case, with 49 repeat and 13 invalid-option
atomic rejections. `goldengate-fased-multi-crossbar-attachment` checks 20
configurations/72 models, 2,664 source field drivers, original module-body
preservation, region/source ordering, 20 repeats and eight atomic negatives.
The [crossbar references](Transforms/Inputs/MultiFASEDXbar/README.md) recompile
the complete original AXI4Xbar, AXI4Buffer and round-robin policy. Eight cases
cover 1/2/4/8 targets, 1/2/3/4 physical channels, 1/3/4/7-bit IDs and per-ID
flight limits 1/2/7/8. They compare every output, including invalid payloads:
511,984 non-reset legal-traffic cycles with assertions and independent causal
scoreboards, plus 96,000 randomized stress cycles with assertions disabled.
Legal traffic checks full IDs, channel/address/control routing, AW/W pairing,
data/strobes/last, read/B responses, pending-transaction resets and complete
drain. These are explicit component cuts, not a full multi-model simulation.

Build `goldengate-host-memory-crossbar-test` and run CTest with
`-R '^goldengate-(host-memory-crossbar|fased-multi-crossbar-attachment|multi-fased-crossbar-source-rtl)$'`
and `--no-tests=error --output-on-failure`. Production attachment uses the
negotiated physical channel geometry and validates every model's actual
buffered master/host-clock path before mutation. Receipts are indexed under
`.local/config-matrix/multi-fased-xbar/` at the Chipyard root.

Driver-header generation now visits every retained FASED model in constructor
order. Each constructor uses its own address/ID geometry, control allocation,
live MCRFile route and register-bank identity. All models are validated before
the single output annotation is changed; a failure in a later model publishes
no partial header. Repeated emission also rejects atomically. Header generation
preserves module bodies and unrelated annotations.

`goldengate-fased-multi-header` uses
[original-target interface projections](Support/Inputs/MultiFASEDHeader/README.md)
for two chiplet models and four seven-bit-ID Mempress models. The projections
retain the inspected control hierarchy and all typed model interfaces; unrelated
datapath bodies are omitted. Both projections emit exactly the same header
bytes as their complete original snapshots. The test checks ten late-model
atomic rejections and two repeated calls, then compiles and executes the
constructors in a recording registry. It checks all 21 read and five write
addresses per model, constructor order, statistics filenames and original
target address sizes. This checks the software interface, not functional RTL.

The complete compiler now succeeds for QuadChannelRocket on U250 and Nitefury
LBP32R32W, both symmetric chiplet variants on U250, and Mempress on U250:
five configurations with 16 models. All pre-header FPGA hardware IR is byte
identical to the preceding crossbar checkpoint; source bridge and clock
constructors are preserved. All final products, including simulator RTL, are
recorded. The actual generated driver fragments also pass the compiled
recording-registry checks. Separate full-snapshot checks cover 25 late-model
atomic rejections and five repeated calls. Twelve existing regression compiles
retain 135 byte-identical products and nine resource lists with only relocated
paths. These results do not establish original TL width-chain equivalence or
independent multi-model DDR support; five DDR probes retain the timing guard
at that header checkpoint. The later DDR timing stage is described below.

Build `goldengate-fased-header-test` and run CTest with
`-R '^goldengate-fased-(header|multi-header)$'`
and `--no-tests=error --output-on-failure`. The multi-model test additionally
requires Python and a C++ compiler. Full-target and full-snapshot receipts are
indexed under `.local/config-matrix/multi-fased-headers/` at the Chipyard root.

DDR timing attachment now builds an independent dependency cluster for every
retained constructor. Each cluster contains its FIFO or first-ready controller,
optional LLC/MSHR state, response release and timing counters. Address/data/ID
widths and effective flight limits come from the selected model. Transaction
IDs retain their width through request queues, scheduler metadata, collapsing
buffers, backend completion queues, LLC entries and response release. The
eight-MSHR LLC keeps the original requirement of at least three ID bits.

Each cluster is constructed in an isolated circuit containing only its selected
constructor, then its definitions and child references receive the same stable
model suffix. The complete attachment is staged before publishing appended
modules and circuit metadata. Late failures preserve every original operation,
handle, body and attribute. Existing single-model module names remain stable.

`goldengate-fased-frfcfs-multi` checks 32 configurations/120 models across both
Print modes, all four FIFO/first-ready and LLC combinations, and 8/16/64 GiB
organizations. It checks 1,440 exact helper-body replays, 57,480 wrapper leaves,
32 repeat rejections and eight atomic failures. Original full DDR snapshots
from Mempress, both chiplet variants and QuadChannelRocket check 16 models,
208 helper replays and 8,496 wrapper leaves while preserving all original
operations and constructor order. The timing milestone advanced these attachments to the independent DDR MMIO
boundary; the MMIO and header stages are described below.

The [DDR source references](Transforms/Inputs/MultiFASEDDDR/README.md) recompile
complete original timing, LLC, controller, scheduler and response-release Scala
with a parameter/clock wrapper. Four cases cover 18 model instances, distinct
address/data/ID geometry, bounded flight limits, independently paused clocks,
resets with pending transactions, varied bursts and full-width transaction IDs.
The portable comparison uses production `emitSimulatorRTL` output. All original
IO outputs compare, with validity guards for response payloads and egress IDs;
independent causal scoreboards check delivered transactions and complete drain.
Extra native internal observations are outside the original IO comparison.

Build `goldengate-fased-frfcfs-multi-test` and `goldengate-simulator-rtl-test`,
then run CTest with
`-R '^goldengate-(fased-frfcfs-multi|multi-fased-ddr-source-rtl)$'`
and `--no-tests=error --output-on-failure`. Source RTL checks require Python,
Verilator and a C++ compiler. Receipts are indexed under
`.local/config-matrix/multi-fased-ddr/` at the Chipyard root.


DDR MMIO attachment now consumes each model's own programming/statistics
boundary, functional response observations and relaxed-policy boundary. It
retains an independent original register catalogue and MCRFile for every
constructor. Host response ID/data widths follow that constructor. Host reset
clears widget programming/error state; target firing and model reset remain
separate timing-model controls. Model zero preserves the legacy names. Every
model is preflighted before the public attachment mutates the circuit.

The DDR driver header walks the actual sequence of timing, MMIO, MCRFile,
control binding and decoder allocation. It checks the selected model's bank
identity, register permissions and routes before appending any constructor.
Later models follow the preceding MMIO wrapper in the shared wrapper chain.

`goldengate-fased-frfcfs-multi-mmio` checks 32 configurations/120 models,
240 exact bank/MCRFile replays, 104,820 wrapper leaves, 64 repeat rejections
and eleven atomic failures. Five original full DDR timing snapshots check
16 models, 32 helper replays and 14,492 wrapper leaves with exact preservation
of the original operations. Isolated body replay normalizes only model names,
constructor identity, source locations and the parser's empty parameter list;
live operation-preservation checks retain all of these attributes.

The [joined DDR MMIO source references](Transforms/Inputs/MultiFASEDDDRMMIO/README.md)
compile complete original DDR/LLC timing models with original Widget register
and MCRFile generation. The comparison exercises control traffic alongside
requests and functional responses, independent target clock pauses and resets,
host resets, address aliases, invalid indices, full-width programming words,
zero strobes and error capture. An independent shadow checks programmable
word/error readbacks; original source RTL supplies the timing/statistics oracle.
Read-only writes remain excluded from the source comparison because the
original asserts on them. Source response payloads and egress IDs compare while
valid, and all handshakes compare continuously. Native extra internal timing
observations are outside the original IO check.

Build `goldengate-fased-frfcfs-multi-mmio-test`,
`goldengate-fased-header-test` and `goldengate-simulator-rtl-test`, then run CTest
with `-R '^goldengate-(fased-frfcfs-multi-mmio|fased-header|fased-multi-header|fased-multi-ddr-header|multi-fased-ddr-mmio-source-rtl)$'`
and `--no-tests=error --output-on-failure`. Source comparisons require Python,
Verilator and a C++ compiler. Full original-target compiler/header receipts
and the status of the joined RTL comparisons are recorded separately under
`.local/config-matrix/multi-fased-ddr-mmio/` at the Chipyard root. The four joined comparisons check 18 models over 96,008 host clocks, including
191,916 control reads and 103,322 control writes. A separate CTest replay must
reproduce the same MLIR, source RTL, testbench and transaction coverage; emitted
RTL may differ only by the exact input pathname. Replay clocks are not counted
as additional unique coverage.

The [compact DDR header fixtures](Support/Inputs/MultiFASEDDDRHeader/README.md)
retain the typed original control hierarchy and original Scala register
catalogues. They check six model constructors, ten late atomic failures and
two repeat rejections. Each projected header must be byte identical to its
verified full original-target snapshot. These component and selected
configuration checks do not establish full matrix coverage or original
TileLink width-chain equivalence.

Build `goldengate-fased-multi-host-test` and run CTest with
`-R '^goldengate-(fased-multi-host|multi-fased-host-source-rtl|multi-fased-host-postwidth-source-rtl)$'`
and `--no-tests=error --output-on-failure`. Source comparisons require firtool
and Verilator. Receipts are indexed at the Chipyard root under
`.local/config-matrix/multi-fased-host/`.

Build `goldengate-fased-multi-mmio-test` and run CTest with
`-R '^goldengate-(fased-multi-mmio|multi-fased-mmio-source-rtl)$'`
and `--no-tests=error --output-on-failure`. Source comparisons require firtool
and Verilator. Receipts are indexed at the Chipyard root under
`.local/config-matrix/multi-fased-mmio/`.

Build `goldengate-fased-multi-timing-test` and run CTest with
`-R '^goldengate-(fased-multi-timing|multi-fased-timing-source-rtl)$'`
and `--no-tests=error --output-on-failure`. Timing receipts are indexed under
`.local/config-matrix/multi-fased-timing/` at the Chipyard root.

Build `goldengate-fased-multi-egress-test` and run CTest with
`-R '^goldengate-(fased-multi-egress|multi-fased-egress-source-rtl)$'`
and `--no-tests=error --output-on-failure`. Source RTL requires Verilator and
firtool; the native test additionally emits through the production emitter.
The final builder can be bound to earlier passing source comparisons by exact
reproduction of each tested MLIR, production RTL and memory-origin descriptor.
No additional simulation cycles are counted for reproduction.

Earlier response evidence is kept at the Chipyard root under
`.local/config-matrix/multi-fased-egress/`. The earlier `multi-fased-ingress/`
and `multi-fased-token/` checkpoints retain their own compiler epochs.

Completed matrix rows can store large non-product `post-*.json` diagnostics as
`.json.gz` files. `automation/config_matrix/archive_diagnostics.py` verifies
uncompressed hashes and journals recovery metadata before removing originals;
source inputs and final compiler products stay at their original paths. Use
`--restore --journal <journal.jsonl>` to restore diagnostic paths, metadata and
hardlink sharing before replaying older diagnostic audits. The journals are stored under `.local/config-matrix/.storage-dedup/`; each
checkpoint records the journal and restore command for its archived diagnostics.

`automation/config_matrix/archive_fir_diagnostics.py` applies the same recovery
format to intermediate `post-*.fir` files in completed successful rows. It
excludes receipt products, source inputs, failed/incomplete rows and hardlink
groups with unselected members. Use that script's `--restore --journal` command
before replaying archived intermediate FIRRTL. Recovery checks cover content,
permissions, access/modification times, hardlink sharing and idempotence.

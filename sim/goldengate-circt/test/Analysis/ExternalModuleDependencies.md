# External module combinational dependencies

Opaque RTL needs an explicit combinational dependency description before native
FAME can determine when its output tokens are valid. Clocked blackboxes can
still have combinational paths from inputs, including asynchronous reset
controls. The presence of a clock port does not establish a registered-output
contract.

`goldengate-circt --compile-baseline --blackbox-contracts contracts.json` accepts
a schema-one catalogue. Each module record binds a dependency description to:

* Its exact `defname`, complete integer parameter values and FIRRTL integer
  types (`firrtl_type`, for example `ui32`), and ordered ports,
  including their names, directions, ground types and widths.
* The SHA256 of the source file selected by its retained `BlackBoxPathAnno`.
  A contract for preprocessed RTL must bind the complete preprocessed file.
  A module supplied by several files instead declares `source_files`, a
  nonempty array of `{ "name": "basename.v", "sha256": "..." }` entries.
  Every retained path or inline source for that module must match this exact
  file set. Duplicate basenames, missing helpers, extra files and changed bytes
  reject. In this form `source_sha256` is the SHA256 of entries sorted by
  basename, each encoded as UTF-8 basename, one NUL byte, the lowercase
  hexadecimal file SHA256, then one LF byte. Names cannot contain separators
  or paths. File locations, annotation order and catalogue entry order may
  vary. Omitting `source_files` retains the single-source behavior.
* Every bit of every output, partitioned into increasing, nonoverlapping ranges.
  Each range lists the input ports on which those output bits can depend in the
  current target cycle. An empty list explicitly asserts no such path.

For example, a flat output `{data, reset, clock}` can describe its clock bit,
reset bit and data bits separately. Selecting only the data bits then follows
the data input, while selecting the complete word follows all three inputs.
Identity nodes and singly driven wires preserve a static selection, as do
nested bit extracts. Other expressions retain the conservative analysis path.

The installer preflights the entire catalogue before changing metadata.
Overlapping or incomplete ranges, stale sources/signatures, unknown input
ports, duplicate records and repeated installation fail without changing the
IR or its operation identities. Dependency queries recheck the installed
signature and range coverage, so malformed or stale metadata produces an
unresolved dependency instead of an empty dependency set. Installation leaves
the physical blackbox, its state, clocks, resets and wiring unchanged.

Baseline compilation and direct FAME model-graph rewriting also consult
`KnownExternalModuleDependencies.h` when no explicit catalogue was supplied.
Its CVA6 records cover the 256 MiB Chipyard/DMI and 4, 8 and 16 GiB FireSim
memory apertures. Each built-in `parameter_variants` entry overrides a complete
group of typed parameters together. The executable region spans the full
aperture. The first cacheable region excludes 4,224 bytes at the start.
Mixing the cacheable size from one aperture with the executable size from
another leaves the module opaque. Explicit contract files must supply one
complete signature per record. Each record still requires the exact preprocessed source
SHA256, parameter values and types, and complete ordered port signature. A
different source, unavailable/ambiguous source annotation or unlisted
parameterization receives no contract and retains opaque-blackbox rejection.

Run the aperture regression with a FireSimCVA6Config input directory containing
`FireSim.fir`, `FireSim.anno.json` and the retained blackbox source.

```sh
python3 test/Analysis/CVA6MemoryRegionsTest.py /path/to/goldengate-circt /path/to/inputs
```

The regression uses the elaborated CVA6 interface in a small FAME model. It
checks all three matched size pairs in emitted RTL and requires rejection of
all six mixed pairs and each matched pair with changed source bytes.
The vendor HLS GCD record binds both the top and flow-control helper files.
Its original outputs retain combinational paths: `ap_idle` depends on
`ap_start`, `ap_return` on `x`, and `ap_done`/`ap_ready` on `ap_start` and `y`.
The five positive-clock state variables are boundaries in that analysis;
the outputs are never assumed to be registered merely because a clock exists.
The Ara records cover the original two-lane VLEN=4096 and four-lane VLEN=8192
signatures used by both Rocket and Shuttle. They bind all seven integer
parameters and all 68 ordered ports to a complete source bundle containing
both original physical and `VERILATOR` implementations. The bundle must retain
source comments, including synthesis `translate_off`/`translate_on` pragmas;
ordinary comment-stripping preprocessing produces a different, unsupported
source identity. The wrapper alone is insufficient to identify Ara's helper
logic. Other source closures or parameterizations retain opaque rejection.

`tools/prepare_ara_resources.py` reproduces this resource from a complete Ara
source checkout with the exact locked dependencies and the original project
SRAM patch applied. It verifies every source/header hash in
`tools/ara_sources.json`, preprocesses both implementations with
`--pp-comments`, and checks the final bundle against the catalogue's source
identity. Missing dependencies or changed source bytes reject before packaging.
For example, with the original full dependency checkout restored:

```sh
python3 tools/prepare_ara_resources.py \
  --source-root /path/to/chipyard/generators/ara/ara \
  --wrapper /path/to/chipyard/generators/ara/src/main/resources/ara/vsrc/AraBlackbox.sv \
  --filelist /path/to/chipyard/generators/ara/ara_files.f \
  --output /path/to/new-resource-directory
```

Run this command from `sims/firesim/sim/goldengate-circt` with the validated
Verilator executable on `PATH`, or supply `--verilator`. The separate output
`AraBlackbox.sv` replaces the original wrapper resource in an isolated FireSim
frontend; the helper does not edit Scala, the original RTL or an existing JAR.
It omits only the two legacy pad declarations after proving that neither has
any reference outside those declarations. All other module bodies, original
comments and synthesis pragmas remain unchanged. The receipt records exact
source inputs, preprocessing commands and output identity. A different tool
version that produces different source bytes requires source-contract
revalidation.

`tools/verilator_dependencies.py` extracts a conservative variable-level graph
from complete flattened Verilator XML. Each procedural destination depends on
every variable read by that procedure, including conditions and indices. Whole
variable aliases retain their scope identities. Clocked state becomes a cut
only after independently proving its event-clock provenance; data-dependent
or circular event clocks remain unresolved. The supported gated-clock proof
requires a unique one-bit low-phase latch and a unique AND writer with an
already proved clock. It preserves the original gate and latch hardware.
Only proved unused class metadata is admitted; live class state, unsupported
hardware operations, partial aliases and undriven output roots reject.

Ara's output contracts conservatively union the dependencies from the two
original source implementations, for each parameter signature. The physical
register-file clock gates are analyzed in their original implementation.
The `goldengate-verilator-source-dependencies` CTest uses actual SV elaborations
to check guarded assignments, aliases, metadata, unsafe clocks and valid and
invalid latch/AND gates, including four-state clock-gate checks. These source
checks support dependency selection; actual native target, resource, RTL
consumer and runtime verification remain separate requirements.

An explicit `--blackbox-contracts` file replaces this automatic selection and
requires every supplied record to match.

This API consumes an asserted dependency contract; matching hashes establish
which RTL it describes, not whether that description is correct. A production
catalogue also needs source analysis and behavioral validation. In particular,
combinational dependency evidence alone does not establish asynchronous reset,
clock-gating or token-stall equivalence. The catalogue's source-specific
evidence must establish those properties separately; module names and clock
ports alone never authorize a state cut.

`ExternalModuleDependenciesTest.cpp` checks whole words and selected clock,
reset and data bits, nested extracts, an explicit no-path constant output,
serialization, unchanged hardware, sixteen atomic rejection cases, repeat
rejection and stale installed signatures. The existing combinational dependency
suite also runs without contracts, retaining opaque-blackbox rejection.

The CVA6 investigation retains the original preprocessed source and exact CIRCT
parameter literals. Its source graph distinguishes flattened interface scope
identities, checks every output and trace-bit range, and identifies all 303
positive clock events and 229 negative reset events. A separate audit follows
491 assignments with reset asserted. The exploratory analyser's static-loop
environment regression has a negative control: its earlier implementation
incorrectly folded an input-dependent output to a constant.

The runtime comparison wraps the unchanged configured CPU in actual native
FAME hardware. It checks all data outputs and actual CPU clock edges against a
separate source instance with independent input availability, invalid non-reset
payloads, output backpressure, disabled clock tokens and target reset pulses.
The trace clock indicators are excluded from data payloads and physical clock
edges are checked separately. Reset tokens remain available and stable through
each target cycle, matching an initialized ResetPulse bridge. This supporting
component comparison uses two-state Verilator startup and explicit target
resets; it does not establish whole-platform or arbitrary-initial-state
equivalence. A deliberate gate bypass must be detected. Complete compiler
probes compare catalogue selection with explicit-contract products and retain
the target memory aperture, clocks, peripherals and blackbox RTL.

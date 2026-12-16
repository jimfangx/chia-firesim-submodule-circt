# FireSim production compilation

FireSim uses the native CIRCT compiler for normal builds. The manager's
`replace-rtl` step generates RTL and builds the driver; its subsequent `driver`
step reuses that compilation when inputs and compiler settings are unchanged.
No SFC compiler is run by this path.

The Firechip frontend and native compiler bootstrap have independent inputs.
The Firechip build rule starts them together, waits for both, and only then
allows design compilation. The compiler bootstrap uses the manager environment;
the frontend sources Chipyard's `env.sh` as before. Failure or interruption
terminates the supervisor's owned process trees and waits for its children.
This does not enable parallel execution of unrelated top-level Make rules.
On Linux the supervisor also adopts and reaps orphaned descendants, including
Ninja workers in separate process groups. The same supervision protects direct
bootstrap and design-compiler calls, so cancellation completes before their
build/output locks are released. SIGINT, SIGTERM and SIGHUP are handled.

## Native compiler build

Production recipes in one checkout share an incremental CMake/Ninja build.
Its configuration includes the source and CIRCT locations, selected C/C++
compiler, build type and native compiler flags. A file lock serializes CMake
configuration and build operations for each configuration. Each successful
build creates an immutable executable named by its SHA-256 beside the original
executable, preserving relative runtime-library paths. Recipes can then run
their pinned executables concurrently without racing a later compiler rebuild.
An interrupted bootstrap is reconfigured and cleaned before reuse.
The cache also fingerprints installed CIRCT/LLVM/MLIR headers, CMake package
files and libraries using file metadata, including inode and change time.
Replacing an installation at the same prefix invalidates its cache even when
file modification times are preserved; library bodies are not rehashed on each
invocation. Only the fingerprint and file count enter per-design receipts.

These ordinary Make overrides control the native build:

| Variable | Default or purpose |
| --- | --- |
| `GOLDENGATE_CIRCT_BUILD_ROOT` | `sim/generated-src/goldengate-circt-build` in this checkout |
| `GOLDENGATE_CIRCT_BUILD_TYPE` | `Release` |
| `GOLDENGATE_CIRCT_BUILD_JOBS` | All available logical CPUs |
| `GOLDENGATE_CIRCT_PREFIX` | CIRCT installation inferred from `firtool` |
| `GOLDENGATE_CIRCT_CXXFLAGS` | Additional flags for building the compiler itself |
| `GOLDENGATE_CIRCT_LDFLAGS` | Additional executable-linker flags for the compiler |
| `GOLDENGATE_CIRCT_PYTHON` | `python3` |

Driver targets export their own `CXXFLAGS` and `LDFLAGS` to prerequisites.
Those flags are excluded from native CMake configuration so a separate
`make driver` does not select another compiler build or inject driver SDK
options into the compiler. Use the explicit native overrides above for native
compiler tuning.

## Generated RTL and headers

Each recipe keeps its own `circt-ingestion` directory and
`.goldengate-circt-complete.json` receipt in `GENERATED_DIR`. The receipt binds:

- Exact FIRRTL and annotation file contents and locations.
- The pinned compiler executable, build configuration, platform, compiler flags
  and publication helper.
- Every published RTL/header/constraint/metadata file and appended blackbox
  resource.

Normal recipes invoke `tools/firesim_compile_resources.py`. It uses the existing
native compiler bootstrap and publishes an audited resource payload alongside
the native collateral. The receipt also binds the publication helpers, separate
C/C++ sources, include headers, auxiliary assets and their original inputs.
The original `firesim_compile.py` module retains its native-output inventory for
consumers that inspect raw compiler results.

Only Verilog and SystemVerilog compilation units are appended to the simulator
RTL. Package providers are placed before their consumers, including dependencies
between packages; source bodies remain intact. A guarded `FIRESIM` definition
before the external units selects their supplied FireSim implementations.
Include headers are copied beside the published RTL. C/C++ units are copied
separately and listed by basename in `<base>.dpi-sources.f`; memory configuration
files such as `custom.mems.conf` are retained as auxiliary assets.

The Verilator, VCS and Xcelium recipes use the SDK's `Makefile.resources` wrapper.
It reads the separate source list, adds those units to the simulator build,
provides the generated include directory, and tracks resource/header changes
as build dependencies. The underlying SDK `Makefile` is unchanged, and outputs
without a separate source list remain usable. Resource packaging does not by
itself establish external RTL behavior or FPGA correctness.

Every Make invocation checks the native build dependencies and receipt.
Matching content reuses the result without rewriting headers or rebuilding a
current driver. Missing, modified or unreceipted outputs trigger compilation;
pre-existing SFC files cannot satisfy this check.

Before a new design compilation the successful receipt is removed and the
ingestion directory is recreated. The compiler must succeed and produce all
required collateral before publication. Input changes during compilation and
missing outputs fail the build. Files are installed atomically and the complete
receipt is written last under a recipe-specific lock. A disabled AutoILA rebuild
removes that recipe's previous generated IP scripts.
Switching to a target that drops a resource removes unchanged files owned by the
previous receipt; a modified previous resource causes an error before removal.

## Validation and timing

`test/Support/FireSimCompilerSelectionTest.py` exercises the production compiler
and FPGA delivery Make rules with controlled compiler/build fixtures. It checks
one design invocation across `replace-rtl` then `driver`, invalidation, stale SFC
files, failure, output timestamps and concurrent recipes/compiler rebuilds.
`test/Support/FireSimBootstrapOverlapTest.py` checks the actual Firechip build
fragment, overlap, joins, environment isolation and process-group cleanup.

Production reuse and overlap reduce real work and latency. A warm shared build
does not establish a cold pre-Vivado speedup. Measurements of a cold run must
include native bootstrap, frontend and driver work with matched inputs and
cache/source policies; a different ordinary build root provides isolation.

Optimize the normal production path. Do not add evaluation-specific shortcuts,
skip required compiler stages, or force production rebuilds to imitate a cold
measurement. First-use comparisons start each configuration independently,
without compiler binaries, generated designs, driver outputs or Scala build
products inherited from another configuration. Reusing outputs produced earlier
within that same build (for example, `replace-rtl` followed by `driver`) is normal
production behavior. Report cold and incremental measurements separately, and
include all required work in the advertised end-to-end interval. Compiler-only
measurements exclude executable bootstrap and elaboration and must use identical
frozen FIRRTL/annotation inputs, matched resources and fresh compiler processes.

Normal helper diagnostics identify native configure/build, actual design
compilation, frontend/bootstrap overlap, and receipt reuse separately. They
print the nested argument vectors and supervised wall durations. The native
build check can run on reuse without executing the design compiler.

External build-timing wrappers must trace these nested children and recognize
the `goldengate-circt-<SHA-256>` executable basename. Counting the whole Python
helper as a compiler invocation would include bootstrap, locks, validation and
publication; its duration is not a compiler-only measurement. Overlapped phase
durations also must not be summed as end-to-end elapsed time. The separate
verification checkout's `FIRESIM_BUILD_TIMING` implementation is not included in
this repository; this helper does not invent a replacement schema for it.

## PeekPoke widget regression

`test/Support/PeekPokeMultiPortRTLTest.py` compares the complete native
PeekPoke engine, STEP queue, register bank, and MCRFile against the unchanged
original Scala widget. Generate the original references using
`automation/config_matrix/reference/PeekPokeReference.scala --observe`, and
export the native widgets using `test/Support/PeekPokeMultiPortBankProbe.cpp`
with the same serialized constructors. The reference runner expects
`source-reference-CASE/key.json`, `source-CASE/PeekPokeReference.v`, and
`widget-CASE.sv`, respectively, for `gpio`, `wide-signed`, and `reset-only`.

```sh
python3 sims/firesim/sim/goldengate-circt/test/Support/PeekPokeMultiPortRTLTest.py \
  --keys /path/to/constructors --original /path/to/original-widgets \
  --native /path/to/native-widgets --output /path/to/replay
```

The runner enables Verilator assertions and applies identical independent
AXI requests and target-channel traffic to both widgets. It checks wide and
signed chunks, repeated and partial pokes, STEP queue backpressure, read/write
response stalls, ignored byte strobes, status writes, and reset behavior. It
compares at the original widget boundary; the surrounding HasWidgets control
router is a separate assembly boundary. `differential.json` records commands
and hashes for the RTL, testbench, and simulation executable. Full target
compilation, platform control routing, driver SDK checks, and the broader
configuration matrix remain separate checks.

RAM modeling and model multithreading also exercise retained clock identities.
When FAME internalizes a model clock output, its top observation port vanishes;
channel metadata must follow the exact instance to the retained Clock wire.
For example, `~Top|Top>observedClock` becomes
`~Top|Top/model:Model>aliasClock`, with every instance/of-module edge checked.
Missing, ambiguous, and UInt declarations must continue to reject. Run the
PeekPoke cycle/header, FAME output selection, and FAME model graph CTests after
changing this transfer. Include the repeated-aliases model graph case: shared
definitions must preserve independent instance paths. Finally compile GPIO
with `WithMultiCycleRamModels` and `WithModelMultiThreading` on both a CPU
managed platform and Vitis, and compile the resulting headers against the
actual runtime SDK. Passing local-clock unit tests alone does not validate
this complete transformation sequence.

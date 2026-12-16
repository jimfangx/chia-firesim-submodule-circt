# Native F2 platform boundary

`BaseF2Config` selects the Scala `midas.F2Config` interface. The native
compiler carries its 32-bit control address through every default widget,
decoder, dispatch, master and shell adapter. U250 retains 25-bit addresses.
Mixed or unsupported widths fail before changing IR.

Current F2 profiles use one 64 GiB host-memory channel (36-bit address,
64-bit data, 16-bit ID) and a CPU-managed interface (64-bit address,
512-bit data, 16-bit ID). Earlier 16 GiB results remain separate compiler
checkpoints. U250 retains its 16 GiB channel.
F2 exposes no physical QSFP ports. Its physical PCIM interface uses 64-bit
addresses, 512-bit data and 6-bit IDs. With no peer streams, Scala leaves its
AW/AR/W payloads DontCare, drives their valid signals low and holds R/B ready
low. The native shim preserves that contract. The two control request ID
counters retain their accepted-request advancement and synchronous reset.
F2 XDC uses `firesim_top` before linking and `WRAPPER/CL/firesim_top` afterward.
The no-peer-stream driver interface still reports no FPGA-managed endpoint.

Oracle sources are `midas/Config.scala`, `configs/CompilerConfigs.scala`,
`midas/platform/F1Shim.scala`, and `midas/core/FPGATop.scala`. The F2 source
configuration follows upstream revision `9db588176c19e7252ed3027b2028bc21095f863a`
for channel capacity and physical PCIM selection. Immutable SFC output is
unchanged.

Focused validation (from a configured native build directory):

```sh
cmake --build . --parallel "${BUILD_JOBS:-1}" --target goldengate-circt \
  goldengate-f1-shim-test goldengate-metasim-interface-header-test \
  goldengate-fpga-top-shell-test goldengate-control-master-test \
  goldengate-simulation-master-control-test goldengate-control-write-dispatch-test \
  goldengate-control-widget-writes-test goldengate-control-read-dispatch-test
ctest --output-on-failure -R '^goldengate-(f2-compiler-config|f1-shim|metasim-interface-header|fpga-top-shell|control-master|simulation-master-control|control-write-dispatch|control-widget-writes|control-read-dispatch)$'
```

Set `BUILD_JOBS` from the available affinity/RAM budget. This session exposes
16 CPUs; an inherited `OMP_NUM_THREADS=1` makes `nproc` report one, so inspect
`os.sched_getaffinity(0)` and the actual cgroup limits as well. The control tests cover 32-bit
payload forwarding and regions ending at `2^32`, alongside U250 cases.
`goldengate-f1-shim-test --f2 <new-directory>/f2.mlir` emits a standalone shell
fixture with a passive typed FPGA-top stand-in for FIRRTL/HDL syntax checking.
That fixture is a focused platform test, not an acceptance simulator.

`BaseNitefuryConfig` also uses the F1Shim, with its original one-GiB host
channel (30-bit address, 64-bit data, 16-bit ID), 64/128/4 CPU interface and
25/32/12 control interface. It exposes no QSFP or PCIM ports. Constraint paths
are `firesim_top` before linking and
`Top_i/firesim_wrapper_0/inst/firesim_top` afterward. Stream FIFO words and
driver counts retain their 512-bit/64-byte geometry.

Each narrow CPU stream has independent conversion state. Reads resume at the
next 128-bit slice across partial AXI transactions and consume a FIFO word
after its fourth slice. Writes assemble four full-strobe beats into one FIFO
word, retaining partial words across transactions and applying FIFO
backpressure on the last slice. The separate source burst counters retain
their original handshake/reset rules. All AXI buffers and shell ports carry
the platform width. Driver-header validation checks the live slice state,
reset, payload routing and complete-word handshakes before emitting counts.

`goldengate-cpu-managed-narrow-streams-source-rtl` compares native transport
against the original complete Scala CPUManagedStreamEngine, width adapters
and FIFO helper at 128, 256 and 512 bits. These are the source-supported
widths: the advertised four-KiB transfer must fit AXI's 256-beat limit. The
replay uses the original FIFO interfaces as boundaries and independent
complete-word traffic scoreboards. It covers partial transactions, concurrent
streams, backpressure, resets and long bursts. Optional `--production-read`
and `--production-write` arguments replay helpers extracted from complete
native simulators, with explicit FIFO address-window translation. These are
finite transport checks; full platform compilation, generated C++ header
checks and FPGA execution remain separate evidence.

The compiler supports the following DDR3 fragments with either `BaseF2Config`
or `DefaultF2Config`. All use four ranks, eight banks, 16 GiB DRAM, and an
eight-entry transaction FIFO. Functional capacity is capped by constructor
`maxFlight`. Target data width, read/write burst lengths, and per-ID reuse are
derived from the bridge annotations. Power-of-two data widths from 8 to 1024
bits are supported with the existing 35-bit address/four-bit ID interface.

The Chia constructor `(dataBits, maxReadTransfer, maxWriteTransfer, idReuse,
maxFlight) = (256, 2, 2, 15, 232)` uses 32 active requests with FR-FCFS (16
with FCFS), a four-beat write ingress queue, four-bit acknowledgment counters,
and 512 read-buffer entries with 257-bit data/last packing. Read per-ID storage
rounds up to a power of two, matching Scala's MultiQueue. Driver headers and
memory-origin sidecars retain the derived widths.

A host-clock AXI adapter splits wider target beats or places narrower target
beats into F2's 64-bit memory port. It preserves IDs, byte strobes, response
errors, last-beat boundaries, and same-ID ordering under backpressure. Read
metadata and assembly state are maintained per ID. Converted bursts must fit
AXI's 256-beat limit. Constructors for which Scala selects read-ID translation
use physical read queues and a per-virtual-ID translation table; the Chia
constructor does not require translation.

| Memory fragment | Base reads/writes | Command scheduler | LLC | MMIO words |
| --- | --- | --- | --- | --- |
| `FCFS16GBQuadRank` | 16/16 | One pipelined FIFO head | None | 58 |
| `FCFS16GBQuadRankLLC4MB` | 16/16 | One pipelined FIFO head | 4096 sets, eight ways | 66 |
| `FRFCFS16GBQuadRank` | 32/32 | Eight-entry first-ready window | None | 60 |
| `FRFCFS16GBQuadRankLLC4MB` | 32/32 | Eight-entry first-ready window | 4096 sets, eight ways | 68 |

The corresponding 8 GiB FCFS/FRFCFS fragments, with or without LLC, and
`FRFCFS64GBQuadRank`/`FRFCFS64GBQuadRankLLC4MB` select their actual DRAM
organizations. Four ranks and eight banks remain fixed; row fields in the
decoder, scheduling window, command path and bank state have 25, 26 or 28 bits
for 8, 16 or 64 GiB respectively. The row mask defaults are 32767, 65535 and
262143 at offset 18. These timing settings do not resize target memory or
change a board's physical channel capacity. All MMIO words retain full 32-bit
readback; narrower model inputs truncate exactly as the Scala registers do.
The unused first-ready transaction-depth setting has a three-bit consumer
and full-width host storage, matching `FirstReadyFCFSMMRegIO`.

`DefaultF2FRFCFS16GBQuadRankConfig`,
`DefaultF2FRFCFS64GBQuadRankConfig` and `DefaultF2LLCConfig` select the
corresponding upstream non-banked recipes. The LLC alias selects the 64 GiB
timing layout. Banked LLC and FPGA-managed stream recipes remain separate.

The three `goldengate-dram-organization-*-source-rtl` tests compare native
bank state, original Widget/MCRFile programming, and complete no-LLC timing
models against current Scala RTL. They cover all three organizations; the
programming tests cover FCFS/FRFCFS with and without LLC. Timing tests use
causal one-beat requests, response stalls, independent target-clock enables,
resets and addresses differing in high row bits. Programming probes hold
read-only observations at zero; they do not establish timing behavior.

UART bridges retain constructor order, baud divisors and token channels. Each
UART has its own serial engine, two 128-byte queues, six programming words and
MCRFile AXI slave. Additional UARTs use indexed symbols; singleton names remain
stable. All constructors and boundaries are checked before mapping any UART.
Driver indices and addresses come from the live per-UART control allocations.
`goldengate-multi-uart-source-rtl` compares complete 2-, 4- and 8-UART paths with
the original Scala bridges, including independent AXI stalls, target resets,
FIFO backpressure and local address aliasing. Global decoder routing and
generated production headers are checked separately from this local RTL test.

The no-LLC paths connect target requests directly to the DDR3 controller and
controller completions directly to the AXI releaser. Their MMIO catalogs omit
all LLC words. FCFS also omits the first-ready window and transaction-depth
registers, which are declared only by Scala's `FirstReadyFCFSMMRegIO`.
The generated driver maps use 256-byte regions for the no-LLC profiles and
512 bytes for the LLC profiles. Duplicate or conflicting memory fragments fail.

FCFS with LLC retains the FCFS capacity and FIFO scheduler. Its 66-word map
omits the two first-ready scheduler controls and includes all eight LLC words.
`goldengate-fcfs-llc-programming-source-rtl` compares names, addresses, widths,
defaults and permissions against the actual Scala configuration, programming
bundles, Widget and MCRFile. The RTL replay checks all read words, full-word
writes, consumer truncation, zero byte strobes and reset priority. Its source
probe holds counter observations at zero; pipeline tests cover timing behavior
separately. `FCFSLLCProgrammingRTLTest.py --production-sv` also checks the bank
extracted from a complete native simulator.

`DefaultF2Config` follows `firesim.configs.DefaultF2Config`: the default bridge
memory model and `midas.F2Config`, including physical PCIM. Debug features are
selected with their explicit fragments. The separately named
`midasexamples.DefaultF2Config` example recipe is not selected by this
unqualified platform configuration. FPGA-managed bridge streams remain a
separate configuration requiring their own engine implementation.

`goldengate-f2-compiler-config`, `goldengate-fased-header`, and
`goldengate-fased-frfcfs-pipeline` cover configuration handoff, register maps,
functional capacities, and native composition for all four DDR memory profiles.
`goldengate-fased-dram-profiles-rtl` lowers and lints both no-LLC pipelines and
also lowers the Chia geometry for all four DDR memory profiles. It simulates
FIFO ordering, pipe replacement, refresh, open/closed page policy,
backend backpressure, and target-fire stalls with hardware assertions enabled.
`goldengate-fased-host-width-adapter-rtl` compares converted payloads,
IDs, strobes and error responses at 8, 32, 128, 256 and 512 bits, with fifteen
queued requests per ID and interleaved host responses. These component checks
do not compile the user's complete MegaBoom target.

These focused tests do not establish any of the four matched-input semantic
comparisons, Jasper LEC/SEC, F2 bitstream/runtime results or compiler speed
goals. CHIA retains ownership of those verification nodes. Their adapters stay
unset until real paired inputs and complete evidence are available.

Changed implementation files are `tools/goldengate.cpp`,
`include/goldengate/{ControlPortWidth,F1Shim,FPGATopShell,MetasimInterfaceHeader}.h`,
`lib/Support/MetasimInterfaceHeader.cpp`, and
`lib/Transforms/{ControlReadDispatch,ControlWidgetWrites,ControlWriteDispatch,F1Shim,FPGATopShell,SimulationMasterControl}.cpp`.
Focused tests change `CMakeLists.txt`,
`test/Support/{F2CompilerConfigTest.cmake,MetasimInterfaceHeaderTest.cpp}` and
`test/Transforms/{ControlMaster,ControlReadDispatch,ControlWidgetWrites,ControlWriteDispatch,F1Shim,SimulationMasterControl}Test.cpp`.
This document is new.

The 2026-10-21 focused build uses installed CIRCT `firtool-1.75.0`, GCC 15.3,
and Verilator 5.022. Build artifacts and logs are under
`/scratch/jfx/goldengate-circt-f2-build`; the complete compiler build used ten
parallel jobs after checking affinity and RAM. These are development checks,
with no compiler-time benchmark claim. The standalone shell commands are:

```sh
goldengate-f1-shim-test --f2 /scratch/jfx/goldengate-circt-f2-build/f2-shell-syntax/f2.mlir
firtool /scratch/jfx/goldengate-circt-f2-build/f2-shell-syntax/f2.mlir --format=mlir --verilog -o /scratch/jfx/goldengate-circt-f2-build/f2-shell-syntax/f2.sv
verilator --lint-only --top-module F1Shim /scratch/jfx/goldengate-circt-f2-build/f2-shell-syntax/f2.sv
```

No SFC golden comparison was run for this change. No four-target F2 golden
was created, overwritten or substituted with a historical U250 artifact.

Validation result: the full native compiler builds, all eight platform/control
CTests pass (452.25 seconds total), and the additional
`goldengate-f2-compiler-config` CTest passes. The final shim fixture also passes
`firtool` lowering and Verilator lint with no diagnostics. The eight-test log
is `focused-ctest.log`; configuration checks are in `f2-config-test.log`;
standalone fixture logs are in `f2-shell-syntax/`, all beneath the build path
above. `git diff --check` passes and the Scala oracle has no diff.

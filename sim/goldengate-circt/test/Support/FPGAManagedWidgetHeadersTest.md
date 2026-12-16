# Allocated non-stream widget headers

`prepareFPGAManagedWidgetHeaders` reuses the existing bridge ABI validators with
an internal allocation context derived from the complete FPGA-managed router.
The public legacy header entry points keep their dispatcher requirements.

The owned instrumented Rocket U250+Print integration replay checks nine driver
kinds independently and together: SimulationMaster, ClockBridge, ResetPulse,
UART, PeekPoke, BlockDev, LoadMem, TSI and FASED. Constructor spelling, field order, indices and
arguments match the frozen legacy compiler. Only MMIO addresses are relocated
using the independently Scala-validated FPGA allocation: its fourteen-word
stream engine moves the smaller banks relative to the CPU-managed allocation.

The resolver checks the full engine/router allocation, unique live bank and
adapter paths, unchanged host clocks/resets, complete regenerated MCR transport,
retained constructor ownership and every ground-field decoded connection. The
bridge ABI validators then check their original register/state contracts. Output
is prepared on a private circuit copy and published as a string only after all
selected bridges pass. Input IR and the caller's output survive any rejection.

Malformed register identities, MCR reset state, decoded lane/clock overrides,
duplicate live instances, changed constructors, wrong producer targets, empty or
duplicate selections and incomplete global control graphs must reject. A late
bank-ABI failure also checks combined-output atomicity.

LoadMem additionally validates all nine words across its four sparse decoded
banks. The legacy entry point still requires live `FPGATop.mem_0`. The allocated
entry point also accepts the real negotiated physical memory boundary before
shell assembly. It regenerates the entire port adapter and forwarding wrapper
from their unchanged real predecessor and compares complete definitions; it
does not fabricate `FPGATop` or legacy control binding metadata. A control-only
replay must reject LoadMem until that physical interface exists.

TSI preserves the original token-engine, word-queue and actual AXI address
translation checks. A memory-backed TSI selection requires LoadMem in the same
selection, preceding TSI. FASED preserves its engine, bank and internal MCR/bridge
control checks, using the verified FPGA routing in place of legacy dispatchers.

Memory rejection cases change the physical adapter, add a wrapper output
connection, override the predecessor buffer clock, corrupt a region offset or
add an AXI address driver. Each remains valid FIRRTL and must reject without
changing the input or output. The combined nine-driver fragments are checked
against actual runtime structs, constructors and registry declarations. A second
check combines those fragments with the validated stream engine, Print and
TracerV fragments, covering all twelve widget kinds in one compilation. Final
driver registry assembly, compiler entry-point selection, shell/CDC integration
and full platform compilation remain separate checks.

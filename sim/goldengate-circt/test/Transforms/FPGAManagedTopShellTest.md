# Ordinary FPGA-managed platform shell

`attachFPGAManagedTopShell` assembles the explicitly selected live boundary into
`FPGATop`, preserving the existing CPU shell's entry points and phase contracts.
It exposes clock, reset, control, physical memory and FPGA-managed DMA with the
source port names. This is the platform-independent shell; platform shim, CDC,
compiler entry-point selection and complete matrix coverage remain separate.

The source reference compiles exact local and pinned upstream9db588 `FPGATop`
sources in isolated classpaths. Seven constructor/node-selection cases per
version cover empty, CPU, ordinary FPGA-managed, peer-only and combined engines.
Upstream collects both engines' FPGA nodes and avoids an unused CPU master.
The probe does not elaborate bridge bodies or complete platform RTL.

Native replay uses the saved actual twelve-bank Rocket U250+Print-derived graph
and a second build using Vitis control12/id1 and DMA22/id4/data512 geometry.
Each checks one, two and four physical memory ports, with a single connected
memory channel and source-compatible tie-offs for unused channels. Existing
module bodies remain identical. Clock/reset/ctrl/memory/DMA forwarding is direct;
annotation targets transfer while literal constructors, clocks, channels and
header text remain intact.

Preflight requires complete allocation/control routing, the ordinary outgoing
stream engine, unique live host clocks and canonical physical memory. The full
stream fabric and queue definitions are regenerated and compared before use.
Memory leaf names, widths and flips are compared independently of bundle field
order, preserving the existing memory port's field order. An external ID echo
field must not be silently discarded.

Rejection cases cover empty/wrong boundaries, duplicate output drivers, altered
fabric reset state, duplicated fabric/engine paths, added inputs or unknown
clocks, inconsistent memory enablement, malformed host identities and occupied
`FPGATop` symbols, including external modules. Every rejection preserves the input. Repeated attachment must
also reject. Legacy shell and LoadMem tests and a complete existing Main replay
provide preservation checks. A Vitis-geometry shell replay is not a complete
Vitis compile until its physical shim/CDC and Main integration are verified.

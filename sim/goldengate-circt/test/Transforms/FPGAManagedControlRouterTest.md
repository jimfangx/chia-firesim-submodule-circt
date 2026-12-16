# Parameterized FPGA-managed control router

The ordinary FPGA-managed path needs the actual platform control address and
ID widths. In particular, the existing U250 control transforms use twelve-bit
IDs, while Vitis uses one bit. Widening an ID at the interface is insufficient:
the original `junctions.ReorderQueue` changes its storage and readiness rules.

`materializeFPGAManagedControlRouter` implements the original `NastiRouter`
with full 32-bit-data NASTI channels, including W.id and all sidebands. It
broadcasts addresses unchanged, decodes explicit allocated ranges, queues AW
routes until accepted W.last, arbitrates B with Chisel RRArbiter prefix grants,
and locks R bursts with the original HellaPeekingArbiter policy. The internal
error endpoint reuses the existing source-verified NastiErrorSlave builder.

For ID widths up to six, tracking uses one queue per tag when the original
queue capacity exceeds the tag space, or the original free-bit semantics when
capacity equals the tag space. Wider IDs use 64 slots selected by six low bits
and store the remaining tag bits. Route data from these trackers is unused by
the source router; only readiness and matches affect its outputs and checks.
Assertions retain the original pre-edge match and reset masking behavior.
Construction rejects source Scala Int overflow in tag-space/slave arithmetic.

The source oracle is
`automation/config_matrix/reference/FPGAManagedControlRouterReference.scala`.
Its build compiles current local NastiRouter, junctions.ReorderQueue and
HellaPeekingArbiter sources. The local reproducible harness compares every
public valid/ready output, plus every payload when valid, with held tokens and
causal AW/W/B and AR/R responder queues. It exercises 1/3/17 slaves, 1/6/12-bit
IDs, bursts, independent stalls, error addresses, reset, and 64-bit addresses.
Directed stalls must reach the actual per-ID capacities, including three or
seventeen simultaneous requests for one ID on narrow interfaces. A changed
native response ID must fail the comparison. Invalid geometry and duplicate
definitions must leave both the original circuit and caller handle untouched.

The harness uses explicit queue deletion and constant queue indices to avoid
stale queue temporaries and dead-return pop elimination in this Verilator
version. It checks the transaction scoreboard as well as comparing the RTL.

This component does not attach widget banks, emit bridge driver constructors,
modify compiler main or CMake, implement platform CDC, or establish a complete
Vitis compile. RTL comparisons use two-state Verilator startup and explicit
resets; they do not prove arbitrary-initial-state or formal equivalence.

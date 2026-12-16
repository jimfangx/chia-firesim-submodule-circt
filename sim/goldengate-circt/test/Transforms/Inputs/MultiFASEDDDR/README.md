Original Scala DDR timing references for independent FASED models.

The four cases cover two-model FCFS, four-model FRFCFS, four-model FCFS with
LLC, and eight-model FRFCFS with LLC, across 8/16/64 GiB DRAM organizations.
Models have distinct target address/data/ID widths and flight limits. No-LLC
cases include one- and two-bit IDs; LLC cases respect the source requirement
of at least three ID bits for eight MSHRs. Seven-bit IDs exercise payload bits
above the former four-bit native limit.

`MultiFASEDDDRReference.scala` elaborates each complete original memory timing
model and exposes its original request, functional-egress and programming IO.
It sets constructor parameters and provides independent model clocks/resets;
it copies no native model equations or state. All original Scala model sources
are recompiled with this wrapper. Unchanged dependencies use the jars recorded
in `provenance.json`; this is an isolated Scala build, not a full SBT assembly.

The native fixture exports exact attached timing dependency clusters at the
same boundaries. The comparison checks every original output. Ready/valid,
statistics and power counters compare continuously; response data/metadata and
egress request IDs compare while their corresponding valid signal is asserted.
Independent causal scoreboards check transaction IDs, write lengths, resets
with pending transactions and complete drain. Native extra internal observation
ports have no counterpart on the original model IO. Wrapper connections and
original-operation preservation have separate native and full-target checks.

These references cover timing/LLC/release components. They do not establish
independent DDR MMIO attachment, full simulator behavior, the original TileLink
width-conversion chain or the entire configuration matrix.

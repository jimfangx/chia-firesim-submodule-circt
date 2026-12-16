# Multiple TSI bridges

The native pipeline creates an independent token scheduler, pair of 16-by-32-bit
word queues, nine-word register bank, MCRFile, control allocation, and driver
instance for each retained TSI constructor. Constructor order defines instance
numbers. Instance zero keeps the existing module names and single-bridge output
format; additional instances use numeric suffixes.

Each bridge's five channels must use one target clock. Different bridges may use
different clocks. The transforms validate all constructors and consumed token
ports before changing the circuit. Control binding follows each actual control
input through the wrapper hierarchy to its own MCRFile.

Header generation resolves each bridge's optional memory-region name against
live address-translation helpers. It verifies allocation metadata and actual AW
and AR translation expressions. Bridges may share a region or use distinct
regions; a bridge with `None` omits the LoadMem argument. Headers retain the
signed `hostBase - virtualBase` offset and constructor index. All snippets are
prepared before the output annotation changes, so a later invalid instance does
not publish earlier constructors.

`goldengate-tsi-multi` exercises 1/2/3/4/8 bridges, distinct clock metadata,
independent control routes, detached routes, and malformed later constructors.
`goldengate-tsi-multi-header` checks distinct named regions with opposite-signed
offsets, shared regions, mixed `None`/named-memory bridges, all-`None` bridges
without a LoadMem header, and later failures
that must leave the entire circuit and header unchanged. Its typed allocation
and translation graphs are synthetic. The original single-instance suites
continue to check the scheduler, queues, MMIO, and header ABI.

The [source RTL test](Transforms/Inputs/MultiTSI/README.md) compares complete
original Scala widgets to the native production components. Supplemental real
Rocket targets are defined in
`automation/config_matrix/reference/MultiTSITargetConfigs.scala` at the Chipyard
root. They replicate only the existing serial TileLink attachment, preserving
the parent clocks, memory, and peripherals. Complete production checks cover
both targets on nine implemented platforms with default and FRFCFS/LLC memory
profiles, plus active counter/printf/assertion/RAM/threading combinations.

Selected run receipts and artifact checks are indexed by
`.local/config-matrix/multi-tsi/verification.json` at the Chipyard root. Those
receipts distinguish full compiles from expected unsupported-feature probes.
Original chiplet targets still require multiple complete FASED engines and
host-memory master routing. Multiple-TSI support does not establish completion
of the full target/profile/platform matrix.

For targeted debugging, repeat `--debug-snapshot-filter=SUBSTRING` to retain only
matching diagnostic MLIR basenames. A filter enables snapshots; annotation
outputs and final simulator products follow the normal pipeline. This avoids
retaining every large intermediate circuit during matrix work.

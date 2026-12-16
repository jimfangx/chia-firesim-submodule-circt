# Original DDR timing, Widget register and MCRFile references

These four compressed RTL fixtures elaborate the complete original DDR timing
models, optional LLC, response release and `Widget.attachIO`/`genCRFile` logic.
The parameter/clock wrapper is
`automation/config_matrix/reference/MultiFASEDDDRMMIOReference.scala` at the
Chipyard root. The register catalogues come from the original Scala Widget
registry, including original register order, permissions, widths and defaults.

The cases contain 2/4/4/8 independent models across FCFS and FRFCFS, with and
without LLC, and 8/16/64 GiB organizations. Models have different address,
data and ID widths and flight limits. Source requests, functional egress
responses, target firing and host response observations are explicit cuts.
The two error-capture register statements are verbatim original
`FASEDMemoryTimingModel.scala`; this includes its B-error latch sourcing the
R response bits. The isolated Scala build recompiles the original source files
and records dependency hashes; it is not a full SBT assembly.

`MultiFASEDDDRMMIORTLTest.py` compares the production RTL emitter's exact native
timing clusters, DDR banks and MCRFiles against these fixtures. Every original
output is checked; control and target response payloads and egress IDs compare
while valid. Native extra timing observations are outside the source IO check.
Independent scoreboards check delivered request IDs, burst lengths, reset
cancellation, drain, programmable words and error readbacks.

The AXI control stimulus reads every allocated word, writes every writable
word, and covers high address aliases, invalid indices, independently delayed
AW/W, response stalls, zero strobes, full-width programming words, target clock
pauses, model reset and host reset. Read-only writes are excluded because the
original source asserts on them. Wrapper routes and preservation are checked
separately by the native MMIO test and full original-target snapshot checks.
This is a component comparison, not complete simulator or FPGA execution.

`provenance.json` binds the original source files, compressed and uncompressed
RTL, and the original register schemas. Passing run receipts are separate from
fixture generation provenance. The local regeneration driver is
`.local/config-matrix/multi-fased-ddr-mmio/build-reference.py` at the Chipyard
root. It uses the recorded isolated Scala compiler command and validates that
both host-error statements are still identical to the original source.

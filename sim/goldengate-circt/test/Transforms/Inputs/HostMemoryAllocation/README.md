# Host memory allocation reference

`oracle.json` comes from constructing the actual `midas.core.FPGATop` with
minimal `UsesHostDRAM` bridges. The reference driver is
`automation/config_matrix/reference/HostMemoryAllocationReference.scala` at
the Chipyard repository root. Compile it together with the complete
`midas/core/FPGATop.scala`, using the project's Scala, Chisel plugin and
dependency classpath. Run `GenerateHostMemoryAllocationReference` with a JSON
object containing a `cases` array and an output filename. Each case's input is
also retained in the oracle, so the input file can be reconstructed directly.
The bridges' hardware is never elaborated. This is an allocation reference,
not an RTL or complete SBT build.

The 56 cases cover shared cache-line-striped memory, independent chiplets,
address holes and high bases, page rounding, sorting before rounding, UTF-16
name ordering, and physical capacity rejection. Acceptance, total allocation,
region ordering, host bases and translation offsets come from `FPGATop`.
`allocated_bytes` renders the documented page rounding for inspection.
`provenance.json` records source and dependency hashes.

`goldengate-host-memory-allocation` compares the native plan against this
reference, checks LoadMem's aggregate zero-fill allocation and connected
channel selection, and rejects malformed metadata without changing IR or
publishing a partial plan. Existing standalone fixtures without any memory
constructor retain their full-capacity LoadMem behavior. Production targets
without host memory bypass that legacy path.

This allocator does not implement multiple FASED engines or multiple TSI
bridges. Those later boundaries continue to reject unsupported targets.

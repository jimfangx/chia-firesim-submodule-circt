# Allocated raw Print driver headers

`prepareFPGAManagedPrintHeaders` validates the actual control-router definition
and live paths, stream engine, complete global allocation, constructor-ordered
Print registry, and bound Print lane before producing either output. Print
configuration, host and MCR modules are regenerated and compared in full so
metadata alone cannot authorize register or clock wiring. Both output strings
and the input circuit remain unchanged on failure.

The retained production probe parses an instrumented Rocket U250+Print snapshot
with real raw Print and TracerV producers. It verifies Print widget index 0,
engine source index 1, depth 6144, six global addresses starting at 608, and all
retained print formats, argument widths and source-clock metadata. Rejections
cover empty and duplicate host lists, changed register read wiring, a changed
transport clock, altered capacity and a valid partial route leaving Print
unbound.

Generated decoder and allocated constructor fragments are compiled against the
actual `synthesized_prints_t` and `PRINTBRIDGEMODULE_struct` runtime declarations.
A recording constructor checks their arguments against retained source metadata
and the original Scala allocation. It does not perform runtime decoding or MMIO.
Other explicit unbound widget lanes do not authorize complete driver emission.

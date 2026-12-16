# FPGA-managed control allocation

`deriveFPGAManagedControlMMIOCatalog` revalidates the attached ordinary
Print/TracerV stream catalog and the actual materialized register banks. It
registers SimulationMaster first, then bridges in retained BridgeIO order,
optional LoadMem, and finally the FPGA-managed stream engine. The allocation
uses `allocateControlMMIORegions`, preserving Scala HasWidgets' stable sort
among equal-sized power-of-two regions. CPU stream banks and extra, omitted,
or incompatible engines reject. Both APIs preserve caller outputs on failure.

The source oracle is
`automation/config_matrix/reference/FPGAManagedControlReference.scala`. It
uses the original Widget/HasWidgets implementation, including actual control
interconnect elaboration and its capacity check, plus the original complete
FPGAManagedStreamEngine and its `genHeader`. Non-stream reference widgets are
register-only banks with word counts independently checked from native banks;
this oracle does not establish their runtime equivalence.

The `.local/config-matrix/fpga-managed-control` reproducible checkpoint covers:

- An instrumented Rocket U250 producer snapshot with actual synthesized Print
  and TracerV producers, raw Print binding, automatic engine/fabric mapping,
  and independently imported complete native control banks. Source annotation
  order is captured before mapping and compared with all 12 registered widgets.
- All 12 native regions versus original Scala HasWidgets. The two-stream engine
  occupies the actual globally allocated 64-byte bank at byte 448.
- Original and native generated engine constructors compiled and executed
  against a recording driver API. Ordered names, capacities, widget index and
  all 14 register addresses must match.
- Missing register metadata, changed engine geometry, wrong control width and
  an extra engine reject without modifying the complete circuit or either
  output list.
- Empty engine omission and 1/3/17/32/64-source allocation comparisons, including
  ties, reordered sources, real engine register counts and the same 64-source
  capacity rejection at 12 address bits / acceptance at 13 bits as Scala.

The independent verifier links the existing compiled bridge implementations
without replacing active production-verification binaries. This checkpoint
does not add the new allocator to compiler main/CMake, wire global control
dispatch, allocate every bridge driver, implement platform CDC, or establish
a Vitis whole-platform compile. Those integration steps remain separate.

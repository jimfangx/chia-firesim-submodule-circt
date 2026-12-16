Original all-source FPGATop AXI4 crossbar references.

Eight cases connect LoadMem plus 1/2/4/8 targets to 1/2/3/4 independent buffered host channels. Target ID widths are 4/7/1/3 bits and per-ID flight limits are 1/2/7/8, repeated in source order. The original AXI4Xbar, default AXI4Buffer and TLArbiter source are recompiled; diplomacy and TLXbar.assignRanges come from the recorded cached Rocket Chip jar. Source, runtime dependencies, Scala compiler/plugin and firtool hashes are recorded in provenance.json.

The test compares all outputs, including invalid payloads. Legal traffic enables assertions and independent causal ledgers checking disjoint full-width IDs, channel/address/control routing, AW/W pairing, write data/strobes/last and read/B payloads. It applies stalls, resets pending traffic, exercises LoadMem's seven-flight backpressure and drains every source. Each case has 64,000 legal host clocks, with 63,998 non-reset comparison cycles, plus 12,000 randomized stress comparisons with protocol assertions disabled.

These are post-translation, post-width-conversion component cuts. Production attachment, source region order, wrapper routes, platform shells and complete generated simulators require separate checks. The isolated Scala build is not a full SBT assembly.

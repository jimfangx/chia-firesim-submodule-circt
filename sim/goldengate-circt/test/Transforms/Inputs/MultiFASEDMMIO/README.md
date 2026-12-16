Original Scala per-model MMIO and LatencyPipe reference RTL.

The generator `automation/config_matrix/reference/MultiFASEDMMIOReference.scala` uses original `Widget.attachIO`, programmable settings, `MCRFile`, `FuncModelProgrammableRegs`, and the complete original `LatencyPipe` computation. It recompiles the full source files and records unchanged dependency hashes in `provenance.json`. The 21-word catalog enables transaction/beat counters and the original occupancy histogram profile. Four cases use 2/4/8 models, base capacities 16/32, control addresses of 25/32 bits, mixed 64/128-bit data and 4/7-bit IDs.

The wrapper exposes target requests, functional-egress responses, qualified target firing and host-response error events. Existing timing state is exposed through observation ports. Host error capture and attachment calls retain the executable source behavior. This is an isolated Scala build, not a full SBT assembly or a complete multi-model FASED/host-memory simulation.

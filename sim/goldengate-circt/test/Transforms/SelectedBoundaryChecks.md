# Explicit bridge construction boundaries

`SelectedBoundaryChecks.h` runs inside the SimulationMaster, TSI token,
BlockDev token, BlockDev write latency and FASED token functional suites.
These builders accept an explicitly selected active boundary so that real
bridge state can be constructed before FPGA-managed global control routing.
Their legacy entry points retain their existing phase requirements.

Each case constructs the legacy fixture and a fixture with a different active
top name. It checks complete engine/bank definition equivalence, transfer of a
copied host-clock annotation target, preservation of target-looking constructor,
clock, channel and output literals, and valid resulting FIRRTL. Empty or wrong
selected boundary names must reject without changing the circuit. Calling the
legacy API at the selected boundary must also reject without mutation.

The surrounding suites continue to exercise their functional interpreters and
malformed bridge/channel cases. These checks establish construction contracts;
they do not establish complete platform memory routing or clock-domain crossing.

The multi-TSI and multi-FASED suites also exercise selected boundaries with
2, 4 and 8 independent constructors, comparing the final indexed engine's
complete definition and preserving all literal metadata. Their malformed final
constructor/channel cases must reject atomically through both entry points.

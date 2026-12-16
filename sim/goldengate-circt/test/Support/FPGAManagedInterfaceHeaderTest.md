# Ordinary FPGA-managed interface headers

`prepareFPGAManagedMetasimInterfaceHeaders` returns C++, Verilog and partition
header fragments for an explicitly selected live ordinary FPGA-managed graph.
It assembles and verifies the actual native shell on a private circuit copy,
then analyzes its real port types. Complete routing, canonical memory and stream
fabric checks run before any output is returned. The caller's IR and all three
output strings remain unchanged on rejection. Legacy header generation keeps
its F1Shim boundary requirements.

The shared formatter preserves existing CPU-managed header bytes and emits
FPGA-managed widths/presence when the selected shell has that endpoint. Every
physical memory port contributes a channel macro and runtime channel count,
including source-compatible unused physical ports. Target names use C string
escaping and Verilog guards sanitize punctuation and newlines. Empty names or
embedded NUL bytes reject.

The owned integration replay uses both control25/id12 and Vitis control12/id1
production graphs, each with one, two and four physical memory ports. It checks
that the input IR is unchanged and composes the generated configuration with
all twelve widget kinds using actual native driver validators. Regenerated
engine, widget, Print, TracerV and decoder fragments remain byte-identical to
the parent shell checkpoint.

Rejection tests cover explicit boundary/target requirements, foreign circuit
owners, legacy phase contracts, DMA/clock/memory wiring and state mutations,
normal/external module symbol collisions and inconsistent physical geometry.
Every failure preserves all outputs. The SDK check compiles real runtime
constructor expressions against the generated configuration, checks geometry
with static assertions, executes the generated TargetConfig's target-name check
and checks every Verilog width/presence macro. It does not execute FPGA drivers
or transport. The physical shim/CDC, output publication and compiler Main
selection remain separate integration work.

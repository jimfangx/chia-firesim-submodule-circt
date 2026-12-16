# Allocated raw TracerV drivers

`prepareFPGAManagedTracerVHeader` emits constructor-ordered drivers from the live
ordinary FPGA stream allocation and global control router. Each driver must
have a unique producer, trigger bank and MCR adapter path. Validation regenerates
the complete trigger bank and MCR definition, follows the actual Nasti and decoded
register bundles, checks every ground-field driver for later overrides, follows
host clock/reset forwarding, and checks constructor-selected observation lanes
including the trace-reset mask. Rational clocks come from retained channel
analysis. Failure preserves the input circuit and caller-owned output string.

The retained instrumented Rocket U250+Print replay exercises real raw Print and
TracerV producers with their actual control banks. TracerV widget 0 uses engine
source 0, depth 6144, fifteen words beginning at global address 256, and its
retained retirement width and clock. Other unbound production widget lanes stay
explicit; selected bridge collateral does not authorize complete driver emission.

Mutation checks include register resets, read wiring, trigger history, MCR ID
capture, internal and wrapper clocks, Nasti/decoded/trigger leaf overrides,
masked observation lanes, missing or duplicate constructors, analyzed-clock
disagreement, unbound lanes, swapped valid widget routes and duplicated live
bank/adapter instances. Mutations must remain valid FIRRTL and rejection must
be read-only and atomic.

The trigger-bank refactor is checked against the previous frozen native object
through complete token/trigger construction for 24 constructors: PC widths
32/40/63, retirement widths 1/2/4/8, instruction widths 16/32 and absent/present
writeback data. Bank IR must be byte-identical. This is preservation evidence;
original Scala behavior comparisons remain separate retained checkpoints.

Generated collateral is also compiled against the actual `tracerv_t` runtime
declaration with recording-only method definitions. Constructor records are
compared with retained metadata and original Scala global allocation. This ABI
check performs no runtime trace decoding or MMIO.

# FASED token and host-counter source cones

These references contain the original `SatUpDownCounter` modules and verbatim
counter, token-gating, payload, status, and reset statements extracted from
`FASEDMemoryTimingModel.scala`. Timing and ingress/egress readiness are explicit
interface cuts. This is a reference for these stages, not for complete FASED
queues, timing engines, or host-memory routing.

The generator at the Chipyard root is
`automation/config_matrix/reference/generate_fased_token_counter_reference.py`.
It records the exact source blocks and their source hash. `provenance.json`
records the generator, original Scala sources, and compressed/uncompressed RTL
hashes. Generation recompiles the complete original `Lib.scala` and
`Widget.scala` in an isolated cached Scala/Chisel build; it is not a full SBT
assembly.

Cases instantiate 2/4/8 independent models with base capacities 16/32, varying
32–36-bit addresses, 64/128-bit data, four/seven-bit IDs, and request limits
1/3/10/17/33/2/8/16 capped by the base capacity. The native side instantiates the
actual production token and host-counter components. All public outputs and
both original egress reset signals are compared across 24,000 cycles per case,
plus one warm-up edge. The eight-model base-32 case exercises the full
32-request capacity and its six-bit counters. The test observes full counters, idle states, target
resets blocked by outstanding requests, and independent model firing.

After building `goldengate-fased-multi-token-test`, run:

```sh
ctest --test-dir BUILD --no-tests=error \
  -R '^goldengate-multi-fased-token-counters-source-rtl$' --output-on-failure
```

The same native executable's `--check-production` mode audits a real emitted
host-counter snapshot against its original frontend annotations. It checks
unique live paths, complete constructor preservation, payload and clock/reset
wiring, all 8,192 wrapper handshake combinations per model, and exact helper
body equality with an isolated replay of each constructor. That comparison
normalizes module identity, model ordinal, parser locations, and an absent
versus empty parameter table; it retains hardware operations, operands, types,
constructor values, and nonempty parameters.

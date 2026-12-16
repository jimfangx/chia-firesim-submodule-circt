These references contain two independently clocked original FRFCFS timing models
with two LLC banks each. Their AXI address/ID/data widths are 35/4/64 and
32/7/128; their maximum request counts are one and ten. Both use 2,048 sets and
eight ways per bank. The two fixtures differ in DRAM organization (16/64 GiB).

The provenance.json file records the source and compressed/uncompressed RTL
hashes. The reference-sources directory preserves the exact source units used
to compile the models. The banking implementation, timing composition and profile
definitions come from FireSim commit 9db588176c19e7252ed3027b2028bc21095f863a;
the other units come from this checkout. BankedFASEDDDRReference.scala supplies
parameters and clock/reset wiring. It does not implement timing or cache behavior.

The CTests compare all 106 original output signals. They exercise independently
stalled target clocks, read/write responses, causal IDs and burst lengths,
mid-transaction resets and a final drain over 24,002 cycles per fixture.
Internal native bank observations have separate component tests.
These checks do not imply complete platform/configuration matrix coverage.

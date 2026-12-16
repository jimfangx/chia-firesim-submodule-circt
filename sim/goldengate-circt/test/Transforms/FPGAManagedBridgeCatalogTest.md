# Automatic FPGA-managed bridge sources

`goldengate-fpga-bridge-catalog` exercises discovery and transactional attachment
of ordinary to-host FPGA-managed streams before CPU queue insertion. The current
catalog recognizes raw Print, TracerV and Cospike producers. Other streaming widgets and
incoming streams reject explicitly; peer-FPGA and QSFP discovery are separate.

Discovery preserves retained BridgeIO annotation order, declared 6144-beat source
capacities, and the source's 512-bit stream width. It checks unique live instance
paths, constructor identity and host clock/reset forwarding. Connection checks
expand aggregate flips to ground fields so a second ready driver or partial
payload override cannot hide behind a whole-bundle forwarding connection.

Raw Print composition retains its declared source capacity independently of
physical CPU queue storage. Decoder generation accepts that raw mode and emits
the same decoder text as the CPU-buffered mode. The existing CPU-managed output
is compared byte-for-byte in a separate regression receipt.

The unit cases include empty omission, two independent real raw Print hosts,
source order and geometry, decoder equivalence, unchanged original modules, and
sixteen rejection cases covering altered source/clock/valid/ready paths,
CPU buffering, unknown stream widgets, incoming streams, late construction
failures, and repeated binding. Failed derivation preserves the caller's source
collection; failed mapping preserves both the complete circuit and output host.

The integration executable accepts a retained native production boundary:

```
goldengate-print-binding-test --fpga-bridge-catalog INPUT.mlir OUTPUT_PREFIX
```

It discovers the ordered catalog, binds the combined engine and physical fabric,
validates the resulting allocation, and verifies that all original modules are
unchanged. Successful output contains `.catalog.json` and `.mapped.mlir` files.
Global control/widget allocation, bridge constructors in the final runtime
registry, platform CDC, and full Vitis compilation require subsequent stages.
Source/native engine and fabric RTL comparisons remain separately scoped; this
catalog test does not establish whole-platform runtime correctness.

The Cospike producer uses the complete engine/channel validator shared with the
CPU-managed path. It has no CPU queue in this raw source catalog. The
optional selected source boundary keeps the surrounding circuit identity intact,
so retained original channel and clock targets still resolve after FPGA engine
binding. The production-object Cospike probe checks real Print/Cospike source
interleavings and complete Vitis driver publication, including twenty atomic
fault rejections and actual SDK compilation of both component headers. The
production control catalog also allocates the original zero-register endpoint's
two-byte region. Driver validation checks its complete MCR definition, live host
clock/reset and unique allocated Nasti route. Faults include changed endpoint
state/register metadata, clock/reset, duplicate instances and aliased controls.
Component receipts remain separate from full original Chipyard target cells.

# Original TSI widget RTL references

These compressed Verilog files instantiate two, four, or eight complete original
Scala `TSIBridgeModule` widgets. The reference recompiles `TSIBridge.scala`, its
interface, and the original `Widget`, `Lib`, and `Bridge` sources. It includes the
original countdown scheduler, both 16-word queues, sampled and pulse registers,
and AXI MCRFile. It does not replace their equations with a handwritten model.

`provenance.json` records source and compressed/uncompressed artifact hashes.
The generator is
`automation/config_matrix/reference/MultiTSIReference.scala` at the Chipyard root.
Generation uses an isolated cached Scala/Chisel build, not a full SBT assembly.
`TSIBridgeParams(None)` affects header construction only; the production targets
also exercise the actual named-memory header path.

`MultiTSIRTLTest.py` exports native production components through
`goldengate-tsi-multi-test`, lowers them with firtool, and compares their public
outputs against these references with Verilator. Cases cover 25- and 32-bit AXI
control addresses, independent held AW/W/AR requests, response backpressure,
high-address aliases, zero strobes, queue-full isolation, countdown reloads,
target resets under stalls, and host resets. Each case checks 24,000 cycles after
one warm-up edge. Invalid payloads are compared only when their valid signal is
asserted.

Run the registered test after building `goldengate-tsi-multi-test`:

```sh
ctest --test-dir BUILD --no-tests=error \
  -R '^goldengate-multi-tsi-source-rtl$' --output-on-failure
```

The focused native tests are `goldengate-tsi-multi` and
`goldengate-tsi-multi-header`. Header fixtures use real native token engines,
queues, and register banks with explicitly synthetic typed control-allocation
and memory-translation graphs. Complete generated simulator checks separately
verify actual control dispatch, response wiring, headers, and platform geometry.

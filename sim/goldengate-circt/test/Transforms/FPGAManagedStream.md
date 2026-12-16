# FPGA-managed stream controller

`materializeFPGAManagedStream` emits one complete FPGA-to-CPU stream controller
from `FPGAManagedStreamEngine.elaborateToHostCPUStream`. It includes the outgoing
synchronous FIFO, acknowledgement metadata FIFO, circular address pointer,
credits, flush state, and seven decoded MCR registers. Its AXI boundary has a
64-bit address and 512-bit data before the source engine's AXI buffers and
cross-stream arbitration. It is a component API; compiler/platform attachment,
physical ID reuse, driver constructor emission, MCRFile transport and Vitis CDC
are separate work. This API does not make Vitis a supported compile platform.

Normal mode sends up to one 4096-byte page per request. P2P mode follows
`F1ShimHasPCIMPorts` and sends one 64-byte beat per request. The outgoing queue
holds two pages. The CPU ring rounds the configured depth up to a power of two;
the metadata queue depth is the configured depth divided by page beats, without
rounding. Depth must exceed one page. The maximum rounded ring is 1 GiB, matching
the source's positive Scala `Int` arithmetic. Incoming streams are not supported
by the source engine.

## Source correctness fixes

Three failures were reproduced in source-generated RTL before fixing both the
Scala source and the native implementation:

* With a full CPU ring, a flush could enter `sendAddress` with zero writable
  beats and advertise `AWLEN=255`. Starting a request now requires positive
  writable beats.
* A configured depth of 65 beats permits a 128-beat outgoing queue, but the old
  seven-bit flush counters could not represent its full occupancy. Both counters
  now cover the greater of configured depth and outgoing queue depth.
* A stalled partial-flush AW request changed its length when another stream
  word arrived. A directed test observed length 4 changing to 5. The request
  address and beat count are now captured when leaving `idle`, and those values
  drive AW, metadata, pointer updates and credit accounting until acceptance.

Original source snapshots and failing traces are preserved under
`.local/config-matrix/fpga-managed-streams/`. The full-source flush regression
programs the actual Widget MMIO registers, fills both ring and outgoing queue,
then returns credits in two pages. Both the 128-beat and 65-beat configurations
now transfer all 256 words, receive four write responses, and assert flush done.

## Register and reset behavior

| Word | Register | Writeable |
| --- | --- | --- |
| 0 | Host physical address high | yes |
| 1 | Host physical address low | yes |
| 2 | Bytes available | no |
| 3 | Bytes consumed | yes |
| 4 | Initialization done | yes |
| 5 | Flush request | yes |
| 6 | Flush done | no |

Every register is readable. MCR write ready stays asserted, including for
read-only words; writes to read-only words assert, as in `MCRIO.bindReg`.
Register writes ignore byte strobes, also matching that implementation.
`doneInit` controls the source assertion and does not gate streaming. Normal
mode clears consumed bytes after applying their credit update; P2P retains the
source behavior of leaving CPU read/write credits unchanged.

Reset clears pointer/control state but does not initialize data RAM, FIFO
payloads, the synchronous lookahead address, physical address registers or the
captured request. Queue memory accesses continue during reset according to the
original queue implementation. Metadata queues retain non-flowing,
non-pipelined behavior, including depth one. B readiness stays asserted and B
response codes remain unused, matching the source.

## Verification boundaries

`goldengate-fpga-managed-stream` checks FIRRTL validity across ten geometries,
repeat installation and invalid geometry rejection without mutation. The RTL
comparison generator is
`.local/config-matrix/fpga-managed-streams/check-native-stream-stable.py`.
It retains the actual source-generated controller, registers, assertions and
queues while replacing only AXI arbitration/buffering and MCRFile transport at
recorded seams. Its causal AXI agent checks ordered data, burst lengths, byte
strobes, last beats, circular addresses, acknowledgements and all register
values. Directed partial flushes check AW stability while new data and MMIO
address writes arrive; randomized traffic adds stalls, credit returns and
flushes. Per-case receipts bind source RTL, seams, native FIRRTL/RTL, generator
binaries and testbench hashes. These are component checks with two-state
Verilator startup and explicit resets, not whole-platform equivalence.

The verified five-case run covers normal depths 65, 128 and 257 and P2P depths
2 and 3: 100,195 cycles, 2,304,485 comparisons, 48,697 ordered words and 9,776
acknowledged write bursts. Each normal case includes the directed partial-flush
and register-write stall sequence. Receipts are indexed by
`.local/config-matrix/fpga-managed-streams/native-component-verification.json`.
The separate full-source flush tests retain real MCRFile transport, AXI buffers
and arbitration; the per-stream comparison explicitly removes those transports.

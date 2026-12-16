# Original multi-model DDR header interface fixtures

These fixtures retain the typed control hierarchy, constructor order, per-model
bank identities, register catalogues, decoder allocation and routes inspected by
the driver header generator. Uninspected target/datapath bodies are removed.
Each projected fixture must generate a header byte identical to the verified
full original-target snapshot.

The cases are four FCFS models from QuadChannelRocket on Corigine and two
FRFCFS/LLC models from the symmetric chiplet configuration on F2. Original
Scala Widget register catalogues are retained unchanged. Annotation files keep
the original FASED constructor rows in source order. `provenance.json` binds the
full snapshot, source annotation file, projected input, generated header and
register schema to their original verification receipts.

`MultiFASEDHeaderTest.py` runs five late-model atomic rejections and a repeated
attachment rejection per fixture. It compiles and executes all generated driver
constructors in a recording C++ registry, checking every readable/writable
address against the original Scala catalogue and live control allocation.
These fixtures check interface/ABI behavior; they do not simulate the datapath.

Build `goldengate-fased-header-test`, then run CTest with
`-R '^goldengate-fased-multi-ddr-header$' --no-tests=error --output-on-failure`.
The local regeneration driver is
`.local/config-matrix/multi-fased-ddr-mmio/freeze-header-fixtures.py` at the
Chipyard root; its input full-snapshot checks must pass before projection.

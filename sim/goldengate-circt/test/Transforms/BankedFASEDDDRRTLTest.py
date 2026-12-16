#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare two complete banked DDR models to independently emitted upstream RTL."""
from pathlib import Path
import argparse
import gzip
import hashlib
import json
import os
import re
import subprocess
from MultiFASEDDDRRTLTest import testbench


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ["native-test", "rtl-emitter", "verilator", "reference", "output-dir"]:
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--size-bits", type=int, choices=[34, 36], required=True)
    args = parser.parse_args()
    out = args.output_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    inputs = [args.native_test, args.rtl_emitter, args.verilator, args.reference,
              Path(__file__), Path(__file__).with_name("MultiFASEDDDRRTLTest.py")]
    hashes = {str(p.resolve()): sha(p) for p in inputs}
    provenance = args.reference.parent / "provenance.json"
    if provenance.exists():
        record = json.loads(provenance.read_text())
        case = next(c for c in record["cases"] if c["filename"] == args.reference.name)
        assert case["size_bits"] == args.size_bits and sha(args.reference) == case["sha256"]
        root = Path(__file__).resolve().parents[6]
        for path, digest in record["sources"].items():
            assert sha(root / path) == digest, "Regenerate original banked reference: " + path
            hashes[str(root / path)] = digest
        hashes[str(provenance.resolve())] = sha(provenance)
    commands = []
    environment = dict(os.environ)
    environment["PATH"] = str(args.verilator.resolve().parent) + ":" + environment.get("PATH", "")

    def run(command, name):
        command = list(map(str, command))
        commands.append(command)
        with (out / (name + ".log")).open("w") as log:
            subprocess.run(command, stdout=log, stderr=subprocess.STDOUT,
                           check=True, env=environment)

    fixture, native, source, tb = [out / name for name in
                                  ["native.mlir", "native.sv", "source.v", "tb.sv"]]
    source.write_bytes(gzip.decompress(args.reference.read_bytes())
                       if args.reference.suffix == ".gz" else args.reference.read_bytes())
    if provenance.exists():
        assert sha(source) == case["uncompressed_sha256"]
    run([args.native_test.resolve(), "--export", fixture, 2, "frfcfs-llc",
         args.size_bits, 2], "fixture")
    run([args.rtl_emitter.resolve(), fixture, native], "emission")
    body, checked = testbench(source.read_text(), native.read_text(), 2,
                              "frfcfs-llc", args.size_bits,
                              extra_native_output_prefixes=("llc_bank_",))
    text = native.read_text()
    names = re.findall(r"^module (\w+)", text, re.M)
    text = re.sub(r"\b(" + "|".join(map(re.escape, names)) + r")\b",
                  lambda m: "Native_" + m[0], text)
    native.write_text(text)
    tb.write_text(body.replace("MultiFASEDDDRNative nativeDUT",
                               "Native_MultiFASEDDDRNative nativeDUT"))
    run([args.verilator.resolve(), "--binary", "--timing", "--assert",
         "-Wno-fatal", "-j", 2, "--top-module", "tb", "--Mdir",
         out / "obj", source, native, tb], "build")
    executable = out / "obj/Vtb"
    executable_hash = sha(executable)
    run([executable], "run")
    coverage = json.loads(re.search(r"^\{.*\}$", (out / "run.log").read_text(), re.M)[0])
    assert sha(executable) == executable_hash
    assert all(sha(p) == digest for p, digest in hashes.items())
    proof = dict(
        passed=True, models=2, banks_per_model=2, size_bits=args.size_bits,
        source_outputs_checked=checked, coverage=coverage, commands=commands,
        input_sha256=hashes, simulation_executable_before_sha256=executable_hash,
        artifacts={str(p): sha(p) for p in
                   [fixture, native, source, tb, executable, out / "run.log"]},
        scope="Complete upstream banked LLC, FRFCFS controller, monitor and releaser "
              "versus native attached dependency clusters with different AXI geometries "
              "and independent clocks, stalls, resets and causal completion ledgers. "
              "Reference compilation provenance is recorded separately.")
    (out / "verification.json").write_text(json.dumps(proof, indent=2) + "\n")
    print(json.dumps(coverage), flush=True)


if __name__ == "__main__":
    main()

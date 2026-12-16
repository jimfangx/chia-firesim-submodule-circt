#!/usr/bin/env python3
# See LICENSE for license details.
"""Compare the complete native host-ID-reuse crossbar to original AXI4 RTL."""
from pathlib import Path
import argparse
import gzip
import hashlib
import json
import os
import re
import subprocess
import HostMemoryCrossbarRTLTest as base
import MultiFASEDXbarRTLTest as multi


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def legal(fields, case):
    sizes = [1] + [1 << n for n in case["id_bits"]]
    starts = [sum(s for j, s in enumerate(sizes) if s > size or (s == size and j > i))
              for i, size in enumerate(sizes)]
    domains = 1 << case["indexed_id_bits"]
    depths = [0] * domains
    for i, (start, size) in enumerate(zip(starts, sizes)):
        for original in range(start, start + size):
            domain = original % domains
            depths[domain] = (case["cap"] if i == 0 else
                              min(case["cap"], depths[domain] + case["flights"][i - 1]))
    body = multi.legal(fields, len(case["id_bits"]), case["channels"],
                       target_id_bits=case["id_bits"], target_flights=case["flights"])
    body = body.replace("Ref_MultiFASEDXbarReference", "Ref_HostIDReuseReference")
    body = body.replace("localparam NS=", f"localparam CB={case['address_bits']};localparam NS=")
    body = body.replace("<<34", "<<CB").replace(">>34", ">>CB").replace("34'", "CB'")

    def replace(old, new, count=1):
        nonlocal body
        assert body.count(old) == count, (old, body.count(old), count)
        body = body.replace(old, new)

    # Embed the original global ID in an ordinary address field. The independent
    # memory ledger can then identify requests despite their aliased wire IDs.
    # The slave's response ID remains the actual indexed ID.
    replace("aa[i]=(64'(destination)<<CB)|(64'(aseq[i])<<6);",
            "aa[i]=(64'(destination)<<CB)|(64'(aseq[i])<<6)|(64'(bases[i]|aid[i])<<24);")
    replace("ra[i]=(64'(destination)<<CB)|(64'(rseq[i])<<6);",
            "ra[i]=(64'(destination)<<CB)|(64'(rseq[i])<<6)|(64'(bases[i]|rid[i])<<24);")
    mask = (1 << case["indexed_id_bits"]) - 1
    alias_step = 1 << case["indexed_id_bits"]
    replace("candidate=(i==0 || cycle<96)?0:((rnd()&1)?sizes[i]-1:0);",
            f"candidate=i==0?0:(cycle<512?((sizes[i]>{alias_step}&&(rnd()&1))?{alias_step}:0):rnd()%sizes[i]);", 2)
    replace("destination=cycle<96?i%CH:rnd()%CH;", "destination=cycle<512?0:rnd()%CH;", 2)
    for ch in range(case["channels"]):
        for channel in ["ar", "aw"]:
            replace(f"src=source(r_mem_{ch}_{channel}_bits_id);lid=r_mem_{ch}_{channel}_bits_id-bases[src];",
                    f"src=int'(r_mem_{ch}_{channel}_bits_qos);"
                    f"if(src<0||src>=NS)$fatal(1,\"bad source QoS\");"
                    f"lid=int'(r_mem_{ch}_{channel}_bits_addr>>24)-bases[src];"
                    f"if(lid<0||lid>=sizes[src]||r_mem_{ch}_{channel}_bits_id!=((bases[src]|lid)&{mask}))"
                    f"$fatal(1,\"wrong indexed host ID\");")
        replace(f"marid[{ch}][mrt[{ch}]]=r_mem_{ch}_ar_bits_id;",
                f"marid[{ch}][mrt[{ch}]]=bases[src]|lid;")
        replace(f"mawid[{ch}][mwt[{ch}]]=r_mem_{ch}_aw_bits_id;",
                f"mawid[{ch}][mwt[{ch}]]=bases[src]|lid;")
        replace(f"mem_{ch}_r_bits_id=marid[{ch}][mrh[{ch}]];",
                f"mem_{ch}_r_bits_id=marid[{ch}][mrh[{ch}]]&{mask};")
        replace(f"mem_{ch}_b_bits_id=mawid[{ch}][mwh[{ch}]];",
                f"mem_{ch}_b_bits_id=mawid[{ch}][mwh[{ch}]]&{mask};")
    replace("int'(ea[src][lid][head] & ((64'h1<<CB)-1))>>6",
            "int'(ea[src][lid][head] & ((64'h1<<24)-1))>>6", case["channels"])
    replace("int candidate,destination,src,lid,head,stalls,capread,capwrite,comparisons,reset_pending;",
            "int candidate,destination,src,lid,head,stalls,capread,capwrite,comparisons,reset_pending;"
            "int read_reorders,write_reorders,off,pos,saved_id,saved_len,saved_seq;"
            "longint unsigned saved_addr;bit allowed;bit rhold[CH],bhold[CH];"
            f"localparam DOMAINS={domains};"
            "int capacities[DOMAINS]='{" + ",".join(map(str, depths)) + "};"
            "int host_reads[CH][DOMAINS],host_writes[CH][DOMAINS];int read_cap_hits,write_cap_hits;")
    replace("mrh[ch]=0;mrt[ch]=0;mrc[ch]=0;mrb[ch]=0;outar[ch]=0;outaw[ch]=0;",
            "mrh[ch]=0;mrt[ch]=0;mrc[ch]=0;mrb[ch]=0;outar[ch]=0;outaw[ch]=0;"
            "rhold[ch]=0;bhold[ch]=0;"
            "for(int id=0;id<DOMAINS;id++)begin host_reads[ch][id]=0;host_writes[ch][id]=0;end")
    # Reorder complete transactions between mapped IDs while preserving FIFO
    # order within each ID. Rotate, rather than swap, so the other IDs retain
    # their order. A response remains stable once presented or during a burst.
    for ch in range(case["channels"]):
        prefix = f"""
 if(!reset&&!rhold[{ch}]&&mrc[{ch}]>0&&cycle>=512&&(cycle%64>=16||cycle>=62000))begin
  off=rnd()%mrc[{ch}];pos=(mrh[{ch}]+off)%Q;allowed=1;
  for(int earlier=0;earlier<off;earlier++)
   if((marid[{ch}][(mrh[{ch}]+earlier)%Q]&{mask})==(marid[{ch}][pos]&{mask}))allowed=0;
  if(allowed&&off>0)begin
   saved_id=marid[{ch}][pos];saved_len=marlen[{ch}][pos];saved_addr=maraddr[{ch}][pos];
   for(int shift=off;shift>0;shift--)begin
    marid[{ch}][(mrh[{ch}]+shift)%Q]=marid[{ch}][(mrh[{ch}]+shift-1)%Q];
    marlen[{ch}][(mrh[{ch}]+shift)%Q]=marlen[{ch}][(mrh[{ch}]+shift-1)%Q];
    maraddr[{ch}][(mrh[{ch}]+shift)%Q]=maraddr[{ch}][(mrh[{ch}]+shift-1)%Q];
   end
   marid[{ch}][mrh[{ch}]]=saved_id;marlen[{ch}][mrh[{ch}]]=saved_len;
   maraddr[{ch}][mrh[{ch}]]=saved_addr;read_reorders++;
  end
  rhold[{ch}]=1;
 end
 if(!reset&&!bhold[{ch}]&&wdone[{ch}]>0&&cycle>=512&&(cycle%64>=32||cycle>=62000))begin
  off=rnd()%wdone[{ch}];pos=(mwh[{ch}]+off)%Q;allowed=1;
  for(int earlier=0;earlier<off;earlier++)
   if((mawid[{ch}][(mwh[{ch}]+earlier)%Q]&{mask})==(mawid[{ch}][pos]&{mask}))allowed=0;
  if(allowed&&off>0)begin
   saved_id=mawid[{ch}][pos];saved_len=mawlen[{ch}][pos];saved_seq=mawseq[{ch}][pos];
   for(int shift=off;shift>0;shift--)begin
    mawid[{ch}][(mwh[{ch}]+shift)%Q]=mawid[{ch}][(mwh[{ch}]+shift-1)%Q];
    mawlen[{ch}][(mwh[{ch}]+shift)%Q]=mawlen[{ch}][(mwh[{ch}]+shift-1)%Q];
    mawseq[{ch}][(mwh[{ch}]+shift)%Q]=mawseq[{ch}][(mwh[{ch}]+shift-1)%Q];
   end
   mawid[{ch}][mwh[{ch}]]=saved_id;mawlen[{ch}][mwh[{ch}]]=saved_len;
   mawseq[{ch}][mwh[{ch}]]=saved_seq;write_reorders++;
  end
  bhold[{ch}]=1;
 end
"""
        replace(f"mem_{ch}_ar_ready=mrc", prefix + f"mem_{ch}_ar_ready=mrc")
        replace(f"if(mem_{ch}_r_bits_last)begin mrh[{ch}]=",
                f"if(mem_{ch}_r_bits_last)begin host_reads[{ch}][mem_{ch}_r_bits_id]--;rhold[{ch}]=0;mrh[{ch}]=")
        replace(f"if(mem_{ch}_b_valid && r_mem_{ch}_b_ready)begin\n   mwh[{ch}]=",
                f"if(mem_{ch}_b_valid && r_mem_{ch}_b_ready)begin\n   host_writes[{ch}][mem_{ch}_b_bits_id]--;bhold[{ch}]=0;mwh[{ch}]=")
        replace(f"if(r_mem_{ch}_ar_valid && mem_{ch}_ar_ready)begin",
                f"if(r_mem_{ch}_ar_valid && mem_{ch}_ar_ready)begin host_reads[{ch}][r_mem_{ch}_ar_bits_id]++;")
        replace(f"if(r_mem_{ch}_aw_valid && mem_{ch}_aw_ready)begin",
                f"if(r_mem_{ch}_aw_valid && mem_{ch}_aw_ready)begin host_writes[{ch}][r_mem_{ch}_aw_bits_id]++;")
    coverage = '$display("ID reuse independent reorder coverage read=%0d write=%0d",read_reorders,write_reorders);'
    if mask:
        coverage += 'if(read_reorders<10||write_reorders<10)$fatal(1,"independent mapped-ID reordering unexercised");'
    replace('$finish;end', coverage + '$finish;end')
    for ch in range(case["channels"]):
        replace(f"mem_{ch}_r_valid=mrc[{ch}]>0;", f"mem_{ch}_r_valid=rhold[{ch}];")
        replace(f"mem_{ch}_b_valid=wdone[{ch}]>0;", f"mem_{ch}_b_valid=bhold[{ch}];")
    replace('if(CH>1 && (capread<10 || capwrite<10))$fatal(1,"LoadMem cap7 unexercised");',
            'if(read_cap_hits<100||write_cap_hits<100)$fatal(1,"configured per-ID flight caps unexercised");'
            '$display("ID reuse cap coverage read=%0d write=%0d",read_cap_hits,write_cap_hits);')
    replace("end\n#1;clock=1;", """
 for(int ch=0;ch<CH;ch++)for(int id=0;id<DOMAINS;id++)begin
  if(host_reads[ch][id]<0||host_reads[ch][id]>capacities[id]||
     host_writes[ch][id]<0||host_writes[ch][id]>capacities[id])$fatal(1,"physical per-ID flight cap violated");
  if(capacities[id]>0&&host_reads[ch][id]==capacities[id])read_cap_hits++;
  if(capacities[id]>0&&host_writes[ch][id]==capacities[id])write_cap_hits++;
 end
end
#1;clock=1;""")
    return body


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ["native-test", "firtool", "verilator", "output-dir"]:
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--reference-dir", type=Path,
                        default=Path(__file__).with_name("Inputs") / "HostIDReuse")
    parser.add_argument("--case", required=True)
    args = parser.parse_args()
    provenance = args.reference_dir / "provenance.json"
    record = json.loads(provenance.read_text()) if provenance.exists() else None
    cases = record["cases"] if record else json.loads((args.reference_dir / "reference-runs.json").read_text())
    case = next(c for c in cases if c["label"] == args.case)
    assert case["returncode"] == 0
    out = args.output_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    reference = (args.reference_dir / case["filename"] if record else
                 args.reference_dir / "reference" / args.case / "HostIDReuseReference.v")
    inputs = [args.native_test, args.firtool, args.verilator, reference,
              Path(__file__), Path(base.__file__), Path(multi.__file__)]
    hashes = {str(p.resolve()): sha(p) for p in inputs}
    if record:
        assert sha(reference) == case["sha256"]
        root = Path(__file__).resolve().parents[6]
        for path, digest in record["sources"].items():
            assert sha(root / path) == digest, "Regenerate original ID-reuse reference: " + path
            hashes[str(root / path)] = digest
        for path, digest in record["source_units"].items():
            assert sha(args.reference_dir / path) == digest
            hashes[str((args.reference_dir / path).resolve())] = digest
        hashes[str(provenance.resolve())] = sha(provenance)
    commands = []
    env = dict(os.environ)
    env["PATH"] = str(args.verilator.resolve().parent) + ":" + env.get("PATH", "")

    def run(command, label):
        command = list(map(str, command))
        commands.append(command)
        with (out / (label + ".log")).open("w") as log:
            subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True, env=env)

    ir, sv, source, tb = [out / name for name in ["native.mlir", "native.sv", "reference.sv", "tb.sv"]]
    run([args.native_test.resolve(), "--reuse-targets", ir, case["channels"], case["address_bits"],
         case["physical_id_bits"], case["indexed_id_bits"], case["cap"],
         ",".join(map(str, case["id_bits"])), ",".join(map(str, case["flights"]))], "export")
    run([args.firtool.resolve(), "--format=mlir", ir, "--disable-all-randomization",
         "--strip-debug-info", "-o", sv], "lowering")
    payload = gzip.decompress(reference.read_bytes()) if reference.suffix == ".gz" else reference.read_bytes()
    if record:
        assert hashlib.sha256(payload).hexdigest() == case["uncompressed_sha256"]
    text = payload.decode()
    modules = re.findall(r"^module\s+(\w+)", text, re.M)
    text = re.sub(r"\b(?:" + "|".join(map(re.escape, modules)) + r")\b",
                  lambda m: "Ref_" + m[0], text)
    source.write_text(text)
    clean = lambda s: re.sub(r"//[^\n]*", "", s)
    native_ports = base.ports(base.module(clean(sv.read_text()), "GGHostMemoryCrossbar"))
    source_ports = base.ports(base.module(clean(text), "Ref_HostIDReuseReference"))
    assert native_ports == source_ports, "original/native public ports differ"
    tb.write_text(legal(native_ports, case))
    run([args.verilator.resolve(), "--binary", "--timing", "--assert", "-Wno-fatal", "-j", 2,
         "--top-module", "tb", "--Mdir", out / "obj", sv, source, tb], "build")
    executable = out / "obj/Vtb"
    before = sha(executable)
    run([executable], "run")
    stdout = (out / "run.log").read_text()
    assert "PASS legal" in stdout and sha(executable) == before
    assert all(sha(p) == digest for p, digest in hashes.items())
    proof = dict(passed=True, case=case, simulation_cycles=64000, comparison_cycles=63998,
                 commands=commands, input_sha256=hashes,
                 simulation_executable_before_sha256=before, stdout=stdout,
                 artifacts={str(p): sha(p) for p in [ir, sv, source, tb, executable, out / "run.log"]},
                 scope="Original buffer/indexer/yanker/buffer chain and native complete host crossbar. "
                       "All public outputs compare outside synchronous reset; causal ledgers check "
                       "indexed/restored IDs, addresses, control, AW/W data pairing, responses and drain.")
    (out / "verification.json").write_text(json.dumps(proof, indent=2) + "\n")
    print(stdout, flush=True)


if __name__ == "__main__":
    main()

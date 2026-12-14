import csv
import hashlib
import json
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SIM = ROOT / "simulator/mpact-riscv/bazel-bin/riscv/rv32g_sim"

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def save_json(path, value):
    path.write_text(json.dumps(value, indent=2) + "\n")

def execute(command, folder, label):
    save_json(folder / f"{label}-command.json", command)
    with (folder / f"{label}.log").open("w") as log:
        result = subprocess.run(
            command, cwd=ROOT, stdout=log,
            stderr=subprocess.STDOUT, timeout=180
        )
    if result.returncode:
        raise RuntimeError(
            f"{label} failed: {folder / (label + '.log')}"
        )
    return (folder / f"{label}.log").read_text()

out = ROOT / sys.argv[1]
out.mkdir(parents=True, exist_ok=False)

sources = [
    "runtime/manager.c",
    "runtime/entry.S",
    "preprocessing/build_runtime.py",
    "simulator/patches/0006-chaining-timing.patch",
    "preprocessing/run_chaining_sweep.py",
]
save_json(out / "versions.json", {
    "git_commit": subprocess.check_output(
        ["git", "rev-parse", "HEAD"], cwd=ROOT, text=True
    ).strip(),
    "source_sha256": {p: sha(ROOT / p) for p in sources},
    "simulator_sha256": sha(SIM),
    "input_sha256": {
        b: sha(ROOT / f"benchmarks/{b}.elf")
        for b in ("fib", "fsm", "matmul", "qsort")
    },
    "timing_assumptions": {"first": 20, "beat": 1, "sram": 1},
})
(out / "working-tree.patch").write_text(
    subprocess.check_output(["git", "diff", "HEAD"], cwd=ROOT, text=True)
)

keys = [
    "native_instructions", "native_cycles",
    "manager_fetches", "slot_fetches",
    "backing_words", "backing_bursts",
    "copy_word_stores", "chain_word_stores",
    "slot_word_stores", "estimated_cycles",
]
fields = ["benchmark", "capacity", "chain", "case", *keys]
count = 0

with (out / "summary.csv").open("w", newline="") as file:
    writer = csv.DictWriter(file, fieldnames=fields)
    writer.writeheader()

    for bench in ("fib", "fsm", "matmul", "qsort"):
        for capacity in (1, 2, 8):
            for chain in ("off", "on"):
                name = f"{bench}-{capacity}-{chain}"
                folder = out / name
                folder.mkdir()
                build = folder / "build"

                execute([
                    sys.executable,
                    str(ROOT / "preprocessing/build_runtime.py"),
                    str(ROOT / f"benchmarks/{bench}.elf"),
                    "--out", str(build),
                    "--capacity", str(capacity),
                    "--chain", chain,
                ], folder, "build")

                manifest = json.loads(
                    (build / "manifest.json").read_text()
                )
                begin = manifest["text_base"]
                end = begin + manifest["text_size"]
                log = execute([
                    str(SIM), "--exit_on_tohost",
                    "--fetch_timing=software",
                    "--timing_first=20",
                    "--timing_beat=1",
                    "--timing_sram=1",
                    f"--timing_text_begin={begin}",
                    f"--timing_text_end={end}",
                    f"--output_dir={folder}",
                    str(build / "runtime.elf"),
                ], folder, "run")

                d = json.loads(
                    (folder / "runtime.timing.json").read_text()
                )
                if not any(line.strip() == "PASS" for line in log.splitlines()):
                    raise RuntimeError(f"{name}: missing PASS")
                if not d["valid"] or d["violations"] != 0:
                    raise RuntimeError(f"{name}: invalid timing")
                if d["fetches"] != d["native_instructions"]:
                    raise RuntimeError(f"{name}: fetch mismatch")
                if d["backing_words"] != d["copy_word_stores"]:
                    raise RuntimeError(f"{name}: copy mismatch")
                if d["slot_word_stores"] != (
                    d["copy_word_stores"] + d["chain_word_stores"]
                ):
                    raise RuntimeError(f"{name}: store mismatch")
                if chain == "off" and d["chain_word_stores"] != 0:
                    raise RuntimeError(f"{name}: unexpected chain writes")

                writer.writerow({
                    "benchmark": bench, "capacity": capacity,
                    "chain": chain, "case": name,
                    **{k: d[k] for k in keys},
                })
                file.flush()
                count += 1
                print(
                    f"{name}: PASS, "
                    f"instructions={d['native_instructions']}, "
                    f"estimated_cycles={d['estimated_cycles']}",
                    flush=True
                )

print(f"Completed {count} cases. Results: {out / 'summary.csv'}")

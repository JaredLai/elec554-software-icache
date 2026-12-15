# Software-managed instruction cache (RV32 prototype)

Post-link RV32IM ELF preprocessing with a resident FIFO runtime on Google's
MPACT-RiscV. The runtime copies real instructions into SRAM slots. Optional
**direct chaining** patches eligible exits to jump between resident blocks,
bypassing the manager; indirect jumps and returns still trap.

Four workloads pass with chaining off/on at capacities 1, 2 and 8. At eight slots,
chaining reduces estimated cycles by 2.54x for fib and 2.23x for matmul, but makes
fsm about 3.1% slower and qsort 2.31x slower. These are matched software-runtime
comparisons at declared latencies, not hardware speedups or universal benefits.

## Layout
- `preprocessing/`: ELF transformer, runtime packager, experiment runners and tests.
- `runtime/`: resident FIFO loader, trap entry and direct-link maintenance.
- `simulator/`: pinned upstream, compatibility/coherence/access-accounting patches.
- `benchmarks/`: deterministic fib, fsm, matmul and qsort workloads.
- `results/reference/runtime/`: older executable-checkpoint reference.
- `results/reference/fetch-timing/`: unchained native/access counts and 640 analytical scenarios.
- `results/reference/chaining/`: 24 matched off/on records and reproduction/hashes.
- `results/raw/`: full local ignored runtime/chaining captures, not current tracked files.
- `report/`: six-page IEEE source/PDF with all-capacity chaining and four-way comparisons;
  compiled directly with pdfLaTeX or VS Code.
- `docs/`, `plans/`: methodology, append-only history, audit and checkpoint status.

## Setup (Ubuntu Linux / Windows WSL Ubuntu)

Install `git`, `curl`, `build-essential`, `openjdk-21-jre`, `python3`,
`gcc-riscv64-unknown-elf` and `binutils-riscv64-unknown-elf`. Install Bazelisk as
`bazel` on PATH. Python tools use the standard library; no pip packages needed.

From a fresh clone and fresh ignored simulator checkout:

```sh
git clone https://github.com/JaredLai/elec554-software-icache.git
cd elec554-software-icache
bash simulator/bootstrap.sh
bash benchmarks/build.sh
python3 -m unittest discover -s preprocessing/tests -v
python3 preprocessing/build_runtime.py benchmarks/fib.elf \
  --out /tmp/fib-chained --capacity 8 --chain on
simulator/mpact-riscv/bazel-bin/riscv/rv32g_sim --exit_on_tohost \
  --fetch_timing=software --output_dir=/tmp/fib-chained /tmp/fib-chained/runtime.elf
```

Choose a new output directory. `--chain off` is the default. Set `RISCV_GCC` to
an absolute GCC path if it is not on PATH; this is required for the chaining
unit test's tool detection when using only a local `.tools` compiler.

**Existing simulator installations:** `0006` changes files introduced/modified by
`0005`. The bootstrap script's per-patch already-applied checks can therefore fail
when rerun on a checkout with the complete stack installed. Use a fresh nested
checkout for upgrades/reproduction; preserve an old checkout outside the project
before rerunning bootstrap. Do not reset local edits blindly. See `simulator/README.md`.

## Reproduce experiments

```sh
# Unchained execution controls (older runner expects the local .tools compiler).
python3 preprocessing/run_runtime.py --out results/raw/runtime-NEW-ID
# Unchained vs uncached/hardware model: 40 runs, 640 analytical repricings.
python3 preprocessing/run_fetch_study.py --out results/raw/runtime-fetch-NEW-ID
# Matched chaining off/on: 24 actual runs; positional output argument.
python3 preprocessing/run_chaining_sweep.py results/raw/chaining-NEW-ID
```

- The full test suite contains 15 tests; the chaining test executes 24 subcases.
  Missing tools may cause skips, which are not successful verification.
- Chaining's 24 reference records and timing JSON were independently reproduced
  exactly on the development host. Runtime allocated sections matched; ELF files
  and simulator hashes were not bit-identical. This was not a fresh-install or
  cross-platform validation. See `results/reference/chaining/README.md`.
- Native `.proto` counters remain separate from `.timing.json` estimates.
  Estimates assume blocking accesses and a sequential external-word buffer;
  `simulator/TIMING.md` states equations, footprint budgets and limits.
- The indexed manager uses a block-to-slot map, exact-entry binary search and
  per-target incoming-link lists. The 24-case reference measures a scan-based
  baseline; the five-case indexed comparison is documented in `runtime/README.md`.
  Flush replacement, indirect chaining, general
  interrupts and complete manager diagnostic export remain unsupported.

Compact summaries and provenance are tracked; raw images/binaries/maps/logs stay
local and ignored. Earlier raw capture commits remain in Git history because
PR #1 was merged normally; the current tree is clean of those artifacts.
Historical documentation in `docs/project-log.md` is not a claim that all planned
features are complete. The report must not be read as measured hardware timing,
energy savings or reproduction of the original paper's near-hardware-cache result.

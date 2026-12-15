# Executable RV32 instruction caching — approved scope and status

## Architectural scope

Adapt Miller/Agarwal, *Software-based Instruction Caching for Embedded Processors*
(ASPLOS 2006, §§2.1–2.3), using a **post-link RV32 ELF** rather than the original
pre-link object rewriting. The deviation is intentional and must be disclosed.
Unsupported opcodes, references and layouts fail rather than silently corrupt code.

Pinned MPACT-RiscV on Linux/WSL executes real transformed instructions copied from
external backing images into 32-byte SRAM slots. A resident RV32 runtime handles
FIFO loading, virtual targets/returns, traps and optional direct chaining.
Instruction coherence uses real `fence.i` with retirement-safe decoded-cache
invalidation. Estimates are separate additive accounting, not hardware timings.

## Checkpoints and evidence

- [x] Offline restricted ELF reader/CFG/block images, destinations/source maps,
  pad/split counts and tiny fixture/benchmark rejection tests. Four programs yield
  fib 14 / FSM 20 / matmul 20 / qsort 30 static images. Initialized data retain VMAs;
  absolute FSM pointers become leaders. Limits: `preprocessing/README.md`.
- [ ] **Resident execution substantially implemented; detailed tracing still open.**
  Actual copying/trap dispatch/virtual returns/GPR preservation work at capacities
  1/2/8. Dynamic fetch-region, retirement and copy/store invariants are checked.
  Older 16-case controls and 40-case timing references remain distinct. Detailed
  block-entry/exit/generation traces and full diagnostic export are not complete.
- [ ] **Direct chaining and FIFO unlinking implemented; full gate still open.**
  Direct `jal x0` exit patching, source-survival checking, incoming EBREAK
  restoration and `fence.i` on each patch are implemented. The indexed manager
  uses a block-to-slot map, exact-entry binary search and per-target incoming-link
  lists; native graph/index tests cover four capacities. All 24 scan-based
  baseline FIFO off/on cases pass and reproduce numerically. Flush policy and
  focused exhaustive stale-chain/branch/return/
  same-slot tests remain incomplete; do not mark this broader gate finished.
- [ ] **Matched study/report partially complete.** 40 unchained timing cases and
  640 analytical latency scenarios; 24 matched FIFO chaining cases at L=20/B=S=1.
  Chaining helps fib/matmul at eight slots but loses on fsm/qsort and every one-/
  two-slot pair. The six-page report/diagram includes a complete benchmark ×
  capacity × off/on baseline table, a four-way control table and a separate
  five-case indexed-manager comparison. The
  full chained/unchained × FIFO/flush matrix, current fresh-clone/WSL validation
  and calibrated hardware comparison are not complete.

## Current implementation and reference files

- `preprocessing/rewrite_rv32.py`, `build_runtime.py`, `run_fetch_study.py`,
  `run_chaining_sweep.py`, and fixture/execution tests.
- `runtime/manager.c` and `runtime/entry.S`: resident copying/traps and links.
- `simulator/patches/0004-*`, `0005-*`, `0006-*`: coherence, observed accesses,
  copy-vs-link store classification. Clean patch application works; the existing
  bootstrap per-patch rerun checks can fail after overlapping patches are applied.
- `results/reference/runtime/`: historical checkpoint native counts.
- `results/reference/fetch-timing/`: unchained access counts/estimates and versions.
- `results/reference/chaining/`: 24 matched counts, original/reproduction source
  metadata and ELF/allocated-section hashes identifying scan-based capture code.
  These source hashes do not describe the indexed manager.
- `report/main.tex`/`main.pdf`: six-page implementation/results report,
  with explicit remaining validation and optimization gates.

The original paper achieved under 10% hardware-cache overhead on five of nine
benchmarks using optimized runtime bypass. Our measured chain benefits/regressions
are conditional software-vs-software comparisons, not that near-parity result.
The paper's FIFO chain-creation bookkeeping discussion is not a universal eviction
penalty for either the scan-based baseline or the indexed/list-based manager.

## Retention and publication

Track scripts, compact reference summaries/source/tool hashes and report. Keep new
full ELFs/images/maps/logs/protos local and ignored without overwriting captures.
PR #1 was normally merged, so historical raw-artifact commits remain in Git even
though the current tree has no raw files. Do not rewrite history silently.

Each claimed checkpoint requires execution evidence, reproducible commands and a
project-log entry. Maintain the append-only log and distinguish the original
agent capture, independent rerun and fresh-environment validation. The latter has
not yet been completed. Do not invent energy, area, instruction-cache hit-rate or
pipeline measurements from aggregate instruction counters.

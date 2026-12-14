# Fetch-latency sensitivity reference

All software rows in this capture have **chaining off**. The merged optional
chaining implementation has separate matched data under `../chaining/`; do not
reinterpret the estimates below as chained performance.

Compact results from local ignored capture
`results/raw/runtime-fetch-reference-20261214/`:

- `access-counts.csv`: **40 actual PASS executions** with valid region checks,
  native instruction/cycle counts and dynamic fetch/transfer counters.
- `sensitivity.csv`: **640 analytical repricings**, not 640 actual executions.
- `artifact-hashes.csv`: ELF hashes and exit statuses for all 40 executions.
- `versions.json`: capture-time simulator/tool/source hashes and assumptions.
  Its Git HEAD is the base commit while these changes were being implemented;
  source hashes identify the capture, not that base commit alone.

Reproduce with `python3 preprocessing/run_fetch_study.py --out
results/raw/runtime-fetch-NEW-ID`. Full generated ELFs, maps, logs and protos stay
local and ignored. Equations/limits and compiler selection are documented in
`simulator/TIMING.md`.

## Example: eight slots, external first word 100 cycles

Assumptions: one-cycle SRAM, one-cycle buffered sequential words, 32-byte lines,
cold direct-mapped hardware cache. Counts below are **estimated total cycles**.
The software cache has 256 evictable bytes **plus** the listed resident footprint.

| Workload | Uncached original | Software | Hardware, 256 data bytes | Software speedup vs uncached | Resident bytes |
|---|---:|---:|---:|---:|---:|
| fib | 3,909,400 | 1,704,512 | 39,843 | 2.29x | 11,576 |
| fsm | 225,800 | 135,536 | 3,435 | 1.67x | 12,568 |
| matmul | 74,400 | 38,285 | 1,814 | 1.94x | 12,568 |
| qsort | 201,600 | 163,509 | 7,901 | 1.23x | 14,216 |

At a 20-cycle first-word latency with the same other assumptions, all these
software configurations are slower than uncached execution. With eight slots,
break-even first-word latencies are approximately 43.58, 58.08, 50.19 and 76.73
cycles for fib/fsm/matmul/qsort. This follows from the recorded native counts and
block-copy transactions; it is not measured hardware behavior.

The model also includes hardware data caches fitting within the software
resident-plus-slot byte allocation (8 KiB in these cases). Hardware tag/control
storage and physical area are not counted, so this is a budget sensitivity check,
not an equal-area comparison. Software remains much slower than the hardware
model in the example above, even when hardware gets only equal slot capacity.

Moving backing images into an external section and requiring volatile loads
changed native manager instruction counts. Do not mix these records with the
older `results/reference/runtime/` executable-checkpoint results. Those historical
records remain unchanged. Native `.proto` counters are never replaced by timing
estimates; no pipeline, energy, interrupt or full hardware-equivalence claim is
made. Runtime hits/evictions are still not separately exported: these new counters
measure actual fetch regions and block-copy traffic, not all manager diagnostics.

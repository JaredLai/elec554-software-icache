# Matched direct-chaining reference

Four deterministic workloads × capacities 1/2/8 × chaining off/on: **24 actual
PASS executions**, not analytical repricing. Assumptions: external first word
L=20 cycles, sequential buffered words B=1, SRAM S=1. Native counters are separate
from theoretical estimated cycles; there is no hardware timing or energy claim.

## Tracked files

- `summary.csv`: native execution, manager/slot fetches, copy/patch stores and estimates.
- `versions.json`: original capture's source/input/simulator hashes.
- `reproduction-versions.json`: rerun provenance before the compact-artifact cleanup.
- `artifact-hashes.csv`: original/rebuilt ELF hashes, matching allocated-section
  digests and GCC version for every case.

Capture-time Git IDs are not renamed to the merge commit. Source hashes and
inputs identify the experiments; later documentation/retention changes are not
new measurements. `chain_word_stores` includes link installation **and** restoring
old exits to traps, not successful chain traversals.

## Eight-slot comparison

| Workload | Off estimated cycles | On estimated cycles | Off/on ratio |
|---|---:|---:|---:|
| fib | 1,703,472 | 669,982 | 2.54x |
| fsm | 127,136 | 131,040 | 0.97x |
| matmul | 36,765 | 16,506 | 2.23x |
| qsort | 133,189 | 307,571 | 0.43x |

Ratios above one favor chaining. Fsm is about 3.1% slower with chaining and qsort
2.31x slower. Every one-/two-slot pairing also loses in this capture. Transfer
counts and slot fetch counts match between modes: the change is manager/link
maintenance work, not fewer block copies. The full all-slot/all-exit invalidation
scan can be expensive even when no useful link survives. This is not the paper's
optimized FIFO bookkeeping or a new measured comparison with hardware caching.

## Reproduce

Use a fresh pinned simulator checkout with all patches through 0006; see
`simulator/README.md` for the bootstrap rerun limitation. Build benchmarks, then:

```sh
python3 preprocessing/run_chaining_sweep.py results/raw/chaining-NEW-ID
```

The output directory is positional and must not exist. If using only a local
compiler, set `RISCV_GCC` to its absolute path for both benchmark build and sweep.
The runner captures commands, statuses, compiler/source/input hashes, generated
images/maps/ELFs, native `.proto` and `.timing.json`. Full captures are ignored;
retain compact new references only after validation, never overwrite old evidence.

## Reproduction evidence and limits

An independent rerun on the existing development host rebuilt the simulator and
executed all 24 cases. Every summary field and complete timing JSON matched the
original. Both standalone timing C++ tests passed; the merged suite now passes
14 methods, including 24 off/on executions in the chaining method.

This is numerical/functional reproduction, not a bit-for-bit build guarantee or
fresh-environment/cross-platform proof. All runtime ELF whole-file hashes and the
simulator binary hash differed. Nevertheless, all 24 runtime pairs matched in
allocated-section addresses/types/flags/sizes/alignment and byte content. Six
ordinary load-image fingerprints matched; in the other eighteen the difference
was embedded ELF program-header metadata for the empty slot segment's file offset,
not emitted instructions or initialized application data.

For `allocated_sections_sha256`, SHA256 receives each SHF_ALLOC section in table
order: name plus NUL, five little-endian uint32 values (type, flags, VMA, size,
alignment), then contents unless NOBITS. It excludes headers and symbol tables.

Full local captures `results/raw/chaining-study-01/` and
`results/raw/runtime-chaining-repro-20261214/` remain untouched and ignored. PR #1
was merged normally, so its earlier raw-artifact commits remain reachable in Git
history even though no raw files are tracked in the current tree. No history
rewrite or secure deletion is implied by the cleanup.

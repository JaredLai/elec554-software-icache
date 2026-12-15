# Executable-runtime methodology

## Implementation and comparisons

The post-link RV32IM rewriter emits eight-word chunks, virtual links and exit
metadata. The resident FIFO runtime copies words into SRAM, fences, and executes
them. Unchained exits trap through a GPR-preserving dispatcher. Optional direct
chaining patches a resident direct exit to `jal x0`; indirect targets/returns still
trap. The indexed manager uses per-target incoming-link lists, a block-to-slot
map and exact-entry binary search. Reference off/on measurements use a scan-based
baseline with full slot/exit scans. A separate five-case comparison evaluates the
combined indexing/list changes; its baseline reads the generated entry index
linearly, and its counts are distinct from the off/on capture.

Three reference sets must be kept distinct:

| Reference | Scope | Interpretation |
|---|---|---|
| `results/reference/runtime/` | Older executable checkpoint: 12 software cases + 4 originals | Historical native counts; before separate volatile backing layout |
| `results/reference/fetch-timing/` | 40 actual unchained/uncached/hardware-model runs; 640 analytical rows | Conditional latency sensitivity, not 640 executions |
| `results/reference/chaining/` | 24 actual matched FIFO off/on runs, plus exact numerical rerun | Chaining effect at L=20/B=S=1, not a new hardware comparison |

Do not mix old generated instruction counts, source hashes or compiler/layout
versions. All benchmark inputs are fixed and checksum-checked; successful runs
require PASS on either output stream, exit 0 and native statistics.

## Reproduction

Use a fresh nested simulator checkout and the pinned patch stack through 0006.
The bootstrap script cannot always recognize an already-applied overlapping
0005/0006 stack; preserve old checkouts outside the project for upgrades rather
than blindly resetting them. See `simulator/README.md`.

```sh
bash benchmarks/build.sh
python3 -m unittest discover -s preprocessing/tests -v
python3 preprocessing/run_fetch_study.py --out results/raw/runtime-fetch-NEW-ID
python3 preprocessing/run_chaining_sweep.py results/raw/chaining-NEW-ID
```

Set `RISCV_GCC` if the compiler is not on PATH; the chaining test otherwise skips
when only a local `.tools` compiler exists. There are 15 test methods, with 24
execution subcases in the chaining method. Skips are not verification. Run both
standalone timing C++ tests as documented under `simulator/`.

Capture only in new directories. Compact validated CSVs/versions/hashes are
tracked; full generated images/ELFs/maps/logs/protos are local and ignored. The
current tree has no raw tracked files, although the normal PR merge retained its
earlier raw-artifact commits in Git history. No history rewrite was performed.

## Counters and costs

Native `num_instructions`/`num_cycles` include the actually executed manager,
copying, link scans, patching, fences and trap entry/restoration. Native cycles
happen to equal instructions here, not measured hardware memory latency. Extra
estimates never change cycle CSRs or scheduling. Native caches/debugger/semihost
combinations are rejected for the timing study.

`simulator/TIMING.md` specifies total latency parameters L/B/S, the sequential
external-word buffering assumption and blocking additive equations. Original
application data and common manager data retain native costs. There is no pipeline
overlap/contention, energy, calibrated trap/fence penalty or equal-hardware-area
model. Resident code, descriptors/state and two stacks are additional to slots;
hardware tag/control storage is excluded from byte-budget sensitivity cases.

With 0006, actual scalar stores are classified by the executing helper PC:

- `backing_words = copy_word_stores = 8 * backing_bursts`.
- `slot_word_stores = copy_word_stores + chain_word_stores`.
- Chain stores combine installation and restoration, **not hits**.
- Every slot store gets the S-1 extra cost; its executed instruction is already native.

Backing copies were unchanged between off/on for all matched cases. Application
slot-fetch counts also match. These observations support separating copy traffic
from manager/link work, but do not isolate precise scan versus dispatch instruction
cost or prove identical dynamic CFG traces. Detailed manager diagnostic counters
remain resident symbols, not automatically exported.

## Reproducibility and interpretation

The 24 chaining records and full timing JSON reproduced exactly after rebuilding
the patched simulator on the existing host. Source hash sets matched. Runtime
allocated sections matched in addresses/flags/types/sizes/alignment/content, but
full ELF and simulator binary hashes differed; some ordinary load-image hashes
also included differing embedded ELF header metadata. This is functional/numerical
reproduction, not bit-identical builds, fresh-install or cross-platform validation.

At eight slots and L=20/B=S=1, `C_off/C_on` is 2.54 for fib, 2.23 for matmul, 0.97
for fsm and 0.43 for qsort. Values below one favor off. All one-/two-slot pairings
lose with chaining. These are not `C_uncached/C_software`, and they do not establish
hardware-cache parity. Avoid attributing differences to branch prediction or
matrix-data caching, neither of which is modeled here.

Per-run fetch intervals, retirement equality and copy/store checks fail on timing
violations. They establish observed region use, not general execute protection,
interrupt safety or exhaustive stale-link correctness. Unsupported cases include
hidden relative code pointers, arbitrary application CSR/interrupt behavior and
flush replacement. Preserve these limits in report conclusions.

Append material changes/tests/AI contributions to the project log. Generate new
references from new captures rather than editing raw observations or relabeling
capture-time hashes as the current commit.

# Executable FIFO runtime with optional direct chaining

The resident RV32 manager copies transformed machine-code images from external
backing storage into executable SRAM slots. `--chain off` (default) traps at every
rewritten exit. `--chain on` allows eligible resident direct exits to bypass the
manager through patched `jal x0` instructions.

From repository root, after compiler/benchmark/patched-simulator setup:

```sh
python3 preprocessing/build_runtime.py benchmarks/fib.elf \
  --out /tmp/fib-chained --capacity 8 --chain on
simulator/mpact-riscv/bazel-bin/riscv/rv32g_sim --exit_on_tohost \
  --fetch_timing=software --output_dir=/tmp/fib-chained /tmp/fib-chained/runtime.elf
```

Choose a new directory. `--cc PATH` or `RISCV_GCC` selects GCC, then PATH/local
fallback. Capacity is 1–1024 slots. `build.json` records chain mode, compiler/
source hashes, linked regions and resident/slot/backing bytes. Full artifacts stay
in ignored `results/raw/runtime-*/` or `results/raw/chaining-*/` captures; compact
references are tracked under `results/reference/`.

## Unpatched execution and memory layout

- Original initialized data and BSS retain their VMAs; transformed startup
  establishes the original stack/global pointer. Original text is not installed
  as executable application code at its original VMA. Supported address
  materializations are rebased by the offline rewriter.
- Resident manager/tables/state/two stacks start at `0x81000000`; 32-byte slots at
  `0x82000000`; volatile source images in `.backing` at `0x83000000`. Application
  map is restricted to `0x80000000..0x80feffff`, with stack placement audited.
- An unpatched exit uses `ebreak`. Assembly swaps to a resident trap stack through
  `mscratch`, saves integer GPRs in 128 bytes, and calls C. The dispatcher uses
  physical `mepc` and current residency to select the original exit descriptor.
- Direct targets are pre-resolved; indirect targets use saved GPRs and require an
  exact virtual block entry. Calls materialize original virtual return addresses
  before their exits, so reusing a caller's physical slot does not invalidate its
  architectural return address.
- A miss selects the next FIFO slot, installs eight words, updates residency and
  executes `fence.i`. The manager/stacks are not evictable. Assembly restores GPRs,
  sets `mepc` to the selected slot entry and uses `mret`.

## Chaining and eviction safety

After an unpatched direct exit dispatches, the manager installs/locates its target.
Only if the source is still resident does it replace that exit's `ebreak` with a
PC-relative `jal x0` to the target slot. Future traversals skip trap entry, register
save/restore and lookup. This applies to known jump/call, taken/not-taken and
synthetic fall-through destinations. Calls retain their preceding virtual-link
instructions. Indirect exits/returns are not chained.

Each physical exit has at most one link node, threaded into a doubly linked
incoming list per target slot. An outgoing bitmask skips empty source slots.
Before victim reuse, its outgoing nodes (including self-links) are discarded;
then *only* surviving incoming nodes are restored to `ebreak` and removed. This
costs O(8 + incoming links) for a linked victim, O(incoming links) with no
outgoing links, instead of scanning every resident exit. An evicted source is
never patched (including capacity one); same-slot direct transfers can chain.
`runtime_chain_write` performs each patch/restoration as an actual `sw; fence.i`.
Counters count removed links once per node; outgoing removals do not store.

Dense block IDs map directly to resident slots, initialized to empty and cleared
before reuse. A generated sorted `(virtual entry PC, block ID)` index uses exact
binary search for indirect exits, rejecting mid-block addresses. Lookup costs are
O(1) for resident blocks and O(log block count) for virtual entries; index/state
live in resident memory. This is not the paper's one-backpointer scheme and a
chain-enabled cache is still not guaranteed faster than unchained execution.

## Counters, safety and limits

`0004` provides retirement-safe decode-cache coherence; `0006` distinguishes slot
stores by the executing helper PC. Timing output reports `copy_word_stores` and
`chain_word_stores`, with total slot stores equal to their sum. Chain stores include
both installation and restoration, not chain hits. Native instructions include
actual patching, scans and fence instructions; additional pipeline/fence costs
are not calibrated. See `simulator/TIMING.md`.

For native graph/index regression checks (no simulator), run
`for n in 1 2 4 8; do gcc -std=c11 -O2 -Wall -Wextra -Werror -Wno-pointer-to-int-cast -DTEST_CAPACITY=$n -Iruntime/tests runtime/tests/manager_test.c -o /tmp/manager-test-$n && /tmp/manager-test-$n; done`.
The executable workload/indirect tests require RV32 GCC, built MPACT and benchmark
ELFs: `python3 -m unittest discover -s preprocessing/tests -v`.

Resident diagnostic symbols `runtime_dispatches`, `runtime_hits`, `runtime_loads`,
`runtime_evictions`, `runtime_links_installed`, `runtime_links_removed` and failure
state are not automatically exported; link symbols exist only when enabled.

Unsupported: asynchronous interrupts/nested traps, arbitrary application CSRs,
dynamic code generation, hidden relative pointers and flush replacement. No
hardware execute protection or energy model is claimed. Unexpected traps and
unknown indirect PCs fail through original `tohost` in BSS. Failure codes:
10 bad block, 11 bad trap, 12 empty slot, 13 non-exit, 14 unknown indirect target,
15 unencodable direct-link displacement.

## Recorded outcome

A local matched comparison using the same copied MPACT simulator and RV32 GCC,
with `--fetch_timing=software`, measured chained native instructions/cycles
(MPACT reports equal values here). Baseline used the prior manager from Git HEAD,
with its virtual-entry array reference adapted to the new generated index but
still scanned linearly; both builds ran identical benchmark ELFs and passed:

| Workload / slots | prior | indexed + linked lists | modeled cycles (prior → new) |
| --- | ---: | ---: | ---: |
| fib / 8 | 683678 | 645576 | 683925 → 645823 |
| fsm / 8 | 130202 | 83195 | 132197 → 85190 |
| qsort / 8 | 300056 | 177844 | 307257 → 185045 |
| qsort / 2 | 198017 | 204513 | 206757 → 213253 |
| fib / 1 | 3142994 | 2973903 | 3328700 → 3159609 |

The optimized values above were rerun after adding the empty-outgoing-mask fast
path; modeled values add the same measured transfer stalls as the matched
baseline (copy/chain store counts unchanged in these runs). They are not a
hardware measurement or a universal speedup: small capacities can regress.

`results/reference/chaining/summary.csv` has 24 matched PASS runs; an independent
rerun matched all counter/timing values. At eight slots and L=20/B=S=1, estimated
chaining speedups vs off are fib 2.54x and matmul 2.23x; fsm is 3.1% slower and qsort
2.31x slower. This is not a hardware-cache comparison or a universal optimization.

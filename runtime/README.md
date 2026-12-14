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

`link_target[source_slot][exit_word]` tracks the target slot. Before overwriting a
victim, `unlink_slot()` scans every slot's eight exit positions. Surviving incoming
links to the victim are restored to `ebreak`; outgoing metadata of the victim is
cleared and its bytes overwritten by the new block. Source-survival checking
prevents patching an evicted source, including capacity-one replacement. Same-slot
direct transfers may still chain. `runtime_chain_write` performs each patch or
restoration as an actual `sw; fence.i` helper.

This is a full `capacity × 8` scan, not the paper's optimized bookkeeping. It can
cost more than the dispatch work it saves, including cases that create no links.
An enabled cache is therefore not guaranteed faster than an unchained cache.

## Counters, safety and limits

`0004` provides retirement-safe decode-cache coherence; `0006` distinguishes slot
stores by the executing helper PC. Timing output reports `copy_word_stores` and
`chain_word_stores`, with total slot stores equal to their sum. Chain stores include
both installation and restoration, not chain hits. Native instructions include
actual patching, scans and fence instructions; additional pipeline/fence costs
are not calibrated. See `simulator/TIMING.md`.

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

`results/reference/chaining/summary.csv` has 24 matched PASS runs; an independent
rerun matched all counter/timing values. At eight slots and L=20/B=S=1, estimated
chaining speedups vs off are fib 2.54x and matmul 2.23x; fsm is 3.1% slower and qsort
2.31x slower. This is not a hardware-cache comparison or a universal optimization.

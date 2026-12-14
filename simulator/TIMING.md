# Address-based fetch and transfer estimates

`0005-fetch-timing.patch` instruments actual dynamic fetches and scalar semantic
memory accesses. `0006-chaining-timing.patch` extends the accounting for actual
link-patch/restoration stores, classified by the executing helper PC. It does not change execution, native counters, memory timing or
program-visible cycle CSRs. Estimates are exported separately to
`<elf-name>.timing.json`; ordinary `.proto` counters retain their original meaning.
This is blocking additive accounting, not cycle-accurate pipeline simulation.

## Modes and geometry

- `--fetch_timing=uncached`: original instructions fetched as individual external
  words, with no instruction buffering or prefetch.
- `--fetch_timing=software`: execute the real packaged runtime, count resident and
  slot fetches, external image reads and slot writes. Linked region symbols are
  required; fetching outside resident executable text and slots invalidates the
  result and returns exit 2. Unmapped backing-code fetches are not silently cheap.
- `--fetch_timing=hardware`: execute the original ELF with a cold set-associative
  LRU instruction-cache model, 32-byte lines, no prefetch and blocking line fills.
  This separate model does not use upstream's optional `--icache` flag.

`--timing_capacity` is hardware data capacity in bytes (positive integral sets,
maximum 64 MiB); `--timing_ways` sets associativity. Software capacity is obtained
from its linked slot interval. Original-text limits are set by
`--timing_text_begin` and `--timing_text_end`; the experiment runner supplies exact
bounds from ELF text. Direct CLI defaults cover the broad original application
region, so use exact bounds when claiming fetch-region validation.

Interactive/debugger/semihost execution and simultaneous native instruction/data
cache models are rejected. Vector accesses invalidate the estimates. Supported
workloads are uncompressed RV32IM scalar programs without cycle-CSR feedback.

## Explicit assumptions and equations

Let `N` be native cycles, `F` dynamic fetches, `L` external first-word latency,
`B` subsequent sequential-word latency, and `S` SRAM latency. All latency flags
are **total cycles**, not extra penalties:

```
--timing_first=20 --timing_beat=1 --timing_sram=1
```

For these runs native execution charges a base cycle per instruction. To avoid
double-counting that base on individual fetches/loads/stores:

- Uncached: `C = N + F*(L-1)`.
- Hardware: `C = N + F*(S-1) + misses*(L+7*B)`.
  The SRAM tag/hit access precedes the eight-word blocking fill on misses.
- Software: `C = N + F*(S-1) + bursts*(L-1)`
  `+ (backing_words-bursts)*(B-1) + slot_word_stores*(S-1)`.

Software copies use eight explicit volatile word loads, not a hardware DMA
engine. The model assumes an external controller/buffer that retains sequential
words within a 32-byte line: the first word costs `L`, subsequent sequential words
cost `B`, and restarting/nonsequential reads starts another transaction. This is
an optimistic declared buffering assumption, not evidence that the compiler
issues a hardware burst. A line boundary always starts a new transaction.

Original application data, manager table/stack accesses and other common data
accesses retain native costs; instruction fetch, code-copy payloads and link
patch/restoration stores get the declared extra stalls. Trap/fence/branch costs beyond their native instruction execution,
queueing, overlap, bus contention, hardware tag storage/energy, and memory
protection are not modeled. There is no energy estimate.

## Actual backing layout and footprint

`build_runtime.py` puts source images in `.backing` at `0x83000000`, separate from
resident code/tables/stacks at `0x81000000` and slots at `0x82000000`. The images are
volatile to require real word reads. Linker symbols bound manager executable text,
slots and backing images. The timing code verifies fetch/retirement counts and eight backing reads/eight
**copy stores** per complete copied block. Link patch/restoration uses an explicit
`runtime_chain_write` helper interval, distinguished through its executing PC:

- `backing_words = copy_word_stores = 8 * backing_bursts`.
- `slot_word_stores = copy_word_stores + chain_word_stores`.
- `chain_word_stores` combines installing and restoring links, not chain hits.

Both classes of stores incur `(S-1)` extra cycles, so `slot_word_stores` in the
software equation above remains the total, including chaining. Patch/fence/scan
instructions already contribute to native cycles. At S=1 no additional slot-store
stalls are charged, but the instructions are not free. These are actual dynamic
fetch/read/store observations, not inferred cache-hit or eviction counters.

`build.json` records resident, slot and external backing-image byte allocations.
Resident bytes include code, descriptors, state, padding and both 4-KiB stacks,
but exclude application storage and unused address gaps. They are additional to
the evictable slots. No equal-area claim follows from equal byte counts.

## Reproduce the comparison

```sh
bash simulator/bootstrap.sh
python3 -m unittest discover -s preprocessing/tests -v
g++ -std=c++17 -Wall -Wextra -Werror -I simulator/mpact-riscv \
  simulator/tests/fetch_timing_test.cc -o /tmp/fetch-timing-test
/tmp/fetch-timing-test
python3 preprocessing/run_fetch_study.py --out results/raw/runtime-fetch-NEW-ID
```

The runner accepts `--cc` or `RISCV_GCC`, then PATH/local compiler fallback. It
refuses to overwrite a run directory. It performs **40 actual simulator runs**:
four uncached originals, twelve software executions, twelve hardware-cache
controls with equal slot data capacity, and twelve hardware-cache controls whose
power-of-two data capacity fits in the software resident-plus-slot allocation.
Hardware tag/control storage is not included, so the latter is a byte-budget
sensitivity case, not equal chip area or total hardware SRAM accounting.

The default sweep has first-word latencies 1/20/100/300, sequential-word latencies
1/4 and SRAM latencies 1/2. The 640 rows are **analytical repricing of the 40 fixed
executed access-count records**, not 640 simulator runs. This is valid only for
this no-feedback additive model. Native cycles must not be overwritten with the
estimated totals. Compact reference CSVs/versions live under
`results/reference/fetch-timing/`; full binaries/logs/protos remain local/ignored.

## Validation

C++ hand-checkable tests cover base-cycle subtraction, cold/conflict/LRU misses,
sequential words and restarted bursts, region violations, unsupported vector
accesses and invalid latency. Executable Python tests compare timed and untimed
native counts, verify copying from separate external storage, and require invalid
configuration/fetch regions to fail. A successful region check establishes only
allowed fetch intervals for that run; it does not prove general CFG correctness,
execute protection, interrupt safety or exhaustive direct-chain invalidation.

## Matched direct-chaining comparison

```sh
# Fresh simulator checkout, then build benchmarks and set RISCV_GCC if needed.
python3 preprocessing/run_chaining_sweep.py results/raw/chaining-NEW-ID
# Extra hand-checkable copy-vs-patch test.
g++ -std=c++17 -Wall -Wextra -Werror -I simulator/mpact-riscv \
  simulator/tests/chaining_fetch_timing_test.cc -o /tmp/chaining-timing-test
/tmp/chaining-timing-test
```

The new runner performs 24 actual cases: four workloads × capacities 1/2/8 ×
chain off/on, at L=20/B=S=1. It verifies PASS, timing validity and copy/patch store
identities. Compact references and independently reproduced counts are in
`results/reference/chaining/`. Source copies stay identical between off/on in
these workloads; the changed totals reflect native manager/link-maintenance work,
not fewer backing blocks. No new hardware-cache comparison is measured by this
runner. The earlier 640-row study remains an **unchained** sensitivity dataset.

Patch 0006 modifies files introduced by 0005. On a fully patched checkout, the
bootstrap script's sequential already-applied checks may reject 0005 even though
its effects are present. For fresh setup/upgrades use a fresh nested checkout and
apply the stack once; preserve old work elsewhere. This known bootstrap rerun
limitation is not fixed by the documentation update.

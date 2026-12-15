# Approved fetch-timing study

User approved address-based fetch/transfer accounting, separate backing storage,
matched uncached/software/hardware comparisons and explicit latency sensitivity.
This is additive theoretical accounting over actual execution, not a return to a
metadata-only instruction-cache implementation or a cycle-accurate core model.

## Implemented and checked
- [x] Dynamic fetch hook in all top-level execution paths; scalar semantic memory
  hooks exclude ELF loading and debugger reads. Native counters remain unchanged.
- [x] Separate linked `.backing` images, volatile word reads, exact resident-text/
  slot/backing symbols and full resident/slot/backing byte allocations.
- [x] Uncached, real software-runtime and cold LRU hardware-cache estimates;
  total access costs explicitly subtract already-counted base cycles.
- [x] Region, retirement and complete-copy invariants fail the timing result on
  violations. This is per-run fetch-interval checking, not a general safety proof.
- [x] Hand-checkable C++ and executable integration tests, invalid-input checks,
  clean patch reconstruction. The earlier idempotency check preceded 0006;
  overlapping 0005/0006 now expose a documented bootstrap rerun limitation.
- [x] Four workloads × three slot capacities, original uncached controls and
  hardware controls for slot-only and resident-plus-slot byte budgets: 40 PASS
  executions, 640 analytical sensitivity rows; compact references tracked and full
  raw artifacts ignored.

## Interpretation and remaining work
For the **unchained** 40-case reference at first-word latency 100, sequential words/SRAM 1, and eight slots, software
estimates beat uncached originals by 1.23–2.29x but remain far behind hardware-cache
controls. At first-word latency 20 those software cases lose. These are conditional
model outputs, not observed hardware speedups or the original paper's performance.

The model assumes blocking accesses and a retained sequential external word
buffer; no overlap, contention, precise trap/fence timing, hardware tag area,
energy or asynchronous interrupts. A separate 24-case off/on study measures the
scan-based chaining baseline. The indexed manager uses per-target incoming-link
restoration and has a separate five-case comparison; the full indexed timing and
footprint matrix remains open.
0006 separates copy and patch stores; all stores retain their SRAM extra costs.
Detailed manager hit/eviction diagnostics and flush policy remain open. Trace
estimates do not feed back into cycle CSRs. Native
counts changed when backing layout/read requirements changed, so old executable
reference results remain historical rather than being silently overwritten.

The report update distinguishes the unchained sensitivity dataset from matched
chaining benefits/regressions and preserves the resident-footprint/area caveats.
The six-page report includes all 12 benchmark/capacity off/on pairs in Table IV
and keeps the indexed comparison separate. It builds directly with pdfLaTeX/VS
Code, not a Python compilation script.
Original and rerun chaining CSV/timing values match exactly on the development
host; that is not a bit-identical build or fresh-environment validation.

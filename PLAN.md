# Executable RV32 instruction cache — current plan

Detailed scope/status: `plans/riscv-binary-preprocessing.md`.
Fetch assumptions and experiments: `plans/fetch-timing.md` and `simulator/TIMING.md`.
Historical decisions remain in the append-only `docs/project-log.md`.

## Implemented and demonstrated
- Restricted post-link RV32IM ELF rewriting into real eight-word images, virtual
  return links, preserved initialized data and explicit rejection diagnostics.
- Resident FIFO copying, machine-mode trap dispatch, GPR preservation, exact
  indirect target checks and instruction-decode coherence through `fence.i`.
- Optional direct `jal x0` chaining, source-survival checks and per-target incoming
  link restoration before slot reuse. Indirect jumps/returns remain unchained.
- Address-based fetch/copy/patch observations and separate conditional latency
  estimates, with per-run fetch intervals/retirement/copy/store validation.
- Compact references for older execution controls, 40 unchained timing cases/640
  analytical scenarios and 24 off/on chaining cases. The latter reproduced all
  numerical records exactly on the existing development host.
- Indexed residency lookup, exact-entry binary search and per-target link lists
  are implemented. Five matched comparisons reduce native instructions in four
  cases; two-slot qsort increases by 3.3%. This is not a full indexed off/on sweep.
- Recorded validation covers 15 Python methods (including 24 chaining subcases),
  native graph/index tests at four capacities and two simulator timing C++ tests.

## Still open
- Flush replacement and its matched chaining comparison.
- Targeted exhaustive stale-link, branch-side, same-slot and displacement tests;
  current workload PASS checks do not replace these coverage gates.
- Detailed block-entry/exit/generation traces and manager hit/eviction/link-hit
  export beyond aggregate fetch/copy/patch counters.
- Full indexed-manager off/on/control timing and resident-footprint matrix, with
  per-operation measurements to separate lookup and link-maintenance costs.
- Fresh-install/WSL validation, robust bootstrap reruns for overlapping 0005/0006,
  calibrated pipeline/memory/fence costs and hardware-area/energy evaluation.

## Reporting and retention

The six-page report includes direct-chain mechanics, patch-vs-copy accounting,
matched benefits/regressions, workload interpretation and a fixed-assumption
original/off/on/256-byte-hardware comparison. Table IV covers every benchmark at
1/2/8 slots with chaining off/on, native instructions, estimated cycles and signed
cycle changes; Table VI separately reports five indexed-manager comparisons. Keep estimates
separate from native execution; do not claim original-paper near-parity or
universal speedup. Compile normally with pdfLaTeX/VS Code, without Python.

Keep source, compact reference CSVs/versions/hashes and report in Git. Full new
raw captures stay local/ignored. Earlier PR raw blobs remain reachable because
the PR was merged normally; tree cleanup is not history erasure. No force-push or
history rewrite without explicit approval.

Final report requirements: at least five IEEE conference pages; one-paragraph
abstract; Ayaan Riaz (`akr6@rice.edu`, `akr6`), YinChuan Lai (`yl505@rice.edu`,
`yl505`), Jared Lai (`jl668@rice.edu`, `jl668`), Rice affiliation; citations, public
project link and explicit AI-use discussion. Preserve supplied source materials.

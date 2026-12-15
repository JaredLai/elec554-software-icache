# Report rubric checklist

Audit date: 2026-12-15. `report/main.tex` and its six-page `main.pdf` describe the
RV32 implementation, baseline chaining matrix, indexed-manager comparison, and
conditional latency model. Checks concern report content and the supplied IEEE
conference template, not completion of every runtime feature or a predicted grade.

- [x] Title (5): Executing Relocated RV32 Instructions with a Resident Software Cache.
- [x] Authors (10): Ayaan Riaz `akr6@rice.edu`/`akr6`; YinChuan Lai
  `yl505@rice.edu`/`yl505`; Jared Lai `jl668@rice.edu`/`jl668`; Rice affiliation.
- [x] Abstract (10): exactly one paragraph, without citations or displayed equations.
- [x] Project write-up (50): motivation; post-link RV32 transformation; FIFO,
  virtual returns, register preservation, direct chaining, indexed lookup and
  instruction coherence; experimental method and verified reference counts;
  workload interpretation, memory-footprint boundaries, limitations, and public
  repository link. Table IV covers all four benchmarks × 1/2/8 slots × off/on
  (24 baseline executions), including native instructions, modeled cycles and
  signed changes. Table V adds uncached/hardware controls; Table VI keeps the
  five-case indexed-manager comparison separate. Hardware timing, energy, cache
  parity, full indexed timing/footprints, and FIFO/flush completion are not claimed.
- [x] References (10): software instruction caching paper, MPACT-RiscV/MPACT-Sim,
  and RISC-V ISA manuals, with numbered citations.
- [x] At least five IEEE conference pages (10): six US-letter pages using the
  unchanged supplied `IEEEtran.cls` in `conference` mode. Ten-point body text,
  two columns, and class-defined margins, spacing, and headings remain intact.
  Figure/table labels use at least eight-point text. Figure caption is below;
  table captions are above; equations are consecutively numbered. PDF fonts are
  embedded. Two pdfLaTeX passes resolve references without warnings or overfull
  boxes. Title, figure, tables, and final references were visually inspected.
- [x] AI/agents (5): assistance, validation experience and lessons, separate agent
  checks, limitations of agent validation, and author responsibility appear in
  Section VIII. This does not claim independent human replication or formal proof.

Validation compares every Table IV entry with
`results/reference/chaining/summary.csv`; all retained table numbers and seven
model/control-flow equations are unchanged. Formatting uses no margin, global
font-size, line-spacing, or page-height reductions to meet the length requirement.
The supplied template and class remain unmodified. Build/reproduction details
reside in `report/README.md` and the artifact documentation.

Before submission, authors still need to review the report and authorize any
publication. Flush replacement, exhaustive stale-link/trace validation, a full
indexed-manager comparison, fresh-environment validation, and calibrated hardware
and energy evaluation remain open project work, as recorded in `PLAN.md`.

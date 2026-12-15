# Executable RV32 instruction-cache report

- `main.tex`: current implementation, matched chaining results and fixed-assumption comparisons.
- `main.pdf`: compiled six-page IEEE conference-format report.
- `IEEEtran.cls` and `template-conference.tex`: supplied template resources.

## Compile

Use VS Code's LaTeX extension on `main.tex`, or:

```sh
cd report
pdflatex -interaction=nonstopmode -halt-on-error main.tex
pdflatex -interaction=nonstopmode -halt-on-error main.tex
```

Tables are directly in LaTeX: no Python generator, experiment rerun or shell-escape
is needed. Standard TeX Live LaTeX-extra/pictures packages supply `flushend` for
final-column balancing and TikZ (`arrows.meta`, `shapes.geometric`) for Figure 1.
Auxiliary outputs are ignored. The report uses the supplied conference class
without margin or line-spacing overrides, with ten-point body text and
eight-point table/figure labels. The six-page PDF exceeds the five-page minimum;
see `docs/rubric-checklist.md` for the content and format audit.

## Current coverage

- Post-link RV32IM rewriting, real SRAM copying, virtual returns, traps/GPRs and
  instruction-decode coherence.
- Optional direct `jal x0` chaining, source-survival checks and per-target incoming
  link restoration before FIFO reuse. Indirect exits/returns still dispatch.
- Figure 1 separates build from execution and explicitly shows the patched-direct
  bypass, unpatched trap path, hit/miss split, unlink/copy and optional patch step.
- The 40-case **unchained** fetch study and its 640 analytical latency rows remain
  separate from the 24 actual matched chaining cases. All 24 numerical results
  reproduced on the existing host; ELF files were not bit-identical.
- The full suite passes 15 methods, including 24 off/on execution subcases, plus
  both standalone timing C++ tests. Focused exhaustive stale-link tests remain open.

## Benchmark, capacity, and chaining comparison (Table IV)

The report includes all 12 matched pairs from
`results/reference/chaining/summary.csv`: four benchmarks, capacities of 1/2/8
slots (32/64/256 bytes), and chaining off/on. The table gives native instruction
counts, estimated cycles at L=20/B=S=1, and the signed percentage change in
estimated cycles. Negative changes favor chaining. These are scan-based baseline
measurements; Table VI reports the separate five-case indexed-manager comparison.

## Four-way comparison (Table V)

Uses eight software slots, a 256-byte hardware **data** cache, L=20 and B=S=1.
Original means uncached external instruction fetching. The table combines original/
hardware records from `results/reference/fetch-timing/access-counts.csv` with off/on
records from `results/reference/chaining/summary.csv`; off totals and backing image/
data bytes agree. It is not a new four-way simulator rerun.

- fib: 781,880 / 1,703,472 / 669,982 / 39,283 estimated cycles.
- fsm: 45,160 / 127,136 / 131,040 / 2,555.
- matmul: 14,880 / 36,765 / 16,506 / 1,014.
- qsort: 40,320 / 133,189 / 307,571 / 3,501.

Order: original / software off / software on / hardware. Fib's chained runtime is
14.3% below original cycles, whereas matmul remains 10.9% above original despite
its large improvement over off. Fsm and qsort lose with chaining. The 2.54x/2.23x
fib/matmul gains compare off/on, not original/on or hardware/on.

Equal slot capacity is not equal total memory or silicon area: software also
requires resident code/tables/stacks; hardware tag/control area is not modeled.
The separate 8-KiB `hardware_total` cases are not used in this four-way table.
No measured hardware speedup, energy benefit, universal chaining gain or original-
paper near-parity claim is made. Existing buffering/no-feedback/trap-cost caveats
and the bootstrap overlapping-patch rerun limitation remain explicit.

All table counts/ratios are checked against the corresponding compact references.
The rendered diagram, four-way table, equations and balanced references were
inspected. Author scientific review and fresh-environment validation remain open.

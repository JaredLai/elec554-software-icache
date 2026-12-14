# RV32IM preprocessing and experiment tools

Python tools use only the standard library. Run from repository root after
building benchmarks and installing the patched simulator.

## Offline rewriting

```sh
python3 preprocessing/rewrite_rv32.py benchmarks/fib.elf --out /tmp/rv32-fib
```

The output is **not an executable ELF**. It contains:
- `blocks.bin`: real eight-word, 32-byte, little-endian instruction images,
  including rewritten exits and padding.
- `data.bin`: unchanged initialized allocated data sections, restored at their
  original VMAs by the packager.
- `destinations.json`: exit descriptors indexed by block ID and word index.
- `manifest.json` (`rv32im-trap-blocks-v1`): virtual entries, source PCs, emitted
  words/exits, source-to-block map, initialized-data layout, counts and hashes.

Exit kinds are direct/taken/not_taken/fallthrough/indirect. Known targets include
resolved block IDs; indirect descriptors specify a base register and signed
immediate. Only exact block entries may be entered, never a containing block's
middle. Every source instruction belongs to one transformed block.

A conditional branch becomes a local +8-byte branch across the not-taken trap to
the taken trap; distinct trap PCs preserve the selected destination. A linked
jump/call materializes `virtual_pc+4` with LUI/ADDI before its trap. Indirect targets
use `(saved_gpr[rs1] + imm) & ~1`, wrapping to 32 bits. Virtual return addresses
remain meaningful after caller-slot eviction.

## Runtime packaging and chaining

```sh
python3 preprocessing/build_runtime.py benchmarks/fib.elf \
  --out /tmp/fib-runtime --capacity 8 --chain on
simulator/mpact-riscv/bazel-bin/riscv/rv32g_sim --exit_on_tohost \
  --fetch_timing=software --output_dir=/tmp/fib-runtime /tmp/fib-runtime/runtime.elf
```

Use a new output directory; `--chain off` is the default. `--cc` or `RISCV_GCC`
selects GCC, then PATH/local fallback. `build()` also accepts `chain=True/False`.
The packager supplies the resident runtime, initialized data/BSS addresses and
fixed memory regions. It does not place original executable text at its old VMA.
Backing images occupy a distinct external `.backing` section with actual volatile
word reads. `build.json` captures compiler/source hashes, mode and allocations.

Initially every image has `ebreak` exits. The resident dispatcher resolves a
physical trap PC to its current slot/block/word, preserves GPRs and returns through
`mret`. When enabled, direct exits whose source survives target installation may
be patched to a physical `jal x0`. Indirect exits still dispatch. Incoming links
are restored before FIFO slot reuse; copied blocks reset their exits. Both code
copies and link updates use `fence.i`. See `runtime/README.md` for the exact ABI,
link scan, memory map and unsupported execution features.

## Failure policy

Input must be linked little-endian ELF32 ET_EXEC, uncompressed RV32IM with one
aligned executable `.text`. Retained relocations, unsupported system/CSR/AMO or
other encodings, out-of-text transfers and misaligned targets are rejected.
Supported adjacent `auipc rd; addi rd,rd` address materializations are rebased to
absolute LUI/ADDI with no independent entry into the ADDI. Standalone AUIPC and
other unsupported PC-relative forms fail. `jalr rd,imm(rs1)` with `rd==rs1!=0`
fails because writing the virtual link first would destroy its target.

Initialized integer data and absolute code-pointer tables stay at their VMAs;
aligned code pointers become block leaders (including FSM's switch table).
Arbitrary relative tables or hidden pointers cannot always be inferred from
post-link ELF: these are unsupported inputs, not universally detected constructs.
Unknown dynamic targets fail rather than enter arbitrary code/data. Four benchmark
ELFs transform, but this does not establish general compiler-output support.

## Tests and experiments

```sh
python3 -m unittest discover -s preprocessing/tests -v
python3 preprocessing/run_runtime.py --out results/raw/runtime-NEW-ID
python3 preprocessing/run_fetch_study.py --out results/raw/runtime-fetch-NEW-ID
python3 preprocessing/run_chaining_sweep.py results/raw/chaining-NEW-ID
```

The suite has 14 test methods; the chaining method runs 24 matched off/on
executions. Set `RISCV_GCC` for local-only compilers, otherwise the chaining test
may skip. Skips are not verification.

The older runtime runner captures 16 unchained/control cases and expects the
local `.tools` compiler. The fetch-study runner accepts compiler selection and
records 40 actual cases plus 640 analytical latency repricings. The chaining
runner uses a **positional** new output directory and records 24 actual cases at
L=20/B=S=1; it does not itself sweep latency or rerun hardware-cache controls.
See `simulator/TIMING.md` for accounting and known setup caveats.

Compact summaries/versions/hashes are tracked in `results/reference/`; raw captures
under `results/raw/runtime-*/` and `results/raw/chaining-*/` remain local and ignored.
Preserve old captures and provenance instead of overwriting or relabeling them.

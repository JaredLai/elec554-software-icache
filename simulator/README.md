# Pinned MPACT-RiscV and instruction coherence

`UPSTREAM_VERSION.md` pins upstream; the ignored nested checkout is
`simulator/mpact-riscv/`. All necessary changes are tracked patches, not private
nested-repository edits. Install Linux/WSL prerequisites from the root README,
then run from a **fresh nested checkout**:

```sh
bash simulator/bootstrap.sh
(cd simulator/mpact-riscv && CC=/usr/bin/gcc bazel test --repo_env=CC=/usr/bin/gcc \
  //riscv/test:riscv_top_test //riscv/test:riscv32_decoder_test \
  //riscv/test:riscv_i_instructions_test)
```

Bazel 8.6.0 and MPACT-Sim 1.0.3 are selected by upstream. `0001` and `0002`
provide GCC compatibility (floating-point flags/inline assembly); integer-only
RV32IM workloads do not validate edge-case FP equivalence with Clang.
`0004-fence-i-decode-cache.patch` now applies directly without the removed
Phase I observer patch. Its numbering is retained for historical references.
The obsolete residency observer and its tests/flags have been removed.
`0005-fetch-timing.patch` independently observes actual fetches and scalar accesses
for the optional address-based timing study; it exports estimates separately from
native statistics. `0006-chaining-timing.patch` adds helper-PC classification of
code-copy versus link patch/restoration stores, so eight-word copy checks remain
valid with executable chaining. See `TIMING.md` for formulas, tests and limits.

When reusing an old modified checkout, move it aside and bootstrap a clean
checkout. Bootstrap checks patch application but does not discard or reconcile
unrelated local changes. In addition, 0006 modifies files introduced by 0005;
the per-patch already-applied check is not robust to this overlap. Rerunning
bootstrap on the fully patched stack can fail at 0005. Preserve the old checkout
outside the project (for example, move it to a new unused `/tmp/` path) and start
a fresh nested checkout for upgrades. Do not reset or delete edits blindly.

Upstream `FenceI` was a no-op. The coherence patch records a pending fence and
invalidates decoded instructions **after retirement**, before the next fetch.
Invalidating during the executing instruction's semantic function could release
its decode object prematurely. This is simulator decode coherence, not hardware
memory timing. Keep upstream `--icache` unset for the runtime experiment.

## Executable fixtures

From repository root, using a compiler on PATH (or an absolute local path):

```sh
riscv64-unknown-elf-gcc -march=rv32im_zicsr_zifencei -mabi=ilp32 -nostdlib \
  -Wl,-T,benchmarks/link.ld simulator/tests/fence_i_selfmodify.S -o /tmp/fence-test.elf
mkdir -p /tmp/elec554-fence-output
simulator/mpact-riscv/bazel-bin/riscv/rv32g_sim --exit_on_tohost \
  --output_dir=/tmp/elec554-fence-output /tmp/fence-test.elf
```

The fixture executes an address, changes its word, fences, then executes the same
address again: PASS is required. Replacing `fence.i` with `nop` is a negative
control and must fail. Compile/run `simulator/tests/ebreak_trap_dispatch.S` with
the same ISA flags to verify machine-mode trap/`mret` behavior. See
`runtime/README.md` for transformed execution and the Python integration tests.
Generated captures belong in ignored `results/raw/runtime-*/` or
`results/raw/chaining-*/` paths. Also run `simulator/tests/fetch_timing_test.cc`
and `simulator/tests/chaining_fetch_timing_test.cc` with `g++ -std=c++17 -I
simulator/mpact-riscv` for hand-checkable timing identities. See `TIMING.md` for
complete command lines.

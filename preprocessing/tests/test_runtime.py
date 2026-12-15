"""Execute packaged RV32 code and verify register preservation and target checks.

These tests require the repository's simulator and a RISC-V GCC. Missing tools
are reported as skips, not as successful runtime validation.
"""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'preprocessing'))
from build_runtime import build

CC = os.environ.get('RISCV_GCC') or shutil.which('riscv64-unknown-elf-gcc') or str(ROOT / '.tools/usr/bin/riscv64-unknown-elf-gcc')
SIM = ROOT / 'simulator/mpact-riscv/bazel-bin/riscv/rv32g_sim'


@unittest.skipUnless(Path(CC).is_file() and SIM.is_file(), 'RISC-V GCC and built MPACT simulator required')
class RuntimeTests(unittest.TestCase):
    def run_fixture(self, body, should_pass, chain=False):
        with tempfile.TemporaryDirectory(prefix='rv32-runtime-test-') as directory:
            tmp = Path(directory)
            source = tmp / 'fixture.S'
            source.write_text('''.section .text.start
.globl _start
_start:
''' + body + '''
.section .bss
.balign 8
.globl tohost
tohost: .word 0
''')
            original = tmp / 'original.elf'
            subprocess.run([CC, '-march=rv32im', '-mabi=ilp32', '-nostdlib',
                            f'-Wl,-T,{ROOT / "benchmarks/link.ld"}', str(source), '-o', str(original)],
                           check=True, capture_output=True)
            output = tmp / 'runtime'
            elf = build(original, output, 1, CC, chain=chain)
            run = subprocess.run([str(SIM), '--exit_on_tohost', f'--output_dir={output}', str(elf)],
                                 text=True, capture_output=True, timeout=30)
            self.assertEqual(run.returncode == 0, should_pass, run.stdout + run.stderr)
            if should_pass:
                self.assertIn('PASS', run.stdout + run.stderr)
            # Reusing an output directory must not silently replace prior evidence.
            with self.assertRaises(FileExistsError):
                build(original, output, 1, CC, chain=chain)

    def test_registers_virtual_link_and_capacity_one_eviction(self):
        # Every jump forces dispatch. Check caller and callee-saved registers,
        # original sp and gp plus return/link state after replacing the only slot.
        self.run_fixture('''
  la sp, __stack_top
  li gp, 123
  li s0, 45
  li a3, 67
  li t6, 89
  mv s1, sp
  jal ra, callee
  li t0, 123
  bne gp, t0, fail
  li t0, 45
  bne s0, t0, fail
  li t0, 67
  bne a3, t0, fail
  li t0, 89
  bne t6, t0, fail
  bne sp, s1, fail
  la t0, tohost
  li t1, 1
  sw t1, 0(t0)
spin: j spin
callee:
  ret
fail:
  la t0, tohost
  li t1, 3
  sw t1, 0(t0)
  j fail
''', True)

    def test_unknown_indirect_address_fails(self):
        # 0x80000004 is the second word of LI, not an exported block entry.
        # Blind source_to_block lookup would incorrectly restart its containing
        # block; the resident manager must reject this exact virtual PC instead.
        self.run_fixture('''
  li t0, 0x80000004
  jr t0
spin: j spin
''', False)

    def test_unknown_indirect_with_chaining(self):
        # Exact-entry lookup must still reject a middle-of-block JALR with links.
        self.run_fixture('''
  li t0, 0x80000004
  jr t0
spin: j spin
''', False, chain=True)


if __name__ == '__main__':
    unittest.main()

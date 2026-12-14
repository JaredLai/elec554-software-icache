"""Execute identical workload ELFs with direct chaining off/on.
Missing toolchains are reported as skips, never as execution evidence.
"""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'preprocessing'))
from build_runtime import build
CC = os.environ.get('RISCV_GCC') or shutil.which('riscv64-unknown-elf-gcc')
SIM = ROOT / 'simulator/mpact-riscv/bazel-bin/riscv/rv32g_sim'

@unittest.skipUnless(CC and SIM.is_file(), 'RISC-V GCC and MPACT required')
class ChainingTests(unittest.TestCase):
    def test_workloads_and_eviction(self):
        for bench in ('fib', 'fsm', 'matmul', 'qsort'):
            for capacity in (1, 2, 8):
                with self.subTest(benchmark=bench, capacity=capacity):
                    counts = []
                    for chain in (False, True):
                        with tempfile.TemporaryDirectory() as temp:
                            out = Path(temp) / 'runtime'
                            elf = build(ROOT / f'benchmarks/{bench}.elf', out,
                                        capacity, CC, chain=chain)
                            run = subprocess.run([str(SIM), '--exit_on_tohost',
                                f'--output_dir={out}', str(elf)], text=True,
                                capture_output=True, timeout=120)
                            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
                            self.assertIn('PASS', run.stdout + run.stderr)
                            proto = (out / 'runtime.proto').read_text()
                            match = re.search(r'name: "num_instructions"\s+uint64_value: (\d+)', proto)
                            self.assertIsNotNone(match)
                            counts.append(int(match.group(1)))
                    print(f'{bench} capacity={capacity}: off={counts[0]} on={counts[1]}', flush=True)
                    # No universal speedup assertion: link maintenance can cost more.

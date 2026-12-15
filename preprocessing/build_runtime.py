#!/usr/bin/env python3
"""Package transformed instruction slots and a resident FIFO manager into an ELF.

Original data/BSS keep their VMAs, but original executable .text is NOT copied.
The fixed prototype layout is intentionally bounded and rejects overlap rather
than silently moving application addresses. Outputs must go to a new directory.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess

from rewrite_rv32 import rewrite, Unsupported

ROOT = Path(__file__).resolve().parents[1]
MANAGER = 0x81000000
CACHE = 0x82000000
BACKING = 0x83000000


def original_layout(path):
    """Read original NOBITS ranges and the tohost symbol from the ELF."""
    raw = path.read_bytes()
    shoff = struct.unpack_from('<I', raw, 32)[0]
    count = struct.unpack_from('<H', raw, 48)[0]
    sections = [struct.unpack_from('<10I', raw, shoff + 40*i) for i in range(count)]
    bss = [(s[3], s[5]) for s in sections if s[1] == 8 and s[2] & 2 and s[5]]
    tohost = None
    for s in sections:
        if s[1] != 2:
            continue
        strings = sections[s[6]]
        names = raw[strings[4]:strings[4] + strings[5]]
        for offset in range(s[4], s[4] + s[5], 16):
            name, value, _, _, _, _ = struct.unpack_from('<IIIBBH', raw, offset)
            if names[name:names.find(b'\0', name)] == b'tohost':
                tohost = value
    if tohost is None:
        raise Unsupported('prototype runtime requires original tohost symbol')
    return bss, tohost


def build(elf, out, capacity, cc, chain=False):
    manifest, image, data_image = rewrite(elf)
    bss, tohost = original_layout(elf)
    # Keep the manager/cache outside application data, virtual text and stack.
    # An application with a different memory map needs an explicit new layout.
    ranges = [(manifest['text_base'], manifest['text_size'])] + bss
    ranges += [(s['virtual_address'], s['size']) for s in manifest['initialized_data_sections']]
    if any(start < 0x80000000 or start + size >= MANAGER - 0x10000 for start, size in ranges):
        raise Unsupported('application outside supported 0x80000000..0x80feffff layout')
    if not any(start <= tohost and tohost + 4 <= start + size for start, size in bss):
        raise Unsupported('tohost must be in original BSS')
    out.mkdir(parents=True, exist_ok=False)
    (out / 'blocks.bin').write_bytes(image)
    (out / 'data.bin').write_bytes(data_image)
    (out / 'destinations.json').write_text(json.dumps(manifest['destinations'], indent=2) + '\n')
    (out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    rows = []
    for block in manifest['blocks']:
        # Dense per-word exit records make a trapped physical word unambiguous.
        cells = ['{0}'] * 8
        for e in block['exits']:
            indirect = e['kind'] == 'indirect'
            cells[e['word_index']] = '{1,%d,%d,%du,%du}' % (
                indirect, e.get('rs1', 0), e.get('imm', 0) & 0xffffffff,
                e.get('target_block_id', 0))
        rows.append('{' + ','.join(cells) + '}')
    header = f'''/* Generated instruction images and per-word exit descriptors. */
#define CACHE_CAPACITY {capacity}
#define BLOCK_COUNT {manifest['block_count']}
#define ENTRY_BLOCK {manifest['entry_block_id']}
struct Exit {{ uint32_t valid, indirect, rs1, imm, target; }};
static const volatile uint32_t block_images[BLOCK_COUNT][8]
    __attribute__((section(".backing"), aligned(32))) = {{
'''
    header += ',\n'.join('{' + ','.join(f'{w}u' for w in b['words']) + '}' for b in manifest['blocks'])
    header += '\n};\nstatic const struct Exit exits[BLOCK_COUNT][8] = {\n' + ',\n'.join(rows) + '\n};\n'
    # Sorted exact-entry index supports bounded binary search for indirect JALR.
    # Preserve block IDs independently of address order.
    entries = sorted((b['virtual_entry'], b['id']) for b in manifest['blocks'])
    if len({pc for pc, _ in entries}) != len(entries):
        raise Unsupported('duplicate virtual block entry')
    header += 'struct VirtualEntry { uint32_t pc, block; };\n'
    header += 'static const struct VirtualEntry virtual_entry_index[BLOCK_COUNT] = {'
    header += ','.join(f'{{{pc}u,{block}u}}' for pc, block in entries) + '};\n'
    (out / 'image.h').write_text(header)
    assembly, layout = [], []
    # Embed bytes directly to avoid absolute-path .incbin dependencies in the
    # generated assembly. These bytes are data, never reconstructed C objects.
    for i, s in enumerate(manifest['initialized_data_sections']):
        raw = data_image[s['image_offset']:s['image_offset'] + s['size']]
        assembly += [f'.section .app_data_{i},"aw"', '.byte ' + ','.join(str(b) for b in raw)]
        layout += [f'.app_data_{i} 0x{s["virtual_address"]:x} : {{ *(.app_data_{i}) }}']
    for i, (start, size) in enumerate(bss):
        layout += [f'.app_bss_{i} 0x{start:x} (NOLOAD) : {{ . += {size}; }}']
    (out / 'app_data.S').write_text('\n'.join(assembly) + '\n')
    (out / 'link.ld').write_text('''OUTPUT_ARCH(riscv)
ENTRY(_start)
SECTIONS {
''' + '\n'.join(layout) + f'''
 tohost = 0x{tohost:x};
 . = 0x{MANAGER:x};
 .text : {{ __resident_text_begin = .; *(.text.start) *(.text*) __resident_text_end = .; }}
 .rodata : {{ *(.rodata*) *(.srodata*) }}
 .data : {{ *(.data*) *(.sdata*) }}
 .bss (NOLOAD) : {{ *(.bss*) *(.sbss*) *(COMMON) }}
 __resident_end = .;
 ASSERT(. < 0x{CACHE:x}, "resident manager overlaps cache")
 .cache 0x{CACHE:x} (NOLOAD) : {{ cache_slots = .; . += {capacity * 32}; __cache_end = .; }}
 .backing 0x{BACKING:x} : {{ __backing_begin = .; *(.backing) __backing_end = .; }}
 /DISCARD/ : {{ *(.comment) *(.eh_frame*) }}
}}
''')
    command = [str(cc), f'-DCHAIN_ENABLED={int(chain)}', '-march=rv32im_zicsr_zifencei', '-mabi=ilp32', '-O2',
               '-msmall-data-limit=0', '-mno-relax', '-ffreestanding', '-fno-builtin',
               '-Wall', '-Wextra', '-Werror',
               '-nostdlib', '-I', str(out), f'-Wl,-T,{out / "link.ld"}',
               f'-Wl,-Map,{out / "runtime.map"}', str(ROOT / 'runtime/entry.S'),
               str(ROOT / 'runtime/manager.c'), str(out / 'app_data.S'),
               '-o', str(out / 'runtime.elf')]
    subprocess.run(command, check=True)
    # The symbol interval includes resident code, tables, state, alignment and
    # both stacks, but excludes original application storage and backing images.
    nm = subprocess.check_output([str(cc), '-print-prog-name=nm'], text=True).strip()
    symbols = {line.split()[2]: int(line.split()[0], 16)
               for line in subprocess.check_output([nm, str(out / 'runtime.elf')], text=True).splitlines()
               if len(line.split()) == 3 and line.split()[1].upper() != 'U'}
    (out / 'build.json').write_text(json.dumps({
        'schema': 'rv32-runtime-build-v1', 'capacity_blocks': capacity,
        'chain': bool(chain),
        'memory_bytes': {'resident': symbols['__resident_end'] - MANAGER,
                         'slots': capacity * 32, 'backing_images': len(image)},
        'memory_regions': {name: symbols[name] for name in
                           ('__resident_text_begin', '__resident_text_end', '__resident_end',
                            'cache_slots', '__cache_end', '__backing_begin', '__backing_end')},
        'input_sha256': manifest['input_sha256'], 'command': command,
        'runtime_elf_sha256': hashlib.sha256((out / 'runtime.elf').read_bytes()).hexdigest(),
        'compiler': subprocess.check_output([str(cc), '--version'], text=True).splitlines()[0],
        'source_sha256': {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
                          for p in [ROOT / 'runtime/entry.S', ROOT / 'runtime/manager.c',
                                    ROOT / 'preprocessing/rewrite_rv32.py', Path(__file__).resolve()]}
    }, indent=2) + '\n')
    return out / 'runtime.elf'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('elf', type=Path)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--chain', choices=('off', 'on'), default='off')
    parser.add_argument('--capacity', type=int, default=8)
    parser.add_argument('--cc', default=os.environ.get('RISCV_GCC') or shutil.which('riscv64-unknown-elf-gcc')
                        or str(ROOT / '.tools/usr/bin/riscv64-unknown-elf-gcc'))
    args = parser.parse_args()
    if not 1 <= args.capacity <= 1024:
        parser.error('capacity must be 1..1024')
    try:
        print(build(args.elf.resolve(), args.out.resolve(), args.capacity, args.cc, chain=args.chain == 'on'))
    except (Unsupported, OSError, subprocess.CalledProcessError) as exc:
        parser.exit(2, f'runtime build failed: {exc}\n')


if __name__ == '__main__':
    main()

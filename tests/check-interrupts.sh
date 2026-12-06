#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
TEST_DIR=$(mktemp -d)
trap 'rm -rf "$TEST_DIR"' EXIT HUP INT TERM
HOST_CC=${HOST_CC:-cc}
"$HOST_CC" -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined \
  tests/interrupts.c -o "$TEST_DIR/check"
ASAN_OPTIONS=detect_leaks=0 "$TEST_DIR/check"
"${PYTHON:-python3}" tests/check-interrupt-code.py "${OBJDUMP:-i686-elf-objdump}" kernel/myos.kernel
"${PYTHON:-python3}" - "$TEST_DIR" <<'PY'
import os, pathlib, shlex, struct, subprocess, sys
objdump = os.environ.get("OBJDUMP", "i686-elf-objdump")
nm = os.environ.get("NM", "i686-elf-nm")
cc = shlex.split(os.environ.get("CC", "i686-elf-gcc"))
directory = pathlib.Path(sys.argv[1])
dump = subprocess.check_output([objdump, '-d', '--no-show-raw-insn', 'kernel/myos.kernel'], text=True)
import re
blocks = {}
name = None
for line in dump.splitlines():
    symbol = re.match(r'^[0-9a-f]+ <([^>]+)>:', line)
    if symbol:
        name = symbol[1]
        blocks[name] = []
    elif name:
        push = re.search(r'\bpush[l]?\s+\$0x([0-9a-f]+)', line)
        if push:
            blocks[name].append(int(push[1], 16))
errors = {8, 10, 11, 12, 13, 14, 17, 21, 29, 30}
for vector in range(32):
    assert blocks['isr' + str(vector)] == ([vector] if vector in errors else [0, vector])
for irq in range(16):
    assert blocks['irq' + str(irq)] == [0, irq + 32]
print('All 48 assembled stubs have the expected vector/error normalization.')
image = bytearray(pathlib.Path('kernel/myos.kernel').read_bytes())
symbols = subprocess.check_output([nm, 'kernel/myos.kernel'], text=True)
address = int(next(line.split()[0] for line in symbols.splitlines() if line.endswith(' T irq_handler')), 16)
phoff = struct.unpack_from('<I', image, 28)[0]
size, count = struct.unpack_from('<HH', image, 42)
for index in range(count):
    kind, offset, virtual, _, length = struct.unpack_from('<IIIII', image, phoff + index * size)
    if kind == 1 and virtual <= address < virtual + length:
        position = offset + address - virtual
        image[position:position+2] = b'\xd9\xd0'  # FNOP, never executed.
        break
else:
    raise AssertionError('irq_handler not in a file-backed LOAD segment')
bad = directory / 'bad.kernel'
bad.write_bytes(image)
result = subprocess.run([sys.executable, 'tests/check-interrupt-code.py', objdump, str(bad)], capture_output=True, text=True)
assert result.returncode != 0 and 'Prohibited interrupt instruction' in result.stderr
result = subprocess.run(cc + ['-ffreestanding', '-mgeneral-regs-only', '-x', 'c', '-c', '-', '-o', str(directory / 'bad.o')],
                        input='void bad(void) { double x; __asm__ volatile ("fldz" : "=t"(x)); }', capture_output=True, text=True)
assert result.returncode != 0, 'Compiler accepted an x87 register constraint in integer-only mode'
print('Negative controls: compiler rejects x87 register allocation; linked-code checker rejects injected FNOP.')
PY

#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
TEST_DIR=$(mktemp -d)
trap 'rm -rf "$TEST_DIR"' EXIT HUP INT TERM
for CONFIG in production instrumented; do
FLAGS=""
if [ "$CONFIG" = instrumented ]; then FLAGS="-DHOBBYOS_PERF=1"; fi
"${HOST_CC:-cc}" $FLAGS -std=gnu11 -O2 -fstrict-aliasing -g -Wall -Wextra -Werror -ffreestanding -fno-builtin \
    -fsanitize=address,undefined -idirafter libc/include -Ikernel/include \
    tests/terminal.c kernel/src/font.c kernel/src/present.c kernel/arch/i386/present.c kernel/src/workload.c libc/stdio/format.c -o "$TEST_DIR/terminal"
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 "$TEST_DIR/terminal"
done

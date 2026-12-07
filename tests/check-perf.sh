#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
TEST_DIR=$(mktemp -d)
trap 'rm -rf "$TEST_DIR"' EXIT HUP INT TERM
HOST_CC=${HOST_CC:-cc}
for TEST in perf perf-clock present; do
    OPTIMIZE="-O1"
    if [ "$TEST" = present ]; then OPTIMIZE="-O2 -fstrict-aliasing"; fi
    "$HOST_CC" -std=gnu11 $OPTIMIZE -g -Wall -Wextra -Werror -ffreestanding -fno-builtin \
        -DHOBBYOS_PERF=1 -fsanitize=address,undefined -idirafter libc/include -Ikernel/include \
        tests/"$TEST".c kernel/src/perf_math.c kernel/src/present.c kernel/arch/i386/present.c kernel/arch/i386/perf_memory.c libc/stdio/format.c -o "$TEST_DIR/$TEST"
    ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 "$TEST_DIR/$TEST"
done

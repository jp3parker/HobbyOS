#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
TEST_DIR=$(mktemp -d)
trap 'rm -rf "$TEST_DIR"' EXIT HUP INT TERM
HOST_CC=${HOST_CC:-cc}
"$HOST_CC" -std=gnu11 -Wall -Wextra -Werror -ffreestanding -fno-builtin \
  -idirafter libc/include -Dprintf=diagnostic_printf -Dputchar=test_putchar \
  -c libc/stdio/printf.c -o "$TEST_DIR/printf.o"
"$HOST_CC" -std=gnu11 -Wall -Wextra -Werror -ffreestanding -fno-builtin \
  -fsanitize=address,undefined -idirafter libc/include -Ikernel/include \
  tests/observability.c libc/stdio/format.c "$TEST_DIR/printf.o" \
  -o "$TEST_DIR/check"
# LeakSanitizer cannot run under some sandbox/ptrace hosts. These tests make
# no allocations; retain AddressSanitizer and UndefinedBehaviorSanitizer.
ASAN_OPTIONS=detect_leaks=0 "$TEST_DIR/check"

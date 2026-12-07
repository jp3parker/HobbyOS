#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
TEST_DIR=$(mktemp -d)
trap 'rm -rf "$TEST_DIR"' EXIT HUP INT TERM
HOST_CC=${HOST_CC:-cc}
"$HOST_CC" -std=gnu11 -O1 -g -Wall -Wextra -Werror -ffreestanding -fno-builtin \
  -fsanitize=address,undefined -idirafter libc/include -Ikernel/include \
  tests/framebuffer.c kernel/src/present.c -o "$TEST_DIR/check"
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 "$TEST_DIR/check"

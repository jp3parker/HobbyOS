#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
TEST_DIR=$(mktemp -d)
trap 'rm -rf "$TEST_DIR"' EXIT HUP INT TERM
for TEST in keyboard keyboard-controller; do
    "${HOST_CC:-cc}" -std=gnu11 -O2 -g -Wall -Wextra -Werror -ffreestanding -fno-builtin \
        -fsanitize=address,undefined -idirafter libc/include -Ikernel/include \
        tests/"$TEST".c -o "$TEST_DIR/$TEST"
    ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 "$TEST_DIR/$TEST"
done

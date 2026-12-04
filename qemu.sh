#!/bin/sh
set -e
. ./config.sh

log_message "$LOG_STEP" "Validating bootable image dependencies..."
. ./iso.sh || { log_message "$LOG_ERR" "ISO validation failed. Cannot boot QEMU."; exit 1; }

ARCH=$(./target-triplet-to-arch.sh "$HOST")

log_message "$LOG_STEP" "Launching QEMU Emulator ($ARCH)..."
# Linux uses QEMU's compiled-in default. Preserve the existing macOS display,
# and allow e.g. QEMU_DISPLAY=gtk, sdl, or none on either platform.
if [ -z "${QEMU_DISPLAY:-}" ]; then
  case "$(uname -s)" in
    Darwin) QEMU_DISPLAY=cocoa,zoom-to-fit=on ;;
  esac
fi
if [ -n "${QEMU_DISPLAY:-}" ]; then
  set -- -display "$QEMU_DISPLAY" "$@"
fi
exec qemu-system-"$ARCH" -cdrom "$ISO_IMAGE" "$@"

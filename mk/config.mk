# Shared defaults. Environment and make command-line overrides are respected.
ROOT_DIR := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
HOST ?= i686-elf
ifeq ($(origin CC),default)
CC := $(HOST)-gcc
endif
CC ?= $(HOST)-gcc
ifeq ($(origin AR),default)
AR := $(HOST)-ar
endif
AR ?= $(HOST)-ar
AS := $(if $(filter default undefined,$(origin AS)),$(HOST)-as,$(AS))
LD := $(if $(filter default undefined,$(origin LD)),$(HOST)-ld,$(LD))
OBJDUMP ?= $(HOST)-objdump
NM ?= $(HOST)-nm
READELF ?= $(HOST)-readelf
HOST_CC ?= cc
PYTHON ?= python3
GRUB_FILE ?= grub-file
GRUB_MKRESCUE ?= grub-mkrescue
GRUB_FLAGS ?=
QEMU ?= qemu-system-i386
QEMU_ARGS ?=
QEMU_GDB ?= 127.0.0.1:1234
GDB ?= gdb
CFLAGS ?= -O2 -g
CPPFLAGS ?=
LDFLAGS ?=
PERF ?= 0
ifeq ($(PERF),0)
else ifeq ($(PERF),1)
else
$(error PERF must be 0 or 1)
endif
ifeq ($(PERF),1)
BUILD_DIR ?= $(ROOT_DIR)/.build/perf
SYSROOT ?= $(ROOT_DIR)/.build/perf/sysroot
ISO_DIR ?= $(ROOT_DIR)/.build/perf/isodir
ISO_IMAGE ?= $(ROOT_DIR)/myos-perf.iso
endif
BUILD_DIR ?= $(ROOT_DIR)/.build
SYSROOT ?= $(ROOT_DIR)/sysroot
ISO_DIR ?= $(ROOT_DIR)/isodir
ISO_IMAGE ?= $(ROOT_DIR)/myos.iso
# Command-line relative paths have the same root in both recursive projects.
override BUILD_DIR := $(abspath $(if $(filter /%,$(BUILD_DIR)),$(BUILD_DIR),$(ROOT_DIR)/$(BUILD_DIR)))
override SYSROOT := $(abspath $(if $(filter /%,$(SYSROOT)),$(SYSROOT),$(ROOT_DIR)/$(SYSROOT)))
override ISO_DIR := $(abspath $(if $(filter /%,$(ISO_DIR)),$(ISO_DIR),$(ROOT_DIR)/$(ISO_DIR)))
override ISO_IMAGE := $(abspath $(if $(filter /%,$(ISO_IMAGE)),$(ISO_IMAGE),$(ROOT_DIR)/$(ISO_IMAGE)))
PREFIX ?= /usr
INCLUDEDIR ?= $(PREFIX)/include
LIBDIR ?= $(PREFIX)/lib
BOOTDIR ?= /boot
TARGET_CPPFLAGS = --sysroot=$(SYSROOT) -isystem =$(INCLUDEDIR)
export ROOT_DIR HOST CC AR AS LD OBJDUMP NM READELF HOST_CC PYTHON MAKE
export GRUB_FILE GRUB_MKRESCUE GRUB_FLAGS QEMU QEMU_ARGS QEMU_GDB GDB
export PERF
export CFLAGS CPPFLAGS LDFLAGS BUILD_DIR SYSROOT ISO_DIR ISO_IMAGE
export PREFIX INCLUDEDIR LIBDIR BOOTDIR

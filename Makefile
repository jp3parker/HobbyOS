.DEFAULT_GOAL := all
include mk/config.mk
.PHONY: all build headers libk kernel iso run debug test smoke check test-build test-framebuffer-boot perf-smoke present-smoke terminal-smoke keyboard-smoke test-keyboard-overflow doctor clean
all: kernel
build: all
headers:
	@$(PYTHON) scripts/stage-headers.py
libk: headers
	+$(MAKE) -C libc install
kernel: libk
	+$(MAKE) -C kernel install
iso: kernel
	@$(PYTHON) scripts/doctor.py iso
	@$(PYTHON) scripts/make-iso.py
run: iso
	@$(PYTHON) scripts/run-qemu.py
debug: iso
	@$(PYTHON) scripts/doctor.py debug
	@$(PYTHON) scripts/run-qemu.py --debug
test: all
	@$(PYTHON) scripts/doctor.py test
	sh tests/check-observability.sh
	sh tests/check-interrupts.sh
	sh tests/check-framebuffer.sh
	sh tests/check-perf.sh
	sh tests/check-terminal.sh
	sh tests/check-keyboard.sh
smoke: iso
	@$(PYTHON) tests/smoke.py --no-build
check: test smoke
perf-smoke: iso
	@$(PYTHON) tests/check-perf-runtime.py
present-smoke: iso
	@$(PYTHON) tests/check-present-runtime.py
terminal-smoke: iso
	@$(PYTHON) tests/check-terminal-runtime.py
keyboard-smoke: iso
	@$(PYTHON) tests/check-keyboard-runtime.py
test-keyboard-overflow:
	@$(PYTHON) tests/check-keyboard-overflow.py
test-build:
	@$(PYTHON) tests/check-build.py
test-framebuffer-boot:
	@$(PYTHON) tests/check-framebuffer-boot.py
doctor:
	@$(PYTHON) scripts/doctor.py $(or $(PROFILE),all)
clean:
	+$(MAKE) -C kernel clean
	+$(MAKE) -C libc clean
	@$(PYTHON) scripts/clean.py

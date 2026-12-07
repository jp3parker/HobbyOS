.DEFAULT_GOAL := all
.DELETE_ON_ERROR:
include ../mk/config.mk
HOSTARCH := $(shell ../target-triplet-to-arch.sh $(HOST))
ARCHDIR := arch/$(HOSTARCH)
include $(ARCHDIR)/make.config
KERNEL_CFLAGS := $(CFLAGS) -std=gnu11 -ffreestanding -Wall -Wextra $(KERNEL_ARCH_CFLAGS)
KERNEL_CPPFLAGS := $(TARGET_CPPFLAGS) $(CPPFLAGS) -D__is_kernel -Iinclude $(KERNEL_ARCH_CPPFLAGS)
KERNEL_LDFLAGS := $(LDFLAGS) $(KERNEL_ARCH_LDFLAGS)
KERNEL_OBJS := $(KERNEL_ARCH_OBJS) src/log.o src/panic.o src/gfx.o src/display.o \
src/renderer.o src/torus.o src/donut.o src/kernel.o src/present.o src/font.o src/terminal.o src/terminal_demo.o src/workload.o src/keyboard_decode.o src/keyboard_input.o src/keyboard_demo.o
ifeq ($(PERF),1)
KERNEL_CPPFLAGS += -DHOBBYOS_PERF=1
KERNEL_OBJS += $(ARCHDIR)/perf_clock.o src/perf_math.o src/perf.o $(ARCHDIR)/present.o $(ARCHDIR)/perf_memory.o
endif
INTEGER_FLAGS := -mgeneral-regs-only
INTERRUPT_SAFE_OBJS := $(filter-out src/renderer.o src/torus.o src/donut.o,$(KERNEL_OBJS))
$(INTERRUPT_SAFE_OBJS): PRIVATE_CFLAGS := $(INTEGER_FLAGS)
C_OBJS := $(filter-out $(ARCHDIR)/boot.o $(ARCHDIR)/gdt_flush.o $(ARCHDIR)/idt_flush.o $(ARCHDIR)/isr.o,$(KERNEL_OBJS))
ASM_OBJS := $(filter-out $(C_OBJS),$(KERNEL_OBJS)) $(ARCHDIR)/crti.o $(ARCHDIR)/crtn.o
CRT_OBJS := $(ARCHDIR)/crtbegin.o $(ARCHDIR)/crtend.o
OBJS := $(ARCHDIR)/crti.o $(ARCHDIR)/crtbegin.o $(KERNEL_OBJS) $(ARCHDIR)/crtend.o $(ARCHDIR)/crtn.o
LIBK := $(SYSROOT)$(LIBDIR)/libk.a
KERNEL_LIBS := $(LIBS) -nostdlib $(LIBK) -lgcc $(KERNEL_ARCH_LIBS)
KERNEL_CONFIG_FILES := Makefile $(ARCHDIR)/make.config ../mk/config.mk
# These objects are shared across output-directory selections: keep their
# active configuration beside them, not in a selectable/cached BUILD_DIR.
C_CONFIG := .build-config/c.json
ASM_CONFIG := .build-config/as.json
CRT_CONFIG := .build-config/crt.json
LINK_CONFIG := .build-config/link.json
export KERNEL_CFLAGS KERNEL_CPPFLAGS KERNEL_LDFLAGS KERNEL_LIBS KERNEL_OBJS
export INTEGER_FLAGS INTERRUPT_SAFE_OBJS KERNEL_CONFIG_FILES
.PHONY: all install install-headers install-kernel clean FORCE
all: myos.kernel
FORCE:
$(C_CONFIG): FORCE
	@$(PYTHON) ../scripts/config-stamp.py $@ CC KERNEL_CFLAGS KERNEL_CPPFLAGS INTEGER_FLAGS INTERRUPT_SAFE_OBJS KERNEL_CONFIG_FILES
$(ASM_CONFIG): FORCE
	@$(PYTHON) ../scripts/config-stamp.py $@ CC KERNEL_CFLAGS KERNEL_CPPFLAGS KERNEL_CONFIG_FILES
$(CRT_CONFIG): FORCE
	@$(PYTHON) ../scripts/config-stamp.py $@ CC KERNEL_CFLAGS KERNEL_LDFLAGS KERNEL_CONFIG_FILES
$(LINK_CONFIG): FORCE
	@$(PYTHON) ../scripts/config-stamp.py $@ CC OBJDUMP GRUB_FILE KERNEL_CFLAGS KERNEL_LDFLAGS KERNEL_LIBS KERNEL_OBJS KERNEL_CONFIG_FILES
$(C_OBJS): $(C_CONFIG)
$(ASM_OBJS): $(ASM_CONFIG)
$(CRT_OBJS): $(CRT_CONFIG)
myos.kernel: $(OBJS) $(LIBK) $(ARCHDIR)/linker.ld $(LINK_CONFIG) ../tests/check-interrupt-code.py
	$(CC) --sysroot=$(SYSROOT) -T $(ARCHDIR)/linker.ld -o $@.tmp $(KERNEL_CFLAGS) $(KERNEL_LDFLAGS) $(ARCHDIR)/crti.o $(ARCHDIR)/crtbegin.o $(KERNEL_OBJS) $(KERNEL_LIBS) $(ARCHDIR)/crtend.o $(ARCHDIR)/crtn.o
	$(GRUB_FILE) --is-x86-multiboot $@.tmp
	$(PYTHON) ../tests/check-interrupt-code.py $(OBJDUMP) $@.tmp
	mv $@.tmp $@
$(LIBK):
	@echo "Missing staged libk: build from the repository root with make" >&2
	@exit 1
$(CRT_OBJS):
	OBJ=`$(CC) --sysroot=$(SYSROOT) $(KERNEL_CFLAGS) $(KERNEL_LDFLAGS) -print-file-name=$(@F)`; $(PYTHON) ../scripts/copy-file.py "$$OBJ" "$@"
%.o: %.c
	$(CC) $(KERNEL_CPPFLAGS) $(KERNEL_CFLAGS) $(PRIVATE_CFLAGS) -MD -MP -c $< -o $@
%.o: %.S
	$(CC) $(KERNEL_CPPFLAGS) $(KERNEL_CFLAGS) -MD -MP -c $< -o $@
install: install-kernel
install-headers:
	@$(PYTHON) ../scripts/stage-headers.py
install-kernel: myos.kernel
	@$(PYTHON) ../scripts/copy-file.py myos.kernel $(SYSROOT)$(BOOTDIR)/myos.kernel
clean:
	rm -f myos.kernel myos.kernel.tmp $(OBJS) $(OBJS:.o=.d) $(wildcard *.o */*.o */*/*.o *.d */*.d */*/*.d)
	rm -rf .build-config
-include $(OBJS:.o=.d)

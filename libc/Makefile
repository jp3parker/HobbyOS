.DEFAULT_GOAL := all
.DELETE_ON_ERROR:
include ../mk/config.mk
HOSTARCH := $(shell ../target-triplet-to-arch.sh $(HOST))
ARCHDIR := arch/$(HOSTARCH)
include $(ARCHDIR)/make.config
LIBK_CFLAGS := $(CFLAGS) -std=gnu11 -ffreestanding -Wall -Wextra $(KERNEL_ARCH_CFLAGS)
LIBK_CPPFLAGS := $(TARGET_CPPFLAGS) $(CPPFLAGS) -D__is_libc -D__is_libk -Iinclude $(KERNEL_ARCH_CPPFLAGS)
LIBK_OBJS := $(ARCH_FREEOBJS:.o=.libk.o) stdio/printf.libk.o stdio/format.libk.o stdio/putchar.libk.o stdio/puts.libk.o \
math/trig.libk.o unistd/sleep.libk.o stdlib/abort.libk.o string/memcmp.libk.o \
string/memcpy.libk.o string/memmove.libk.o string/memset.libk.o string/strlen.libk.o
INTEGER_FLAGS := -mgeneral-regs-only
$(filter-out math/trig.libk.o,$(LIBK_OBJS)): PRIVATE_CFLAGS := $(INTEGER_FLAGS)
LIBK_CONFIG_FILES := Makefile ../mk/config.mk $(ARCHDIR)/make.config
C_CONFIG := .build-config/c.json
AR_CONFIG := .build-config/ar.json
ifeq ($(origin ARFLAGS),default)
ARFLAGS := rcs
endif
ARFLAGS ?= rcs
export LIBK_CFLAGS LIBK_CPPFLAGS LIBK_OBJS INTEGER_FLAGS LIBK_CONFIG_FILES ARFLAGS
.PHONY: all install install-headers install-libs clean FORCE
all: libk.a
FORCE:
$(C_CONFIG): FORCE
	@$(PYTHON) ../scripts/config-stamp.py $@ CC LIBK_CFLAGS LIBK_CPPFLAGS INTEGER_FLAGS LIBK_CONFIG_FILES
$(AR_CONFIG): FORCE
	@$(PYTHON) ../scripts/config-stamp.py $@ AR ARFLAGS LIBK_OBJS LIBK_CONFIG_FILES
$(LIBK_OBJS): $(C_CONFIG)
libk.a: $(LIBK_OBJS) $(AR_CONFIG)
	rm -f $@.tmp
	$(AR) $(ARFLAGS) $@.tmp $(LIBK_OBJS)
	mv $@.tmp $@
%.libk.o: %.c
	$(CC) $(LIBK_CPPFLAGS) $(LIBK_CFLAGS) $(PRIVATE_CFLAGS) -MD -MP -c $< -o $@
%.libk.o: %.S
	$(CC) $(LIBK_CPPFLAGS) $(LIBK_CFLAGS) -MD -MP -c $< -o $@
install: install-libs
install-headers:
	@$(PYTHON) ../scripts/stage-headers.py
install-libs: libk.a
	@$(PYTHON) ../scripts/copy-file.py libk.a $(SYSROOT)$(LIBDIR)/libk.a
clean:
	rm -f libk.a libk.a.tmp libc.a $(LIBK_OBJS) $(LIBK_OBJS:.o=.d) $(wildcard *.o */*.o */*/*.o *.d */*.d */*/*.d)
	rm -rf .build-config
-include $(LIBK_OBJS:.o=.d)

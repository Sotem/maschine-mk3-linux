# mk3 kernel module Makefile.
#
# KDIR defaults to the devshell's KERNEL_DEV (nix flake); override to
# /lib/modules/$(uname -r)/build on a non-NixOS setup.
KDIR ?= $(KERNEL_DEV)
ifeq ($(KDIR),)
KDIR := /lib/modules/$(shell uname -r)/build
endif

obj-m := mk3.o
mk3-y := mk3_drv.o mk3_hid.o mk3_input.o mk3_midi.o mk3_usb.o mk3_sysfs.o \
         mk3-core/control_table.o mk3-core/palette.o mk3-core/curve.o \
         mk3-core/mk3_cfg.o mk3-core/default_map.o mk3-core/led_render.o

ccflags-y += -I$(src)/mk3-core

# curve.c is the only module object using floating point (the velocity/
# pressure curve LUTs, computed at config-apply time under kernel_fpu_begin);
# the kernel disables SSE globally, so re-enable it for just that object.
CFLAGS_mk3-core/curve.o += -msse -msse2

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean

# nix/flake build: installs mk3.ko under $(INSTALL_MOD_PATH)/lib/modules/$(KVER)
modules_install:
	$(MAKE) -C $(KDIR) M=$(CURDIR) INSTALL_MOD_PATH=$(INSTALL_MOD_PATH) modules_install

load: all
	insmod ./mk3.ko

unload:
	rmmod mk3

.PHONY: all clean load unload

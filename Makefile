# LinOS-Lite
# Build produces a bootable raw disk image: build/linos-lite.img

# Toolchain. The defaults work on the development machine; override with, e.g.,
# make TOOLBIN=/usr/bin NASM=nasm PYTHON=python3 on other systems.
TOOLBIN ?= C:/msys64/ucrt64/bin
CC      := $(TOOLBIN)/gcc.exe
LD      := $(TOOLBIN)/ld.exe
NASM    ?= C:/msys64/clang64/bin/nasm.exe
PYTHON  ?= py -3

CFLAGS := -std=gnu17 -Wall -Wextra -Werror \
	-ffreestanding -fno-stack-protector -mno-red-zone -mno-sse -mno-mmx -mno-sse2 -mno-80387 \
	-m64 -fno-asynchronous-unwind-tables -fno-exceptions -fno-pic -fno-pie -O2 \
	-Iinclude

BUILD := build
OBJ   := $(BUILD)/obj

KERNEL_OBJS := \
	$(OBJ)/entry.o \
	$(OBJ)/isr.o \
	$(OBJ)/kmain.o \
	$(OBJ)/console.o \
	$(OBJ)/serial.o \
	$(OBJ)/printf.o \
	$(OBJ)/string.o \
	$(OBJ)/exit.o \
	$(OBJ)/gdt.o \
	$(OBJ)/idt.o \
	$(OBJ)/pic.o \
	$(OBJ)/pit.o \
	$(OBJ)/keyboard.o \
	$(OBJ)/pmm.o \
	$(OBJ)/paging.o \
	$(OBJ)/heap.o \
	$(OBJ)/vfs.o \
	$(OBJ)/shell.o \
	$(OBJ)/sched.o \
	$(OBJ)/panic.o

KERNEL_BIN := $(BUILD)/kernel.bin
KERNEL_PE  := $(BUILD)/kernel.pe
KERNEL_ELF := $(BUILD)/kernel.elf
BOOT_BIN   := $(BUILD)/boot.bin
IMAGE      := $(BUILD)/linos-lite.img
USB_IMAGE  := $(BUILD)/linos-lite-usb.img
LINKMAP    := $(BUILD)/kernel.linkmap
MAP        := $(BUILD)/kernel.map

QEMU ?= qemu-system-x86_64
QEMUFLAGS := -m 256M -no-reboot -display none -serial stdio \
	-drive file=$(IMAGE),format=raw,if=ide \
	-device isa-debug-exit,iobase=0xf4,iosize=0x04

# Target object format. Windows keeps the PE/COFF pipeline (byte-stable
# release images). Any other host builds native ELF with its regular
# gcc/ld/NASM, which is all `make test` needs there. Override with
# KFORMAT=pe or KFORMAT=elf.
ifeq ($(OS),Windows_NT)
KFORMAT ?= pe
else
KFORMAT ?= elf
endif

ifeq ($(KFORMAT),pe)
NASM_FMT := win64
KERNEL_LINK := $(KERNEL_PE)
EXTRACTOR  := tools/pe2flat.py
LDFLAGS    := -m i386pep -nostdlib --image-base 0x100000
else
NASM_FMT := elf64
KERNEL_LINK := $(KERNEL_ELF)
EXTRACTOR  := tools/elf2flat.py
LDFLAGS    := -m elf_x86_64 -n -N -Ttext 0x100000
endif

.PHONY: all clean image usb dist run smoke audit test test-kernel test-qemu test-docker test-wsl bundle selftest

all: dist

$(OBJ):
	@$(PYTHON) -c "import os; os.makedirs('$(OBJ)', exist_ok=True)"

$(OBJ)/%.o: src/%.c | $(OBJ)
	$(CC) $(CFLAGS) -c -o $@ $<

$(OBJ)/entry.o: src/entry.asm | $(OBJ)
	$(NASM) -f $(NASM_FMT) -o $@ $<

$(OBJ)/isr.o: src/isr.asm | $(OBJ)
	$(NASM) -f $(NASM_FMT) -o $@ $<

$(KERNEL_PE): $(KERNEL_OBJS) | $(OBJ)
	$(LD) $(LDFLAGS) -e kernel_entry \
		-Map $(LINKMAP) -o $@ $(KERNEL_OBJS)

$(KERNEL_ELF): $(KERNEL_OBJS) | $(OBJ)
	$(LD) $(LDFLAGS) -e kernel_entry \
		-Map $(LINKMAP) -o $@ $(KERNEL_OBJS)

$(KERNEL_BIN): $(KERNEL_LINK) $(EXTRACTOR)
	$(PYTHON) $(EXTRACTOR) $(KERNEL_LINK) $@ --base 0x100000 \
		--linkmap $(LINKMAP) --map $(MAP)

$(BOOT_BIN): boot/bootloader.asm $(KERNEL_BIN)
	$(eval KSECTORS := $(shell $(PYTHON) -c "import math,os; print((os.path.getsize('$(KERNEL_BIN)')+511)//512)"))
	$(NASM) -f bin -DKERNEL_SECTORS=$(KSECTORS) -o $@ $<

$(IMAGE): $(BOOT_BIN) $(KERNEL_BIN) tools/mkimg.py
	$(PYTHON) tools/mkimg.py $(BOOT_BIN) $(KERNEL_BIN) $@
	@$(PYTHON) -c "import shutil; shutil.copyfile('$(IMAGE)', '$(BUILD)/os.img')"

usb: $(IMAGE)
	$(PYTHON) -c "d=open('$(IMAGE)','rb').read(); n=4*1024*1024; d=d+b'\x00'*(n-len(d)) if len(d)<n else d; open('$(USB_IMAGE)','wb').write(d); print('usb image:', '$(USB_IMAGE)', len(d), 'bytes')"

image: $(IMAGE)

# Keep the distributable raw images in sync with the build outputs.
# kernel.bin + kernel.map are committed so tools/selftest.py can run the
# full gate on machines without a toolchain (only Python + unicorn).
dist: $(IMAGE) usb $(KERNEL_BIN)
	@$(PYTHON) -c "import shutil; shutil.copyfile('$(IMAGE)', 'dist/linos-lite.img'); shutil.copyfile('$(USB_IMAGE)', 'dist/linos-lite-usb.img'); shutil.copyfile('$(KERNEL_BIN)', 'dist/kernel.bin'); shutil.copyfile('$(MAP)', 'dist/kernel.map'); print('dist artifacts updated')"

run: $(IMAGE)
	$(QEMU) $(QEMUFLAGS)

smoke: $(IMAGE)
	$(PYTHON) tools/smoke.py $(IMAGE) $(MAP)

audit: dist
	$(PYTHON) tools/static_checks.py .
	$(PYTHON) tools/image_audit.py $(IMAGE) $(USB_IMAGE)

test-kernel: $(KERNEL_BIN)
	$(PYTHON) tools/test_kernel_unicorn.py $(KERNEL_BIN) $(MAP) --input-file tools/test_input.txt

# The default test does not require QEMU. It executes the kernel in Unicorn,
# checks serial assertions, and audits the flashable raw image.
test: smoke audit test-kernel
	@echo ""
	@echo "ALL TESTS PASS (no QEMU required)."
	@echo "Real BIOS/QEMU boot test: make test-qemu,"
	@echo "or in a container: make test-docker / make test-wsl"

test-qemu: $(IMAGE)
	$(PYTHON) tools/test_qemu.py "$(QEMU)" "$(IMAGE)" tools/test_input.txt

# Container backends for hosts where QEMU cannot run directly (Smart App
# Control, no root). The container only hosts QEMU; it boots the raw image
# and exits through isa-debug-exit. First run pulls/installs QEMU inside.
test-docker: $(IMAGE)
	$(PYTHON) tools/test_docker.py "$(IMAGE)" tools/test_input.txt --backend docker

test-wsl: $(IMAGE)
	$(PYTHON) tools/test_docker.py "$(IMAGE)" tools/test_input.txt --backend wsl

# Self-contained source bundle for running the test gate on another
# machine (see run-tests.sh / run-tests.ps1).
bundle:
	git archive --prefix linos-lite/ -o linos-lite-src.tar.gz HEAD

# No-toolchain gate: runs the full test suite against the committed
# dist/ artifacts with only Python 3 + unicorn. For machines without
# admin rights or a compiler (see docs/BUILD_AND_TEST.md).
selftest:
	$(PYTHON) tools/selftest.py

clean:
	@$(PYTHON) -c "import shutil; shutil.rmtree('$(BUILD)', ignore_errors=True)"

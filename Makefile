# LinOS-Lite
# Build produces a bootable raw disk image: build/linos-lite.img
# Requires: nasm, x86_64-elf-capable clang (or gcc) - see Makefile vars.
# Host tools: python3 (for flat-binary linker/image packer), make

# Toolchain (WinLibs LLVM/MinGW, as used in this workspace)
TOOLBIN ?= C:/Users/linus.PC-LINUS/AppData/Local/Microsoft/WinGet/Packages/BrechtSanders.WinLibs.POSIX.MSVCRT.LLVM_Microsoft.Winget.Source_8wekyb3d8bbwe/mingw64/bin
CC      := $(TOOLBIN)/clang.exe
NASM    := $(TOOLBIN)/nasm.exe
PYTHON  ?= python

CFLAGS := -target x86_64-unknown-none-elf -std=gnu17 -Wall -Wextra -Werror \
	-ffreestanding -fno-stack-protector -mno-red-zone -mno-sse -mno-mmx -mno-sse2 -mno-80387 \
	-fno-asynchronous-unwind-tables -fno-exceptions -fno-pic -fno-pie -O2 \
	-Iinclude

BUILD := build
OBJ   := $(BUILD)/obj

KERNEL_OBJS := \
	$(OBJ)/entry.elf.o \
	$(OBJ)/kmain.elf.o \
	$(OBJ)/console.elf.o \
	$(OBJ)/serial.elf.o \
	$(OBJ)/printf.elf.o \
	$(OBJ)/string.elf.o \
	$(OBJ)/exit.elf.o

KERNEL_BIN := $(BUILD)/kernel.bin
BOOT_BIN   := $(BUILD)/boot.bin
IMAGE      := $(BUILD)/linos-lite.img
USB_IMAGE  := $(BUILD)/linos-lite-usb.img
MAP        := $(BUILD)/kernel.map

QEMU ?= qemu-system-x86_64
QEMUFLAGS := -m 256M -nographic -serial stdio -drive file=$(IMAGE),format=raw,if=ide -device isa-debug-exit,iobase=0xf4,iosize=0x04 -no-reboot

.PHONY: all clean image usb run smoke test test-qemu

all: $(IMAGE)

$(OBJ):
	@mkdir -p $(OBJ)

$(OBJ)/%.elf.o: src/%.c | $(OBJ)
	$(CC) $(CFLAGS) -c -o $@ $<

$(OBJ)/entry.elf.o: src/entry.asm | $(OBJ)
	$(NASM) -f elf64 -o $@ $<

$(KERNEL_BIN): $(KERNEL_OBJS) tools/linkflat.py
	$(PYTHON) tools/linkflat.py -o $@ -e kernel_entry --base 0x100000 -map $(MAP) $(KERNEL_OBJS)

$(BOOT_BIN): boot/bootloader.asm $(KERNEL_BIN)
	$(eval KSECTORS := $(shell $(PYTHON) -c "import os,math; s=os.path.getsize('$(KERNEL_BIN)'); print(int(math.ceil(s/512.0)))"))
	$(NASM) -f bin -DKERNEL_SECTORS=$(KSECTORS) -o $@ $<

$(IMAGE): $(BOOT_BIN) $(KERNEL_BIN) tools/mkimg.py
	$(PYTHON) tools/mkimg.py $(BOOT_BIN) $(KERNEL_BIN) $@
	@cp -f $@ $(BUILD)/os.img

# Flashable USB/disk image (raw). Same content, padded to 4MiB for convenience.
usb: $(IMAGE)
	$(PYTHON) -c "import shutil,os; d=open('$(IMAGE)','rb').read(); t=4*1024*1024; d=d+(b'\x00'*(t-len(d))) if len(d)<t else d; open('$(USB_IMAGE)','wb').write(d); print('usb image:', '$(USB_IMAGE)', len(d), 'bytes')"

image: $(IMAGE)

run: $(IMAGE)
	$(QEMU) $(QEMUFLAGS)

# Smoke test without QEMU: validates boot signature, image layout, symbols.
smoke: $(IMAGE)
	$(PYTHON) tools/smoke.py $(IMAGE) $(MAP)

# Default test: always runs smoke checks (no QEMU required).
# For real boot verification, run: make test-qemu
test: smoke
	@echo ""
	@echo "NOTE: QEMU runtime boot test not executed by default in this environment."
	@echo "Run 'make test-qemu' on a machine with QEMU available."

test-qemu: $(IMAGE)
	$(PYTHON) tools/test_qemu.py "$(QEMU)" "$(IMAGE)"

clean:
	rm -rf $(BUILD)

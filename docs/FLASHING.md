# Flashing LinOS-Lite

`dist/linos-lite.img` is a raw MBR bootable disk image. `dist/linos-lite-usb.img` is the same image padded to 4 MiB for easier flashing. Both are refreshed by `make`.

These are raw disk images, not ISO files. Use DD/image mode in flashing tools.

## Verify before flashing

```sh
make audit
```

The audit checks the MBR signature, empty partition table, kernel payload at LBA 1, 512-byte alignment, image sizes, zero padding, build/dist equality, and prints SHA256 hashes for both distributable images.

## Linux

```sh
make
lsblk                      # identify target disk, e.g. /dev/sdX
sudo dd if=dist/linos-lite-usb.img of=/dev/sdX bs=1M conv=fsync status=progress
sync
```

## Windows

1. Run `make` (or use an already built `dist/linos-lite-usb.img`).
2. Open **Rufus** and select `dist/linos-lite-usb.img`.
3. Choose **DD image mode** / **Write image in DD mode**, not ISO mode.
4. Select the target USB device and start.
5. Boot the target machine with legacy BIOS/CSM enabled.

USBImager and Win32DiskImager also work with the raw `.img` file.

## macOS

```sh
make
diskutil list              # identify target disk, e.g. /dev/disk2
sudo dd if=dist/linos-lite-usb.img of=/dev/rdiskN bs=1m
sync
```

## QEMU

```sh
make run
```

Manual:

```sh
qemu-system-x86_64 -m 256M -nographic -serial stdio \
  -drive file=build/linos-lite.img,format=raw,if=ide \
  -device isa-debug-exit,iobase=0xf4,iosize=0x04 -no-reboot
```

Type `exit` in the shell for a clean QEMU exit.

## Notes

- BIOS/legacy boot only; no UEFI loader.
- Output goes to VGA text mode and COM1 serial (115200 8N1).
- Flashing wipes the target device. Check the device name carefully.
- The image is partitionless by design: boot code is in the MBR and the kernel starts at LBA 1.

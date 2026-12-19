# Flashing LinOS-Lite

`build/linos-lite.img` is a raw MBR bootable disk image. `build/linos-lite-usb.img` is the same image padded to 4 MiB for easier flashing.

## Linux

```bash
make usb
lsblk                      # identify target disk, e.g. /dev/sdX
sudo dd if=build/linos-lite-usb.img of=/dev/sdX bs=1M conv=fsync status=progress
sync
```

## Windows

1. Build: `make usb`
2. Use **Rufus** and select `build/linos-lite-usb.img` in DD/image mode (not ISO mode), or use USBImager/Win32DiskImager.
3. Boot the target machine with legacy BIOS/CSM enabled.

## QEMU

```bash
make run
# or
qemu-system-x86_64 -m 256M -nographic -serial stdio \
  -drive file=build/linos-lite.img,format=raw,if=ide \
  -device isa-debug-exit,iobase=0xf4,iosize=0x04 -no-reboot
```

## Notes

- BIOS/legacy boot only (no UEFI).
- Writes to VGA text mode and COM1 serial (115200 8N1).
- The image is raw disk data (MBR + kernel payload), like a minimal Linux raw disk image.

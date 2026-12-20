#!/usr/bin/env python3
"""Host-side secure/static checks for the raw bootable image.
No QEMU, no root. Validates flashable raw-MBR image properties."""
import hashlib
import os, sys, struct

def read(path):
    return open(path,'rb').read()

def main():
    img_path = sys.argv[1] if len(sys.argv) > 1 else 'build/linos-lite.img'
    usb_path = sys.argv[2] if len(sys.argv) > 2 else 'build/linos-lite-usb.img'
    img = read(img_path)
    ok = True
    def check(name, cond, msg=''):
        nonlocal ok
        print(('[OK]   ' if cond else '[FAIL] ') + name + ('' if cond else f'  ({msg})'))
        if not cond: ok=False

    check('image exists', len(img) > 0)
    check('image size is multiple of 512', len(img) % 512 == 0, f'size={len(img)}')
    check('image >= 1MiB', len(img) >= 1024*1024, f'size={len(img)}')
    check('MBR signature 0x55AA', img[510:512] == b'\x55\xAA', f'got={img[510:512].hex()}')
    # boot sector should not contain obviously dangerous active partition flag patterns beyond MBR code;
    # we just sanity check partition table is empty (raw boot image, not partitioned).
    ptab = img[446:510]
    check('MBR partition table empty (raw image)', ptab == b'\x00'*64, 'partition entries present')
    # kernel payload present after MBR
    check('kernel payload present at LBA1', any(b != 0 for b in img[512:1024]), 'LBA1 is all zeroes')
    # entry bytes from our entry.asm: FA 66 B8 10 00 ... (cli; mov ax,0x10)
    check('kernel entry starts with expected CLI+MOV AX,0x10', img[512:518] == bytes([0xFA,0x66,0xB8,0x10,0x00,0x8E]), f'got={img[512:520].hex()}')

    if os.path.exists(usb_path):
        usb = read(usb_path)
        check('USB image exists', True)
        check('USB image is multiple of 512', len(usb) % 512 == 0, f'size={len(usb)}')
        check('USB image >= 4MiB (flash-friendly padding)', len(usb) >= 4*1024*1024, f'size={len(usb)}')
        check('USB image has same MBR', usb[:512] == img[:512], 'MBR differs')
        check('USB image contains base image prefix', usb[:len(img)] == img, 'prefix mismatch')
        check('USB padding is zeroed', all(b == 0 for b in usb[len(img):]), 'non-zero padding')
    else:
        check('USB image exists', False, f'missing {usb_path}')

    # distributed images must match freshly built ones
    dist_img = os.path.join(os.path.dirname(img_path) or '.', '..', 'dist', os.path.basename(img_path))
    dist_usb = os.path.join(os.path.dirname(img_path) or '.', '..', 'dist', os.path.basename(usb_path))
    check('dist raw image exists', os.path.exists(dist_img), dist_img)
    if os.path.exists(dist_img):
        check('dist raw image matches build', open(dist_img, 'rb').read() == img)
    check('dist USB image exists', os.path.exists(dist_usb), dist_usb)
    if os.path.exists(dist_usb) and os.path.exists(usb_path):
        check('dist USB image matches build', open(dist_usb, 'rb').read() == open(usb_path, 'rb').read())
    if os.path.exists(dist_img):
        print('SHA256 dist/linos-lite.img:', hashlib.sha256(open(dist_img, 'rb').read()).hexdigest())
    if os.path.exists(dist_usb):
        print('SHA256 dist/linos-lite-usb.img:', hashlib.sha256(open(dist_usb, 'rb').read()).hexdigest())

    # no accidental secrets / host paths baked in kernel binary
    low = img.lower()
    for bad in [b'c:\\users', b'/users/linus', b'python3']:
        check(f'no host-path/string leak: {bad.decode(errors="ignore")}', bad not in low, 'found in image')

    print('RESULT:', 'PASS' if ok else 'FAIL')
    return 0 if ok else 1

if __name__ == '__main__':
    sys.exit(main())

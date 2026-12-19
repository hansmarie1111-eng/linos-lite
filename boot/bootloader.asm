; ---------------------------------------------------------------------------
; LinOS-Lite MBR bootloader (LBA, BIOS INT 13h AH=42h)
;
; Loads KERNEL_SECTORS 512-byte sectors starting at LBA 1 to physical
; 0x00010000 (real-mode buffer), enables A20, enters 32-bit protected mode,
; copies kernel to 0x00100000, then jumps to the kernel entry.
;
; Build: nasm -f bin -DKERNEL_SECTORS=<n> -o boot.bin boot/bootloader.asm
; ---------------------------------------------------------------------------

BITS 16
ORG 0x7C00

%ifndef KERNEL_SECTORS
%define KERNEL_SECTORS 128
%endif

KERNEL_BUFFER_SEG equ 0x1000      ; physical 0x00010000
KERNEL_BUFFER_LIN equ 0x00010000
KERNEL_DEST       equ 0x00100000

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti

    mov [boot_drive], dl

    ; Enable A20 (BIOS + fast A20 gate)
    mov ax, 0x2401
    int 0x15
    in al, 0x92
    or al, 2
    out 0x92, al

    ; Load kernel to KERNEL_BUFFER_SEG:0000
    mov word [dap_seg], KERNEL_BUFFER_SEG
    mov word [dap_off], 0x0000
    mov dword [dap_lba_lo], 1
    mov dword [dap_lba_hi], 0
    mov si, KERNEL_SECTORS

.load_loop:
    cmp si, 0
    je .load_done
    mov ax, si
    cmp ax, 127
    jbe .chunk_ok
    mov ax, 127
.chunk_ok:
    mov [dap_count], ax
    push si
    mov ah, 0x42
    mov dl, [boot_drive]
    mov bx, dap
    int 0x13
    jc .disk_error
    pop si

    movzx eax, word [dap_count]
    sub si, ax
    add dword [dap_lba_lo], eax

    ; advance destination pointer by eax*512 bytes (segment += eax*32)
    mov cx, ax
    shl cx, 5
    add word [dap_seg], cx
    jmp .load_loop

.load_done:
    cli
    lgdt [gdt_descriptor]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp 0x08:protected_mode

.disk_error:
    mov si, err_msg
.print_err:
    lodsb
    test al, al
    jz .hang
    mov ah, 0x0E
    mov bx, 0x0007
    int 0x10
    jmp .print_err
.hang:
    cli
    hlt
    jmp .hang

BITS 32
protected_mode:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x0009FF00

    ; Copy kernel from buffer (0x10000) to destination (0x100000)
    mov esi, KERNEL_BUFFER_LIN
    mov edi, KERNEL_DEST
    mov ecx, (KERNEL_SECTORS * 512) / 4
    cld
    rep movsd

    jmp 0x08:KERNEL_DEST

; ---- GDT ----
align 16
gdt_start:
    dq 0x0000000000000000
    dq 0x00CF9A000000FFFF        ; 32-bit code
    dq 0x00CF92000000FFFF        ; 32-bit data
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

; ---- Disk Address Packet ----
align 4
dap:
    db 0x10
    db 0
dap_count: dw 0
dap_off:   dw 0
dap_seg:   dw 0
dap_lba_lo: dd 0
dap_lba_hi: dd 0

boot_drive: db 0
err_msg: db "LinOS-Lite: disk read error", 0

times 510 - ($ - $$) db 0
dw 0xAA55

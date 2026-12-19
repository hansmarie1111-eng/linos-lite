; ---------------------------------------------------------------------------
; kernel_entry
; 32-bit protected mode entry at 0x00100000 (paging off, flat GDT loaded by
; bootloader). Builds 1:1 identity map (first 4 GiB, 2MiB pages), enables
; PAE+long mode+paging, jumps to 64-bit kmain.
; Assembled as COFF (win64) object for linking with GCC-produced COFF objects.
; ---------------------------------------------------------------------------
BITS 32
DEFAULT REL

section .text

global kernel_entry
extern kmain

KERNEL_STACK_TOP equ 0x0009FF00
PML4_ADDR equ 0x01000000
PDPT_ADDR equ 0x01001000
PD0_ADDR  equ 0x01002000
PD1_ADDR  equ 0x01003000
PD2_ADDR  equ 0x01004000
PD3_ADDR  equ 0x01005000

kernel_entry:
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, KERNEL_STACK_TOP

    ; Zero 6 pages (PML4 + PDPT + 4 PDs) = 24 KiB
    mov edi, PML4_ADDR
    mov ecx, (6 * 4096) / 4
    xor eax, eax
    cld
    rep stosd

    ; PML4[0] -> PDPT
    mov dword [PML4_ADDR], PDPT_ADDR + 0x003
    mov dword [PML4_ADDR + 4], 0

    ; PDPT[0..3] -> PD0..PD3
    mov dword [PDPT_ADDR + 0],  PD0_ADDR + 0x003
    mov dword [PDPT_ADDR + 4],  0
    mov dword [PDPT_ADDR + 8],  PD1_ADDR + 0x003
    mov dword [PDPT_ADDR + 12], 0
    mov dword [PDPT_ADDR + 16], PD2_ADDR + 0x003
    mov dword [PDPT_ADDR + 20], 0
    mov dword [PDPT_ADDR + 24], PD3_ADDR + 0x003
    mov dword [PDPT_ADDR + 28], 0

    ; Fill PDs with 2MiB identity pages
    mov edi, PD0_ADDR
    mov eax, 0x00000083          ; P | RW | PS
    xor edx, edx
    mov ecx, 2048
.fill_pd:
    mov dword [edi], eax
    mov dword [edi + 4], edx
    add eax, 0x00200000
    adc edx, 0
    add edi, 8
    dec ecx
    jnz .fill_pd

    ; Enable PAE
    mov eax, cr4
    or eax, (1 << 5)
    mov cr4, eax

    ; Load CR3
    mov eax, PML4_ADDR
    mov cr3, eax

    ; Enable long mode (EFER.LME)
    mov ecx, 0xC0000080
    rdmsr
    or eax, (1 << 8)
    wrmsr

    ; Enable paging
    mov eax, cr0
    or eax, (1 << 31) | 1
    mov cr0, eax

    lgdt [gdt64_ptr]
    jmp 0x08:long_mode

BITS 64
long_mode:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov rsp, KERNEL_STACK_TOP
    and rsp, -16
    sub rsp, 32
    call kmain
.hang:
    cli
    hlt
    jmp .hang

align 16
gdt64:
    dq 0x0000000000000000
    dq 0x00AF9A000000FFFF        ; 64-bit code
    dq 0x00CF92000000FFFF        ; data
gdt64_end:

gdt64_ptr:
    dw gdt64_end - gdt64 - 1
    dd gdt64

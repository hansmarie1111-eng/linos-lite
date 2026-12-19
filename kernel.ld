# ---------------------------------------------------------------------------
# LinOS-Lite kernel linker script
#
# The kernel is a flat ELF image linked at 0x00100000 (1 MiB) and loaded by
# the bootloader as a single contiguous blob. Temporary 1:1 paging structures
# live at 0x1000000, which is why the kernel image must not exceed 6 MiB.
# ---------------------------------------------------------------------------

KERNEL_START   = 0x00100000;
PT_BASE        = 0x1000000;
KERNEL_STACK_TOP = 0x0009FF00;

ENTRY(kernel_entry);

SECTIONS
{
    . = 0x00100000;

    .text   : { *(.text) *(.text.*) }
    .rodata : { *(.rodata) *(.rodata.*) }
    .data   : { *(.data) *(.data.*) }
    .bss    : { *(COMMON) *(.bss) *(.bss.*) }

    . = ALIGN(0x1000);

    /DISCARD/ : {
        *(.note.*)
        *(.comment)
        *(.eh_frame)
        *(.symtab)
        *(.strtab)
    }

    end = .;
}

ASSERT("LinOS-Lite: kernel image larger than 6 MiB, cannot coexist with PT_BASE",
       end < PT_BASE);

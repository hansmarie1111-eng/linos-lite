# Roadmap

All planned milestones are complete in LinOS-Lite 1.0.

| Milestone | Scope | Status |
|---|---|---|
| M1 | Bootable raw image, long-mode entry, VGA/COM1 console, `kprintf`, clean QEMU exit | Complete |
| M2 | GDT, IDT, PIC remap, PIT, PS/2 keyboard, panic handling | Complete |
| M3 | Bitmap PMM, 4-level paging API, null guard, page faults, kernel heap | Complete |
| M4 | In-RAM VFS and interactive serial/keyboard shell | Complete |
| M5 | Cooperative threads, sleep ticks, wait queues, `context_switch` | Complete |
| M6 | `make test`, no-QEMU harness, static checks, image audit, docs, zero-warning build | Complete |

## Verification gate

The release gate is:

```sh
make clean && make && make test
```

It must produce no compiler warnings and end with `ALL TESTS PASS (no QEMU required).`

QEMU validation is optional because the development host blocked `qemu-system-x86_64.exe` with Smart App Control. The no-root Unicorn harness executes the same 64-bit kernel binary and checks serial markers, port writes, scheduler ordering, shell commands, and debug exit.

## Possible future work

These are outside the M1-M6 scope and are not present in this release:

- UEFI boot path
- Disk-backed filesystem
- Preemptive scheduling
- User mode and system calls
- APIC/SMP

; ---------------------------------------------------------------------------
; x86_64 interrupt plumbing and low-level context helpers.
;
; All interrupt gates jump to one common entry point which saves a full register
; frame, calls the C handler with a pointer to that frame (Windows x64 ABI:
; first argument in RCX, 32 bytes of shadow space), then restores and IRETs.
; ---------------------------------------------------------------------------
BITS 64
DEFAULT REL

section .text

extern isr_handler

global gdt_flush
global idt_flush
global context_switch
global isr_gates

; void gdt_flush(void *gdtr);
gdt_flush:
    lgdt [rcx]
    push 0x08
    lea rax, [rel .reload_done]
    push rax
    retfq
.reload_done:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    ret

; void idt_flush(void *idtr);
idt_flush:
    lidt [rcx]
    ret

; void context_switch(u64 *old_rsp, u64 new_rsp);
; Saves the four callee-saved registers required by the Windows x64 ABI plus
; RSI/RDI, stores the outgoing stack pointer, and resumes the incoming stack.
context_switch:
    push rbx
    push rbp
    push rsi
    push rdi
    push r12
    push r13
    push r14
    push r15
    mov [rcx], rsp
    mov rsp, rdx
    pop r15
    pop r14
    pop r13
    pop r12
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    ret

%macro ISR_NOERR 1
global isr%1
isr%1:
    push 0
    push %1
    jmp isr_common
%endmacro

%macro ISR_ERR 1
global isr%1
isr%1:
    push %1
    jmp isr_common
%endmacro

; Exceptions 0-31. Vectors with an architectural error code must not get the
; synthetic zero pushed by ISR_NOERR.
ISR_NOERR 0
ISR_NOERR 1
ISR_NOERR 2
ISR_NOERR 3
ISR_NOERR 4
ISR_NOERR 5
ISR_NOERR 6
ISR_NOERR 7
ISR_ERR   8
ISR_NOERR 9
ISR_ERR   10
ISR_ERR   11
ISR_ERR   12
ISR_ERR   13
ISR_ERR   14
ISR_NOERR 15
ISR_NOERR 16
ISR_ERR   17
ISR_NOERR 18
ISR_NOERR 19
ISR_NOERR 20
ISR_ERR   21
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_ERR   29
ISR_ERR   30
ISR_NOERR 31

; IRQs 0-255; the PIC only uses 32-47, but every gate has a valid target.
%assign isr_index 32
%rep 224
ISR_NOERR isr_index
%assign isr_index isr_index + 1
%endrep

isr_common:
    ; Stack on entry: vector, error, RIP, CS, RFLAGS, RSP, SS.
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    mov rbp, rsp
    and rsp, -16
    sub rsp, 32                 ; Windows x64 shadow space
    mov rcx, rbp                ; isr_regs_t *regs
    call isr_handler
    mov rsp, rbp

    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax
    add rsp, 16                 ; discard vector + error
    iretq

%macro ISR_PTR 1
    dq isr%1
%endmacro

align 16
isr_gates:
%assign isr_index 0
%rep 256
    ISR_PTR isr_index
%assign isr_index isr_index + 1
%endrep

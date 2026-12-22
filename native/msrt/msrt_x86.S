/* msrt_x86.S -- what clang's 32-bit Windows target calls from Microsoft's
   runtime, with its conventions. */
    .text

/* a frame over a page: %eax bytes, which it also takes off the stack */
    .globl _chkstk
    .hidden _chkstk
_chkstk:
    push %ecx
    lea 8(%esp), %ecx
    sub %eax, %ecx
    mov %esp, %eax
    mov %ecx, %esp
    mov (%eax), %ecx
    push 4(%eax)
    ret

/* setjmp with the exception frame's arguments, which are not used: the C
   library's, by a jump, so it returns to the caller both times */
    .globl _setjmp3
    .hidden _setjmp3
_setjmp3:
    jmp *nolf_p_setjmp

/* a pure virtual called; here, so the link's aliases can name it */
    .globl _purecall
    .hidden _purecall
_purecall:
    jmp *nolf_p_purecall

/* 64-bit division: both operands on the stack, taken off by the callee */
.macro DIV64 name, fn
    .globl \name
    .hidden \name
\name:
    push %ebp
    mov %esp, %ebp
    and $-16, %esp
    push 20(%ebp)
    push 16(%ebp)
    push 12(%ebp)
    push 8(%ebp)
    call \fn
    leave
    ret $16
.endm
    DIV64 _alldiv, nolf_ldiv
    DIV64 _aulldiv, nolf_uldiv
    DIV64 _allrem, nolf_lrem
    DIV64 _aullrem, nolf_ulrem

/* the system's functions, by address: a call through the PLT of a shared
   library would need %ebx set up */
    .data
    .p2align 2
nolf_p_setjmp:      .long _setjmp
nolf_p_purecall:    .long nolf_purecall

    .section .note.GNU-stack,"",@progbits

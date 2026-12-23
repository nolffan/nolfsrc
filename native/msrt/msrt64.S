/* msrt64.S -- setjmp and longjmp for code with 32-bit pointers in a 64-bit
   program: the buffer is the 32-bit C library's (156 bytes), which holds
   what has to be kept when addresses take four. */
    .text
#if defined(__x86_64__)
    .globl _setjmp, setjmp, _setjmp3, longjmp
    .hidden _setjmp, setjmp, _setjmp3, longjmp
_setjmp:
setjmp:
_setjmp3:
    mov (%rsp), %rax
    mov %rbx, 0(%edi)
    mov %rbp, 8(%edi)
    mov %r12, 16(%edi)
    mov %r13, 24(%edi)
    mov %r14, 32(%edi)
    mov %r15, 40(%edi)
    lea 8(%rsp), %rdx
    mov %rdx, 48(%edi)
    mov %rax, 56(%edi)
    xor %eax, %eax
    ret
longjmp:
    mov 0(%edi), %rbx
    mov 8(%edi), %rbp
    mov 16(%edi), %r12
    mov 24(%edi), %r13
    mov 32(%edi), %r14
    mov 40(%edi), %r15
    mov 48(%edi), %rsp
    mov 56(%edi), %rdx
    mov %esi, %eax
    test %eax, %eax
    jnz 1f
    inc %eax
1:  jmp *%rdx
#elif defined(__aarch64__)
    .globl _setjmp, setjmp, _setjmp3, longjmp
    .hidden _setjmp, setjmp, _setjmp3, longjmp
_setjmp:
setjmp:
_setjmp3:
    mov w0, w0
    stp x19, x20, [x0, #0]
    stp x21, x22, [x0, #16]
    stp x23, x24, [x0, #32]
    stp x25, x26, [x0, #48]
    stp x27, x28, [x0, #64]
    mov x2, sp
    stp w29, w30, [x0, #80]
    str w2, [x0, #88]
    add x3, x0, #92
    str d8, [x3]
    str d9, [x3, #8]
    str d10, [x3, #16]
    str d11, [x3, #24]
    str d12, [x3, #32]
    str d13, [x3, #40]
    str d14, [x3, #48]
    str d15, [x3, #56]
    mov w0, #0
    ret
longjmp:
    mov w0, w0
    ldp x19, x20, [x0, #0]
    ldp x21, x22, [x0, #16]
    ldp x23, x24, [x0, #32]
    ldp x25, x26, [x0, #48]
    ldp x27, x28, [x0, #64]
    ldp w29, w30, [x0, #80]
    ldr w2, [x0, #88]
    mov sp, x2
    add x3, x0, #92
    ldr d8, [x3]
    ldr d9, [x3, #8]
    ldr d10, [x3, #16]
    ldr d11, [x3, #24]
    ldr d12, [x3, #32]
    ldr d13, [x3, #40]
    ldr d14, [x3, #48]
    ldr d15, [x3, #56]
    cmp w1, #0
    csinc w0, w1, wzr, ne
    ret
#endif
    .section .note.GNU-stack,"",%progbits

/* MT5880 ARMv7-A, without NEON. Overlap is handled locally so an
 * optimizing compiler cannot turn bcopy back into a recursive memmove. */
#include <machine/asm.h>
.syntax unified
.arm

ENTRY(bcopy)
        mov     ip, r0
        mov     r0, r1
        mov     r1, ip
        b       .Lmove
END(bcopy)

ENTRY(memmove)
.Lmove:
        cmp     r2, #0
        bxeq    lr
        subs    ip, r0, r1
        bxeq    lr
        blo     .Lforward
        cmp     ip, r2
        bhs     memcpy

        /* Destination starts inside the source. Work back from the ends. */
        add     r3, r0, r2
        add     r1, r1, r2
        tst     ip, #3
        bne     .Lback_bytes
.Lback_align:
        tst     r3, #3
        beq     .Lback_bulk
        ldrb    ip, [r1, #-1]!
        strb    ip, [r3, #-1]!
        subs    r2, r2, #1
        bne     .Lback_align
        bx      lr
.Lback_bulk:
        cmp     r2, #16
        blo     .Lback_words
        push    {r4-r7}
1:      ldmdb   r1!, {r4-r7}
        stmdb   r3!, {r4-r7}
        sub     r2, r2, #16
        cmp     r2, #16
        bhs     1b
        pop     {r4-r7}
.Lback_words:
        cmp     r2, #4
        ldrhs   ip, [r1, #-4]!
        strhs   ip, [r3, #-4]!
        subhs   r2, r2, #4
        bhs     .Lback_words
        cmp     r2, #0
        bxeq    lr
.Lback_bytes:
        ldrb    ip, [r1, #-1]!
        strb    ip, [r3, #-1]!
        subs    r2, r2, #1
        bne     .Lback_bytes
        bx      lr

.Lforward:
        rsb     ip, ip, #0
        cmp     ip, r2
        bhs     memcpy
        mov     r3, r0
        tst     ip, #3
        bne     .Lfwd_bytes
.Lfwd_align:
        tst     r3, #3
        beq     .Lfwd_bulk
        ldrb    ip, [r1], #1
        strb    ip, [r3], #1
        subs    r2, r2, #1
        bne     .Lfwd_align
        bx      lr
.Lfwd_bulk:
        cmp     r2, #16
        blo     .Lfwd_words
        push    {r4-r7}
2:      ldmia   r1!, {r4-r7}
        stmia   r3!, {r4-r7}
        sub     r2, r2, #16
        cmp     r2, #16
        bhs     2b
        pop     {r4-r7}
.Lfwd_words:
        cmp     r2, #4
        ldrhs   ip, [r1], #4
        strhs   ip, [r3], #4
        subhs   r2, r2, #4
        bhs     .Lfwd_words
        cmp     r2, #0
        bxeq    lr
.Lfwd_bytes:
        ldrb    ip, [r1], #1
        strb    ip, [r3], #1
        subs    r2, r2, #1
        bne     .Lfwd_bytes
        bx      lr
END(memmove)
.section .note.GNU-stack,"",%progbits

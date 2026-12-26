/*
 * Copyright (C) 2008 The Android Open Source Group
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *  * Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *  * Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in
 *    the documentation and/or other materials provided with the
 *    distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
 * COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS
 * OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
 * AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT
 * OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

/*
 * ARMv7-A memset() tuned for VFPv3-D16 CPUs (no NEON, no D32).
 * Uses STMIA for 32-byte bulk stores and STRD for medium/tail stores,
 * with PLD prefetch hints for large blocks.
 */

#include <machine/asm.h>
#include "libc_events.h"

        .syntax unified
        .arm

ENTRY(__memset_chk)
        cmp         r2, r3
        bls         done

        ldr         r0, error_message
        ldr         r1, error_code
1:
        add         r0, pc
        bl          __fortify_chk_fail
error_code:
        .word       BIONIC_EVENT_MEMSET_BUFFER_OVERFLOW
error_message:
        .word       error_string-(1b+8)

END(__memset_chk)

ENTRY(bzero)
        mov         r2, r1
        mov         r1, #0

done:
        // Fall through to memset...
END(bzero)

ENTRY(memset)
        /* Tiny fills do not need a stack frame or a replicated word. */
        cmp         r2, #4
        bhs         0f
        cmp         r2, #0
        strbne      r1, [r0]
        cmp         r2, #2
        strbhs      r1, [r0, #1]
        strbhi      r1, [r0, #2]
        bx          lr
0:      /* Save original destination pointer (r0 is the return value). */
        .save       {r0, r4-r7, lr}
        push        {r0, r4-r7, lr}

        /* Compute the offset to align the destination to a word boundary. */
        rsb         r3, r0, #0
        and         r3, r3, #3

        /* Splat the fill byte into all four bytes of r1. */
        uxtb        r1, r1
        orr         r1, r1, r1, lsl #8
        orr         r1, r1, r1, lsl #16

        /* r4/r5 and r6/r7 are even/odd pairs for STRD in the tail paths. */
        mov         r4, r1
        mov         r5, r1
        mov         r6, r1
        mov         r7, r1

        sub         r2, r2, r3
        cmp         r3, #0
        beq         2f
1:      subs        r3, r3, #1
        strb        r1, [r0], #1
        bne         1b

2:      cmp         r2, #32
        blo         4f

        /* Fill 32 bytes per iteration with a single STMIA. */
        mov         r3, r1
        mov         r12, r1
        mov         lr, r1
        pld         [r0, #64]
3:      subs        r2, r2, #32
        pld         [r0, #128]
        stmia       r0!, {r1, r3, r4, r5, r6, r7, r12, lr}
        cmp         r2, #32
        bhs         3b

4:      cmp         r2, #16
        blo         5f
        strd        r4, r5, [r0], #8
        strd        r6, r7, [r0], #8
        sub         r2, r2, #16
5:      cmp         r2, #8
        blo         6f
        strd        r4, r5, [r0], #8
        sub         r2, r2, #8
6:      cmp         r2, #4
        blo         7f
        str         r1, [r0], #4
        sub         r2, r2, #4
7:      cmp         r2, #2
        blo         8f
        strh        r1, [r0], #2
        sub         r2, r2, #2
8:      cmp         r2, #1
        blo         9f
        strb        r1, [r0]
9:      pop         {r0, r4-r7, lr}
        bx          lr
END(memset)

        .data
error_string:
        .string     "memset buffer overflow"

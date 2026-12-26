/*
 * Copyright (C) 2008 The Android Open Source Project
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
 * ARMv7-A __memcmp16() (compare n 16-bit values) for VFPv3-D16 CPUs.
 * Congruent pointers use LDRD to compare 4 halfwords per iteration.
 */

#include <machine/asm.h>

        .syntax unified
        .arm

ENTRY(__memcmp16)
        cmp         r2, #0
        moveq       r0, #0
        bxeq        lr
        cmp         r0, r1
        moveq       r0, #0
        bxeq        lr

        .save       {r4-r7}
        push        {r4-r7}

        mov         r3, r0

        /* Align the first pointer to a 4-byte boundary (one halfword). */
        tst         r3, #2
        beq         2f
        ldrh        r0, [r3], #2
        ldrh        r4, [r1], #2
        subs        r0, r0, r4
        bne         9f
        subs        r2, r2, #1
        beq         12f

2:      eor         r0, r3, r1
        tst         r0, #2
        bne         6f

        /* Congruent case: 4 halfwords (8 bytes) per iteration. */
        cmp         r2, #4
        blo         5f
3:      ldrd        r4, r5, [r3], #8
        ldrd        r6, r7, [r1], #8
        cmp         r4, r6
        cmpeq       r5, r7
        bne         10f
        subs        r2, r2, #4
        cmp         r2, #4
        bhs         3b

5:      cmp         r2, #2
        blo         7f
        ldr         r4, [r3], #4
        ldr         r6, [r1], #4
        cmp         r4, r6
        bne         11f
        subs        r2, r2, #2

7:      cmp         r2, #0
        beq         12f
8:      ldrh        r0, [r3], #2
        ldrh        r4, [r1], #2
        subs        r0, r0, r4
        bne         9f
        subs        r2, r2, #1
        bne         8b
12:     mov         r0, #0
        b           9f

10:     /* Select the first unequal word, then its lowest unequal lane.
         * Both words are already in registers. No second memory pass. */
        cmp         r4, r6
        moveq       r4, r5
        moveq       r6, r7
11:     eor         r12, r4, r6
        rbit        r12, r12
        clz         r12, r12
        bic         r12, r12, #15
        lsr         r4, r4, r12
        lsr         r6, r6, r12
        uxth        r4, r4
        uxth        r6, r6
        sub         r0, r4, r6
        b           9f
6:      /* Non-congruent case: 2 halfwords per iteration. */
        cmp         r2, #2
        blo         7b
        ldrh        r4, [r3], #2
        ldrh        r5, [r3], #2
        ldrh        r6, [r1], #2
        ldrh        r7, [r1], #2
        cmp         r4, r6
        cmpeq       r5, r7
        bne         13f
        subs        r2, r2, #2
        b           6b

13:     subs        r0, r4, r6
        subeq       r0, r5, r7

9:      pop         {r4-r7}
        bx          lr
END(__memcmp16)

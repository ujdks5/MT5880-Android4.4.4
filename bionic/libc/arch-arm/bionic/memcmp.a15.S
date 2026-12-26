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
 * ARMv7-A memcmp() tuned for VFPv3-D16 CPUs (no NEON, no D32).
 * Uses LDRD to compare 8 bytes per iteration with PLD prefetch hints.
 * On mismatch, selects the first differing word and returns the
 * unsigned byte difference required by the C standard.
 */

#include <machine/asm.h>

        .syntax unified
        .arm

ENTRY(memcmp)
        cmp         r2, #0
        moveq       r0, #0
        bxeq        lr
        cmp         r0, r1
        moveq       r0, #0
        bxeq        lr

        .save       {r4-r7}
        push        {r4-r7}

        mov         r3, r0

        /* Align the first pointer to an word boundary (up to 3 bytes). */
        rsb         r12, r3, #0
        and         r12, r12, #3
        cmp         r12, r2
        movhi       r12, r2
        sub         r2, r2, r12
        cmp         r12, #0
        beq         2f
1:      ldrb        r0, [r3], #1
        ldrb        r4, [r1], #1
        subs        r0, r0, r4
        bne         9f
        subs        r12, r12, #1
        bne         1b

2:      /* LDRD requires word alignment on both inputs. */
        tst         r1, #3
        bne         5f
        cmp         r2, #8
        blo         4f
        pld         [r3, #64]
        pld         [r1, #64]
3:      subs        r2, r2, #8
        ldrd        r4, r5, [r3], #8
        ldrd        r6, r7, [r1], #8
        cmp         r4, r6
        cmpeq       r5, r7
        bne         10f
        cmp         r2, #8
        bhs         3b

4:      cmp         r2, #4
        blo         5f
        ldr         r4, [r3], #4
        ldr         r6, [r1], #4
        cmp         r4, r6
        bne         11f
        sub         r2, r2, #4

5:      cmp         r2, #0
        beq         12f
6:      ldrb        r0, [r3], #1
        ldrb        r4, [r1], #1
        subs        r0, r0, r4
        bne         9f
        subs        r2, r2, #1
        bne         6b
12:     mov         r0, #0

9:      pop         {r4-r7}
        bx          lr

10:     /* Select the first unequal word, then its lowest unequal lane.
         * Both words are already in registers. No second memory pass. */
        cmp         r4, r6
        moveq       r4, r5
        moveq       r6, r7
11:     eor         r12, r4, r6
        rbit        r12, r12
        clz         r12, r12
        bic         r12, r12, #7
        lsr         r4, r4, r12
        lsr         r6, r6, r12
        uxtb        r4, r4
        uxtb        r6, r6
        sub         r0, r4, r6
        b           9b
END(memcmp)

/* Little-endian ARMv7-A, scalar registers only. */
.syntax unified
.arm
.text
.p2align 2
.hidden zng_slide_arm
.global zng_slide_arm
.type zng_slide_arm, %function
/* Pos tables contain a multiple of four 16-bit entries. USAT clamps
 * each signed difference to [0, 65535] without a data-dependent branch. */
zng_slide_arm:
    push {r4-r6,lr}
1:
    ldrh r3, [r0]
    ldrh r4, [r0,#2]
    ldrh r5, [r0,#4]
    ldrh r6, [r0,#6]
    sub r3, r3, r2
    sub r4, r4, r2
    sub r5, r5, r2
    sub r6, r6, r2
    usat r3, #16, r3
    usat r4, #16, r4
    usat r5, #16, r5
    usat r6, #16, r6
    strh r3, [r0]
    strh r4, [r0,#2]
    strh r5, [r0,#4]
    strh r6, [r0,#6]
    add r0, r0, #8
    subs r1, r1, #4
    bne 1b
    pop {r4-r6,pc}
.size zng_slide_arm, .-zng_slide_arm

/* r0/r1 hold the two unreduced sums on entry and return. Process
 * 16..5552 aligned bytes in groups of four. Accumulate four independent
 * byte streams, then correct the weight of the last three streams once. */
.p2align 2
.hidden zng_adler_arm
.global zng_adler_arm
.type zng_adler_arm, %function
zng_adler_arm:
    push {r4-r8,lr}
    mov r4, #0
    mov r5, #0
    mov r6, #0
    mov r7, #0
1:
    .rept 4
    ldr r8, [r2], #4
    uxtab r0, r0, r8
    uxtab r4, r4, r8, ror #8
    uxtab r5, r5, r8, ror #16
    uxtab r6, r6, r8, ror #24
    add ip, r0, r4
    add lr, r5, r6
    add r7, r7, ip
    add r7, r7, lr
    .endr
    subs r3, r3, #16
    bne 1b
    add r0, ip, lr
    add r1, r1, r7, lsl #2
    sub r1, r1, r4
    sub r1, r1, lr, lsl #1
    sub r1, r1, r6
    pop {r4-r8,pc}
.size zng_adler_arm, .-zng_adler_arm

/* Aligned LZ77 candidates only. A mismatch never reads past byte 255. */
.p2align 2
.hidden zng_match_arm
.global zng_match_arm
.type zng_match_arm, %function
zng_match_arm:
    mov r2, #0
1:
    .rept 4
    ldr r3, [r0, r2]
    ldr ip, [r1, r2]
    eors r3, r3, ip
    bne 2f
    add r2, r2, #4
    .endr
    cmp r2, #256
    blo 1b
    mov r0, r2
    bx lr
2:
    rbit r3, r3
    clz r3, r3
    add r0, r2, r3, lsr #3
    bx lr
.size zng_match_arm, .-zng_match_arm
.section .note.GNU-stack,"",%progbits

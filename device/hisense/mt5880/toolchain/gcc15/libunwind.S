/* Support functions for the unwinder.
   Copyright (C) 2003-2025 Free Software Foundation, Inc.
   Contributed by Paul Brook

   This file is free software; you can redistribute it and/or modify it
   under the terms of the GNU General Public License as published by the
   Free Software Foundation; either version 3, or (at your option) any
   later version.

   This file is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   General Public License for more details.

   Under Section 7 of GPL version 3, you are granted additional
   permissions described in the GCC Runtime Library Exception, version
   3.1, as published by the Free Software Foundation.

   You should have received a copy of the GNU General Public License and
   a copy of the GCC Runtime Library Exception along with this program;
   see the files COPYING3 and COPYING.RUNTIME respectively.  If not, see
   <http://www.gnu.org/licenses/>.  */

/* An executable stack is *not* required for these functions.  */
#if defined(__ELF__) && defined(__linux__)
.section .note.GNU-stack,"",%progbits
.previous
#endif

#ifdef __ARM_EABI__
/* Some attributes that are common to all routines in this file.  */
	/* Tag_ABI_align_needed: This code does not require 8-byte
	   alignment from the caller.  */
	/* .eabi_attribute 24, 0  -- default setting.  */
	/* Tag_ABI_align_preserved: This code preserves 8-byte
	   alignment in any callee.  */
	.eabi_attribute 25, 1
#endif /* __ARM_EABI__ */


.macro FUNC_END name
 .size __\name, . - __\name
.endm

.macro FUNC_START name
 .text
 .globl __\name
 .type __\name,function
 .align 0
 .force_thumb
 .thumb_func

__\name:
.endm

.macro ARM_FUNC_START name
       FUNC_START \name
       .syntax unified
.endm

.macro UNPREFIX name
 .global \name
 .thumb_set \name, __\name
.endm
ARM_FUNC_START restore_core_regs
 add r1, r0, #52
 ldmia r1, {r3, r4, r5}
 mov ip, r3
 mov lr, r4
 str r5, [ip, #-4]!
 ldmia r0, {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, sl, fp}
 mov sp, ip
 pop {pc}
 FUNC_END restore_core_regs
 UNPREFIX restore_core_regs
ARM_FUNC_START gnu_Unwind_Restore_VFP
 ldc p11,cr0,[r0],{0x21}
 bx lr
ARM_FUNC_START gnu_Unwind_Save_VFP
 stc p11,cr0,[r0],{0x21}
 bx lr
ARM_FUNC_START gnu_Unwind_Restore_VFP_D
 ldc p11,cr0,[r0],{0x20}
 bx lr
ARM_FUNC_START gnu_Unwind_Save_VFP_D
 stc p11,cr0,[r0],{0x20}
 bx lr

.macro UNWIND_WRAPPER name nargs
 ARM_FUNC_START \name
 mov ip, sp
 push {lr}
 push {ip, lr}
 stmfd sp!, {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, sl, fp, ip}
 mov r3, #0
 stmfd sp!, {r2, r3}
 add r\nargs, sp, #4
 bl __gnu\name
 ldr lr, [sp, #64]
 add sp, sp, #72
 bx lr
 FUNC_END \name
 UNPREFIX \name
.endm
UNWIND_WRAPPER _Unwind_RaiseException 1
UNWIND_WRAPPER _Unwind_Resume 1
UNWIND_WRAPPER _Unwind_Resume_or_Rethrow 1
UNWIND_WRAPPER _Unwind_ForcedUnwind 3
UNWIND_WRAPPER _Unwind_Backtrace 2

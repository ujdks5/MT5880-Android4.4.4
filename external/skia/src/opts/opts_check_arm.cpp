/***************************************************************************
 * Copyright (c) 2010, Code Aurora Forum. All rights reserved.
 * Copyright 2006-2010, The Android Open Source Project
 *
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 ***************************************************************************/

/* Changes:
 * 2011-04-01 ARM
 *    Merged the functions from src/opts/opts_check_arm_neon.cpp
 *    Modified to return ARM version of memset16 and memset32 if no neon
 *    available in the core
 */

#include "SkBlitRow.h"
#include "SkUtils.h"

#include "SkUtilsArm.h"
#include "SkMorphology_opts.h"
#include "SkBlurImage_opts.h"

extern "C" void arm_memset16(uint16_t* dst, uint16_t value, int count);
extern "C" void arm_memset32(uint32_t* dst, uint32_t value, int count);

// FIXME: memset.arm.S is using syntax incompatible with XCode
template <typename Proc>
static Proc arm_memset_proc(Proc armProc) {
#if !defined(SK_CPU_LENDIAN) || defined(SK_BUILD_FOR_IOS)
    return NULL;
#else
    return armProc;
#endif
}

SkMemset16Proc SkMemset16GetPlatformProc() {
    return arm_memset_proc(arm_memset16);
}

SkMemset32Proc SkMemset32GetPlatformProc() {
    return arm_memset_proc(arm_memset32);
}

SkBlitRow::ColorRectProc PlatformColorRectProcFactory() {
    return NULL;
}

SkMorphologyProc SkMorphologyGetPlatformProc(SkMorphologyProcType type) {
    return NULL;
}

bool SkBoxBlurGetPlatformProcs(SkBoxBlurProc* boxBlurX,
                               SkBoxBlurProc* boxBlurY,
                               SkBoxBlurProc* boxBlurXY,
                               SkBoxBlurProc* boxBlurYX) {
    return false;
}

/*
 * Copyright (C) 2009 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#define _CODEGEN_C
#define _ARMV7_A
#define TGT_LIR ArmLIR

#if defined(__ARM_NEON__)
#error "MT5880 JIT codegen must be built for VFPv3-D16 without NEON"
#endif

/*
 * This TU aggregates the ARMv7-A (Thumb-2, D16-only) JIT codegen pipeline.
 * MT5880 optimizations applied through the included units:
 *   - Thumb2/Factory.cpp: loadConstantNoClobber() emits MOVW/MOVT for 32-bit
 *     constants instead of a literal-pool PC-relative D-cache load
 *     (kThumb2Movt in ArmLIR.h / Assemble.cpp).
 *   - ArchVariant.cpp: JIT code cache capped to 768KB for 1GB RAM.
 */

#include "Dalvik.h"
#include "interp/InterpDefs.h"
#include "libdex/DexOpcodes.h"
#include "compiler/CompilerInternals.h"
#include "compiler/codegen/arm/ArmLIR.h"
#include "mterp/common/FindInterface.h"
#include "compiler/codegen/Ralloc.h"
#include "compiler/codegen/arm/Codegen.h"
#include "compiler/Loop.h"
#include "ArchVariant.h"

/* Arm codegen building blocks */
#include "../CodegenCommon.cpp"

/* Thumb2-specific factory utilities */
#include "../Thumb2/Factory.cpp"
/* Target independent factory utilities */
#include "../../CodegenFactory.cpp"
/* Arm-specific factory utilities */
#include "../ArchFactory.cpp"

/* Thumb2-specific codegen routines */
#include "../Thumb2/Gen.cpp"
/* Thumb2+VFP codegen routines */
#include "../FP/Thumb2VFP.cpp"

/* Thumb2-specific register allocation */
#include "../Thumb2/Ralloc.cpp"

/* MIR2LIR dispatcher and architectural independent codegen routines */
#include "../CodegenDriver.cpp"

/* Architecture manifest */
#include "ArchVariant.cpp"

/*
 * Method-based JIT is disabled for ARM. The removed armv7-a-neon
 * MethodCodegenDriver.cpp provided this empty implementation as well.
 */
void dvmCompilerMethodMIR2LIR(CompilationUnit *cUnit)
{
    // Method-based JIT not supported for ARM.
}

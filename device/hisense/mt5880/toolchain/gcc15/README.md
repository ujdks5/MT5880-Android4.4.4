# MT5880 ARM exception unwinding

Based on [GCC 15.2.0 libgcc](https://github.com/gcc-mirror/gcc/tree/releases/gcc-15.2.0/libgcc).
See COPYING3 and COPYING.RUNTIME here. The target's arm-none-eabi library has
absolute relocations in unwind-arm.o and includes upper-bank VFP operations
in libunwind.o. Rebuild these members and config/arm/pr-support.c for the Android ABI.

* config/arm/unwind-arm.c rejects unsupported register ranges and omits
  the D32 and iWMMXt save areas and paths.
* unwind-arm-common.inc uses standard headers in place of GCC build headers.
* config/arm/libunwind.S contains only the ARMv7 Thumb-2 wrappers and lower
  VFP register helpers with the required config/arm/lib1funcs.S macros expanded
  for this target. GCC supplies unwind.h and unwind-arm-common.h.

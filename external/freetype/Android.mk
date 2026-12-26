# FreeType 2.15.0 for Android (ARMv7-A, VFPv3-D16, no NEON).
LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)

# Compile in ARM mode: the glyph loader/renderer is a hotspot.
LOCAL_ARM_MODE := arm

LOCAL_SRC_FILES := \
	src/autofit/autofit.c \
	src/base/ftbase.c \
	src/base/ftbbox.c \
	src/base/ftbitmap.c \
	src/base/ftdebug.c \
	src/base/ftfstype.c \
	src/base/ftgasp.c \
	src/base/ftglyph.c \
	src/base/ftinit.c \
	src/base/ftmm.c \
	src/base/ftstroke.c \
	src/base/ftsystem.c \
	src/base/fttype1.c \
	src/cff/cff.c \
	src/gzip/ftgzip.c \
	src/lzw/ftlzw.c \
	src/psaux/psaux.c \
	src/pshinter/pshinter.c \
	src/psnames/psnames.c \
	src/raster/raster.c \
	src/sfnt/sfnt.c \
	src/smooth/smooth.c \
	src/truetype/truetype.c

LOCAL_C_INCLUDES += \
	$(LOCAL_PATH)/builds \
	$(LOCAL_PATH)/include \
	external/libpng \
	external/zlib

LOCAL_CFLAGS += -W -Wall -fPIC -DPIC
LOCAL_CFLAGS += "-DDARWIN_NO_CARBON" "-DFT2_BUILD_LIBRARY" -O2

LOCAL_SHARED_LIBRARIES += libpng libz

LOCAL_MODULE := libft2

include $(BUILD_SHARED_LIBRARY)

LOCAL_PATH := $(call my-dir)

# zlib-ng 2.3.3 in ZLIB_COMPAT mode: source/ABI compatible with zlib 1.x,
# built without NEON or ARMv8 Crypto extensions for MT5880 (VFPv3-D16 only).
# Runtime CPU detection and the indirect functable are compiled out: the CPU
# feature set is fixed at build time.

zlib_ng_src_files := \
	arch/generic/adler32_c.c \
	arch/generic/adler32_fold_c.c \
	arch/generic/chunkset_c.c \
	arch/generic/compare256_c.c \
	arch/generic/crc32_braid_c.c \
	arch/generic/crc32_chorba_c.c \
	arch/generic/crc32_fold_c.c \
	arch/generic/slide_hash_c.c \
	adler32.c \
	compress.c \
	crc32.c \
	crc32_braid_comb.c \
	deflate.c \
	deflate_fast.c \
	deflate_huff.c \
	deflate_medium.c \
	deflate_quick.c \
	deflate_rle.c \
	deflate_slow.c \
	deflate_stored.c \
	gzlib.c \
	gzread.c \
	gzwrite.c \
	infback.c \
	inflate.c \
	inftrees.c \
	insert_string.c \
	insert_string_roll.c \
	trees.c \
	uncompr.c \
	zutil.c

zlib_ng_cflags := \
	-O3 -std=gnu11 -fPIC -fno-semantic-interposition -DUSE_MMAP \
	-DDISABLE_RUNTIME_CPU_DETECTION \
	-DHAVE_ATTRIBUTE_ALIGNED \
	-DHAVE_BUILTIN_ASSUME_ALIGNED \
	-DHAVE_BUILTIN_CTZ \
	-DHAVE_BUILTIN_CTZLL \
	-DHAVE_VISIBILITY_HIDDEN \
	-DHAVE_VISIBILITY_INTERNAL \
	-DWITH_ALL_FALLBACKS \
	-DWITH_GZFILEOP \
	-DWITH_OPTIM \
	-DZLIB_COMPAT \
	-D_LARGEFILE64_SOURCE=1 \
	-D__USE_LARGEFILE64

ifeq ($(TARGET_DEVICE),mt5880)
zlib_ng_src_files += arch/arm/mt5880.S
zlib_ng_cflags += -DZNG_MT5880_ARM
endif

include $(CLEAR_VARS)
LOCAL_ARM_MODE := arm
LOCAL_MODULE := libz
LOCAL_MODULE_TAGS := optional
LOCAL_CFLAGS := $(zlib_ng_cflags)
LOCAL_SRC_FILES := $(zlib_ng_src_files)
LOCAL_EXPORT_C_INCLUDE_DIRS := $(LOCAL_PATH)
include $(BUILD_SHARED_LIBRARY)

include $(CLEAR_VARS)
LOCAL_ARM_MODE := arm
LOCAL_MODULE := libz
LOCAL_MODULE_TAGS := optional
LOCAL_CFLAGS := $(zlib_ng_cflags)
LOCAL_SRC_FILES := $(zlib_ng_src_files)
LOCAL_EXPORT_C_INCLUDE_DIRS := $(LOCAL_PATH)
include $(BUILD_STATIC_LIBRARY)

# Legacy libunz subset (used by adb) and gzip tool.
include $(CLEAR_VARS)
LOCAL_ARM_MODE := arm
LOCAL_MODULE := libunz
LOCAL_MODULE_TAGS := optional
LOCAL_CFLAGS := $(zlib_ng_cflags)
LOCAL_SRC_FILES := $(zlib_ng_src_files)
include $(BUILD_STATIC_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := gzip
LOCAL_MODULE_TAGS := optional
LOCAL_C_INCLUDES := $(LOCAL_PATH)
LOCAL_SRC_FILES := minigzip.c
LOCAL_STATIC_LIBRARIES := libz
include $(BUILD_EXECUTABLE)

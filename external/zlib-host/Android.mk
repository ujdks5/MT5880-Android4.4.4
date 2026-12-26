LOCAL_PATH := $(call my-dir)

# Host-only zlib 1.2.8 for legacy AOSP host tools (aapt, zipalign, etc.).
# Target libz is zlib-ng 2.3.3 from external/zlib.

zlib_host_src_files := \
	src/adler32.c \
	src/compress.c \
	src/crc32.c \
	src/deflate.c \
	src/gzclose.c \
	src/gzlib.c \
	src/gzread.c \
	src/gzwrite.c \
	src/infback.c \
	src/inflate.c \
	src/inftrees.c \
	src/inffast.c \
	src/trees.c \
	src/uncompr.c \
	src/zutil.c

include $(CLEAR_VARS)
LOCAL_MODULE := libz
LOCAL_MODULE_TAGS := optional
LOCAL_CFLAGS := -O3 -DUSE_MMAP
LOCAL_C_INCLUDES := $(LOCAL_PATH)/src
LOCAL_SRC_FILES := $(zlib_host_src_files)
include $(BUILD_HOST_STATIC_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := libz
LOCAL_MODULE_TAGS := optional
LOCAL_CFLAGS := -O3 -DUSE_MMAP
LOCAL_C_INCLUDES := $(LOCAL_PATH)/src
LOCAL_SRC_FILES := $(zlib_host_src_files)
include $(BUILD_HOST_SHARED_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := libunz
LOCAL_MODULE_TAGS := optional
LOCAL_CFLAGS := -O3 -DUSE_MMAP
LOCAL_C_INCLUDES := $(LOCAL_PATH)/src
LOCAL_SRC_FILES := $(zlib_host_src_files)
include $(BUILD_HOST_STATIC_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := minigzip
LOCAL_MODULE_TAGS := optional
LOCAL_C_INCLUDES := $(LOCAL_PATH)/src
LOCAL_SRC_FILES := src/test/minigzip.c
LOCAL_STATIC_LIBRARIES := libz
include $(BUILD_HOST_EXECUTABLE)

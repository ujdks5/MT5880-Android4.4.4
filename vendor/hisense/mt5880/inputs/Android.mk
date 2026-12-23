# KitKat listener re-execs the same binary with the private ICS linker.
LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := tv-input
LOCAL_SRC_FILES := tv-input.c
LOCAL_SHARED_LIBRARIES := libdl
LOCAL_C_INCLUDES := hardware/libhardware/include system/core/include
LOCAL_CFLAGS := -std=gnu99 -O2 -Wall -Werror -U_FORTIFY_SOURCE
LOCAL_LDFLAGS := -Wl,-no-pie
LOCAL_MODULE_TAGS := optional
LOCAL_MODULE_PATH := $(TARGET_OUT_EXECUTABLES)
include $(BUILD_EXECUTABLE)

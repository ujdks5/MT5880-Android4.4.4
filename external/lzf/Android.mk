LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := liblzf
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := liblzf/lzf_c.c
include $(BUILD_STATIC_LIBRARY)

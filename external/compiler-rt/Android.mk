LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := libcompiler_rt-extras
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := lib/arm/mulodi4.c
include $(BUILD_STATIC_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := libcompiler_rt
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := lib/arm/mulodi4.c
LOCAL_PRELINK_MODULE := false
include $(BUILD_SHARED_LIBRARY)

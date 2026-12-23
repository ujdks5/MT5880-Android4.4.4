# MT5880 OMX bridge + desktop helper tools (AOSP 4.4)
LOCAL_PATH := $(call my-dir)

# OMX plugin bridge: loads libmt5880_stagefright.so / libmtal_dynamic.so at
# runtime and forwards to the vendor createOMXPlugin() entry point.
include $(CLEAR_VARS)
LOCAL_MODULE := libmt5880_omx_bridge
LOCAL_SRC_FILES := omx_bridge.cpp
LOCAL_SHARED_LIBRARIES := liblog libcutils libutils libdl
LOCAL_C_INCLUDES := \
    hardware/libhardware/include \
    system/core/include \
    frameworks/native/include \
    frameworks/native/include/media/openmax \
    frameworks/av/include
LOCAL_CFLAGS := -fPIC -Wall -Wno-unused-parameter
LOCAL_MODULE_PATH := $(TARGET_OUT_SHARED_LIBRARIES)
LOCAL_MODULE_TAGS := optional
include $(BUILD_SHARED_LIBRARY)

# TV speaker on/off control helper.
include $(CLEAR_VARS)
LOCAL_MODULE := mt5880_speaker
LOCAL_SRC_FILES := mt5880_speaker.c
LOCAL_CFLAGS := -std=gnu99 -Wall -Wno-unused-parameter
LOCAL_MODULE_PATH := $(TARGET_OUT_EXECUTABLES)
LOCAL_MODULE_TAGS := optional
include $(BUILD_EXECUTABLE)

# p5 desktop app_process wrapper.
include $(CLEAR_VARS)
LOCAL_MODULE := desktop_app_process
LOCAL_SRC_FILES := desktop_app_process.c
LOCAL_CFLAGS := -std=gnu99 -Wall -Wno-unused-parameter
LOCAL_MODULE_PATH := $(TARGET_OUT_EXECUTABLES)
LOCAL_MODULE_TAGS := optional
include $(BUILD_EXECUTABLE)

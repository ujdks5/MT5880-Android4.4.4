LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := \
    src/local/mt5880/tvime/TvIme.java
LOCAL_RESOURCE_DIR := $(LOCAL_PATH)/res
LOCAL_PACKAGE_NAME := TvIme
LOCAL_CERTIFICATE := platform
LOCAL_SDK_VERSION := 19
LOCAL_PROGUARD_ENABLED := disabled

include $(BUILD_PACKAGE)

# Private libcurl used by the MT5880 vendor middleware.
ifeq ($(TARGET_DEVICE),mt5880)
LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
include $(LOCAL_PATH)/lib/Makefile.inc
LOCAL_MODULE := libcurl
LOCAL_MODULE_TAGS := optional
LOCAL_MODULE_PATH := $(TARGET_OUT_SHARED_LIBRARIES)/mt5880
LOCAL_SRC_FILES := $(addprefix lib/,$(CSOURCES))
LOCAL_C_INCLUDES := $(LOCAL_PATH)/include external/openssl/include external/zlib
LOCAL_CFLAGS := -DHAVE_CONFIG_H -std=gnu99 -U_FORTIFY_SOURCE
LOCAL_SHARED_LIBRARIES := libcrypto libssl libz
include $(BUILD_SHARED_LIBRARY)
endif

# MT5880 USB storage auto-mount daemon (whole-disk and partitioned FAT32).
LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := mt-usbd
LOCAL_SRC_FILES := usb.c
LOCAL_SHARED_LIBRARIES := liblog libcutils
LOCAL_C_INCLUDES := hardware/libhardware/include system/core/include
LOCAL_CFLAGS := -std=gnu99 -Os -Wall -Werror -fPIE -pie -Wl,-z,relro,-z,now
LOCAL_MODULE_PATH := $(TARGET_OUT_EXECUTABLES)
include $(BUILD_EXECUTABLE)

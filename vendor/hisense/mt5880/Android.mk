# MT5880 vendor HALs (AOSP 4.4)
LOCAL_PATH := $(call my-dir)
MT5880_VENDOR := $(LOCAL_PATH)

# HW decode / display components (lights HAL, standby tool, OMX plugin).
include $(MT5880_VENDOR)/avc19/Android.mk

# USB storage auto-mount daemon.
include $(MT5880_VENDOR)/usb/Android.mk

# Signal-source switch daemon.
include $(MT5880_VENDOR)/inputs/Android.mk

# OMX plugin bridge + desktop helper tools.
include $(MT5880_VENDOR)/omx/Android.mk

# Subdirectory Android.mk files reset LOCAL_PATH to their own directories.
# Reset it back to the vendor root for the modules defined below.
LOCAL_PATH := $(MT5880_VENDOR)

# Read directly by the P5 desktop scripts. Keep classes.dex in the JAR.
include $(CLEAR_VARS)
LOCAL_MODULE := tvprobe
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := tvprobe/TvProbe.java
LOCAL_MODULE_PATH := $(TARGET_OUT_ETC)/mt5880-p5
LOCAL_SDK_VERSION := 19
LOCAL_DX_FLAGS := --no-locals
LOCAL_DEX_PREOPT := false
include $(BUILD_JAVA_LIBRARY)

# hwcomposer HAL (MDDI display, framebuffer-only)
include $(CLEAR_VARS)
LOCAL_MODULE := hwcomposer.mt5880
LOCAL_SRC_FILES := hwcomposer.cpp
LOCAL_SHARED_LIBRARIES := libhardware libsync liblog
LOCAL_C_INCLUDES := hardware/libhardware/include
LOCAL_CFLAGS := -fPIC
LOCAL_MODULE_PATH := $(TARGET_OUT_SHARED_LIBRARIES)/hw
include $(BUILD_SHARED_LIBRARY)

# Prebuilt vendor UMP transport library (MT5880 kernel ump.ko). Shipped as a
# binary; the gralloc HAL below links against it.
include $(CLEAR_VARS)
LOCAL_MODULE := libUMP
LOCAL_PREBUILT_MODULE_FILE := $(TARGET_OUT_INTERMEDIATES)/UMP_LINK/libUMP.so
$(LOCAL_PREBUILT_MODULE_FILE): $(LOCAL_PATH)/stock/libUMP.so $(LOCAL_PATH)/ump_link_copy.py
	$(hide) mkdir -p $(dir $@)
	$(hide) /usr/bin/python3 $(word 2,$^) $< $@
LOCAL_MODULE_CLASS := SHARED_LIBRARIES
LOCAL_MODULE_SUFFIX := .so
LOCAL_MODULE_PATH := $(TARGET_OUT_SHARED_LIBRARIES)
LOCAL_UNINSTALLABLE_MODULE := true
LOCAL_EXPORT_C_INCLUDES := $(LOCAL_PATH)
include $(BUILD_PREBUILT)

# gralloc HAL (MT5880 UMP for GLES, ashmem + fbdev fallback)
include $(CLEAR_VARS)
LOCAL_MODULE := gralloc.mt5880
LOCAL_SRC_FILES := gralloc.cpp
LOCAL_SHARED_LIBRARIES := libUMP liblog libcutils
LOCAL_C_INCLUDES := $(LOCAL_PATH) hardware/libhardware/include
LOCAL_CFLAGS := -fPIC
LOCAL_MODULE_PATH := $(TARGET_OUT_SHARED_LIBRARIES)/hw
include $(BUILD_SHARED_LIBRARY)

# audio HAL (snd-mtk virtual PCM, 4.4 audio_hw_device 2.0)
include $(CLEAR_VARS)
LOCAL_MODULE := audio.primary.mt5880
LOCAL_SRC_FILES := audio_hw.c
LOCAL_SHARED_LIBRARIES := liblog libtinyalsa
LOCAL_C_INCLUDES := \
    hardware/libhardware/include \
    system/core/include \
    external/tinyalsa/include
LOCAL_CFLAGS := -std=gnu99 -fPIC -Wall -Wno-unused-parameter
LOCAL_MODULE_PATH := $(TARGET_OUT_SHARED_LIBRARIES)/hw
LOCAL_MODULE_TAGS := optional
include $(BUILD_SHARED_LIBRARY)

# Loaded only in dtv_svc. Do not replace KitKat libc or its public exports.
include $(CLEAR_VARS)
LOCAL_MODULE := libmt5880_dtv_ipc
LOCAL_MODULE_PATH := $(TARGET_OUT_SHARED_LIBRARIES)/mt5880
LOCAL_SRC_FILES := dtv_ipc.c
LOCAL_MODULE_TAGS := optional
include $(BUILD_SHARED_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := libdtv_getline
LOCAL_SRC_FILES := dtv_getline.c
# The stock ICS client has a prelinked Thumb call to getline at 0x9ec006e9.
LOCAL_ARM_MODE := thumb
LOCAL_LDFLAGS := -Wl,--section-start=.mt5880_getline=0x6e8
LOCAL_SYSTEM_SHARED_LIBRARIES := libc
LOCAL_MODULE_PATH := $(TARGET_OUT_SHARED_LIBRARIES)/mt5880
LOCAL_MODULE_TAGS := optional
include $(BUILD_SHARED_LIBRARY)

# The ICS loader resolves the KitKat checked libc calls from this library.
# Source the checks from Bionic; no changes to either libc or its exports.
ifeq ($(TARGET_DEVICE),mt5880)
LOCAL_PATH := .
include $(CLEAR_VARS)
LOCAL_MODULE := libmt5880_ics_compat
# These implementations must call the underlying libc primitives directly.
LOCAL_CFLAGS := -U_FORTIFY_SOURCE
LOCAL_MODULE_TAGS := optional
LOCAL_MODULE_PATH := $(TARGET_OUT_SHARED_LIBRARIES)/mt5880/ics/lib
LOCAL_SRC_FILES := $(MT5880_VENDOR)/ics_compat.cpp \
    $(addprefix bionic/libc/bionic/__,$(addsuffix _chk.cpp,memcpy memmove memset \
        strcat strchr strcpy strlcpy strlen strrchr vsnprintf vsprintf))
LOCAL_C_INCLUDES := bionic/libc/private
LOCAL_SYSTEM_SHARED_LIBRARIES := libc
include $(BUILD_SHARED_LIBRARY)
LOCAL_PATH := $(MT5880_VENDOR)
endif

# MT5880 HW decode / display components built from the AOSP tree.
# See build.sh for the OMX plugin and boot-time tool compilation.
LOCAL_PATH := $(call my-dir)
AVC := $(LOCAL_PATH)

# Lights HAL (panel backlight / key LED control over the MT5880 panel node).
include $(CLEAR_VARS)
LOCAL_MODULE := lights.mt5880
LOCAL_SRC_FILES := lights.c
LOCAL_SHARED_LIBRARIES := liblog libcutils libutils
LOCAL_C_INCLUDES := $(AVC) hardware/libhardware/include system/core/include
LOCAL_CFLAGS := -std=gnu99 -fPIC -Wall -Wno-unused-parameter
LOCAL_MODULE_PATH := $(TARGET_OUT_SHARED_LIBRARIES)/hw
include $(BUILD_SHARED_LIBRARY)

# Standby controller (input-driven TV standby / wake over MT5880 keys).
include $(CLEAR_VARS)
LOCAL_MODULE := mt_standby
LOCAL_SRC_FILES := standby.c
LOCAL_SHARED_LIBRARIES := liblog libcutils
LOCAL_C_INCLUDES := $(AVC) system/core/include
LOCAL_CFLAGS := -std=gnu99 -Os -Wall -Wno-unused-parameter
LOCAL_MODULE_PATH := $(TARGET_OUT_EXECUTABLES)
include $(BUILD_EXECUTABLE)

# Only the broker opens mtal. The lights HAL talks to it over a local socket.
include $(CLEAR_VARS)
LOCAL_MODULE := panel-broker
LOCAL_SRC_FILES := lights.c
LOCAL_CFLAGS := -std=gnu99 -DPANEL_BROKER
LOCAL_MODULE_TAGS := optional
include $(BUILD_EXECUTABLE)

# ICS's linker requires an ET_EXEC client and the original libc ABI.
include $(CLEAR_VARS)
LOCAL_MODULE := avcserve
LOCAL_SRC_FILES := server.c
LOCAL_CFLAGS := -std=gnu99 -U_FORTIFY_SOURCE
LOCAL_LDFLAGS := -Wl,-no-pie
LOCAL_SHARED_LIBRARIES := libdl
LOCAL_MODULE_TAGS := optional
include $(BUILD_EXECUTABLE)

# Standard KitKat OMX plugin. No LD_LIBRARY_PATH override in mediaserver.
include $(CLEAR_VARS)
LOCAL_MODULE := libstagefrighthw
LOCAL_SRC_FILES := plugin.cpp
LOCAL_CFLAGS := -DMT5880_HD
LOCAL_C_INCLUDES := frameworks/av/media/libstagefright frameworks/native/include/media/openmax
LOCAL_SHARED_LIBRARIES := libstagefright_omx libutils liblog libhardware libstagefright_foundation libmedia
LOCAL_MODULE_TAGS := optional
include $(BUILD_SHARED_LIBRARY)

# Standalone lab targets for build.sh. Do not install in the TV image.
include $(CLEAR_VARS)
LOCAL_MODULE := pushavc
LOCAL_SRC_FILES := pushavc.c
LOCAL_MODULE_TAGS := optional
LOCAL_LDFLAGS := -Wl,-no-pie
LOCAL_CFLAGS := -std=gnu99 -U_FORTIFY_SOURCE
LOCAL_SHARED_LIBRARIES := libdl
LOCAL_UNINSTALLABLE_MODULE := true
include $(BUILD_EXECUTABLE)

include $(CLEAR_VARS)
LOCAL_MODULE := avcmedia
LOCAL_SRC_FILES := launcher.c
LOCAL_MODULE_TAGS := optional
LOCAL_UNINSTALLABLE_MODULE := true
include $(BUILD_EXECUTABLE)

include $(CLEAR_VARS)
LOCAL_MODULE := libmt5880_avc_fast
LOCAL_SRC_FILES := fast.cpp
LOCAL_C_INCLUDES := frameworks/av/media/libstagefright frameworks/native/include/media/openmax
LOCAL_SHARED_LIBRARIES := libstagefright_omx libutils liblog libhardware libstagefright_foundation libmedia
LOCAL_MODULE_TAGS := optional
LOCAL_UNINSTALLABLE_MODULE := true
include $(BUILD_SHARED_LIBRARY)

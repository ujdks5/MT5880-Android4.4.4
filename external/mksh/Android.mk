LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := mksh
LOCAL_MODULE_TAGS := shell_mksh
LOCAL_MODULE_CLASS := EXECUTABLES
LOCAL_MODULE_PATH := $(TARGET_OUT_EXECUTABLES)
# Upstream performs compile/link probes and generates headers in its build dir.
mksh_build := $(call local-intermediates-dir)/r59c
LOCAL_PREBUILT_MODULE_FILE := $(mksh_build)/mksh
$(LOCAL_PREBUILT_MODULE_FILE): $(LOCAL_PATH)/build-android.sh $(LOCAL_PATH)/android-config.h \
        $(wildcard $(LOCAL_PATH)/src/*) $(TARGET_CRTBEGIN_DYNAMIC_O) $(TARGET_CRTEND_O)
	@echo "Cross-compiling mksh R59c for Android API 19"
	$(hide) bash $< $(dir $@) $(TARGET_OUT_INTERMEDIATE_LIBRARIES)
include $(BUILD_PREBUILT)

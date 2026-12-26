LOCAL_PATH := $(call my-dir)
ifeq ($(TARGET_DEVICE),mt5880)
include $(CLEAR_VARS)
LOCAL_MODULE := toybox
LOCAL_MODULE_TAGS := optional
LOCAL_MODULE_CLASS := EXECUTABLES
LOCAL_MODULE_PATH := $(TARGET_OUT)/bin
toybox_kitkat := $(call intermediates-dir-for,STATIC_LIBRARIES,libtoybox_kitkat)/libtoybox_kitkat.a
toybox_build := $(OUT_DIR)/../toybox-build
LOCAL_PREBUILT_MODULE_FILE := $(toybox_build)/bin/toybox
$(LOCAL_PREBUILT_MODULE_FILE): $(LOCAL_PATH)/build.sh $(LOCAL_PATH)/config-mt5880 $(LOCAL_PATH)/kitkat-applets $(toybox_kitkat) \
        $(LOCAL_PATH)/kitkat-compat.h $(LOCAL_PATH)/kitkat-compat.c \
        $(wildcard $(LOCAL_PATH)/src/*.[ch]) $(wildcard $(LOCAL_PATH)/src/toys/*/*.[ch]) \
        $(wildcard $(LOCAL_PATH)/src/lib/*.[ch]) $(wildcard $(LOCAL_PATH)/src/scripts/*.sh) \
        $(addprefix $(TARGET_OUT)/lib/,libc.so libdl.so libm.so libselinux.so libcutils.so) $(TARGET_LIBGCC) \
        $(TARGET_CRTBEGIN_DYNAMIC_O) $(TARGET_CRTEND_O)
	@echo "Cross-compiling toybox 0.8.15 for Android API 19"
	$(hide) bash $< $(dir $@) $(or $(JOBS),20)
include $(BUILD_PREBUILT)

toybox_links := $(addprefix $(TARGET_OUT)/bin/,$(shell cat $(LOCAL_PATH)/mt5880-applets))
$(toybox_links): $(LOCAL_INSTALLED_MODULE) $(LOCAL_PATH)/mt5880-applets
	$(hide) ln -sfn toybox $@
toybox_compat_link := $(TARGET_OUT)/opt/bin/toybox
$(toybox_compat_link): $(LOCAL_INSTALLED_MODULE)
	$(hide) mkdir -p $(dir $@)
	$(hide) ln -sfn ../../bin/toybox $@
toybox: $(toybox_links) $(toybox_compat_link)
ALL_DEFAULT_INSTALLED_MODULES += $(toybox_links) $(toybox_compat_link)
ALL_MODULES.toybox.INSTALLED += $(toybox_links) $(toybox_compat_link)
endif

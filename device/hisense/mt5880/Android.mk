ifeq ($(TARGET_DEVICE),mt5880)
# mkbootfs preserves staged symlinks. PRODUCT_COPY_FILES dereferences them.
BUSYBOOT_ROOT := $(TARGET_ROOT_OUT)

MT5880_BB_DIR := device/hisense/mt5880
MT5880_BB_TARGET := $(TARGET_ROOT_OUT)/sbin/busybox
MT5880_BB_FILES := $(shell find external/busybox external/musl -type f)
$(MT5880_BB_TARGET): $(TARGET_LIBGCC) $(mt5880_check_d16) $(MT5880_BB_DIR)/build-busybox.sh $(MT5880_BB_DIR)/busybox-cc \
        $(MT5880_BB_DIR)/busybox.config $(MT5880_BB_FILES)
	@echo "Building static MT5880 BusyBox and musl"
	+@$(MT5880_BB_DIR)/build-busybox.sh "$@" "$(NDK_R25C)" "$(PRODUCT_OUT)/obj/MT5880_BUSYBOX" "$(TARGET_LIBGCC)"
ALL_DEFAULT_INSTALLED_MODULES += $(MT5880_BB_TARGET)
.PHONY: mt5880-busybox
mt5880-busybox: $(MT5880_BB_TARGET)

# Shell tools exposed in /system/bin (all resolve to /sbin/busybox).
# /sbin/sh is additionally needed as the interpreter for #!/sbin/sh scripts.
BUSYBOOT_SHELL_TOOLS := \
    sh id uname ls cat ps mount insmod lsmod dmesg ifconfig route ping cp mv rm \
    mkdir chmod chown grep sed awk find sleep tar nc

# All symlink destinations, used as extra prerequisites of ramdisk.img.
BUSYBOOT_LINKS := $(BUSYBOOT_ROOT)/sbin/sh
$(foreach t, $(BUSYBOOT_SHELL_TOOLS), \
    $(eval BUSYBOOT_LINKS += $(BUSYBOOT_ROOT)/system/bin/$(t)))

# Each symlink depends on the statically linked ramdisk executable.
# The recipe uses $$ so $(dir $$@) / $$@ are expanded at recipe run time,
# not when this define is expanded via $(call)/$(eval).
define busyboot-link
$(1): $(BUSYBOOT_ROOT)/sbin/busybox
	@mkdir -p $$(dir $$@)
	@ln -sf /sbin/busybox $$@
endef

$(eval $(call busyboot-link,$(BUSYBOOT_ROOT)/sbin/sh))
$(foreach t, $(BUSYBOOT_SHELL_TOOLS), \
    $(eval $(call busyboot-link,$(BUSYBOOT_ROOT)/system/bin/$(t))))

# Repack ramdisk.img after the symlinks have been (re)created. This rule only
# adds prerequisites; the packaging recipe itself lives in build/core/Makefile
# (GNU make merges multiple rules that share the same target).
$(PRODUCT_OUT)/ramdisk.img: $(BUSYBOOT_LINKS)

# Standalone userdebug image: pre-authorize a public key and keep WPA material
# out of the source tree and /system. Fail closed if either input is missing.
MT5880_ADB_PUB ?= $(HOME)/.android/adbkey.pub
MT5880_WIFI_CONF ?= $(HOME)/.config/mt5880/wpa.conf
$(TARGET_ROOT_OUT)/adb_keys: $(MT5880_ADB_PUB)
	@mkdir -p $(dir $@)
	@install -m 0644 $< $@
$(TARGET_ROOT_OUT)/mt5880-wpa.conf: $(MT5880_WIFI_CONF)
	@mkdir -p $(dir $@)
	@install -m 0600 $< $@

# Bionic uses an absolute interpreter path. Copy the WEXT executable and
# transitive DT_NEEDED dependencies into the unmounted /system directory.
MT5880_WPA_FILES := bin/linker bin/wpa_supplicant \
    $(addprefix lib/,libbinder.so libc.so libcorkscrew.so libcrypto.so \
        libcutils.so libdl.so libgccdemangle.so libkeystore_binder.so \
        liblog.so libm.so libssl.so libstdc++.so libutils.so)
MT5880_WPA_TARGETS := $(addprefix $(TARGET_ROOT_OUT)/system/,$(MT5880_WPA_FILES))
$(MT5880_WPA_TARGETS): $(TARGET_ROOT_OUT)/system/%: $(TARGET_OUT)/%
	@mkdir -p $(dir $@)
	@cp -p $< $@
$(PRODUCT_OUT)/ramdisk.img: $(MT5880_WPA_TARGETS) $(TARGET_ROOT_OUT)/adb_keys $(TARGET_ROOT_OUT)/mt5880-wpa.conf
$(TARGET_ROOT_OUT)/default.prop $(TARGET_OUT)/build.prop: device/hisense/mt5880/aosp_mt5880.mk

# build.sh stages these before the image goals. Track them even if no
# Android module changed since the preceding systemimage build.
ALL_DEFAULT_INSTALLED_MODULES += $(wildcard $(TARGET_OUT)/opt/bin/curl* \
    $(TARGET_OUT)/opt/openssl3/bin/openssl* $(TARGET_OUT)/opt/openssl3/lib/*.so.3 \
    $(TARGET_OUT)/opt/openssl3/ssl/openssl.cnf)

# This reduced tree omits development/build/Android.mk (SDK stubs).
ifeq ($(wildcard development/build/Android.mk),)
$(TARGET_OUT_COMMON_INTERMEDIATES)/JAVA_LIBRARIES/android_stubs_current_intermediates/classes.jar: prebuilts/sdk/19/android.jar
	@mkdir -p $(dir $@)
	@cp $< $@
endif
# Zulu 7 emits an invalid code-less anonymous class for the constant-false
# DBG_PORT branch in GSMPhone. Only this product excludes that unused class.
MT5880_PHONE_JAR := $(TARGET_OUT_COMMON_INTERMEDIATES)/JAVA_LIBRARIES/telephony-common_intermediates/classes-full-debug.jar
$(MT5880_PHONE_JAR): override PRIVATE_JAR_EXCLUDE_FILES := 'GSMPhone$$1.class'
$(MT5880_PHONE_JAR): device/hisense/mt5880/Android.mk

# The system trial differs only by a second init import. Never mutate the
# standalone root directory during packaging.
MT5880_TRIAL := $(PRODUCT_OUT)/obj/MT5880_TRIAL
$(PRODUCT_OUT)/boot-system.img: $(PRODUCT_OUT)/boot.img device/hisense/mt5880/init.system.rc
	@mkdir -p $(MT5880_TRIAL)
	@rm -rf $(MT5880_TRIAL)/root
	@cp -a $(TARGET_ROOT_OUT) $(MT5880_TRIAL)/root
	@cp device/hisense/mt5880/init.system.rc $(MT5880_TRIAL)/root/
	@sed -i '/^import \/init.mt5880.rc/a import /init.system.rc' $(MT5880_TRIAL)/root/init.rc
	$(hide) $(MKBOOTFS) $(MT5880_TRIAL)/root | $(MINIGZIP) > $(MT5880_TRIAL)/ramdisk.img
	$(hide) $(MKBOOTIMG) $(subst $(INSTALLED_RAMDISK_TARGET),$(MT5880_TRIAL)/ramdisk.img,$(INTERNAL_BOOTIMAGE_ARGS)) $(BOARD_MKBOOTIMG_ARGS) --output $@
	$(hide) $(call assert-max-image-size,$@,$(BOARD_BOOTIMAGE_PARTITION_SIZE),raw)
.PHONY: mt5880-trial
mt5880-trial: $(PRODUCT_OUT)/boot-system.img

# Explicit QEMU test goal. Keep its executable out of system and the ramdisk.
LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := mt5880-native-test
LOCAL_MODULE_TAGS := optional
LOCAL_MODULE_PATH := $(TARGET_OUT_INTERMEDIATES)/MT5880_QEMU
LOCAL_SRC_FILES := tests/qemu/native.cpp
LOCAL_C_INCLUDES := external/skia/src/core frameworks/av/include \
    frameworks/av/media/libstagefright/omx frameworks/native/include/media/hardware \
    frameworks/native/include/media/openmax
LOCAL_SHARED_LIBRARIES := liblog libcutils libutils libbinder libskia libnetutils libandroid_runtime \
    libstagefright_foundation libstagefright libstagefright_omx
include external/stlport/libstlport.mk
include $(BUILD_EXECUTABLE)
endif

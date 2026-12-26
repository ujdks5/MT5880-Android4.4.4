# KitKat base with boot jars and software media codecs.
$(call inherit-product, build/target/product/core_minimal.mk)
# core_base subset for this tree (stagefright uses chromium_http_stub.cpp).
PRODUCT_BOOT_JARS := core:conscrypt:okhttp:core-junit:bouncycastle:ext:framework:framework2:telephony-common:voip-common:android.policy:services:apache-xml
PRODUCT_PACKAGES += telephony-common voip-common mdnsd \
    DefaultContainerService ContactsProvider UserDictionaryProvider \
    libaudiopreprocessing libaudioutils libwebrtc_audio_preprocessing \
    libstagefright_soft_aacdec libstagefright_soft_aacenc \
    libstagefright_soft_amrdec libstagefright_soft_amrnbenc libstagefright_soft_amrwbenc \
    libstagefright_soft_flacenc libstagefright_soft_g711dec libstagefright_soft_gsmdec \
    libstagefright_soft_h264dec libstagefright_soft_h264enc libstagefright_soft_mp3dec \
    libstagefright_soft_mpeg4dec libstagefright_soft_mpeg4enc libstagefright_soft_rawdec \
    libstagefright_soft_vorbisdec libstagefright_soft_vpxdec libstagefright_soft_vpxenc
$(call inherit-product, frameworks/base/data/fonts/fonts.mk)
$(call inherit-product, frameworks/base/data/keyboards/keyboards.mk)
PRODUCT_LOCALES := zh_CN en_US

PRODUCT_DEVICE := mt5880
PRODUCT_NAME := aosp_mt5880
PRODUCT_BRAND := Android
PRODUCT_MODEL := Vision-TV
PRODUCT_MANUFACTURER := Hisense

PRODUCT_CHARACTERISTICS := tablet,nosdcard
PRODUCT_PROPERTY_OVERRIDES += \
    ro.mt5880.trial=1 \
    ro.radio.noril=true \
    ro.carrier=wifi-only \
    wifi.interface=wlan0 \
    ro.sf.lcd_density=160 \
    ro.opengles.version=131072 \
    ro.zygote.disable_gl_preload=1 \
    debug.sf.mt5880_no_capture=1

# Vendor config (MDDI HAL etc.)
$(call inherit-product, vendor/hisense/mt5880/vendor-mt5880.mk)

# ---- MT5880 TV support: kernel .ko, wifi, init scripts, boot wiring ----
# The standalone boot loads all six modules from the ramdisk.
BUSYBOOT_KO_MODULES := \
    device/hisense/mt5880/prebuilt/modules/ump.ko \
    device/hisense/mt5880/prebuilt/modules/mali_dual.ko \
    device/hisense/mt5880/prebuilt/modules/mt7601Usta.ko
$(foreach k, $(BUSYBOOT_KO_MODULES), $(eval PRODUCT_COPY_FILES += $(k):root/$(notdir $(k))))

# Static busybox -> ramdisk /sbin/busybox, plus Busyboot Wi-Fi bringup script.
PRODUCT_COPY_FILES += \
    device/hisense/mt5880/etc/script/busyboot_net.sh:root/sbin/busyboot_net.sh

PRODUCT_DEFAULT_PROPERTY_OVERRIDES += ro.adb.secure=1 service.adb.tcp.port=5555
PRODUCT_PACKAGES += Launcher2 SystemUI Settings TvIme toybox
PRODUCT_COPY_FILES += \
    device/hisense/mt5880/file_contexts:root/file_contexts \
    device/hisense/mt5880/init.rc:root/init.rc \
    device/hisense/mt5880/init.mt5880.rc:root/init.mt5880.rc

PRODUCT_COPY_FILES += \
    device/hisense/mt5880/etc/script/mt5880_dhcp.sh:root/sbin/mt5880_dhcp.sh \
    device/hisense/mt5880/etc/script/mt5880_av.sh:root/sbin/mt5880_av.sh \
    device/hisense/mt5880/etc/wifi/RT2870STA.dat:root/system/etc/Wireless/RT2870STA/RT2870STA.dat \
    device/hisense/mt5880/etc/wifi/RT2870STA.dat:system/etc/Wireless/RT2870STA/RT2870STA.dat
PRODUCT_PACKAGES += InputDevices Keyguard power.default local_time.default
PRODUCT_COPY_FILES += \
    device/hisense/mt5880/fstab.mt5880:root/fstab.mt5880 \
    device/hisense/mt5880/media_codecs.xml:system/etc/media_codecs.xml \
    external/mksh/mkshrc:system/etc/mkshrc


# The original TV has 610 MiB visible RAM and a 96 MiB per-app heap cap.
PRODUCT_PROPERTY_OVERRIDES += dalvik.vm.heapstartsize=5m dalvik.vm.heapgrowthlimit=48m dalvik.vm.heapsize=96m
PRODUCT_COPY_FILES += device/hisense/mt5880/etc/script/mt5880_dtv.sh:system/bin/mt5880_dtv.sh

# Built-in TV remote.
PRODUCT_COPY_FILES += \
    device/hisense/mt5880/etc/mtkinp_events.kl:system/usr/keylayout/mtkinp_events.kl

# Isolated OpenSSL 3.5 LTS + curl 8.24.0 (TLSv1.3) are built from source by
# device/hisense/mt5880/build.sh into /system/opt/openssl3 and /system/opt/bin.
# System /system/lib/libssl.so / libcrypto.so (1.0.1e) stay untouched for
# vendor closed-source binaries.

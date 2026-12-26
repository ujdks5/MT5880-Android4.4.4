# Keep the original KitKat libjavacrypto.so for platform crypto services.
PRODUCT_COPY_FILES += \
    vendor/hisense/mt5880/tls/libmt5880tls_jni.so:system/lib/libmt5880tls_jni.so

PRODUCT_PACKAGES += hwcomposer.mt5880 gralloc.mt5880 libGLES_android \
    audio.primary.mt5880 audio_policy.default libtinyalsa wpa_supplicant \
    lights.mt5880 mt_standby \
    mt5880_speaker panel-broker tv-input avcserve libstagefrighthw libhwui
PRODUCT_COPY_FILES += \
    vendor/hisense/mt5880/audio_policy.conf:system/etc/audio_policy.conf \
    frameworks/av/media/libeffects/data/audio_effects.conf:system/etc/audio_effects.conf \
    vendor/hisense/mt5880/desktop-ump.xml:system/etc/permissions/desktop-ump.xml \
    vendor/hisense/mt5880/android.hardware.type.television.xml:system/etc/permissions/android.hardware.type.television.xml

# Verified against the running September 2016 board. Keep legacy libraries
# private to the panel/audio service and leave the KitKat linker in place.
MT5880_STOCK := vendor/hisense/mt5880/stock
PRODUCT_PACKAGES += libmt5880_dtv_ipc libcurl tvprobe libmt5880_ics_compat
PRODUCT_COPY_FILES += \
    $(MT5880_STOCK)/kernel:kernel \
    $(MT5880_STOCK)/dtv_driver.ko:root/dtv_driver.ko \
    $(MT5880_STOCK)/mtk_mmap.ko:root/mtk_mmap.ko \
    $(MT5880_STOCK)/snd-mtk.ko:root/snd-mtk.ko \
    $(MT5880_STOCK)/dtv_svc:system/bin/dtv_svc \
    $(MT5880_STOCK)/libnetmagic.so:system/lib/mt5880/libnetmagic.so \
    $(MT5880_STOCK)/libUMP.so:system/lib/libUMP.so \
    $(MT5880_STOCK)/libMali.so:system/lib/libMali.so \
    $(MT5880_STOCK)/libEGL_mali.so:system/lib/egl/libEGL_mali.so \
    $(MT5880_STOCK)/libGLESv1_CM_mali.so:system/lib/egl/libGLESv1_CM_mali.so \
    $(MT5880_STOCK)/libGLESv2_mali.so:system/lib/egl/libGLESv2_mali.so

# The input and video clients need the ICS vendor runtime. Only the two
# chrooted clients see this linker and these libraries as /system.
MT5880_ICS := ics/system/bin/linker $(patsubst $(MT5880_STOCK)/%,%,\
    $(wildcard $(MT5880_STOCK)/ics/system/lib/*.so))
PRODUCT_COPY_FILES += $(foreach f,$(MT5880_ICS),\
    $(MT5880_STOCK)/$(f):system/lib/mt5880/ics/$(patsubst ics/system/%,%,$(f)))

# Share the installed source-built libraries by name inside the client root.
MT5880_SHARED := vendor/hisense/mt5880/ics-shared.txt
PRODUCT_PACKAGES += $(basename $(notdir $(shell cat $(MT5880_SHARED))))
PRODUCT_COPY_FILES += $(MT5880_SHARED):system/etc/mt5880-ics-shared.txt

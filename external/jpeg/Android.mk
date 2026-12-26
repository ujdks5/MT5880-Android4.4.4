LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)

# libjpeg-turbo 3.2.2 (libjpeg 6b API), 8/12/16-bit precision wrappers, no SIMD:
# WITH_SIMD is undefined in jconfig.h so no ARM NEON code is compiled.
LOCAL_SRC_FILES := \
    src/jaricom.c \
    src/jcapimin.c \
    src/jcarith.c \
    src/jchuff.c \
    src/jcicc.c \
    src/jcinit.c \
    src/jclhuff.c \
    src/jcmarker.c \
    src/jcmaster.c \
    src/jcomapi.c \
    src/jcparam.c \
    src/jcphuff.c \
    src/jctrans.c \
    src/jdapimin.c \
    src/jdarith.c \
    src/jdatadst.c \
    src/jdatasrc.c \
    src/jdhuff.c \
    src/jdicc.c \
    src/jdinput.c \
    src/jdlhuff.c \
    src/jdmarker.c \
    src/jdmaster.c \
    src/jdphuff.c \
    src/jdtrans.c \
    src/jerror.c \
    src/jfdctflt.c \
    src/jmemmgr.c \
    src/jmemnobs.c \
    src/jpeg_android_compat.c \
    src/jpeg_nbits.c \
    src/wrapper/jcapistd-8.c \
    src/wrapper/jcapistd-12.c \
    src/wrapper/jcapistd-16.c \
    src/wrapper/jccoefct-8.c \
    src/wrapper/jccoefct-12.c \
    src/wrapper/jccolor-8.c \
    src/wrapper/jccolor-12.c \
    src/wrapper/jccolor-16.c \
    src/wrapper/jcdctmgr-8.c \
    src/wrapper/jcdctmgr-12.c \
    src/wrapper/jcdiffct-8.c \
    src/wrapper/jcdiffct-12.c \
    src/wrapper/jcdiffct-16.c \
    src/wrapper/jclossls-8.c \
    src/wrapper/jclossls-12.c \
    src/wrapper/jclossls-16.c \
    src/wrapper/jcmainct-8.c \
    src/wrapper/jcmainct-12.c \
    src/wrapper/jcmainct-16.c \
    src/wrapper/jcprepct-8.c \
    src/wrapper/jcprepct-12.c \
    src/wrapper/jcprepct-16.c \
    src/wrapper/jcsample-8.c \
    src/wrapper/jcsample-12.c \
    src/wrapper/jcsample-16.c \
    src/wrapper/jdapistd-8.c \
    src/wrapper/jdapistd-12.c \
    src/wrapper/jdapistd-16.c \
    src/wrapper/jdcoefct-8.c \
    src/wrapper/jdcoefct-12.c \
    src/wrapper/jdcolor-8.c \
    src/wrapper/jdcolor-12.c \
    src/wrapper/jdcolor-16.c \
    src/wrapper/jddctmgr-8.c \
    src/wrapper/jddctmgr-12.c \
    src/wrapper/jddiffct-8.c \
    src/wrapper/jddiffct-12.c \
    src/wrapper/jddiffct-16.c \
    src/wrapper/jdlossls-8.c \
    src/wrapper/jdlossls-12.c \
    src/wrapper/jdlossls-16.c \
    src/wrapper/jdmainct-8.c \
    src/wrapper/jdmainct-12.c \
    src/wrapper/jdmainct-16.c \
    src/wrapper/jdmerge-8.c \
    src/wrapper/jdmerge-12.c \
    src/wrapper/jdpostct-8.c \
    src/wrapper/jdpostct-12.c \
    src/wrapper/jdpostct-16.c \
    src/wrapper/jdsample-8.c \
    src/wrapper/jdsample-12.c \
    src/wrapper/jdsample-16.c \
    src/wrapper/jfdctfst-8.c \
    src/wrapper/jfdctfst-12.c \
    src/wrapper/jfdctint-8.c \
    src/wrapper/jfdctint-12.c \
    src/wrapper/jidctflt-8.c \
    src/wrapper/jidctflt-12.c \
    src/wrapper/jidctfst-8.c \
    src/wrapper/jidctfst-12.c \
    src/wrapper/jidctint-8.c \
    src/wrapper/jidctint-12.c \
    src/wrapper/jidctred-8.c \
    src/wrapper/jidctred-12.c \
    src/wrapper/jquant1-8.c \
    src/wrapper/jquant1-12.c \
    src/wrapper/jquant2-8.c \
    src/wrapper/jquant2-12.c \
    src/wrapper/jutils-8.c \
    src/wrapper/jutils-12.c \
    src/wrapper/jutils-16.c

LOCAL_C_INCLUDES := $(LOCAL_PATH)/src
LOCAL_CFLAGS := -O3 -fstrict-aliasing -fPIC
LOCAL_EXPORT_C_INCLUDE_DIRS := $(LOCAL_PATH)/src

LOCAL_MODULE := libjpeg_static
LOCAL_MODULE_TAGS := optional
include $(BUILD_STATIC_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := libjpeg
LOCAL_MODULE_TAGS := optional
LOCAL_WHOLE_STATIC_LIBRARIES := libjpeg_static
LOCAL_EXPORT_C_INCLUDE_DIRS := $(LOCAL_PATH)/src
include $(BUILD_SHARED_LIBRARY)

/*
 * hwcomposer_mt5880.cpp - MT5880 最小 HWC 1.3 直通实现
 *
 * 背景：原厂 hwcomposer.mt5880.so 实为 AOSP "Sample hwcomposer module"(HWC 0.0)，
 * 而 Android 4.4 的 SurfaceFlinger 在 HWComposer.cpp:338 有成硬断言
 *   LOG_ALWAYS_FATAL_IF(!hwcHasApiVersion(mHwc, HWC_DEVICE_API_VERSION_1_1));
 * 本模块把版本抬到 1.3，语义保持"直通/软合成"：
 *   - prepare(): 所有图元层标记 HWC_FRAMEBUFFER（交给 SF/GPU 合成），
 *                仅保留 caller 设置的 HWC_FRAMEBUFFER_TARGET 层。
 *   - set()    : 主屏把 HWC_FRAMEBUFFER_TARGET 层的 buffer 用 framebuffer HAL 的
 *                post() 上屏（HWC 1.1 起不再使用 dpy/sur），并回收 fence。
 *                虚拟屏（HWC_DISPLAY_VIRTUAL，投屏/WFD 用）全部交给 GLES 合成，
 *                set() 只做 fence 管理：outbufAcquireFenceFd 透传为 retireFenceFd。
 *   - vsync    : 按 framebuffer 报告的刷新率回调 procs->vsync，驱动 SF 的 EventThread。
 *   - getDisplayConfigs/getDisplayAttributes/query 返回 fb0 的宽高/刷新率。
 *
 * HWC 1.3 使 SurfaceFlinger 的 mNumDisplays 扩到 HWC_NUM_DISPLAY_TYPES(3)，
 * 从而 allocateDisplayId() 能分配 HWC_DISPLAY_VIRTUAL(2) 给虚拟屏/投屏。
 *
 * 用真实 4.4 头文件编译，结构体布局与 SF 完全一致。
 */

#include <hardware/hardware.h>
#include <hardware/hwcomposer.h>
#include <hardware/fb.h>
#include <hardware/gralloc.h>

#include <sync/sync.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>

struct hwc_context_t {
    hwc_composer_device_1_t device;   /* 必须是第一个成员，便于 dev<->ctx 互转 */

    framebuffer_device_t* fb;

    hwc_procs_t const* procs;
    pthread_mutex_t mutex;
    int vsync_enabled;
    int running;
    pthread_t vsync_thread;

    int width;
    int height;
    int64_t vsync_period_ns;
};

static inline hwc_context_t* ctx_of(hwc_composer_device_1_t* dev) {
    return (hwc_context_t*)dev;
}

static int64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

/* 用 libhardware 的 gralloc 模块打开 fb0，拿到 framebuffer_device_t（带 post()） */
static framebuffer_device_t* open_fb(void) {
    const hw_module_t* m = NULL;
    if (hw_get_module(GRALLOC_HARDWARE_MODULE_ID, &m) || !m) return NULL;
    framebuffer_device_t* fb = NULL;
    if (framebuffer_open(m, &fb) != 0 || !fb) return NULL;
    return fb;
}

static void* vsync_thread_fn(void* arg) {
    hwc_context_t* c = (hwc_context_t*)arg;
    for (;;) {
        usleep((useconds_t)(c->vsync_period_ns / 1000));
        pthread_mutex_lock(&c->mutex);
        const bool running = c->running;
        const hwc_procs_t* callbacks = c->vsync_enabled ? c->procs : NULL;
        pthread_mutex_unlock(&c->mutex);
        if (!running) break;
        if (callbacks && callbacks->vsync)
            callbacks->vsync(callbacks, HWC_DISPLAY_PRIMARY, now_ns());
    }
    return NULL;
}

/* ------------------------------------------------------------------------- */

static int hwc_prepare(hwc_composer_device_1_t* dev, size_t numDisplays,
                       hwc_display_contents_1_t** displays) {
    (void)dev;
    for (size_t d = 0; d < numDisplays; d++) {
        hwc_display_contents_1_t* dc = displays ? displays[d] : NULL;
        if (!dc) continue;
        dc->retireFenceFd = -1;
        for (size_t i = 0; i < dc->numHwLayers; i++) {
            hwc_layer_1_t* l = &dc->hwLayers[i];
            if (l->compositionType == HWC_FRAMEBUFFER_TARGET) {
                /* 交给 SF 的 GLES 合成目标，保持不变 */
                continue;
            }
            l->compositionType = HWC_FRAMEBUFFER;
            l->hints = 0;
            l->releaseFenceFd = -1;
            /* acquireFenceFd 只在 set() 有效，此处不碰 */
        }
    }
    return 0;
}

static int hwc_set(hwc_composer_device_1_t* dev, size_t numDisplays,
                   hwc_display_contents_1_t** displays) {
    hwc_context_t* c = ctx_of(dev);
    int error = 0;
    for (size_t d = 0; d < numDisplays; ++d) {
        hwc_display_contents_1_t* dc = displays ? displays[d] : NULL;
        if (!dc) continue;
        dc->retireFenceFd = -1;
        buffer_handle_t target = NULL;
        for (size_t i = 0; i < dc->numHwLayers; ++i) {
            hwc_layer_1_t& layer = dc->hwLayers[i];
            layer.releaseFenceFd = -1;
            int fence = layer.acquireFenceFd;
            if (d == HWC_DISPLAY_PRIMARY && layer.compositionType == HWC_FRAMEBUFFER_TARGET) {
                target = layer.handle;
                if (target && fence >= 0 && sync_wait(fence, 3000) < 0)
                    error = -errno;
            }
            if (fence >= 0) close(fence);
            layer.acquireFenceFd = -1;
        }
        if (d == HWC_DISPLAY_PRIMARY && target && !error)
            error = c->fb->post(c->fb, target);
        if (d >= HWC_DISPLAY_VIRTUAL) {
            dc->retireFenceFd = dc->outbufAcquireFenceFd;
            dc->outbufAcquireFenceFd = -1;
        }
    }
    return error;
}

static int hwc_eventControl(hwc_composer_device_1_t* dev, int disp,
                            int event, int enabled) {
    hwc_context_t* c = ctx_of(dev);
    if (disp != HWC_DISPLAY_PRIMARY) return -EINVAL;
    if (event != HWC_EVENT_VSYNC) return -EINVAL;
    if (enabled != 0 && enabled != 1) return -EINVAL;
    pthread_mutex_lock(&c->mutex);
    c->vsync_enabled = enabled;
    pthread_mutex_unlock(&c->mutex);
    return 0;
}

static int hwc_blank(hwc_composer_device_1_t* dev, int disp, int blank) {
    hwc_context_t* c = ctx_of(dev);
    if (disp != HWC_DISPLAY_PRIMARY) return -EINVAL;
    if (c->fb && c->fb->enableScreen) return c->fb->enableScreen(c->fb, blank ? 0 : 1);
    return 0;
}

static int hwc_query(hwc_composer_device_1_t* dev, int what, int* value) {
    (void)dev;
    switch (what) {
        case HWC_BACKGROUND_LAYER_SUPPORTED:
            *value = 0;                 /* 不支持 background 层 */
            return 0;
        case HWC_DISPLAY_TYPES_SUPPORTED:
            *value = HWC_DISPLAY_PRIMARY_BIT | HWC_DISPLAY_VIRTUAL_BIT;
            return 0;
        default:
            return -EINVAL;
    }
}

static void hwc_registerProcs(hwc_composer_device_1_t* dev,
                              hwc_procs_t const* procs) {
    hwc_context_t* c = ctx_of(dev);
    pthread_mutex_lock(&c->mutex);
    c->procs = procs;
    pthread_mutex_unlock(&c->mutex);
}

static int hwc_getDisplayConfigs(hwc_composer_device_1_t* dev, int disp,
                                 uint32_t* configs, size_t* numConfigs) {
    (void)dev;
    if (disp != HWC_DISPLAY_PRIMARY) return -EINVAL;
    if (*numConfigs > 0 && configs) configs[0] = 0;
    *numConfigs = 1;
    return 0;
}

static int hwc_getDisplayAttributes(hwc_composer_device_1_t* dev, int disp,
                                    uint32_t config, const uint32_t* attributes,
                                    int32_t* values) {
    if (config || !attributes || !values) return -EINVAL;
    hwc_context_t* c = ctx_of(dev);
    if (disp != HWC_DISPLAY_PRIMARY) return -EINVAL;

    int out = 0;
    for (int i = 0; attributes[i] != HWC_DISPLAY_NO_ATTRIBUTE; i++) {
        switch (attributes[i]) {
            case HWC_DISPLAY_VSYNC_PERIOD: values[out++] = (int32_t)c->vsync_period_ns; break;
            case HWC_DISPLAY_WIDTH:        values[out++] = c->width;  break;
            case HWC_DISPLAY_HEIGHT:       values[out++] = c->height; break;
            case HWC_DISPLAY_DPI_X:        values[out++] = 0; break;
            case HWC_DISPLAY_DPI_Y:        values[out++] = 0; break;
            default: return -EINVAL;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------------- */

static int hwc_device_close(struct hw_device_t* dev) {
    hwc_context_t* c = (hwc_context_t*)dev;
    if (!c) return 0;
    pthread_mutex_lock(&c->mutex);
    c->running = 0;
    pthread_mutex_unlock(&c->mutex);
    pthread_join(c->vsync_thread, NULL);
    pthread_mutex_destroy(&c->mutex);
    if (c->fb) {
        if (c->fb->common.close) c->fb->common.close((hw_device_t*)c->fb);
        c->fb = NULL;
    }
    free(c);
    return 0;
}

static int hwc_device_open(const struct hw_module_t* module, const char* name,
                           struct hw_device_t** device) {
    if (strcmp(name, HWC_HARDWARE_COMPOSER)) return -EINVAL;

    hwc_context_t* c = (hwc_context_t*)calloc(1, sizeof(*c));
    if (!c) return -ENOMEM;

    c->fb = open_fb();
    if (!c->fb || !c->fb->post) {
        if (c->fb) framebuffer_close(c->fb);
        free(c);
        return -ENODEV;
    }
    pthread_mutex_init(&c->mutex, NULL);
    c->width = c->fb->width;
    c->height = c->fb->height;
    c->vsync_period_ns = c->fb->fps > 0
            ? static_cast<int64_t>(1000000000.0 / c->fb->fps + 0.5)
            : 20000000;  // MT5880 stock display mode, 50 Hz

    c->device.common.tag = HARDWARE_DEVICE_TAG;
    c->device.common.version = HWC_DEVICE_API_VERSION_1_3;   /* 抬到 1.3：支持虚拟屏/投屏 */
    c->device.common.module = const_cast<hw_module_t*>(module);
    c->device.common.close = hwc_device_close;

    c->device.prepare              = hwc_prepare;
    c->device.set                  = hwc_set;
    c->device.eventControl         = hwc_eventControl;
    c->device.blank                = hwc_blank;
    c->device.query                = hwc_query;
    c->device.registerProcs        = hwc_registerProcs;
    c->device.dump                 = NULL;
    c->device.getDisplayConfigs    = hwc_getDisplayConfigs;
    c->device.getDisplayAttributes = hwc_getDisplayAttributes;

    c->running = 1;
    if (pthread_create(&c->vsync_thread, NULL, vsync_thread_fn, c) != 0) {
        pthread_mutex_destroy(&c->mutex);
        framebuffer_close(c->fb);
        free(c);
        return -ENOMEM;
    }

    *device = &c->device.common;
    return 0;
}

static struct hw_module_methods_t hwc_module_methods = {
    .open = hwc_device_open,
};

hwc_module_t HAL_MODULE_INFO_SYM = {
    .common = {
        .tag = HARDWARE_MODULE_TAG,
        .module_api_version = HWC_MODULE_API_VERSION_0_1,
        .hal_api_version = HARDWARE_HAL_API_VERSION,
        .id = HWC_HARDWARE_MODULE_ID,
        .name = "MT5880 HWC 1.3 passthrough",
        .author = "hisense-aosp444-port",
        .methods = &hwc_module_methods,
        .dso = NULL,
        .reserved = {0},
    },
};

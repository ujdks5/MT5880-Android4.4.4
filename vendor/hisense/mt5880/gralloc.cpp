// MT5880 KitKat test HAL. UMP for GLES, ashmem for CPU-only allocations.
// Never trust a transported address, stride, mapping length or framebuffer fd.
#define LOG_TAG "gralloc.mt5880"
#include <hardware/gralloc.h>
#include <hardware/fb.h>
#include <cutils/ashmem.h>
#include <cutils/log.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <pthread.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

namespace {
enum { FD, MAGIC, WIDTH, HEIGHT, FORMAT, COUNT };
const int kMagic = 0x58804404;
struct Mapping {
    buffer_handle_t key;
    int width, height, format, stride;
    void* ump;
    size_t bytes;
    void* base;
    Mapping* next;
};
static Mapping* buffers;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
struct Guard {
    Guard() { pthread_mutex_lock(&mutex); }
    ~Guard() { pthread_mutex_unlock(&mutex); }
};

static int pixelSize(int format) {
    switch (format) {
    case HAL_PIXEL_FORMAT_RGBA_8888:
    case HAL_PIXEL_FORMAT_RGBX_8888:
    case HAL_PIXEL_FORMAT_BGRA_8888: return 4;
    case HAL_PIXEL_FORMAT_RGB_888: return 3;
    case HAL_PIXEL_FORMAT_RGB_565: return 2;
    default: return 0;
    }
}
static size_t sizeOf(int w, int h, int fmt) {
    if (w < 1 || h < 1 || w > 8192 || h > 8192) return 0;
    return size_t(w) * h * pixelSize(fmt);
}
static Mapping** find(buffer_handle_t handle) {
    Mapping** p = &buffers;
    while (*p && (*p)->key != handle) p = &(*p)->next;
    return p;
}
#include "ump.inc"
static int attach(const gralloc_module_t*, buffer_handle_t h) {
    if (h && h->version==sizeof(native_handle_t) && h->numFds==0 && h->numInts==WORDS) {
        Guard g;
        return mapUmp(const_cast<native_handle_t*>(h),false);
    }
    if (!h || h->version != sizeof(native_handle_t) || h->numFds != 1 ||
        h->numInts != COUNT-1 || h->data[MAGIC] != kMagic) return -EINVAL;
    const int* d = h->data;
    size_t bytes = sizeOf(d[WIDTH], d[HEIGHT], d[FORMAT]);
    if (!bytes || ashmem_get_size_region(d[FD]) != int(bytes)) return -EINVAL;
    Guard g;
    if (*find(h)) return -EEXIST;
    Mapping* m = (Mapping*)calloc(1, sizeof(*m));
    if (!m) return -ENOMEM;
    m->base = mmap(NULL, bytes, PROT_READ|PROT_WRITE, MAP_SHARED, d[FD], 0);
    if (m->base == MAP_FAILED) {
        int err = -errno;
        free(m);
        return err;
    }
    m->key = h;
    m->width = m->stride = d[WIDTH];
    m->height = d[HEIGHT];
    m->format = d[FORMAT];
    m->bytes = bytes;
    m->next = buffers;
    buffers = m;
    return 0;
}
static int detach(const gralloc_module_t*, buffer_handle_t h) {
    Guard g;
    Mapping** p = find(h);
    if (!*p) return -EINVAL;
    Mapping* m = *p;
    *p = m->next;
    if (m->ump) {
        int* d=const_cast<native_handle_t*>(h)->data;
        d[BASE]=d[HANDLE]=d[LOCK_STATE]=d[PID]=0;
        dropUmp(m->ump,m->base);
    } else munmap(m->base, m->bytes);
    free(m);
    return 0;
}
static int allocate(alloc_device_t*, int w, int h, int fmt, int usage,
                    buffer_handle_t* handle, int* stride) {
    size_t bytes = sizeOf(w, h, fmt);
    if (!handle || !stride || !bytes || (usage & GRALLOC_USAGE_PROTECTED)) return -EINVAL;
    if (usage & (GRALLOC_USAGE_HW_TEXTURE | GRALLOC_USAGE_HW_RENDER | GRALLOC_USAGE_HW_2D))
        return newUmp(w,h,fmt,usage,handle,stride);
    native_handle_t* n = native_handle_create(1, COUNT-1);
    if (!n) return -ENOMEM;
    n->data[FD] = ashmem_create_region("mt5880", bytes);
    n->data[MAGIC] = kMagic;
    n->data[WIDTH] = w;
    n->data[HEIGHT] = h;
    n->data[FORMAT] = fmt;
    int err = n->data[FD] < 0 ? -errno : attach(NULL, n);
    if (err) {
        if (n->data[FD] >= 0) native_handle_close(n);
        native_handle_delete(n);
        return err;
    }
    *handle = n;
    *stride = w;
    return 0;
}
static int release(alloc_device_t*, buffer_handle_t h) {
    int err = detach(NULL, h);
    if (err) return err;
    native_handle_close(h);
    return native_handle_delete(const_cast<native_handle_t*>(h));
}
static int lock(const gralloc_module_t*, buffer_handle_t h, int, int x, int y,
                int w, int ht, void** addr) {
    Guard g;
    Mapping* m = *find(h);
    if (!m || !addr || x < 0 || y < 0 || w < 0 || ht < 0 ||
        x > m->width-w || y > m->height-ht) return -EINVAL;
    syncUmp(m);
    *addr = m->base;
    return 0;
}
static int unlock(const gralloc_module_t*, buffer_handle_t h) {
    Guard g;
    Mapping* m = *find(h);
    if (!m) return -EINVAL;
    syncUmp(m);
    return 0;
}

struct Display {
    framebuffer_device_t fb;
    int fd;
    unsigned char* memory;
    size_t length, offset;
    unsigned pitch;
    bool pan;
    bool unblanked;
    fb_var_screeninfo v;
};
static int closeFb(hw_device_t* device) {
    Display* d = (Display*)device;
    if (d->memory) munmap(d->memory, d->length);
    close(d->fd);
    free(d);
    return 0;
}
static int swapInterval(framebuffer_device_t*, int interval) {
    return (interval == 0 || interval == 1) ? 0 : -EINVAL;
}
static int complete(framebuffer_device_t*) { return 0; }
static int screenPower(Display* d, bool enabled) {
    if (ioctl(d->fd, FBIOBLANK, enabled ? FB_BLANK_UNBLANK : FB_BLANK_NORMAL) < 0) {
        // Some TV kernels only implement power control through dtv_svc.
        if (errno != ENOTTY && errno != EINVAL && errno != ENOSYS) return -errno;
    }
    d->unblanked = enabled;
    return 0;
}
static int enableScreen(framebuffer_device_t* fb, int enabled) {
    Guard g;
    return screenPower((Display*)fb, enabled != 0);
}
template<bool opaque> static inline uint32_t swapRB(uint32_t pixel) {
    return (__builtin_bswap32(pixel)>>8) | (opaque ? 0xff000000u : pixel & 0xff000000u);
}
// The two ranges belong to distinct allocations. Process one Cortex-A9
// cache line per iteration, including a scalar tail for odd widths.
template<bool opaque> static void convertRow(uint32_t* __restrict dst, const uint32_t* __restrict src,
                       unsigned width) {
    unsigned x=0;
    for (;x+8<=width;x+=8) {
        if (x+64<width) __builtin_prefetch(src+x+64,0,0);
        for (unsigned i=0;i<8;++i) dst[x+i]=swapRB<opaque>(src[x+i]);
    }
    for (;x<width;++x) dst[x]=swapRB<opaque>(src[x]);
}
static int post(framebuffer_device_t* fb, buffer_handle_t handle) {
    Display* d = (Display*)fb;
    Guard g;
    Mapping* m = *find(handle);
    if (!m || m->width != int(fb->width) || m->height != int(fb->height)) return -EINVAL;
    syncUmp(m);
    // On this TV the boot logo often occupies the second 1080-line page.
    // Paint the other page before panning, retaining any hardware line padding.
    size_t next = d->offset;
    const unsigned nextY = d->v.yoffset ? 0 : fb->height;
    if (d->pan) next = size_t(nextY)*d->pitch + d->v.xoffset*pixelSize(fb->format);
    const int srcBytes = pixelSize(m->format);
    const bool bgra = m->format == HAL_PIXEL_FORMAT_BGRA_8888;
    for (unsigned y = 0; y < fb->height; ++y) {
        unsigned char* dst = d->memory + next + y*d->pitch;
        const unsigned char* src = (unsigned char*)m->base + y*m->stride*srcBytes;
        if (m->format == fb->format) {
            memcpy(dst, src, fb->width*srcBytes);
            continue;
        }
        if (srcBytes==4 && d->v.bits_per_pixel==32) {
            // Preserve the composited alpha over the separate VDEC plane.
            const uint32_t* in=(const uint32_t*)src;
            uint32_t* out=(uint32_t*)dst;
            if (m->format==HAL_PIXEL_FORMAT_RGBX_8888 &&
                    fb->format==HAL_PIXEL_FORMAT_RGBA_8888) {
                for (unsigned x=0; x<fb->width; ++x) out[x]=in[x]|0xff000000u;
            } else if (m->format==HAL_PIXEL_FORMAT_RGBX_8888) {
                convertRow<true>(out,in,fb->width);
            } else {
                convertRow<false>(out,in,fb->width);
            }
            continue;
        }
        for (unsigned x = 0; x < fb->width; ++x, src += srcBytes) {
            unsigned r, green, b;
            if (srcBytes == 2) {
                unsigned value = src[0] | (src[1] << 8);
                r = (value >> 11) * 255 / 31;
                green = ((value >> 5) & 63) * 255 / 63;
                b = (value & 31) * 255 / 31;
            } else {
                r = src[bgra ? 2 : 0];
                green = src[1];
                b = src[bgra ? 0 : 2];
            }
            if (d->v.bits_per_pixel == 16) {
                ((uint16_t*)dst)[x] = ((r>>3)<<11) | ((green>>2)<<5) | (b>>3);
            } else {
                ((uint32_t*)dst)[x] = 0xff000000u | (r<<d->v.red.offset) |
                                      (green<<8) | (b<<d->v.blue.offset);
            }
        }
    }
    if (d->pan) {
        fb_var_screeninfo flip = d->v;
        flip.yoffset = nextY;
        flip.activate = FB_ACTIVATE_VBL;
        if (ioctl(d->fd, FBIOPAN_DISPLAY, &flip) == 0 && flip.yoffset == nextY) {
            d->offset = next;
            d->v.yoffset = nextY;
        } else {
            ALOGW("fb0 pan rejected, using visible page");
            d->pan = false;
            for (unsigned y=0; y<fb->height; ++y)
                memcpy(d->memory + d->offset + y*d->pitch, d->memory + next + y*d->pitch,
                       fb->width*pixelSize(fb->format));
        }
    }
    return d->unblanked ? 0 : screenPower(d, true);
}
static int setupFb(Display* d) {
    fb_fix_screeninfo f;
    fb_var_screeninfo& v = d->v;
    if (ioctl(d->fd, FBIOGET_FSCREENINFO, &f) < 0 ||
        ioctl(d->fd, FBIOGET_VSCREENINFO, &v) < 0) return -errno;
    int format;
    if (v.bits_per_pixel == 16 && v.red.offset == 11 && v.green.offset == 5 &&
        v.blue.offset == 0 && v.red.length == 5 && v.green.length == 6 && v.blue.length == 5)
        format = HAL_PIXEL_FORMAT_RGB_565;
    else if (v.bits_per_pixel == 32 && v.red.length == 8 && v.green.length == 8 &&
             v.blue.length == 8 && v.green.offset == 8 &&
             ((v.red.offset == 16 && v.blue.offset == 0) ||
              (v.red.offset == 0 && v.blue.offset == 16)))
        format = v.red.offset ? HAL_PIXEL_FORMAT_BGRA_8888 : HAL_PIXEL_FORMAT_RGBA_8888;
    else return -ENOTSUP;
    unsigned bpp = pixelSize(format);
    if (!sizeOf(v.xres, v.yres, format) || f.line_length % bpp ||
        (uint64_t(v.xoffset)+v.xres)*bpp > f.line_length ||
        (uint64_t(v.yoffset)+v.yres)*f.line_length > f.smem_len) return -EINVAL;
    d->offset = v.yoffset*f.line_length + v.xoffset*bpp;
    d->pitch = f.line_length;
    d->length = (v.yoffset+v.yres)*f.line_length;
    d->pan = v.yres_virtual >= v.yres*2 && (v.yoffset == 0 || v.yoffset == v.yres) &&
             uint64_t(v.yres)*2*f.line_length <= f.smem_len;
    if (d->pan) d->length = v.yres*2*f.line_length;
    void* mem = mmap(NULL, d->length, PROT_READ|PROT_WRITE, MAP_SHARED, d->fd, 0);
    if (mem == MAP_FAILED && d->pan) {
        d->pan = false;
        d->length = (v.yoffset+v.yres)*f.line_length;
        mem = mmap(NULL, d->length, PROT_READ|PROT_WRITE, MAP_SHARED, d->fd, 0);
    }
    if (mem == MAP_FAILED) return -errno;
    d->memory = (unsigned char*)mem;
    framebuffer_device_t& fb = d->fb;
    const_cast<uint32_t&>(fb.width) = v.xres;
    const_cast<uint32_t&>(fb.height) = v.yres;
    const_cast<int&>(fb.stride) = f.line_length / bpp;
    const_cast<int&>(fb.format) = format;
    const_cast<float&>(fb.xdpi) = const_cast<float&>(fb.ydpi) = 160;
    // Stock SurfaceFlinger reports 50 Hz. This fbdev returns zero timing fields.
    const_cast<float&>(fb.fps) = 50.0f;
    const_cast<int&>(fb.maxSwapInterval) = 1;
    const_cast<int&>(fb.numFramebuffers) = d->pan ? 2 : 1;
    fb.enableScreen = enableScreen;
    fb.setSwapInterval = swapInterval;
    fb.post = post;
    fb.compositionComplete = complete;
    ALOGI("fb0 %ux%u, pitch=%u, format=%d", v.xres, v.yres, f.line_length, format);
    return 0;
}
static int closeAlloc(hw_device_t* dev) { free(dev); return 0; }
static int openDevice(const hw_module_t* module, const char* id, hw_device_t** out) {
    if (!id || !out) return -EINVAL;
    if (!strcmp(id, GRALLOC_HARDWARE_GPU0)) {
        alloc_device_t* a = (alloc_device_t*)calloc(1, sizeof(*a));
        if (!a) return -ENOMEM;
        a->alloc = allocate;
        a->free = release;
        a->common.close = closeAlloc;
        a->common.version = GRALLOC_DEVICE_API_VERSION_0_1;
        *out = &a->common;
    } else if (!strcmp(id, GRALLOC_HARDWARE_FB0)) {
        Display* d = (Display*)calloc(1, sizeof(*d));
        if (!d) return -ENOMEM;
        d->fd = open("/dev/graphics/fb0", O_RDWR);
        if (d->fd < 0) d->fd = open("/dev/fb0", O_RDWR);
        int err = d->fd < 0 ? -errno : setupFb(d);
        if (err) {
            ALOGE("fb0 unavailable: %s", strerror(-err));
            closeFb(&d->fb.common);
            return err;
        }
        d->fb.common.close = closeFb;
        *out = &d->fb.common;
    } else return -EINVAL;
    (*out)->tag = HARDWARE_DEVICE_TAG;
    (*out)->module = const_cast<hw_module_t*>(module);
    return 0;
}
static hw_module_methods_t methods = { openDevice };
} // namespace

gralloc_module_t HAL_MODULE_INFO_SYM = {
    .common = {
        .tag = HARDWARE_MODULE_TAG,
        .module_api_version = GRALLOC_MODULE_API_VERSION_0_1,
        .hal_api_version = HARDWARE_HAL_API_VERSION,
        .id = GRALLOC_HARDWARE_MODULE_ID,
        .name = "MT5880 UMP test + ashmem and fbdev",
        .author = "MT5880 port",
        .methods = &methods,
    },
    .registerBuffer = attach,
    .unregisterBuffer = detach,
    .lock = lock,
    .unlock = unlock,
};

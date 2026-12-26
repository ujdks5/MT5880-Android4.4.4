// Local regression tests for the MT5880 ARM userspace. Run with native.sh.
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <binder/Parcel.h>
#include <cutils/sockets.h>
#include <log/log.h>
#include <netutils/ifc.h>
#include <media/stagefright/MetaData.h>
#include <media/stagefright/foundation/AString.h>
#include <utils/String8.h>
#include "SkPictureFlat.h"
#include "OMXMaster.h"

using namespace android;

extern "C" int ipv4NetmaskToPrefixLength(in_addr_t);
namespace android {
bool android_util_Log_isVerboseLogEnabled(const char* tag);
}

#define REQUIRE(expr) do { if (!(expr)) { \
    fprintf(stderr, "Failed at line %d (%s) errno=%d\n", __LINE__, #expr, errno); \
    exit(1); \
} } while (0)

static void checkSystem() {
    int fd = open("/", O_RDONLY);
    REQUIRE(fd >= 0);
    const int names[] = { _PC_NAME_MAX, _PC_LINK_MAX, _PC_PATH_MAX, _PC_PIPE_BUF,
                          _PC_FILESIZEBITS, _PC_2_SYMLINKS, _PC_SYMLINK_MAX };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        REQUIRE(pathconf("/", names[i]) == fpathconf(fd, names[i]));
    }
    REQUIRE(pathconf("/", -1) == -1 && errno == EINVAL);
    REQUIRE(fpathconf(-1, _PC_NAME_MAX) == -1 && errno == EBADF);
    close(fd);

    for (int i = 0; i < 4; ++i) {
        const int type = (i & 1) ? SOCK_DGRAM : SOCK_STREAM;
        fd = (i & 2) ? socket_loopback_server(0, type) : socket_inaddr_any_server(0, type);
        REQUIRE(fd >= 0);
        struct sockaddr_in address;
        socklen_t len = sizeof(address);
        REQUIRE(getsockname(fd, (struct sockaddr*)&address, &len) == 0);
        REQUIRE(address.sin_addr.s_addr == htonl((i & 2) ? INADDR_LOOPBACK : INADDR_ANY));
        int listening;
        len = sizeof(listening);
        REQUIRE(getsockopt(fd, SOL_SOCKET, SO_ACCEPTCONN, &listening, &len) == 0);
        REQUIRE(listening == (type == SOCK_STREAM));
        close(fd);
    }
    REQUIRE(__android_log_write(ANDROID_LOG_INFO, NULL, "test") == 7);
    REQUIRE(__android_log_write(ANDROID_LOG_INFO, "RIL", "test") > 0);
    REQUIRE(__android_log_buf_write(LOG_ID_RADIO, ANDROID_LOG_INFO, "RIL", "test") == 10);
    REQUIRE(!android_util_Log_isVerboseLogEnabled("tag-longer-than-23-bytes"));
    for (int bits = 0; bits <= 32; ++bits) {
        REQUIRE(ipv4NetmaskToPrefixLength(prefixLengthToIpv4Netmask(bits)) == bits);
    }
    REQUIRE(ipv4NetmaskToPrefixLength(htonl(0xff1f0000U)) == 8);
    int index;
    REQUIRE(ifc_init() == 0 && ifc_init() == 0);
    REQUIRE(ifc_get_ifindex("lo", &index) == 0 && index > 0);
    ifc_close();
    ifc_close();
}

static void checkStrings() {
    String8 text("old");
    REQUIRE(text.setTo("abcdef") == 0 && text.setTo(text.string() + 2) == 0);
    REQUIRE(!strcmp(text.string(), "cdef"));
    REQUIRE(text.append(text) == 0 && !strcmp(text.string(), "cdefcdef"));
    REQUIRE(text.append(text.string() + 2, 4) == 0 && !strcmp(text.string(), "cdefcdefefcd"));
    REQUIRE(text.append("x", (size_t)-1) == NO_MEMORY);
    const char16_t utf16[] = { 0x4e2d, 0x6587 };
    const char32_t utf32[] = { 0x4e2d, 0x6587 };
    REQUIRE(text.setTo(utf16, 2) == 0 && !strcmp(text.string(), "中文"));
    REQUIRE(text.setTo(utf32, 2) == 0 && !strcmp(text.string(), "中文"));
    REQUIRE(text.setTo("") == 0 && text.size() == 0);
    String16 a, b(utf16, 2);
    REQUIRE(a.append(b) == 0 && a == b);
    REQUIRE(a.append(a) == 0 && a.size() == 4 && b.size() == 2);
    REQUIRE(a.append(utf16, 2) == 0 && a.size() == 6);
    REQUIRE(!strcmp(String8(a).string(), "中文中文中文"));
    REQUIRE(a.append(a.string() + 1, 2) == 0 && !strcmp(String8(a).string(), "中文中文中文文中"));
    REQUIRE(a.append(utf16, (size_t)-1) == NO_MEMORY);

    AString value;
    value.append(-3);
    value.append(4U);
    value.append(-5L);
    value.append(6UL);
    value.append(-7LL);
    value.append(8ULL);
    value.append(1.5f);
    value.append(-0.5);
    REQUIRE(!strcmp(value.c_str(), "-34-56-781.500000-0.500000"));
    AString part(value, 1, 3);
    REQUIRE(!strcmp(part.c_str(), "34-"));
    char expected[384];
    snprintf(expected, sizeof(expected), "%f%p", 1e100, (void*)&a);
    value.clear();
    value.append(1e100);
    value.append((void*)&a);
    REQUIRE(value.size() == strlen(expected) && !strcmp(value.c_str(), expected));
}

static void checkParcel() {
    Parcel parcel;
    const int32_t ints[] = { 23, -42 };
    const uint8_t bytes[] = { 1, 2, 3 };
    REQUIRE(parcel.writeByteArray(4, NULL) == 0);
    REQUIRE(parcel.writeInt32Array(0, ints) == 0);
    REQUIRE(parcel.writeByteArray(3, bytes) == 0);
    REQUIRE(parcel.writeInt32Array(2, ints) == 0);
    Parcel copy;
    REQUIRE(copy.appendFrom(&parcel, 0, parcel.dataSize()) == 0);
    REQUIRE(copy.dataSize() == parcel.dataSize());
    REQUIRE(!memcmp(copy.data(), parcel.data(), parcel.dataSize()));
    parcel.setDataPosition(0);
    REQUIRE(parcel.readInt32() == -1 && parcel.readInt32() == 0);
    REQUIRE(parcel.readInt32() == 3);
    const uint8_t *data = (const uint8_t*)parcel.readInplace(3);
    REQUIRE(data && !memcmp(data, bytes, 3) && data[3] == 0);
    REQUIRE(parcel.readInt32() == 2 && parcel.readInt32() == 23);
    REQUIRE(parcel.readInt32() == -42 && parcel.dataAvail() == 0);
}

static void checkMetadata() {
    sp<MetaData> meta = new MetaData;
    int32_t a = 0, b, c, d;
    int64_t wide;
    float f;
    void *ptr;
    REQUIRE(!meta->findInt32(7, &a));
    meta->setFloat(7, 1.25f);
    REQUIRE(!meta->findInt32(7, &a) && a == 0);
    REQUIRE(meta->findFloat(7, &f) && f == 1.25f);
    meta->setInt32(7, -9);
    REQUIRE(meta->findInt32(7, &a) && a == -9);
    meta->setInt64(7, 1LL << 50);
    REQUIRE(meta->findInt64(7, &wide) && wide == (1LL << 50));
    meta->setPointer(7, &f);
    REQUIRE(meta->findPointer(7, &ptr) && ptr == &f);
    meta->setRect(7, 1, 2, 3, 4);
    REQUIRE(meta->findRect(7, &a, &b, &c, &d));
    REQUIRE(a == 1 && b == 2 && c == 3 && d == 4);
}

static void checkSkia() {
    SkBitmapHeap heap(1, 1);
    SkChunkFlatController controller(1024);
    controller.setBitmapStorage(&heap);
    SkMatrixDictionary matrices(&controller);
    SkMatrix m;
    m.setTranslate(2, 3);
    REQUIRE(matrices.find(m) == 1 && matrices.find(m) == 1);
    const SkFlatData *old = matrices[0];
    m.setScale(5, 6);
    bool added, replaced;
    matrices.findAndReplace(m, old, &added, &replaced);
    REQUIRE(added && replaced && matrices.count() == 1);
    SkMatrix *copy = matrices.unflatten(1);
    REQUIRE(*copy == m);
    delete copy;
    SkRegionDictionary regions(&controller);
    SkRegion r;
    r.setRect(1, 2, 3, 4);
    REQUIRE(regions.find(r) == 1 && regions.find(r) == 1);
    SkRegion *region = regions.unflatten(1);
    REQUIRE(*region == r);
    delete region;
    SkPaintDictionary paints(&controller);
    SkPaint paint;
    REQUIRE(paints.find(paint) == 1 && paints.find(paint) == 1);
}

// The same OMXMaster used by mediaserver must load the vendor plugin.
// Stop at the Loaded state. Feeding frames requires the TV's DTV service.
static void checkAvcPlugin() {
    OMXMaster master;
    char name[128];
    bool found = false;
    for (OMX_U32 i = 0; i < 256; ++i) {
        OMX_ERRORTYPE result = master.enumerateComponents(name, sizeof(name), i);
        if (result == OMX_ErrorNoMore) break;
        REQUIRE(result == OMX_ErrorNone);
        if (!strcmp(name, "OMX.MTK.Video.Decoder.H264")) {
            found = true;
            break;
        }
    }
    REQUIRE(found);
    Vector<String8> roles;
    REQUIRE(master.getRolesOfComponent(name, &roles) == OMX_ErrorNone);
    REQUIRE(roles.size() == 1 && roles[0] == String8("video_decoder.avc"));
    OMX_CALLBACKTYPE callbacks = {};
    OMX_COMPONENTTYPE *component = NULL;
    REQUIRE(master.makeComponentInstance(name, &callbacks, NULL, &component) == OMX_ErrorNone);
    REQUIRE(component != NULL);
    OMX_STATETYPE state;
    REQUIRE(component->GetState(component, &state) == OMX_ErrorNone && state == OMX_StateLoaded);
    REQUIRE(master.destroyComponentInstance(component) == OMX_ErrorNone);
    puts("OMXMaster OMX.MTK.Video.Decoder.H264 enumerate/role/create/destroy PASS");
}

int main() {
    checkSystem();
    checkStrings();
    checkParcel();
    checkMetadata();
    checkSkia();
    checkAvcPlugin();
    puts("MT5880 native regression tests PASS");
    return 0;
}

// Read-only MT5880 ICS DTV input enumeration, using the same RPC setup as server.c.
// Run once inside the existing ics chroot, never inside the KitKat framework.
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static void *runtime;
static void *lookup(const char *name) {
    void *p = dlsym(runtime, name);
    if (!p) { fprintf(stderr, "%s\n", dlerror()); exit(2); }
    return p;
}

int main(void) {
    alarm(8);
    setbuf(stdout, NULL);
    if (access("/tmp/DTVService", F_OK) || access("/tmp/dtv_svc_is_ready", F_OK))
        return 1;
    runtime = dlopen("libandroid_runtime.so", RTLD_NOW);
    if (!runtime) { puts(dlerror()); return 2; }
    int (*rtos)(void *) = lookup("x_rtos_init");
    int (*handles)(unsigned, void **, unsigned *) = lookup("handle_init");
    int (*os)(void *, unsigned) = lookup("os_init");
    int (*init)(void) = lookup("c_rpc_init_client");
    int (*connect_rpc)(void) = lookup("c_rpc_start_client");
    int (*count)(uint8_t *, uint8_t *) = lookup("a_inps_get_rec_and_grp_num");
    int (*get)(unsigned, void *, void *, unsigned) = lookup("a_inps_get_rec_by_idx");
    uint32_t cfg[8] = {0};
    unsigned n = 12 << 20;
    void *heap = NULL;
    if (rtos(cfg) || handles(4096, &heap, &n) || os(heap, n) || init() ||
        connect_rpc() <= 0) return 3;
    uint8_t records = 0, groups = 0;
    int rc = count(&records, &groups);
    printf("rc=%d records=%u groups=%u\n", rc, records, groups);
    if (rc < 0 || !records || records > 64) return 4;
    for (unsigned i = 0; i < records; ++i) {
        // til.mt5880.so mtk_source_init uses a 72-byte record and 20-byte aux area.
        uint32_t rec[128] = {0}, aux[128] = {0};
        rc = get(i, rec, aux, 20);
        if (rc < 0) { printf("index=%u rc=%d\n", i, rc); return 5; }
        printf("index=%u id=%u type=0x%08x aux=", i, rec[0] & 255, rec[7]);
        const unsigned char *s = (const unsigned char *)aux;
        for (unsigned k = 0; k < 20 && s[k]; ++k)
            putchar(s[k] >= 32 && s[k] < 127 ? s[k] : '.');
        putchar('\n');
    }
    return 0;
}

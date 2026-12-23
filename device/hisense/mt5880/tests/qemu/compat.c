#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>
#define check(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            printf("FAIL line %d errno %d\n", __LINE__, errno);                                    \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)
int main(int argc, char **argv) {
    if (argc > 1) {
        void *lib = dlopen("/system/lib/mt5880/libmt5880_dtv_ipc.so", RTLD_NOW);
        check(lib);
        void *(*attach)(int, const void *, int) = dlsym(lib, "shmat");
        int (*detach)(const void *) = dlsym(lib, "shmdt");
        check(attach && detach);
        int id = syscall(__NR_shmget, 0, 4096, 0600 | 01000);
        check(id >= 0);
        char *a = attach(id, NULL, 0), *b = attach(id, NULL, 0);
        check(a != (char *)-1 && b != (char *)-1 && a != b);
        strcpy(a, "shared");
        check(!strcmp(b, "shared"));
        check(detach(a) == 0 && detach(b) == 0);
        check(attach(-1, NULL, 0) == (void *)-1);
        puts("SysV IPC round trip PASS");
    }
    void *g = dlopen("libdtv_getline.so", RTLD_NOW);
    check(g);
    ssize_t (*line)(char **, size_t *, FILE *) = dlsym(g, "getline");
    check(line);
    if (argc == 1) check((unsigned long)line == 0x9ec006e9UL);
    char *s = NULL;
    size_t size = 0;
    check(line(&s, &size, stdin) == 1 && !strcmp(s, "\n"));
    check(line(&s, &size, stdin) == 514 && s[513] == '\n' && s[514] == 0);
    check(line(&s, &size, stdin) == 3 && !strcmp(s, "end"));
    check(line(&s, &size, stdin) == -1);
    free(s);
    puts("getline PASS");
    if (argc == 1) {
        void *compat = dlopen("libmt5880_ics_compat.so", RTLD_NOW);
        check(compat);
        int (*format)(char *, size_t, int, size_t, const char *, ...) =
            dlsym(compat, "__snprintf_chk");
        char buf[32];
        check(format && format(buf, sizeof(buf), 0, sizeof(buf), "mt%d", 5880) == 6);
        check(!strcmp(buf, "mt5880"));
        puts("ICS checked formatting PASS");
        void *runtime = dlopen("libandroid_runtime.so", RTLD_NOW);
        if (!runtime) puts(dlerror());
        check(runtime);
        const char *symbols[] = {
            "x_rtos_init", "handle_init", "os_init", "c_rpc_init_client", "c_rpc_start_client",
            "a_inps_get_rec_and_grp_num", "a_inps_get_rec_by_idx", "a_inps_init",
            "a_inps_bind", "a_inps_mute", "a_inps_get_video_src_resolution",
            "IMtkPb_Ctrl_Open", "IMtkPb_Ctrl_RegCallback", "IMtkPb_Ctrl_SetEngineParam",
            "IMtkPb_Ctrl_SetMediaInfo", "IMtkPb_Ctrl_Play", "IMtkPb_Ctrl_GetBuffer",
            "IMtkPb_Ctrl_SendData", "IMtkPb_Ctrl_SetPushModelEOS", "IMtkPb_Ctrl_Stop",
            "IMtkPb_Ctrl_Close", "IMtkPb_Ctrl_Pause", "IMtkPb_Ctrl_GetCurrentPTS"
        };
        size_t count = sizeof(symbols) / sizeof(symbols[0]);
        for (size_t i = 0; i < count; ++i) {
            if (!dlsym(runtime, symbols[i])) {
                printf("FAIL missing %s\n", symbols[i]);
                return 1;
            }
        }
        printf("ICS input and playback symbols (%u) PASS\n", (unsigned)count);
        return 0;
    }
    void *c = dlopen("libcurl.so", RTLD_NOW);
    check(c);
    void *(*create)(void) = dlsym(c, "curl_easy_init");
    void (*cleanup)(void *) = dlsym(c, "curl_easy_cleanup");
    check(create && cleanup);
    void *h = create();
    check(h);
    cleanup(h);
    puts("curl_easy_init/cleanup PASS");
    return 0;
}

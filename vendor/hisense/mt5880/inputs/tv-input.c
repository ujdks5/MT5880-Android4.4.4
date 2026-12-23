// MT5880 DTV client for the stock ICS runtime. The Android side owns the
// foreground socket. A disconnect also ends the session on Home or standby.
#include <dlfcn.h>
#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

static void *runtime;
static void *lookup(const char *name) {
    void *p = dlsym(runtime, name);
    if (!p) { fprintf(stderr, "%s\n", dlerror()); _exit(2); }
    return p;
}

static int find_source(unsigned request) {
    int (*count)(uint8_t *, uint8_t *) = lookup("a_inps_get_rec_and_grp_num");
    int (*get)(unsigned, void *, void *, unsigned) = lookup("a_inps_get_rec_by_idx");
    int (*init)(void) = lookup("a_inps_init");
    uint8_t records = 0, groups = 0;
    if (count(&records,&groups) < 0) return -1;
    if (!records) {
        if (init() < 0) return -1;
        for (int i = 0; i < 12 && !records; ++i) {
            usleep(100000);
            if (count(&records,&groups) < 0) return -1;
        }
    }
    // mtk_source_init reads the input id at +0, instance at +1, type at +28.
    if (!records || records > 64) return -1;
    unsigned type = request == 3 ? 0x03000004 : 0x03000007;
    unsigned port = request == 2 ? 1 : 0;
    for (unsigned i = 0; i < records; ++i) {
        uint32_t rec[128] = {0}, aux[128] = {0};
        if (get(i,rec,aux,20) < 0) return -1;
        if (rec[7] == type && ((rec[0] >> 8) & 255) == port)
            return rec[0] & 255;
    }
    return -1;
}

static int session(int fd) {
    alarm(10);
    unsigned char request;
    if (read(fd,&request,1) != 1 || request < 1 || request > 3) return 1;
    runtime = dlopen("libandroid_runtime.so",RTLD_NOW);
    if (!runtime) { puts(dlerror()); return 2; }
    int (*rtos)(void *) = lookup("x_rtos_init");
    int (*handles)(unsigned,void **,unsigned *) = lookup("handle_init");
    int (*os)(void *,unsigned) = lookup("os_init");
    int (*init)(void) = lookup("c_rpc_init_client");
    int (*connect_rpc)(void) = lookup("c_rpc_start_client");
    uint32_t cfg[8] = {0};
    unsigned n = 12 << 20;
    void *heap = NULL;
    if (rtos(cfg) || handles(4096,&heap,&n) || os(heap,n) ||
        init() || connect_rpc() <= 0) return 3;
    int id = find_source(request);
    if (id < 0) return 4;
    int (*select_input)(int,int) = lookup("a_inps_bind");
    int (*mute)(int,int) = lookup("a_inps_mute");
    int (*video)(int,void *) = lookup("a_inps_get_video_src_resolution");
    int selected = select_input(0,id);
    printf("source=%u id=%d bind=%d\n",request,id,selected);
    if (selected < 0) return 5;
    printf("unmute=%d\n",mute(0,0));
    unsigned previous[3] = {~0u,0,0};
    for (;;) {
        alarm(6);
        unsigned info[128] = {0};
        if (video(0,info) < 0 || info[1] > 8192 || info[2] > 4320)
            memset(info,0,sizeof(info));
        if (memcmp(info,previous,sizeof(previous))) {
            printf("status=%ux%u rate=%u\n",info[1],info[2],info[0]);
            memcpy(previous,info,sizeof(previous));
        }
        char line[64];
        int len = snprintf(line,sizeof(line),"%u %u %u\n",info[1],info[2],info[0]);
        if (send(fd,line,len,MSG_NOSIGNAL) != len) break;
        fd_set set;
        FD_ZERO(&set);
        FD_SET(fd,&set);
        struct timeval delay = {0,600000};
        int ready = select(fd+1,&set,NULL,NULL,&delay);
        if (ready != 0 && !(ready < 0 && errno == EINTR)) break;
    }
    printf("exit id=%d mute=%d\n",id,mute(0,1));
    return 0;
}

static int allowed(int fd) {
    struct { int pid; unsigned uid, gid; } peer;
    socklen_t len = sizeof(peer);
    if (getsockopt(fd,SOL_SOCKET,SO_PEERCRED,&peer,&len) || len != sizeof(peer)) return 0;
    FILE *f = fopen("/data/system/packages.list","r");
    if (!f) return 0;
    char line[1024], package[256];
    unsigned uid;
    int ok = 0;
    while (fgets(line,sizeof(line),f)) {
        /* Accept the standalone app or the Settings-embedded activity. */
        if (sscanf(line,"%255s %u",package,&uid)==2 && uid==peer.uid &&
            (!strcmp(package,"local.mt5880.inputs") ||
             !strcmp(package,"com.android.settings"))) { ok = 1; break; }
    }
    fclose(f);
    return ok;
}

int main(int argc,char **argv) {
    setbuf(stdout,NULL);
    if (argc == 2 && !strcmp(argv[1],"session")) return session(3);
    if (argc != 2 || getuid() != 0) return 1;
    int listener = socket(AF_UNIX,SOCK_STREAM,0);
    struct sockaddr_un addr = {.sun_family=AF_UNIX};
    const char name[] = "mt5880.inputs";
    memcpy(addr.sun_path+1,name,sizeof(name)-1);
    if (listener < 0 || bind(listener,(struct sockaddr *)&addr,
        offsetof(struct sockaddr_un,sun_path)+sizeof(name)) || listen(listener,3)) return 2;
    puts("ready");
    for (;;) {
        int fd = accept(listener,NULL,NULL);
        if (fd < 0) { if (errno == EINTR) continue; return 3; }
        if (!allowed(fd)) { close(fd); continue; }
        pid_t child = fork();
        if (!child) {
            close(listener);
            prctl(PR_SET_PDEATHSIG,SIGTERM,0,0,0);
            if (getppid() == 1 || dup2(fd,3) < 0) _exit(6);
            if (fd != 3) close(fd);
            // The static chroot helper passes this only to the ICS session.
            if (setenv("LD_PRELOAD", "libmt5880_ics_compat.so", 1)) _exit(7);
            execl("/sbin/busybox","busybox","chroot",argv[1],"/tv-input","session",(char *)0);
            _exit(7);
        }
        close(fd);
        if (child>0) {
            int status;
            while (waitpid(child,&status,0)<0 && errno == EINTR) {}
            printf("session exit=%d\n",status);
        }
    }
}

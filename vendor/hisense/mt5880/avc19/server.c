#include "wire.h"
#include <poll.h>
#include <time.h>
static int64_t nowMs(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
#include <sys/wait.h>
#include <sys/prctl.h>
static volatile int ready,ended;
// MT5880 KitKat to stock ICS player. Run only with matching libandroid_runtime in the existing ics chroot.
#include <stdint.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dlfcn.h>
#include <signal.h>
#include <errno.h>
static void *lib;
static void *sym(const char *n){
    void *p=dlsym(lib,n);
    if(!p){fprintf(stderr,"missing %s\n",n);_exit(2);}
    return p;
}
#define PB(name) sym("IMtkPb_Ctrl_" #name)
static int callback(unsigned event,void *arg,unsigned x){
    if(event==9)ready=1;
    if(event==15)ended=1;
    if(event!=2)printf("event %u\n",event);
    return 0;
}
#define TRY(x) do {int e=(x);printf("%s => %d\n",#x,e); if(e) goto done;} while(0)
static int session(int fd){
    alarm(12);
    if(access("/tmp/DTVService",F_OK)||access("/tmp/dtv_svc_is_ready",F_OK))return 1;
    lib=dlopen("libandroid_runtime.so",RTLD_NOW);
    if(!lib){puts(dlerror());return 2;}
    int (*rtos)(void*)=sym("x_rtos_init"),(*handles)(unsigned,void**,unsigned*)=sym("handle_init");
    int (*os)(void*,unsigned)=sym("os_init"),(*rpc)(void)=sym("c_rpc_init_client"),(*connectRpc)(void)=sym("c_rpc_start_client");
    int (*openPb)(unsigned*,int,int,void*)=PB(Open),(*reg)(unsigned,void*,typeof(callback)*)=PB(RegCallback);
    int (*engine)(unsigned,void*)=PB(SetEngineParam),(*media)(unsigned,void*)=PB(SetMediaInfo);
    int (*play)(unsigned,int)=PB(Play),(*get)(unsigned,unsigned,void**)=PB(GetBuffer);
    int (*send)(unsigned,unsigned,void*)=PB(SendData),(*eos)(unsigned)=PB(SetPushModelEOS);
    int (*stop)(unsigned)=PB(Stop),(*closePb)(unsigned)=PB(Close);
    uint32_t cfg[8]={0},en[16]={3},info[112]={14,~0u,~0u,~0u,0,0,3};
    info[42]=3;
    unsigned n=12<<20,id=0;void *heap=NULL;
    int opened=0,started=0,rc=1;
    TRY(rtos(cfg)); TRY(handles(4096,&heap,&n));TRY(os(heap,n));TRY(rpc());
    if(connectRpc()<=0)goto done;
    TRY(openPb(&id,3,1,NULL)); opened=1;
    TRY(reg(id,&id,callback)); TRY(engine(id,en)); TRY(media(id,info)); TRY(play(id,0));started=1;
    int (*pausePb)(unsigned)=PB(Pause);
    int (*getPts)(unsigned,int64_t*,int64_t*)=PB(GetCurrentPTS);
    int64_t began=nowMs();
    int paused=0,muted=0,hold=0;
    struct ClockReply clock={0,0};
    unsigned frame=0;
    int64_t audioPts=0;
    for(;;){
        uint32_t len;
        int64_t pts;
        alarm(0);
        if(transfer(fd,&len,4,0))goto done;
        alarm(10);
        if(len==AVC_MUSIC_PAUSE||len==AVC_MUSIC_PLAY||len==AVC_WAIT_CLOCK||len==AVC_RUN_CLOCK){
            if(len==AVC_WAIT_CLOCK||len==AVC_RUN_CLOCK)hold=len==AVC_WAIT_CLOCK;
            else muted=len==AVC_MUSIC_PAUSE;
            int wantPause=hold||muted;
            int rc=0;
            if(ready&&paused!=wantPause){
                rc=wantPause?pausePb(id):play(id,0);
                if(!rc)paused=wantPause;
            }
            int64_t v=0,a=0;
            if(ready)getPts(id,&v,&a);
            printf("music %s ms=%lld frame=%u ready=%d v=%lld rc=%d\n",
                    wantPause?"pause":"play",(long long)(nowMs()-began),frame,
                    ready,(long long)v/90,rc);
            continue;
        }
        if(!len&&paused)TRY(play(id,0));
        if(!len)break;
        if(len>AVC_LIMIT||transfer(fd,&pts,8,0)||pts<0||pts>86400000000LL)goto done;
        static unsigned char data[AVC_LIMIT];
        if(transfer(fd,data,len,0))goto done;
        void *buf=NULL;
        int e=get(id,len+18,&buf);
        if(e || !buf){printf("GetBuffer %d frame=%u\n",e,frame);goto done;}
        unsigned char *p=buf;
        int64_t ticks=pts*9/100;
        memcpy(p,"\x3e\xd1\xa7\xe4",4);
        memcpy(p+4,&ticks,8);memcpy(p+12,&len,4);p[16]=1;p[17]=0;
        memcpy(p+18,data,len);
        e=send(id,len+18,p);
        if(e){printf("SendData %d frame=%u\n",e,frame);goto done;}
        // Stock push mode waits for an AAC clock even on video-only input.
        if(ticks>audioPts+900000)goto done;
        while(audioPts<=ticks+144000){
            void *ab=NULL;
            if(get(id,31,&ab)||!ab)goto done;
            unsigned char *a=ab;
            memcpy(a,"\x3e\xd1\xa7\xe4",4);
            memcpy(a+4,&audioPts,8);a[12]=13;a[13]=a[14]=a[15]=0;a[16]=2;a[17]=0;
            memcpy(a+18,"\xff\xf1\x4c\x80\x01\xbf\xfc\x21\x10\x04\x60\x8c\x1c",13);
            if(send(id,31,ab))goto done;
            audioPts+=1920;
        }
        ++frame;
        clock.running=ready;
        if(ready&&!paused&&(muted||hold)&&!pausePb(id))paused=1;
        if(ready&&frame%4==0){
            int64_t v=0,a=0;
            if(!getPts(id,&v,&a)&&v>=0&&v<=7776000000LL)clock.videoMs=v/90;
        }
        if(transfer(fd,&clock,sizeof(clock),1))goto done;
    }
    TRY(eos(id));
    for(int i=0;i<60&&!ready&&!ended;i++)usleep(10000);
    unsigned char reply=ready?1:0;
    if(transfer(fd,&reply,1,1))goto done;
    // Wait for the app to release its last surface buffer or flush.
    for(int i=0;i<750&&!ended;i++){
        if(recv(fd,&reply,1,MSG_DONTWAIT)>=0)break;
        usleep(10000);
    }
    printf("drain submitted=%u started=%d ended=%d\n",frame,ready,ended);
    rc=0;
done:
    alarm(5);
    if(started)printf("stop %d\n",stop(id));
    if(opened)printf("close %d\n",closePb(id));
    return rc;
}
int main(void){
    setbuf(stdout,NULL);
    int listener=socket(AF_UNIX,SOCK_STREAM,0);
    struct sockaddr_un addr;
    socklen_t len=address(&addr);
    if(listener<0||bind(listener,(struct sockaddr*)&addr,len)||listen(listener,1))return 2;
    puts("avc19 listening");
    for(;;){
        int fd=accept(listener,NULL,NULL);
        if(fd<0){if(errno==EINTR)continue;return 3;}
        if(!peer_is(fd,1013)){close(fd);continue;}
        pid_t pid=fork();
        if(!pid){
            close(listener);
            prctl(PR_SET_PDEATHSIG,SIGTERM,0,0,0);
            _exit(session(fd));
        }
        close(fd);
        if(pid>0){
            int status=0;
            while(waitpid(pid,&status,0)<0&&errno==EINTR){}
            printf("player exit %d\n",status);
        }
    }
}

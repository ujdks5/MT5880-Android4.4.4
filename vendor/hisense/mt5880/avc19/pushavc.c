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
    printf("event %u\n",event);
    return 0;
}
#define TRY(x) do {int e=(x);printf("%s => %d\n",#x,e); if(e) goto done;} while(0)
int main(int argc,char **argv){
    setbuf(stdout,NULL);
    alarm(20);
    if(access("/tmp/DTVService",F_OK)||access("/tmp/dtv_svc_is_ready",F_OK))return 1;
    FILE *in=fopen("/avc.bin","rb");
    if(!in)return 1;
    lib=dlopen("libandroid_runtime.so",RTLD_NOW);
    if(!lib){puts(dlerror());return 2;}
    void *mt=dlopen("libmtal_dynamic.so",RTLD_NOW);
    int (*init)(void)=dlsym(mt,"MTAL_Init");
    int (*first)(unsigned,unsigned*)=dlsym(mt,"MTOSD_PLA_GetFirstRegion");
    int (*property)(unsigned,unsigned,unsigned*)=dlsym(mt,"MTOSD_RGN_Get");
    if(mt&&init&&first&&property&&!init()){
        for(unsigned i=0;i<4;i++){
            unsigned r=~0u,key=0,on=0;
            int a=first(i,&r);
            if(!a&&r<120){
                int b=property(r,25,&key), c=property(r,26,&on);
                printf("plane %u region %u key=%08x enabled=%u rc=%d,%d\n",i,r,key,on,b,c);
            }
        }
    }
    int (*rtos)(void*)=sym("x_rtos_init"),(*handles)(unsigned,void**,unsigned*)=sym("handle_init");
    int (*os)(void*,unsigned)=sym("os_init"),(*rpc)(void)=sym("c_rpc_init_client"),(*connectRpc)(void)=sym("c_rpc_start_client");
    int (*openPb)(unsigned*,int,int,void*)=PB(Open),(*reg)(unsigned,void*,typeof(callback)*)=PB(RegCallback);
    int (*engine)(unsigned,void*)=PB(SetEngineParam),(*media)(unsigned,void*)=PB(SetMediaInfo);
    int (*play)(unsigned,int)=PB(Play),(*get)(unsigned,unsigned,void**)=PB(GetBuffer);
    int (*send)(unsigned,unsigned,void*)=PB(SendData),(*eos)(unsigned)=PB(SetPushModelEOS);
    int (*size)(unsigned,unsigned*,unsigned*)=PB(GetVideoResolution);
    int (*stop)(unsigned)=PB(Stop),(*closePb)(unsigned)=PB(Close);
    uint32_t cfg[8]={0},en[16]={3},info[112]={14,~0u,~0u,~0u,0,0,3};
    info[42]=3;
    unsigned n=12<<20,id=0;void *heap=NULL;
    int opened=0,started=0,rc=1;
    TRY(rtos(cfg)); TRY(handles(4096,&heap,&n));TRY(os(heap,n));TRY(rpc());
    if(connectRpc()<=0)goto done;
    TRY(openPb(&id,3,1,NULL)); opened=1;
    TRY(reg(id,&id,callback)); TRY(engine(id,en)); TRY(media(id,info)); TRY(play(id,0));started=1;
    for(unsigned frame=0;;frame++){
        uint32_t len; int64_t pts;
        if(fread(&len,4,1,in)!=1)break;
        if(!len||len>1048576||fread(&pts,8,1,in)!=1)goto done;
        static unsigned char data[1048576];
        if(fread(data,1,len,in)!=len)goto done;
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
        static int64_t audioPts=0;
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
        if(frame%25==0){
            unsigned w=0,h=0;
            int q=size(id,&w,&h);
            printf("sent %u query %d %ux%u\n",frame,q,w,h);
        }
        usleep(36000);
    }
    TRY(eos(id));
    for(int i=0;i<10;i++){
        unsigned w=0,h=0;
        usleep(300000);int q=size(id,&w,&h);printf("drain %d %ux%u\n",q,w,h);
        if(!q&&w&&h)rc=0;
    }
done:
    if(started)printf("stop %d\n",stop(id));
    if(opened)printf("close %d\n",closePb(id));
    _exit(rc);
}

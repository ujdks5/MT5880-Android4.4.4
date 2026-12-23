// Run in the same ICS chroot as avcserve. Only access the main display.
#include <dlfcn.h>
#include <stdint.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void *lib;
static void *sym(const char *n){
    void *p=dlsym(lib,n);
    if(!p){fprintf(stderr,"missing %s\n",n);_exit(2);}
    return p;
}
#define TRY(x) do{int res=(x);if(res){printf("%s rc=%d\n",#x,res);return 2;}}while(0)
int main(void){
    alarm(6);setbuf(stdout,NULL);
    lib=dlopen("libandroid_runtime.so",RTLD_NOW);
    if(!lib){puts(dlerror());return 1;}
    int (*rtos)(void*)=sym("x_rtos_init"),(*handles)(unsigned,void**,unsigned*)=sym("handle_init");
    int (*os)(void*,unsigned)=sym("os_init"),(*rpc)(void)=sym("c_rpc_init_client"),(*connectRpc)(void)=sym("c_rpc_start_client");
    int (*openDisp)(void*,unsigned*)=sym("c_scc_comp_open"),(*closeDisp)(unsigned)=sym("c_scc_comp_close");
    int (*get)(unsigned,void*)=sym("c_scc_disp_get_back_light_ctrl");
    unsigned cfg[8]={0},n=12<<20,id=0;void *heap=NULL;
    TRY(rtos(cfg));TRY(handles(4096,&heap,&n));TRY(os(heap,n));TRY(rpc());
    if(connectRpc()<=0)return 3;
    int (*map)(const char*,void*,void*)=sym("a_cfg_map_string_2_id");
    int (*bounds)(unsigned,void*,void*)=sym("a_cfg_av_get_min_max");
    int (*readCfg)(unsigned,unsigned,void*,void*)=sym("a_cfg_av_get");
    const char *names[]={"grp_disp_backlight","blt","grp_video_brightness","bri"};
    for(int i=0;i<4;i++){
        unsigned group=0,item=0,lo=0,hi=0,len=64;uint16_t val[64]={0};
        int r=map(names[i],&group,&item);
        printf("%s rc=%d group=%x item=%x\n",names[i],r,group,item);
        if(!r&&group){
            int b=bounds(group,&lo,&hi);
            unsigned sources[]={255,1,0};
            for(unsigned j=0;j<3;j++){
            len=64;int g=readCfg(sources[j],group,val,&len);
            printf("src=%u ",sources[j]);
            printf("bounds=%d %u..%u get=%d value=%u len=%u\n",b,lo,hi,g,val[0],len);}
        }
    }
    uint32_t disp[8]={0x80000000,2,16,(uintptr_t)"snk_MainDisp",0,0};
    TRY(openDisp(disp,&id));
    unsigned char level[16]={255};
    int rc=get(id,level);
    printf("backlight rc=%d value=%u\n",rc,level[0]);
    TRY(closeDisp(id));
    return rc!=0;
}

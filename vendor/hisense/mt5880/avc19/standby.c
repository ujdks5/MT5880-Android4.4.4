// LED42L288: power key stays available even with Android's InputReader gone.
// The kernel input device and the DTV service remain running. No EVIOCGRAB.
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/system_properties.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <sys/file.h>
#include <stdlib.h>
// KitKat Bionic exports the platform setter outside the NDK headers.
extern int __system_property_set(const char *,const char *);

static int prop(const char *key,const char *value) {
    char buf[PROP_VALUE_MAX]={0};
    return __system_property_get(key,buf)>0 && !strcmp(buf,value);
}
static int state(const char *s){return prop("init.svc.zygote",s);}
static int64_t ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return 1000LL*t.tv_sec+t.tv_nsec/1000000;
}
static int pwm(void) {
    FILE *fp=fopen("/dev/mt5880-panel/last","r");
    if(!fp)return -1;
    int android=-1,value=-1,rc=-1;
    int n=fscanf(fp,"android=%d pwm=%d rc=%d",&android,&value,&rc);
    fclose(fp);
    if(n!=3||rc||value<0||value>255||((android==0)!=(value==0)))return -1;
    return value;
}
static int openKeys(void) {
    for(int i=0;i<32;i++){
        char path[48],name[128]={0};
        snprintf(path,sizeof(path),"/dev/input/event%d",i);
        int fd=open(path,O_RDONLY|O_NOFOLLOW);
        if(fd<0)continue;
        if(ioctl(fd,EVIOCGNAME(sizeof(name)-1),name)>0&&!strcmp(name,"mtkinp_events")){
            printf("listening %s\n",path);
            return fd;
        }
        close(fd);
    }
    return -1;
}
static void request(int start){
    const char *wanted=start?"running":"stopped";
    int rc=__system_property_set(start?"ctl.start":"ctl.stop","zygote");
    for(int i=0;i<60&&!state(wanted);i++)usleep(50000);
    printf("%lld %s rc=%d confirmed=%d pwm=%d\n",(long long)ms(),wanted,rc,state(wanted),pwm());
    if(state(wanted))__system_property_set("sys.mt5880.standby",start?"0":"1");
}
int main(void){
    if(getuid()!=0||!prop("ro.product.device","mt5880"))return 1;
    if(!prop("sys.boot_completed","1")||!prop("sys.mt5880.dtv","ready"))return 0;
    setbuf(stdout,NULL);
    signal(SIGHUP,SIG_IGN);
    int lock=open("/dev/mt5880-panel/key.lock",O_RDWR|O_CREAT|O_NOFOLLOW,0600);
    if(lock<0||flock(lock,LOCK_EX|LOCK_NB))return 2;
    int fd=openKeys();
    if(fd<0)return 3;
    int armed=0;
    int64_t down=0,ignore_until=0;
    for(;;) {
        struct input_event e;
        ssize_t n=read(fd,&e,sizeof(e));
        if(n<0&&errno==EINTR)continue;
        if(n!=sizeof(e))break;
        if(e.type==EV_SYN && e.code==3)armed=0;
        if(e.type!=EV_KEY||e.code!=KEY_POWER||e.value==2)continue;
        int64_t now=ms();
        if(e.value==1){
            if(armed)continue;
            down=now;
            if(now<ignore_until)continue;
            if(state("stopped"))armed=2;
            else if(state("running")&&pwm()>0)armed=1;
            continue;
        }
        if(!armed||e.value!=0)continue;
        int action=armed;
        armed=0;
        // The regular Android power menu owns long presses while running.
        if(action==1 && now-down>=850)continue;
        ignore_until=now+750;
        if(action==2){
            if(state("stopped"))request(1);
        }else{
            // Require the stock power policy to have actually turned off
            // the panel. Ignore cancelled keys, menu and screenshot chords.
            for(int i=0;i<50 && pwm()!=0;++i)usleep(40000);
            if(pwm()==0&&state("running"))request(0);
        }
    }
    // Never strand the user in standby if the input device disappears.
    if(state("stopped"))request(1);
    return 4;
}


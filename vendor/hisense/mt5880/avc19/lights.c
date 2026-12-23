// MT5880 KitKat Lights HAL and a narrow backlight-only broker.
// Never grant the Android framework raw access to /dev/mtal.
#define _GNU_SOURCE
#include <sys/socket.h>
#include <sys/un.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <stdio.h>
static const struct sockaddr_un endpoint={.sun_family=AF_UNIX,.sun_path="/dev/mt5880-panel/panel.sock"};
static int channel(void){
    int fd=socket(AF_UNIX,SOCK_DGRAM,0);
    if(fd>=0)fcntl(fd,F_SETFD,FD_CLOEXEC);
    return fd;
}
static inline unsigned duty(unsigned x){
    // DisplayPowerController sends a distinct zero when the screen is off.
    // The minimum lit setting is 10. Keep transition values 1..9 visible.
    if(x==0)return 0;
    if(x<=10)return 40;
    return 40+((x-10)*215u+122u)/245u;
}
#ifdef PANEL_BROKER
int main(int argc,char **argv){
    if(argc!=2||getuid()!=0)return 1;
    int panel=open(argv[1],O_RDWR|O_NOFOLLOW);
    struct stat st;
    if(panel<0||fstat(panel,&st)||!S_ISCHR(st.st_mode)||st.st_rdev!=(241<<8))return 2;
    int fd=channel(),one=1;
    if(fd<0||setsockopt(fd,SOL_SOCKET,SO_PASSCRED,&one,sizeof(one)))return 3;
    // The parent directory is root-owned and not writable by Android apps.
    umask(077);
    if(bind(fd,(const struct sockaddr *)&endpoint,sizeof(endpoint))||
       chown(endpoint.sun_path,0,1000)||chmod(endpoint.sun_path,0620))return 4;
    int last=-1;
    int report=open("/dev/mt5880-panel/last",O_WRONLY|O_CREAT|O_NOFOLLOW,0600);
    for(;;){
        uint8_t level;
        struct iovec vec={&level,1};
        union { struct cmsghdr align; char data[CMSG_SPACE(sizeof(struct ucred))]; } ctl;
        struct msghdr msg;
        memset(&msg,0,sizeof(msg));
        msg.msg_iov=&vec;msg.msg_iovlen=1;
        msg.msg_control=ctl.data;msg.msg_controllen=sizeof(ctl.data);
        ssize_t n=recvmsg(fd,&msg,0);
        if(n<0){if(errno==EINTR)continue;return 5;}
        if(n!=1||msg.msg_flags&(MSG_TRUNC|MSG_CTRUNC))continue;
        struct cmsghdr *c=CMSG_FIRSTHDR(&msg);
        if(!c||c->cmsg_level!=SOL_SOCKET||c->cmsg_type!=SCM_CREDENTIALS||
           c->cmsg_len!=CMSG_LEN(sizeof(struct ucred)))continue;
        struct ucred u;
        memcpy(&u,CMSG_DATA(c),sizeof(u));
        if(u.uid!=1000)continue;
        uint32_t args[2]={0,duty(level)};
        if((int)args[1]!=last){
            int result=ioctl(panel,0x40080d0dUL,args);
            if(result==0)last=args[1];
            if(report>=0){
                char buf[96];
                int len=snprintf(buf,sizeof(buf),"android=%03u pwm=%03u rc=%d\n",
                    (unsigned)level,(unsigned)args[1],result<0?-errno:0);
                if(len>0&&len<(int)sizeof(buf)&&lseek(report,0,SEEK_SET)>=0){
                    if(write(report,buf,len)==len)ftruncate(report,len);
                }
            }
        }
    }
}
#else
#include <hardware/lights.h>
static int set(struct light_device_t *dev,const struct light_state_t *state){
    (void)dev;
    if(!state)return -EINVAL;
    unsigned x=state->color;
    uint8_t level=(77*((x>>16)&255)+150*((x>>8)&255)+29*(x&255))>>8;
    int fd=channel();
    if(fd<0)return -errno;
    int rc=sendto(fd,&level,1,MSG_DONTWAIT|MSG_NOSIGNAL,
                  (const struct sockaddr *)&endpoint,sizeof(endpoint))==1?0:-errno;
    close(fd);
    return rc;
}
static int release(hw_device_t *d){free(d);return 0;}
static int openLight(const hw_module_t *mod,const char *name,hw_device_t **out){
    if(!out||!name||strcmp(name,LIGHT_ID_BACKLIGHT))return -EINVAL;
    struct light_device_t *d=calloc(1,sizeof(*d));
    if(!d)return -ENOMEM;
    d->common.tag=HARDWARE_DEVICE_TAG;d->common.module=(hw_module_t*)mod;
    d->common.close=release;d->set_light=set;*out=&d->common;
    return 0;
}
static hw_module_methods_t methods={.open=openLight};
hw_module_t HAL_MODULE_INFO_SYM={
    .tag=HARDWARE_MODULE_TAG,.module_api_version=HARDWARE_MODULE_API_VERSION(1,0),
    .hal_api_version=HARDWARE_HAL_API_VERSION,.id=LIGHTS_HARDWARE_MODULE_ID,
    .name="MT5880 panel backlight",.author="MT5880 port",.methods=&methods
};
#endif

// Temporary MT5880 panel test. Do not switch panel power or persist to EEPROM.
#include <fcntl.h>
#include <stdio.h>
#include <stdint.h>
#include <unistd.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <stdlib.h>
static int dim(int fd, unsigned value){
    uint32_t pwm[2]={0,value}; // 0 selects the vendor driver's 200 Hz fallback
    int r=ioctl(fd,0x40080d0dUL,pwm);
    printf("duty=%u status=%d errno=%d\n",value,r,r<0?errno:0);
    return r;
}
int main(int argc,char **argv){
    if(argc!=3)return 1;
    unsigned normal=atoi(argv[2]);if(normal<150||normal>255)return 2;
    int fd=open(argv[1],O_RDWR|O_NOFOLLOW);
    struct stat st;
    if(fd<0||fstat(fd,&st)||!S_ISCHR(st.st_mode)||st.st_rdev!=(241<<8))return 3;
    setbuf(stdout,NULL);
    signal(SIGHUP,SIG_IGN);signal(SIGPIPE,SIG_IGN);signal(SIGTERM,SIG_IGN);signal(SIGINT,SIG_IGN);
    if(dim(fd,100))return 4;
    sleep(5);
    int rc=dim(fd,normal);
    if(rc){sleep(1);rc=dim(fd,normal);}
    close(fd);
    return rc?5:0;
}

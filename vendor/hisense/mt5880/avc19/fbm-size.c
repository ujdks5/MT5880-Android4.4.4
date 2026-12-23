// MT5880 stock fbm_ioctl command 1 returns page-rounded pool size only.
// No mapping, physical addresses, register access, or allocation changes.
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
int main(int argc,char **argv) {
    if(argc!=2)return 1;
    int fd=open(argv[1],O_RDONLY|O_NOFOLLOW);
    struct stat s;
    if(fd<0||fstat(fd,&s)||!S_ISCHR(s.st_mode)||s.st_rdev!=(251<<8|69))return 2;
    unsigned size=0;
    if(ioctl(fd,1,&size)){perror("fbm size");return 3;}
    close(fd);
    printf("MPEG pool (page rounded) %u bytes; 1920x1088 YUV420 payload %u bytes per frame\n",size,1920*1088*3/2);
    return 0;
}

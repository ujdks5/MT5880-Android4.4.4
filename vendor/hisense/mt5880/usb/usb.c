#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <dirent.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/mount.h>
#include <sys/inotify.h>
#include <sys/file.h>
#include <sys/prctl.h>
#include <poll.h>
#include <ctype.h>
#include <android/log.h>
#define N 8
#define LOG(...) __android_log_print(ANDROID_LOG_INFO,"MT5880USB",__VA_ARGS__)
static char path[N][40], source[N][48];
static ino_t inode[N];
static int taken[N];
static int sd(const char *p) {
    if (strncmp(p,"sd",2)||p[2]<'a'||p[2]>'z'||strlen(p)>6) return 0;
    for(p+=3;*p;p++) if(!isdigit(*p))return 0;
    return 1;
}
static ino_t usb(const char *dev) {
    struct stat st;
    char sys[128],target[512];
    if(strncmp(dev,"/dev/block/",11)||!sd(dev+11)||lstat(dev,&st)||!S_ISBLK(st.st_mode))return 0;
    snprintf(sys,sizeof(sys),"/sys/class/block/%s",dev+11);
    int n=readlink(sys,target,sizeof(target)-1);
    if(n<=0)return 0;
    target[n]=0;
    return strstr(target,"/MtkUsbHcd.") && strstr(target,"/usb") && strstr(target,"/block/") ? st.st_ino : 0;
}
static void scan(void) {
    char buf[1024],dev[128],mnt[256],type[32];
    FILE *fp=fopen("/proc/mounts","r");
    if(!fp)return;
    memset(taken,0,sizeof(taken));
    char seen[32][48]; int count=0;
    while(fgets(buf,sizeof(buf),fp)){
        if(sscanf(buf,"%127s %255s %31s",dev,mnt,type)!=3)continue;
        int stale=0;
        for(int i=0;i<N;i++) if(!strcmp(mnt,path[i])){
            taken[i]=1;
            if(strncmp(dev,"/dev/block/",11)||!sd(dev+11)||strcmp(type,"vfat"))break;
            ino_t id=usb(dev);
            if(!id || (inode[i]&&inode[i]!=id&&!strcmp(source[i],dev))){
                if(!umount2(mnt,MNT_DETACH)){
                    LOG("detached %s",mnt);
                    taken[i]=0; inode[i]=0; stale=1;
                    rmdir(mnt);
                }
            }else{
                inode[i]=id;
                strlcpy(source[i],dev,sizeof(source[i]));
            }
        }
        if(!stale&&count<32&&!strncmp(dev,"/dev/block/sd",13))
            strlcpy(seen[count++],dev,sizeof(seen[0]));
    }
    fclose(fp);
    DIR *dir=opendir("/dev/block");
    if(!dir)return;
    struct dirent *e;
    while((e=readdir(dir))){
        if(!sd(e->d_name))continue;
        snprintf(dev,sizeof(dev),"/dev/block/%.6s",e->d_name);
        ino_t id=usb(dev); if(!id)continue;
        int used=0;
        for(int i=0;i<count;i++)if(!strcmp(seen[i],dev))used=1;
        if(used)continue;
        if(strlen(e->d_name)==3){
            snprintf(buf,sizeof(buf),"/sys/class/block/%s/uevent",e->d_name);
            fp=fopen(buf,"r"); if(!fp)continue;
            while(fgets(buf,sizeof(buf),fp))if(!strncmp(buf,"NPARTS=",7)&&atoi(buf+7)>0)used=1;
            fclose(fp);
            if(used)continue;
        }
        int j=0;while(j<N&&taken[j])j++;
        if(j==N)break;
        int fd=open(dev,O_RDONLY|O_NOFOLLOW);
        if(fd<0)continue;
        unsigned char b[512];
        int len=read(fd,b,sizeof(b));close(fd);
        if(len!=512||b[510]!=0x55||b[511]!=0xaa||
          (memcmp(b+82,"FAT32",5)&&memcmp(b+54,"FAT",3)))continue;
        struct stat st;
        if(mkdir(path[j],0755)&&errno!=EEXIST)continue;
        if(j>0){char alias[48];snprintf(alias,sizeof(alias),"/storage/usb%d",j);symlink(path[j],alias);}
        if(lstat(path[j],&st)||!S_ISDIR(st.st_mode)||st.st_uid!=0||(st.st_mode&0022))continue;
        unsigned long flags=MS_NODEV|MS_NOSUID|MS_NOEXEC|MS_NOATIME|MS_SYNCHRONOUS;
        const char *opts="uid=1000,gid=1015,dmask=0007,fmask=0117,utf8,shortname=mixed";
        if(mount(dev,path[j],"vfat",flags,opts)&&mount(dev,path[j],"vfat",flags|MS_RDONLY,opts)){
            LOG("mount %s: %s",dev,strerror(errno));rmdir(path[j]);continue;
        }
        taken[j]=1; inode[j]=id;strlcpy(source[j],dev,sizeof(source[j]));
        LOG("mounted %s at %s",dev,path[j]);
    }
    closedir(dir);
}
// Keep mount propagation local to removable storage. Zygote receives a slave copy.
static int shared_usb(void) {
    const char *root="/storage/usb";
    struct stat st;
    if(mkdir(root,0755)&&errno!=EEXIST)return -1;
    if(lstat(root,&st)||!S_ISDIR(st.st_mode)||st.st_uid!=0||(st.st_mode&0022))return -1;
    FILE *fp=fopen("/proc/mounts","r");
    if(!fp)return -1;
    char line[1024]; int exists=0;
    while(fgets(line,sizeof(line),fp))if(strstr(line," /storage/usb tmpfs "))exists=1;
    fclose(fp);
    if(!exists&&mount("mt-usb",root,"tmpfs",MS_NOSUID|MS_NODEV|MS_NOEXEC,"mode=0755,size=64k"))return -1;
    return mount(NULL,root,NULL,1UL<<20,NULL); /* MS_SHARED */
}
int main(int argc,char **argv){
    if(getuid()!=0)return 1;
    if(argc==1){
        if(access("/system/etc/mt5880-usb.disabled",F_OK)!=0 && shared_usb()==0 && fork()==0){
            for(int i=3;i<256;i++)close(i);
            setsid();
            execl("/system/bin/mt-usbd","mt-usbd","watch",(char*)0);
            _exit(1);
        }
        execv("/system/bin/vold.mt5880-stock",argv);
        return 1;
    }
    if(argc!=2||strcmp(argv[1],"watch"))return 1;
    signal(SIGHUP,SIG_IGN);
    prctl(PR_SET_NAME,"mt-usbd",0,0,0);
    int lock=open("/dev/mt-usbd.lock",O_CREAT|O_RDWR|O_NOFOLLOW,0600);
    if(lock<0 || flock(lock,LOCK_EX|LOCK_NB))return 2;
    umask(022);
    if(shared_usb())return 3;
    for(int i=0;i<N;i++)snprintf(path[i],sizeof(path[i]),"/storage/usb/usb%d",i);
    symlink(path[0],"/storage/usb0");
    symlink(path[0],"/mnt/usbdisk");
    symlink(path[0],"/mnt/usb");
    int fd=inotify_init();
    if(fd>=0 && inotify_add_watch(fd,"/dev/block",IN_CREATE|IN_DELETE|IN_MOVED_TO|IN_MOVED_FROM)<0){close(fd);fd=-1;}
    for(;;){
        scan();
        struct pollfd p={fd,POLLIN,0};
        if(poll(&p,1,fd<0?2000:15000)>0){
            char events[8192]; if(read(fd,events,sizeof(events))<0)sleep(1);
            usleep(300000);
        }
    }
}

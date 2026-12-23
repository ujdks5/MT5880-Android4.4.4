// LED42L288, 32-bit MT5880 stock 3.0.13. Run in the private DTV root.
// Mirror the three libmtal_dynamic calls without loading the ICS library.
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

#define SET_MASTER_VOLUME 0x40080116u  // pointer to {decoder, volume}
#define HARDWARE_MUTE     0x40040007u  // immediate, only 0 is implemented
#define SPEAKER_MUTE      0x40040003u  // immediate, 0 enables the speakers

static int set_output(int fd, int enable) {
    uint32_t volume[2] = {0, 12};
    if (!enable && ioctl(fd, SPEAKER_MUTE, 1UL)) return -1;
    if (ioctl(fd, SET_MASTER_VOLUME, volume)) return -1;
    if (enable && (ioctl(fd, HARDWARE_MUTE, 0UL) ||
                   ioctl(fd, SPEAKER_MUTE, 0UL))) return -1;
    printf("speaker enabled=%d master=%u\n", enable, volume[1]);
    return 0;
}

int main(int argc, char **argv) {
    struct stat st;
    if (argc != 2 || (strcmp(argv[1],"on") && strcmp(argv[1],"off"))) return 64;
    alarm(5);
    int enable = !strcmp(argv[1],"on");
    if (enable && (stat("/tmp/dtv_svc_is_ready",&st) || !S_ISREG(st.st_mode) ||
                   stat("/tmp/DTVService",&st) || !S_ISSOCK(st.st_mode))) return 3;
    int fd=open("/dev/mtal", O_RDWR | O_NOFOLLOW);
    if (fd<0 || fstat(fd,&st) || !S_ISCHR(st.st_mode) ||
        major(st.st_rdev)!=241 || minor(st.st_rdev)!=0) return 4;
    int rc=set_output(fd, enable);
    if (rc) perror("MT5880 speaker control");
    close(fd);
    return rc ? 5 : 0;
}

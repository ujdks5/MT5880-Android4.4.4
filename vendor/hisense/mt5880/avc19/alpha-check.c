// Read-only MT5880 OSD measurement. Never saves or emits pixel data.
#include <stdint.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/fb.h>
int main(void) {
    struct fb_var_screeninfo v;
    struct fb_fix_screeninfo f;
    int fd=open("/dev/graphics/fb0",O_RDONLY);
    if(fd<0||ioctl(fd,FBIOGET_VSCREENINFO,&v)||ioctl(fd,FBIOGET_FSCREENINFO,&f)||
       v.bits_per_pixel!=32||v.xres!=1920||v.yres!=1080||f.line_length!=7680||
       v.xoffset||v.yoffset>1080||v.red.offset!=16)return 1;
    uint32_t row[1920];
    unsigned exact=0,near=0,bottom=0,clear=0,black=0,partial=0,purple=0;
    if(lseek(fd,v.yoffset*f.line_length,SEEK_SET)<0)return 2;
    for(unsigned y=0;y<v.yres;y++){
        if(read(fd,row,sizeof(row))!=sizeof(row))return 3;
        for(unsigned x=0;x<v.xres;x++){
            unsigned c=row[x];
            if(!c)clear++; if(c==0xff000000u)black++; if((c>>24)>0&&(c>>24)<255)partial++; if((c>>16&255)>(c>>8&255)+14&&(c&255)>(c>>8&255)+14)purple++;
            if(c==0xfff74dffu){++exact;if(y>=1072)++bottom;}
            else if(((c>>16&255)-245u)<=4 && ((c>>8&255)-75u)<=4 && (c&255)>=253)++near;
        }
    }
    close(fd);
    printf("clear=%u black=%u partial=%u purple=%u ",clear,black,partial,purple);
    printf("pixels=%u exact=%u near=%u other=%u bottom8=%u/15360\n",1920*1080,exact,near,1920*1080-exact-near,bottom);
    return 0;
}

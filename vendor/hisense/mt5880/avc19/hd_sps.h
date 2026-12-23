// Conservative checks for progressive 8-bit 4:2:0 HD on MT5880.
// Parse the encoded resource requirements, not just MediaFormat's dimensions.
#pragma once
#include <stdint.h>
struct HdSps {
    unsigned profile,level,refs,dpb,width,height,scale,tick;
    bool ok;
    const uint8_t *p;
    unsigned n,at,bits,byte,zeros;
    unsigned read(unsigned count){
        unsigned v=0;
        while(count-- && ok){
            if(!bits){
                if(at==n){ok=false;break;}
                if(zeros>=2 && p[at]==3){
                    ++at;zeros=0;
                    if(at==n || p[at]>3){ok=false;break;}
                }
                byte=p[at++];bits=8;
                zeros=byte?0:zeros+1;
            }
            v=(v<<1)|((byte>>--bits)&1);
        }
        return v;
    }
    unsigned ue(){
        unsigned k=0;
        while(ok&&!read(1))if(++k>30){ok=false;return 0;}
        return ok?((1u<<k)-1)+read(k):0;
    }
    void hrd(){
        unsigned m=ue();
        if(m>31){ok=false;return;}
        read(8);
        for(unsigned j=0;j<=m;++j){ue();ue();read(1);}
        read(20);
    }
    // Six references can signal "running" while hardware PTS stalls at 66 ms.
    // Guard the decoded buffer requirements even for a mislabeled Level 4 SPS.
    bool exceedsFhdBuffers() const {
        return width==1920 && height==1088 && (refs>5 || dpb>5);
    }
    bool inspect(const uint8_t *src,unsigned size){
        p=src;n=size;at=bits=zeros=byte=refs=dpb=width=height=scale=tick=0;ok=true;
        profile=read(8);read(8);level=read(8);
        if(ue()>31)return false;
        if(profile==100){
            if(ue()!=1||ue()!=0||ue()!=0||read(1)||read(1))return false;
        }else if(profile!=66&&profile!=77)return false;
        if(ue()>12)return false;
        unsigned poc=ue();
        if(poc==0){if(ue()>12)return false;}
        else if(poc==1){
            read(1);ue();ue();unsigned cnt=ue();
            if(cnt>255)return false;
            while(cnt--)ue();
        }else if(poc!=2)return false;
        refs=ue();read(1);
        unsigned cols=ue(),rows=ue();
        if(cols>119 || rows>67)return false;
        width=(cols+1)*16; height=(rows+1)*16;
        if(!read(1))return false;
        read(1);
        if(read(1)){ue();ue();ue();ue();}
        if(!read(1))return false;
        if(read(1)&&read(8)==255)read(32);
        if(read(1))read(1);
        if(read(1)){read(4);if(read(1))read(24);}
        if(read(1)){ue();ue();}
        if(read(1)){tick=read(32);scale=read(32);read(1);}
        bool nal=read(1);if(nal)hrd();
        bool vcl=read(1);if(vcl)hrd();
        if(nal||vcl)read(1);
        read(1);
        if(!read(1))return false;
        read(1);ue();ue();ue();ue();
        unsigned reorder=ue();dpb=ue();
        return ok && width==1920 && height==1088 && refs<=5 && dpb>=refs &&
               dpb<=5 && reorder<=dpb && tick && scale && scale<=60ULL*tick &&
               level<=50;
    }
};

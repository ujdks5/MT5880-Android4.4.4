// KitKat's OMX state machine handles ports and buffer ownership. VDEC writes
// to the TV plane. Native window buffers carry the OSD key, never linear YUV.
#define LOG_TAG "MT5880AVC"
#include "wire.h"
#ifdef MT5880_HD
#include "hd_sps.h"
#endif
#include <pthread.h>
#include <media/AudioSystem.h>
#include <sys/time.h>
#include <media/hardware/OMXPluginBase.h>
#include <hardware/gralloc.h>
#include <utils/Log.h>
#include "include/SoftVideoDecoderOMXComponent.h"
namespace android {
namespace {
const char NAME[]="OMX.MTK.Video.Decoder.H264";
const char ROLE[]="video_decoder.avc";
const CodecProfileLevel levels[]={
    {OMX_VIDEO_AVCProfileBaseline,OMX_VIDEO_AVCLevel4},
    {OMX_VIDEO_AVCProfileMain,OMX_VIDEO_AVCLevel4},
    {OMX_VIDEO_AVCProfileHigh,OMX_VIDEO_AVCLevel4}};
enum {ENABLE=0x7f588010, USAGE, USE};
class Avc : public SoftVideoDecoderOMXComponent {
    int fd;
    bool surface,failed,playing,eos,sentEOS;
    int64_t start,lastKey,times[128];
    unsigned pending,csdLen;
    uint8_t csd[65536];
    bool needCsd,haveKey;
    pthread_mutex_t io;
    pthread_t monitor;
    bool tracking;
    int quit,music;
    int64_t sent[40],renderer;
    unsigned sentCount;
    uint32_t videoMs;
    bool waiting,aligned;
    void setHold(bool hold){
        if(fd<0||waiting==hold)return;
        uint32_t cmd=hold?AVC_WAIT_CLOCK:AVC_RUN_CLOCK;
        pthread_mutex_lock(&io);
        if(!transfer(fd,&cmd,4,1))waiting=hold;
        pthread_mutex_unlock(&io);
    }
    static void *trackMusic(void *ctx){
        Avc *self=(Avc*)ctx;
        bool last=false;
        while(!__atomic_load_n(&self->quit,__ATOMIC_ACQUIRE)){
            bool active=false;
            if(AudioSystem::isStreamActive(AUDIO_STREAM_MUSIC,&active,0)==0&&last!=active){
                pthread_mutex_lock(&self->io);
                if(!__atomic_load_n(&self->quit,__ATOMIC_ACQUIRE)){
                    uint32_t cmd=active?AVC_MUSIC_PLAY:AVC_MUSIC_PAUSE;
                    if(!transfer(self->fd,&cmd,4,1)){
                        last=active;
                        __atomic_store_n(&self->music,int(active),__ATOMIC_RELEASE);
                    }
                }
                pthread_mutex_unlock(&self->io);
            }
            usleep(40000);
        }
        return NULL;
    }
    void stopMonitor(){
        if(!tracking)return;
        __atomic_store_n(&quit,1,__ATOMIC_RELEASE);
        pthread_join(monitor,NULL);
        tracking=false;
    }
    void resetStream(){
        stopMonitor();
        if(fd>=0)close(fd);
        fd=-1; pending=0;lastKey=0;haveKey=false;needCsd=true;
        failed=playing=eos=sentEOS=false;
        sentCount=videoMs=0;renderer=0;waiting=aligned=false;music=0;
    }
    void onReset(){
        resetStream();csdLen=0;
        SoftVideoDecoderOMXComponent::onReset();
    }
    void onPortFlushCompleted(OMX_U32 port){if(!port)resetStream();}
    OMX_ERRORTYPE getExtensionIndex(const char *n,OMX_INDEXTYPE *i){
        if(!n||!i)return OMX_ErrorBadParameter;
        if(!strcmp(n,"OMX.google.android.index.enableAndroidNativeBuffers"))*i=(OMX_INDEXTYPE)ENABLE;
        else if(!strcmp(n,"OMX.google.android.index.getAndroidNativeBufferUsage"))*i=(OMX_INDEXTYPE)USAGE;
        else if(!strcmp(n,"OMX.google.android.index.useAndroidNativeBuffer2"))*i=(OMX_INDEXTYPE)USE;
        else return OMX_ErrorUnsupportedIndex;
        return OMX_ErrorNone;
    }
    OMX_ERRORTYPE internalGetParameter(OMX_INDEXTYPE i,OMX_PTR p){
        if((unsigned)i==USAGE){
            OMX_U32 *v=(OMX_U32*)p;
            if(v[0]<16||v[2]!=1)return OMX_ErrorBadParameter;
            v[3]=GRALLOC_USAGE_SW_WRITE_OFTEN | GRALLOC_USAGE_PRIVATE_2;
            return OMX_ErrorNone;
        }
        if(i==OMX_IndexParamVideoProfileLevelQuerySupported){
            OMX_VIDEO_PARAM_PROFILELEVELTYPE *q=(OMX_VIDEO_PARAM_PROFILELEVELTYPE*)p;
            if(q->nPortIndex!=0||q->nProfileIndex>=ARRAY_SIZE(levels))return OMX_ErrorNoMore;
            q->eProfile=levels[q->nProfileIndex].mProfile;
            q->eLevel=levels[q->nProfileIndex].mLevel;
            return OMX_ErrorNone;
        }
        OMX_ERRORTYPE r=SoftVideoDecoderOMXComponent::internalGetParameter(i,p);
        if(!r&&i==OMX_IndexParamVideoPortFormat){
            OMX_VIDEO_PARAM_PORTFORMATTYPE *q=(OMX_VIDEO_PARAM_PORTFORMATTYPE*)p;
            if(q->nPortIndex==1)q->eColorFormat=OMX_COLOR_FormatAndroidOpaque;
        }
        return r;
    }
    OMX_ERRORTYPE internalSetParameter(OMX_INDEXTYPE i,const OMX_PTR p){
        if((unsigned)i==ENABLE){
            OMX_U32 *v=(OMX_U32*)p;
            if(v[0]<16||v[2]!=1)return OMX_ErrorBadParameter;
            surface=v[3]!=0;
            ALOGI("native=%d %ux%u",surface,mWidth,mHeight);
            return OMX_ErrorNone;
        }
        if(i==OMX_IndexParamPortDefinition){
            OMX_PARAM_PORTDEFINITIONTYPE *q=(OMX_PARAM_PORTDEFINITIONTYPE*)p;
            if(q->nSize!=sizeof(*q)||q->nPortIndex>1)return OMX_ErrorBadParameter;
            unsigned w=q->format.video.nFrameWidth,h=q->format.video.nFrameHeight;
            if(!w||w>1920||!h||h>1088)return OMX_ErrorUnsupportedSetting;
            OMX_PARAM_PORTDEFINITIONTYPE &d=editPortInfo(q->nPortIndex)->mDef;
            if(q->nBufferCountActual<d.nBufferCountMin||q->nBufferCountActual>32||
               q->nBufferSize>16777216)return OMX_ErrorBadParameter;
            if(q->nPortIndex==0){
                mWidth=w;mHeight=h;updatePortDefinitions();
            }
            if(q->nBufferSize<d.nBufferSize)q->nBufferSize=d.nBufferSize;
        }
        return SoftVideoDecoderOMXComponent::internalSetParameter(i,p);
    }
    void updatePortDefinitions(){
        SoftVideoDecoderOMXComponent::updatePortDefinitions();
        OMX_PARAM_PORTDEFINITIONTYPE &d=editPortInfo(1)->mDef;
        d.format.video.eColorFormat=(OMX_COLOR_FORMATTYPE)HAL_PIXEL_FORMAT_RGBX_8888;
        d.nBufferSize=mWidth*mHeight*4;
    }
    bool connectPlayer(){
        struct sockaddr_un a;
        socklen_t len=address(&a);
        fd=socket(AF_UNIX,SOCK_STREAM,0);
        if(fd<0)return false;
        timeval tv={3,0};
        setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof(tv));
        setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv));
        return !connect(fd,(struct sockaddr*)&a,len)&&peer_is(fd,0);
    }
    // Reject unsupported high-level HD streams before opening CMPB. On
    // MT5880, a 1080p Level 5 stream left the stock DTV RPC service blocked.
    bool supportedSps(const uint8_t *p,unsigned n){
        for(unsigned i=0;i+7<=n;++i){
            if(p[i]||p[i+1]||p[i+2]!=1||(p[i+3]&31)!=7)continue;
            unsigned profile=p[i+4],level=p[i+6];
            ALOGI("SPS profile=%u level=%u size=%ux%u",profile,level,mWidth,mHeight);
            bool highLevel=(mWidth>1280||mHeight>720)&&level>41;
#ifdef MT5880_HD
            if(highLevel || mWidth==1920){
                HdSps s;
                unsigned end=i+4;
                while(end+2<n&&(p[end]||p[end+1]||p[end+2]!=1))++end;
                if(end+2>=n)end=n;
                bool allow=s.inspect(p+i+4,end-i-4);
                if(!highLevel && !s.exceedsFhdBuffers())continue;
                ALOGI("HD SPS coded=%ux%u refs=%u dpb=%u rate=%u/(2*%u) allow=%d",
                      s.width,s.height,s.refs,s.dpb,s.scale,s.tick,allow);
                if(!allow||mWidth!=1920||mHeight<1080)return false;
            }
#else
            if(highLevel)return false;
#endif
        }
        return true;
    }
    bool submit(uint8_t *data,unsigned n,int64_t t){
        bool rebase=false;
        if(fd>=0&&renderer>0&&playing&&__atomic_load_n(&music,__ATOMIC_ACQUIRE)&&!waiting){
            // Media3 can drop preroll output buffers after a seek. The
            // independent video plane must not replay that whole GOP.
            int64_t skew=(renderer-start)/1000-videoMs;
            if(skew>550 && !aligned && t-start>2200000){
                for(unsigned i=0;i+4<=n;++i){
                    if(data[i]||data[i+1]||data[i+2]!=1||(data[i+3]&31)!=5)continue;
                    ALOGI("AV realign at IDR skew=%lld ms", (long long)skew);
                    stopMonitor();close(fd);fd=-1;needCsd=true;playing=false;
                    music=0;videoMs=0;aligned=true;rebase=true;
                    break;
                }
            }
        }
        if(fd<0){
            ALOGI("first sample ptsUs=%lld bytes=%u csd=%u", (long long)t,n,csdLen);
            if(!connectPlayer()){ALOGE("player connect failed");return false;}
            start=t;
            if(rebase)setHold(true);
            quit=0;tracking=!pthread_create(&monitor,NULL,trackMusic,this);
        }
        // Media3 adds a large renderer offset. Only CMPB needs a zero-based
        // clock. Preserve the exact timestamp for the client's output buffers.
        uint64_t delta=t>start?uint64_t(t)-uint64_t(start):0;
        if(delta>86400000000ULL||pending>=ARRAY_SIZE(times)){
            ALOGE("bad stream offset %llu us",(unsigned long long)delta);
            return false;
        }
        int64_t pts=delta;
        unsigned extra=needCsd?csdLen:0;
        uint32_t size=n+extra;
        ClockReply reply;
        if(size>AVC_LIMIT){ALOGE("access unit too large %u",size);return false;}
        pthread_mutex_lock(&io);
        bool bad=transfer(fd,&size,4,1)||transfer(fd,&pts,8,1)||
            transfer(fd,csd,extra,1)||transfer(fd,data,n,1);
        pthread_mutex_unlock(&io);
        if(bad||transfer(fd,&reply,sizeof(reply),0)){
            ALOGE("player I/O failed at %lld us",(long long)pts);
            return false;
        }
        if(reply.running&&!playing)ALOGI("VDEC ready at %lld us",(long long)pts);
        needCsd=false;playing=reply.running!=0;videoMs=reply.videoMs;
        unsigned j=pending++;
        while(j&&times[j-1]>t){times[j]=times[j-1];--j;}
        times[j]=t;
        return true;
    }
    bool plane(OMX_BUFFERHEADERTYPE *h){
        buffer_handle_t b=(buffer_handle_t)h->pBuffer;
        if(!surface||!b||b->numFds||b->numInts!=12||b->data[0]!=0x03141592)return false;
        unsigned geom=b->data[11];
        if((geom&16383)!=mWidth||((geom>>14)&16383)!=mHeight||
           (geom>>28)!=HAL_PIXEL_FORMAT_RGBX_8888)return false;
        // Each native buffer only needs the fixed key once.
        if(h->pOutputPortPrivate)return true;
        const hw_module_t *mod=NULL;
        if(hw_get_module(GRALLOC_HARDWARE_MODULE_ID,&mod))return false;
        const gralloc_module_t *gr=(const gralloc_module_t*)mod;
        void *mem=NULL;
        if(gr->lock(gr,b,GRALLOC_USAGE_SW_WRITE_OFTEN,0,0,mWidth,mHeight,&mem)||!mem)return false;
        uint32_t *pixels=(uint32_t*)mem;
        for(unsigned j=0;j<((mWidth+1)&~1u)*mHeight;++j)pixels[j]=0xffff4df7;
        if(gr->unlock(gr,b))return false;
        h->pOutputPortPrivate=this;
        return true;
    }
    void error(const char *why,OMX_ERRORTYPE code=OMX_ErrorHardware){
        stopMonitor();
        failed=true;
        if(fd>=0){close(fd);fd=-1;}
        ALOGE("%s errno=%d pending=%u",why,errno,pending);
        notify(OMX_EventError,code,0,NULL);
    }
    void onQueueFilled(OMX_U32 port){
        if(port==1 && sentCount){
            renderer=sent[0];
            memmove(sent,sent+1,--sentCount*sizeof(*sent));
            if(fd>=0 && waiting && renderer>=start-100000)setHold(false);
            if(fd>=0 && renderer>0 && renderer%1000000<105000)
                ALOGI("clock render=%lld hw=%u buffers=%u waiting=%d", (long long)((renderer-start)/1000),videoMs,sentCount,waiting);
        }
        List<BufferInfo*>& in=getPortQueue(0);
        List<BufferInfo*>& out=getPortQueue(1);
        while(!failed&&!sentEOS){
            // Keep the stock demuxer above its rebuffer threshold. Limit
            // the window by time rather than assuming a particular FPS.
            uint64_t lead=pending>1?uint64_t(times[pending-1])-uint64_t(times[0]):0;
            bool buffered=pending>=90 || (pending>8 && lead>=1100000);
            if((eos||(playing&&buffered))&&!out.empty()){
                // The TV video plane advances independently. Re-compositing
                // the identical key at 25 Hz starves the feeder on this board.
                // Keep the last PTS and refresh the mask at most every 100 ms.
                if(pending && !(eos&&pending==1) && haveKey &&
                   (times[0]<=lastKey || uint64_t(times[0])-uint64_t(lastKey)<100000)){
                    memmove(times,times+1,--pending*sizeof(*times));
                    continue;
                }
                BufferInfo *b=*out.begin();
                OMX_BUFFERHEADERTYPE *h=b->mHeader;
                h->nOffset=0;h->nFlags=0;h->nFilledLen=0;h->nTimeStamp=0;
                if(pending){
                    if(!plane(h)){error("OSD key buffer");return;}
                    if(sentCount<ARRAY_SIZE(sent))sent[sentCount++]=times[0];
                    haveKey=true;h->nTimeStamp=lastKey=times[0];h->nFilledLen=h->nAllocLen;
                    memmove(times,times+1,--pending*sizeof(*times));
                }else{h->nFlags=OMX_BUFFERFLAG_EOS;sentEOS=true;}
                out.erase(out.begin());b->mOwnedByUs=false;notifyFillBufferDone(h);
                continue;
            }
            if(eos||in.empty()||(playing&&(pending>=105||(pending>12&&lead>=1300000))))return;
            if(pending>=120){error("no player start");return;}
            BufferInfo *b=*in.begin();
            OMX_BUFFERHEADERTYPE *h=b->mHeader;
            if(!surface||h->nOffset>h->nAllocLen||h->nFilledLen>h->nAllocLen-h->nOffset){
                error("Surface required or invalid range");return;
            }
            uint8_t *data=h->pBuffer+h->nOffset;
            unsigned n=h->nFilledLen;
            if(h->nFlags&OMX_BUFFERFLAG_CODECCONFIG){
                if(n>sizeof(csd)-csdLen){error("CSD too large");return;}
                memcpy(csd+csdLen,data,n);csdLen+=n;needCsd=true;
            }else if(n){
                if((needCsd&&!supportedSps(csd,csdLen))||
                   ((needCsd||mWidth==1920||(h->nFlags&OMX_BUFFERFLAG_SYNCFRAME))&&!supportedSps(data,n))){
                    error("unsupported AVC SPS",OMX_ErrorUnsupportedSetting);return;
                }
                if(!submit(data,n,h->nTimeStamp)){error("VDEC submit");return;}
            }
            if(h->nFlags&OMX_BUFFERFLAG_EOS){
                stopMonitor();
                uint32_t zero=0;unsigned char ack=0;
                if(fd>=0&&(transfer(fd,&zero,4,1)||transfer(fd,&ack,1,0)||!ack)){
                    error("VDEC drain");return;
                }
                eos=true;
            }
            in.erase(in.begin());b->mOwnedByUs=false;notifyEmptyBufferDone(h);
        }
    }
public:
    Avc(const OMX_CALLBACKTYPE *c,void *a,OMX_COMPONENTTYPE **p):
      SoftVideoDecoderOMXComponent(NAME,ROLE,OMX_VIDEO_CodingAVC,levels,ARRAY_SIZE(levels),320,240,c,a,p),
      fd(-1),surface(false),start(0),csdLen(0),tracking(false){pthread_mutex_init(&io,NULL);resetStream();initPorts(6,AVC_LIMIT,3,"video/avc");}
    ~Avc(){resetStream();pthread_mutex_destroy(&io);}
};
class Plugin: public OMXPluginBase {
public:
    OMX_ERRORTYPE enumerateComponents(OMX_STRING p,size_t n,OMX_U32 i){
        if(i)return OMX_ErrorNoMore;
        if(n<sizeof(NAME))return OMX_ErrorBadParameter;
        memcpy(p,NAME,sizeof(NAME));return OMX_ErrorNone;
    }
    OMX_ERRORTYPE getRolesOfComponent(const char *name,Vector<String8>*roles){
        if(strcmp(name,NAME))return OMX_ErrorInvalidComponentName;
        roles->clear();roles->push(String8(ROLE));return OMX_ErrorNone;
    }
    OMX_ERRORTYPE makeComponentInstance(const char *name,const OMX_CALLBACKTYPE*c,OMX_PTR data,OMX_COMPONENTTYPE**p){
        if(strcmp(name,NAME))return OMX_ErrorInvalidComponentName;
        Avc *d=new Avc(c,data,p);d->incStrong(this);return OMX_ErrorNone;
    }
    OMX_ERRORTYPE destroyComponentInstance(OMX_COMPONENTTYPE*p){
        SoftOMXComponent *d=(SoftOMXComponent*)p->pComponentPrivate;
        d->prepareForDestruction();d->decStrong(this);return OMX_ErrorNone;
    }
};
}
extern "C" OMXPluginBase* createOMXPlugin(){return new Plugin;}
}

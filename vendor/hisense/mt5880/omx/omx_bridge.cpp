// Keep the MTK-specific buffer support, but query roles through the OMX core
// with an explicit bounded capacity. The ICS first query leaves its count undefined.
#include <media/hardware/OMXPluginBase.h>
#include <dlfcn.h>
#include <string.h>
#include <stdio.h>
using namespace android;
namespace {
typedef OMX_ERRORTYPE (*Query)(char*,OMX_U32*,OMX_U8**);
typedef OMXPluginBase* (*Create)();
class Bridge : public OMXPluginBase {
    OMXPluginBase* vendor;
    void *adapter,*core;
    Query query;
public:
    Bridge() : vendor(NULL),adapter(NULL),core(NULL),query(NULL) {
        adapter=dlopen("libmt5880_stagefright.so",RTLD_NOW);
        if (!adapter) return;
        Create create=(Create)dlsym(adapter,"_ZN7android15createOMXPluginEv");
        core=dlopen("libmtal_dynamic.so",RTLD_NOW);
        if (!core || !create) return;
        query=(Query)dlsym(core,"OMX_GetRolesOfComponent");
        if(query) vendor=create();
    }
    ~Bridge() {
        delete vendor;
        if(core) dlclose(core);
        if(adapter) dlclose(adapter);
    }
    OMX_ERRORTYPE makeComponentInstance(const char* n,const OMX_CALLBACKTYPE* c,
            OMX_PTR data,OMX_COMPONENTTYPE** p) {
        return vendor ? vendor->makeComponentInstance(n,c,data,p) : OMX_ErrorNotReady;
    }
    OMX_ERRORTYPE destroyComponentInstance(OMX_COMPONENTTYPE* p) {
        return vendor ? vendor->destroyComponentInstance(p) : OMX_ErrorNotReady;
    }
    OMX_ERRORTYPE enumerateComponents(OMX_STRING n,size_t sz,OMX_U32 i) {
        if (!n || sz<2) return OMX_ErrorBadParameter;
        return vendor ? vendor->enumerateComponents(n,sz,i) : OMX_ErrorNoMore;
    }
    OMX_ERRORTYPE getRolesOfComponent(const char* n,Vector<String8>* roles) {
        if(!n || !roles) return OMX_ErrorBadParameter;
        roles->clear();
        if(!vendor) return OMX_ErrorNotReady;
        // This particular MTAL only writes the count if the array is
        // non-null. Supply the full capacity on the first call.
        enum { limit=35 }; // total entries in the stock component table
        OMX_U8 bytes[limit][OMX_MAX_STRINGNAME_SIZE]={},*ptr[limit];
        for (OMX_U32 i=0;i<limit;i++) ptr[i]=bytes[i];
        OMX_U32 count=limit;
        OMX_ERRORTYPE rc=query(const_cast<char*>(n),&count,ptr);
        if(rc!=OMX_ErrorNone) return rc;
        if(!count || count>limit) return OMX_ErrorUndefined;
        for(OMX_U32 i=0;i<count;i++){
            if(!bytes[i][0] || !memchr(bytes[i],0,sizeof(bytes[i]))) return OMX_ErrorUndefined;
            roles->push(String8((const char*)bytes[i]));
        }
        return OMX_ErrorNone;
    }
};
}
extern "C" OMXPluginBase* createOMXPlugin() { return new Bridge; }

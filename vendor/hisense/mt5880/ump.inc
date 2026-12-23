// ARM32 MT5880. Keep the entire 60-byte vendor private_handle prefix.
// The EGLImage RGB mapper reads offset +52 even for UMP, unlike
// native_buffer_get_info. Each allocation here starts at byte zero.
// Window surfaces require exactly 12 ints. Pack w,h,format in the last
// fbdev-only word (bits 0..13,14..27,28..30). Keep fd and offset zero.
extern "C" {
int ump_open(void);
void ump_close(void);
void* ump_ref_drv_allocate(unsigned, unsigned);
unsigned ump_secure_id_get(void*);
unsigned ump_size_get(void*);
void* ump_handle_create_from_secure_id(unsigned);
void* ump_mapped_pointer_get(void*);
void ump_mapped_pointer_release(void*);
void ump_reference_release(void*);
int ump_cpu_msync_now(void*, unsigned, void*, int);
}
enum { UMAGIC, FLAGS, SIZE, BASE, LOCK_STATE, OWNER, PID, ID, HANDLE,
       FB_FD, BYTE_OFFSET, GEOMETRY, WORDS };
const int kUmpMagic = 0x03141592;
typedef char check_arm32[(sizeof(void*) == 4 && sizeof(native_handle_t)==12 &&
                          WORDS==12 && HANDLE==8 && BYTE_OFFSET==10) ? 1 : -1];

static int alignedStride(int width, int fmt) {
    // Preserve alignment in whole pixels, including RGB888.
    int unit = 8;
    if (pixelSize(fmt)==4) unit=2;
    if (pixelSize(fmt)==2) unit=4;
    return (width+unit-1)&-unit;
}
static void dropUmp(void* obj, void* base) {
    if (base) ump_mapped_pointer_release(obj);
    if (obj) ump_reference_release(obj);
    ump_close();
}
// Caller holds mutex. Never use another process's pointer, PID or lock state.
static int mapUmp(native_handle_t* n, bool create, unsigned constraints=0) {
    int* d=n->data;
    const unsigned geometry=d[GEOMETRY];
    const int w=geometry&0x3fff, h=(geometry>>14)&0x3fff, fmt=geometry>>28;
    if (d[UMAGIC]!=kUmpMagic || d[FLAGS]!=2 || d[FB_FD] || d[BYTE_OFFSET] ||
        !sizeOf(w,h,fmt))
        return -EINVAL;
    int stride=alignedStride(w,fmt);
    size_t bytes=(sizeOf(stride,h,fmt)+4095)&~4095u;
    if (!bytes || (!create && (d[SIZE]!=int(bytes) || d[ID]==-1)))
        return -EINVAL;
    if (*find(n)) return -EEXIST;
    d[BASE]=d[HANDLE]=d[PID]=d[OWNER]=d[LOCK_STATE]=0;
    if (ump_open()!=0) return -ENODEV;
    // UMP constraint bit 2 requests a CPU cached mapping for HWC targets.
    // The driver can fall back to uncached. msync checks the actual mapping.
    void* obj=create ? ump_ref_drv_allocate(bytes,constraints) :
                       ump_handle_create_from_secure_id((unsigned)d[ID]);
    if (!obj) { ump_close(); return -ENOMEM; }
    unsigned id=ump_secure_id_get(obj);
    if (id==~0u || (!create && id!=(unsigned)d[ID]) || ump_size_get(obj)!=bytes) {
        dropUmp(obj,NULL);
        return -EINVAL;
    }
    void* base=ump_mapped_pointer_get(obj);
    if (!base || base==MAP_FAILED) { dropUmp(obj,NULL); return -EIO; }
    Mapping* m=(Mapping*)calloc(1,sizeof(*m));
    if (!m) { dropUmp(obj,base); return -ENOMEM; }
    m->key=n; m->base=base; m->ump=obj; m->bytes=bytes;
    m->width=w; m->height=h; m->format=fmt; m->stride=stride;
    m->next=buffers; buffers=m;
    d[SIZE]=bytes; d[BASE]=(int)base; d[PID]=getpid();
    d[ID]=id; d[HANDLE]=(int)obj; d[LOCK_STATE]=0x40000000;
    return 0;
}
static int newUmp(int w,int h,int fmt,int usage,buffer_handle_t* handle,int* stride) {
    native_handle_t* n=native_handle_create(0,WORDS);
    if (!n) return -ENOMEM;
    int* d=n->data;
    memset(d,0,sizeof(int)*WORDS);
    d[UMAGIC]=kUmpMagic; d[FLAGS]=2;
    d[GEOMETRY]=w | (h<<14) | (fmt<<28);
    Guard g;
    int err=mapUmp(n,true,(usage & GRALLOC_USAGE_HW_FB) ? 4u : 0u);
    if (err) { native_handle_delete(n); return err; }
    *handle=n;
    *stride=alignedStride(w,fmt);
    return 0;
}

// This libUMP uses operation 1 for clean + invalidate. Run before reading
// completed GPU work and after software access. Uncached mappings are no-ops.
static void syncUmp(Mapping* m) {
    if (m->ump) ump_cpu_msync_now(m->ump,1,m->base,m->bytes);
}

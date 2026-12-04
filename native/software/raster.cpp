// Standalone CPU raster core. Screen-space triangles; larger Z is nearer.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <functional>
#if defined(_M_X64) || defined(__x86_64__)
#include <immintrin.h>
#define WCW_SSE 1
#endif
#ifdef _WIN32
#define API extern "C" __declspec(dllexport)
#else
#define API extern "C" __attribute__((visibility("default")))
#endif
#ifdef WCW_SSE
#ifdef _MSC_VER
#include <intrin.h>
#define WCW_AVX_TARGET __declspec(noinline)
#else
#define WCW_AVX_TARGET __attribute__((target("avx2"),noinline))
#endif
static bool avx2_supported() {
#ifdef _MSC_VER
    int regs[4]; __cpuid(regs,0);
    if(regs[0]<7)return false;
    __cpuid(regs,1);
    if((regs[2]&((1<<27)|(1<<28)))!=((1<<27)|(1<<28)))return false;
    if((_xgetbv(0)&6)!=6)return false;
    __cpuidex(regs,7,0);
    return (regs[1]&(1<<5))!=0;
#else
    return __builtin_cpu_supports("avx2");
#endif
}
static WCW_AVX_TARGET int coverage8(int x,float cx,float ux,float vx,float ur,float vr,
    float az,float bz,float cz,const float* depth,float* zs,
    float au,float bu,float cu,float av,float bv,float cv,bool textured,float* sus,float* svs) {
    __m256 dx=_mm256_sub_ps(_mm256_add_ps(_mm256_setr_ps(float(x),float(x+1),float(x+2),float(x+3),float(x+4),float(x+5),float(x+6),float(x+7)),_mm256_set1_ps(.5f)),_mm256_set1_ps(cx));
    __m256 u=_mm256_add_ps(_mm256_mul_ps(_mm256_set1_ps(ux),dx),_mm256_set1_ps(ur));
    __m256 v=_mm256_add_ps(_mm256_mul_ps(_mm256_set1_ps(vx),dx),_mm256_set1_ps(vr));
    __m256 t=_mm256_sub_ps(_mm256_sub_ps(_mm256_set1_ps(1.f),u),v);
    __m256 eps=_mm256_set1_ps(-1e-8f);
    __m256 mask=_mm256_and_ps(_mm256_and_ps(_mm256_cmp_ps(u,eps,_CMP_GE_OQ),_mm256_cmp_ps(v,eps,_CMP_GE_OQ)),_mm256_cmp_ps(t,eps,_CMP_GE_OQ));
    __m256 z=_mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(u,_mm256_set1_ps(az)),_mm256_mul_ps(v,_mm256_set1_ps(bz))),_mm256_mul_ps(t,_mm256_set1_ps(cz)));
    int bits=_mm256_movemask_ps(_mm256_and_ps(mask,_mm256_cmp_ps(z,_mm256_loadu_ps(depth),_CMP_GT_OQ)));
    if(bits)_mm256_storeu_ps(zs,z);
    if(bits&&textured){
        __m256 su=_mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(u,_mm256_set1_ps(au)),_mm256_mul_ps(v,_mm256_set1_ps(bu))),_mm256_mul_ps(t,_mm256_set1_ps(cu)));
        __m256 sv=_mm256_sub_ps(_mm256_sub_ps(_mm256_sub_ps(_mm256_set1_ps(1.f),_mm256_mul_ps(u,_mm256_set1_ps(av))),_mm256_mul_ps(v,_mm256_set1_ps(bv))),_mm256_mul_ps(t,_mm256_set1_ps(cv)));
        _mm256_storeu_ps(sus,su);_mm256_storeu_ps(svs,sv);
    }
    _mm256_zeroupper();
    return bits;
}
// Only active, validated texel offsets participate in the gather.
static WCW_AVX_TARGET void gather8(const uint8_t* texture,const int* offsets,int bits,uint32_t* pixels){
    __m256i indices=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(offsets));
    __m256i mask=_mm256_setr_epi32(-(!!(bits&1)),-(!!(bits&2)),-(!!(bits&4)),-(!!(bits&8)),-(!!(bits&16)),-(!!(bits&32)),-(!!(bits&64)),-(!!(bits&128)));
    __m256i result=_mm256_mask_i32gather_epi32(_mm256_setzero_si256(),reinterpret_cast<const int*>(texture),indices,mask,4);
    _mm256_storeu_si256(reinterpret_cast<__m256i*>(pixels),result);
    _mm256_zeroupper();
}
// Store only fully opaque, depth-tested lanes. Partial alpha stays scalar.
static WCW_AVX_TARGET int storeOpaque8(uint8_t* rgba,float* depth,int32_t* picking,const uint32_t* pixels,const float* zs,int bits,int face){
    __m256i colors=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(pixels));
    __m256i active=_mm256_setr_epi32(-(!!(bits&1)),-(!!(bits&2)),-(!!(bits&4)),-(!!(bits&8)),-(!!(bits&16)),-(!!(bits&32)),-(!!(bits&64)),-(!!(bits&128)));
    __m256i opaque=_mm256_and_si256(active,_mm256_cmpeq_epi32(_mm256_srli_epi32(colors,24),_mm256_set1_epi32(255)));
    int done=_mm256_movemask_ps(_mm256_castsi256_ps(opaque));
    if(done==255){
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(rgba),colors);
        _mm256_storeu_ps(depth,_mm256_loadu_ps(zs));
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(picking),_mm256_set1_epi32(face));
    }else if(done){
        _mm256_maskstore_epi32(reinterpret_cast<int*>(rgba),opaque,colors);
        _mm256_maskstore_ps(depth,opaque,_mm256_loadu_ps(zs));
        _mm256_maskstore_epi32(picking,opaque,_mm256_set1_epi32(face));
    }
    _mm256_zeroupper();
    return done;
}
#endif
API int wcw_raster_capabilities() {
#ifdef WCW_SSE
    static const int caps=3|(avx2_supported()?4:0);
    return caps;
#else
    return 1;
#endif
}
static std::atomic<int> requested_mode{0};
API int wcw_raster_set_mode(int mode) {
    if(mode!=0&&mode!=1&&mode!=2&&mode!=4)return -1;
    if(mode&&!(wcw_raster_capabilities()&mode))return -1;
    requested_mode.store(mode);
    return 0;
}
API int wcw_raster_get_mode() {
    int mode=requested_mode.load(),caps=wcw_raster_capabilities();
    return mode?mode:((caps&4)?4:((caps&2)?2:1));
}
struct Vertex { float x,y,z,u,v; };
struct Triangle {
    Vertex a,b,c;
    const uint8_t* texture;
    int tw,th,face,wrap;
};
// Explicit shutdown is required before unloading the DLL.
class WorkerPool {
    std::mutex mutex;
    std::condition_variable wake,done;
    std::vector<std::thread> threads;
    std::function<void()> job;
    unsigned generation=0;
    int pending=0,active=0;
    bool stopping=false;
public:
    void execute(int workers,const std::function<void()>& task) {
        std::unique_lock<std::mutex> lock(mutex);
        try {
            while(int(threads.size())<workers-1) {
                int index=int(threads.size());
                unsigned initial=generation;
                threads.emplace_back([this,index,initial] {
                    std::unique_lock<std::mutex> guard(mutex);
                    unsigned seen=initial;
                    for(;;) {
                        wake.wait(guard,[&]{return stopping||generation!=seen;});
                        if(stopping)return;
                        seen=generation;
                        if(index>=active)continue;
                        guard.unlock();
                        job();
                        guard.lock();
                        if(--pending==0)done.notify_one();
                    }
                });
            }
        } catch(...) {}
        active=std::min(workers-1,int(threads.size()));
        pending=active;
        job=task;
        ++generation;
        wake.notify_all();
        lock.unlock();
        task();
        lock.lock();
        done.wait(lock,[&]{return pending==0;});
        job={};
    }
    void shutdown() {
        {std::lock_guard<std::mutex> lock(mutex);stopping=true;}
        wake.notify_all();
        for(auto& t:threads)t.join();
        threads.clear();
        stopping=false;
    }
};
static std::mutex* call_mutex=new std::mutex;
static WorkerPool* pool=new WorkerPool;
API void wcw_raster_shutdown() {
    std::lock_guard<std::mutex> lock(*call_mutex);
    pool->shutdown();
}
API int wcw_raster(int w,int h,uint8_t* rgba,float* depth,int32_t* picking,
                   const Triangle* tris,int count,int workers) {
    if(w<=0||h<=0||w>8192||h>8192||count<0||!rgba||!depth||!picking||(!tris&&count)) return -1;
    const int simd=wcw_raster_get_mode();
    const unsigned hw=std::max(1u,std::thread::hardware_concurrency());
    const int requestedWorkers=std::clamp(workers>0?workers:int(hw),1,64);
    // Resolution-based starting point, constrained by available parallel work.
    // This is a heuristic, not a measured hardware-specific optimum.
    const int64_t area=int64_t(w)*h;
    int tile=area<=640*480?16:area<=1920*1080?32:area<=4096LL*2160?64:128;
    if(count>4096&&tile<128)tile*=2;
    while(tile>16&&int64_t((w+tile-1)/tile)*((h+tile-1)/tile)<requestedWorkers*8LL)tile/=2;
    const int nx=(w+tile-1)/tile,ny=(h+tile-1)/tile;
    struct Prepared {
        int left=0,right=0,top=0,bottom=0;
        float ux=0,uy=0,vx=0,vy=0;
    };
    std::vector<Prepared> prepared;
    try { prepared.resize(count); } catch(...) { return -2; }
    for(int i=0;i<count;++i) {
        const auto& q=tris[i];const auto& a=q.a;const auto& b=q.b;const auto& c=q.c;
        if(!std::isfinite(a.x)||!std::isfinite(a.y)||!std::isfinite(b.x)||!std::isfinite(b.y)||!std::isfinite(c.x)||!std::isfinite(c.y))continue;
        float den=(b.y-c.y)*(a.x-c.x)+(c.x-b.x)*(a.y-c.y);
        if(!std::isfinite(den)||std::abs(den)<1e-8f)continue;
        auto& p=prepared[i];
        p.left=int(std::floor(std::clamp(std::min({a.x,b.x,c.x}),0.f,float(w))));
        p.right=int(std::ceil(std::clamp(std::max({a.x,b.x,c.x}),0.f,float(w))));
        p.top=int(std::floor(std::clamp(std::min({a.y,b.y,c.y}),0.f,float(h))));
        p.bottom=int(std::ceil(std::clamp(std::max({a.y,b.y,c.y}),0.f,float(h))));
        float inv=1.f/den;
        p.ux=(b.y-c.y)*inv;p.uy=(c.x-b.x)*inv;
        p.vx=(c.y-a.y)*inv;p.vy=(a.x-c.x)*inv;
    }
    // Preserve original triangle order within each tile for depth ties and alpha blending.
    std::vector<size_t> offsets;
    std::vector<int> references;
    bool indexed=false;
    try {
        const size_t tiles=size_t(nx)*ny;
        offsets.assign(tiles+1,0);
        constexpr size_t max_references=8*1024*1024;
        size_t total=0;
        indexed=true;
        auto visit=[&](const Prepared& p,auto&& fn){
            if(p.left>=p.right||p.top>=p.bottom)return;
            for(int ty=p.top/tile;ty<=(p.bottom-1)/tile;++ty)
                for(int tx=p.left/tile;tx<=(p.right-1)/tile;++tx)
                    fn(size_t(ty)*nx+tx);
        };
        for(int i=0;i<count;++i){
            const auto& p=prepared[i];
            if(p.left>=p.right||p.top>=p.bottom)continue;
            size_t n=size_t((p.right-1)/tile-p.left/tile+1)*size_t((p.bottom-1)/tile-p.top/tile+1);
            if(n>max_references-total){indexed=false;break;}
            total+=n;
            visit(p,[&](size_t id){++offsets[id+1];});
        }
        if(indexed){
            for(size_t i=1;i<offsets.size();++i)offsets[i]+=offsets[i-1];
            references.resize(total);
            auto cursor=offsets;
            for(int i=0;i<count;++i)
                visit(prepared[i],[&](size_t id){references[cursor[id]++]=i;});
        }
    } catch(...) {indexed=false;}
    if(!indexed){std::vector<size_t>().swap(offsets);std::vector<int>().swap(references);}
    // Compact the work queue without changing the triangle order inside tiles.
    std::vector<int> activeTiles;
    bool compact=false;
    if(indexed){
        try{
            activeTiles.reserve(nx*ny);
            for(int id=0;id<nx*ny;++id)
                if(offsets[id]!=offsets[id+1])activeTiles.push_back(id);
            compact=true;
        }catch(...){activeTiles.clear();}
    }
    const int jobs=compact?int(activeTiles.size()):nx*ny;
    if(!jobs)return 0;
    const int activeWorkers=std::min(requestedWorkers,jobs);
    // Small batches reduce atomic contention while retaining dynamic balancing.
    const int batch=std::clamp(jobs/(activeWorkers*32),1,8);
    std::atomic<int> next{0};
    auto run=[&] {
        for(;;) {
            const int firstJob=next.fetch_add(batch,std::memory_order_relaxed);
            if(firstJob>=jobs)break;
            for(int job=firstJob;job<std::min(jobs,firstJob+batch);++job){
            const int id=compact?activeTiles[job]:job;
            int x0=(id%nx)*tile,y0=(id/nx)*tile;
            int x1=std::min(w,x0+tile),y1=std::min(h,y0+tile);
            const size_t first=indexed?offsets[id]:0;
            const int candidates=indexed?int(offsets[id+1]-first):count;
            for(int candidate=0;candidate<candidates;++candidate) {
                const int i=indexed?references[first+candidate]:candidate;
                const auto& q=tris[i];const auto& a=q.a;const auto& b=q.b;const auto& c=q.c;
                const auto& p=prepared[i];
                int left=std::max(x0,p.left),right=std::min(x1,p.right);
                int top=std::max(y0,p.top),bottom=std::min(y1,p.bottom);
                if(left>=right||top>=bottom)continue;
                const bool textured=q.texture&&q.tw>0&&q.th>0&&q.tw<=8192&&q.th<=8192;
                for(int y=top;y<bottom;++y) {
                    float ur=p.uy*(y+.5f-c.y),vr=p.vy*(y+.5f-c.y);
                    auto coord=[&](float f,int n){
                        f=q.wrap?f-std::floor(f):std::clamp(f,0.f,1.f);
                        return std::min(n-1,int(f*n));
                    };
                    auto shade=[&](int x,float su,float sv,float z,const uint8_t* sampled=nullptr) {
                    int p=y*w+x;
                    if(!std::isfinite(z)||z<=depth[p]) return;
                    const uint8_t fallback[4]={133,151,168,255};
                    const uint8_t* src=fallback;
                    if(sampled)src=sampled;
                    else if(textured) {
                        if(!std::isfinite(su)||!std::isfinite(sv)) return;
                        src=q.texture+4*(coord(sv,q.th)*q.tw+coord(su,q.tw));
                    }
                    if(!src[3]) return;
                    auto* dst=rgba+4*p;
                    const unsigned alpha=src[3];
                    if(alpha==255){
                        dst[0]=src[0];dst[1]=src[1];dst[2]=src[2];
                    }else{
                        const unsigned inverse=255-alpha;
                        for(int k=0;k<3;++k)dst[k]=uint8_t((src[k]*alpha+dst[k]*inverse+127)/255);
                    }
                    dst[3]=255;depth[p]=z;picking[p]=q.face;
                    };
                    int x=left;
#ifdef WCW_SSE
                    if(simd==4)for(;x+8<=right;x+=8) {
                        float zs[8],sus[8]{},svs[8]{};
                        int bits=coverage8(x,c.x,p.ux,p.vx,ur,vr,a.z,b.z,c.z,depth+y*w+x,zs,a.u,b.u,c.u,a.v,b.v,c.v,textured,sus,svs);
                        if(textured&&bits){
                            int offsets[8]{};
                            for(int lane=0;lane<8;++lane)if(bits&(1<<lane)){
                                if(!std::isfinite(sus[lane])||!std::isfinite(svs[lane])||!std::isfinite(zs[lane])){bits&=~(1<<lane);continue;}
                                offsets[lane]=coord(svs[lane],q.th)*q.tw+coord(sus[lane],q.tw);
                            }
                            // Sparse coverage is cheaper with ordinary scalar loads.
                            if(bits&&(bits&(bits-1))){
                                uint32_t pixels[8]{};
                                gather8(q.texture,offsets,bits,pixels);
                                const int base=y*w+x;
                                bits&=~storeOpaque8(rgba+4*base,depth+base,picking+base,pixels,zs,bits,q.face);
                                for(int lane=0;lane<8;++lane)if(bits&(1<<lane)){
                                    uint8_t texel[4];std::memcpy(texel,&pixels[lane],4);
                                    shade(x+lane,sus[lane],svs[lane],zs[lane],texel);
                                }
                                continue;
                            }
                        }
                        for(int lane=0;lane<8;++lane)if(bits&(1<<lane))shade(x+lane,sus[lane],svs[lane],zs[lane]);
                    }
                    if(simd!=1)for(;x+4<=right;x+=4) {
                        __m128 dx=_mm_sub_ps(_mm_add_ps(_mm_setr_ps(float(x),float(x+1),float(x+2),float(x+3)),_mm_set1_ps(.5f)),_mm_set1_ps(c.x));
                        __m128 u=_mm_add_ps(_mm_mul_ps(_mm_set1_ps(p.ux),dx),_mm_set1_ps(ur));
                        __m128 v=_mm_add_ps(_mm_mul_ps(_mm_set1_ps(p.vx),dx),_mm_set1_ps(vr));
                        __m128 t=_mm_sub_ps(_mm_sub_ps(_mm_set1_ps(1.f),u),v);
                        __m128 eps=_mm_set1_ps(-1e-8f);
                        __m128 mask=_mm_and_ps(_mm_and_ps(_mm_cmpge_ps(u,eps),_mm_cmpge_ps(v,eps)),_mm_cmpge_ps(t,eps));
                        __m128 z=_mm_add_ps(_mm_add_ps(_mm_mul_ps(u,_mm_set1_ps(a.z)),_mm_mul_ps(v,_mm_set1_ps(b.z))),_mm_mul_ps(t,_mm_set1_ps(c.z)));
                        int bits=_mm_movemask_ps(_mm_and_ps(mask,_mm_cmpgt_ps(z,_mm_loadu_ps(depth+y*w+x))));
                        if(!bits)continue;
                        float sus[4]{},svs[4]{},zs[4];
                        _mm_storeu_ps(zs,z);
                        if(textured){
                            __m128 su=_mm_add_ps(_mm_add_ps(_mm_mul_ps(u,_mm_set1_ps(a.u)),_mm_mul_ps(v,_mm_set1_ps(b.u))),_mm_mul_ps(t,_mm_set1_ps(c.u)));
                            __m128 sv=_mm_sub_ps(_mm_sub_ps(_mm_sub_ps(_mm_set1_ps(1.f),_mm_mul_ps(u,_mm_set1_ps(a.v))),_mm_mul_ps(v,_mm_set1_ps(b.v))),_mm_mul_ps(t,_mm_set1_ps(c.v)));
                            _mm_storeu_ps(sus,su);_mm_storeu_ps(svs,sv);
                        }
                        for(int lane=0;lane<4;++lane)if(bits&(1<<lane))shade(x+lane,sus[lane],svs[lane],zs[lane]);
                    }
#endif
                    for(;x<right;++x) {
                        float u=p.ux*(x+.5f-c.x)+ur,v=p.vx*(x+.5f-c.x)+vr,t=1-u-v;
                        if(u< -1e-8f||v< -1e-8f||t< -1e-8f)continue;
                        shade(x,textured?u*a.u+v*b.u+t*c.u:0.f,textured?1-u*a.v-v*b.v-t*c.v:0.f,u*a.z+v*b.z+t*c.z);
                    }
                }
            }
        }
        }
    };
    std::lock_guard<std::mutex> lock(*call_mutex);
    if(activeWorkers==1)run();else pool->execute(activeWorkers,run);
    return 0;
}

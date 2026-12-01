// Standalone CPU raster core. Screen-space triangles; larger Z is nearer.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <thread>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <functional>
#ifdef _WIN32
#define API extern "C" __declspec(dllexport)
#else
#define API extern "C" __attribute__((visibility("default")))
#endif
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
    constexpr int tile=32;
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
    std::vector<std::vector<int>> bins;
    bool indexed=false;
    try {
        bins.resize(nx*ny);
        size_t references=0;
        constexpr size_t max_references=8*1024*1024;
        indexed=true;
        for(int i=0;i<count;++i) {
            const auto& p=prepared[i];
            if(p.left>=p.right||p.top>=p.bottom)continue;
            int tx0=p.left/tile,tx1=(p.right-1)/tile;
            int ty0=p.top/tile,ty1=(p.bottom-1)/tile;
            references+=size_t(tx1-tx0+1)*size_t(ty1-ty0+1);
            if(references>max_references){indexed=false;break;}
            for(int ty=ty0;ty<=ty1;++ty)
                for(int tx=tx0;tx<=tx1;++tx)
                    bins[ty*nx+tx].push_back(i);
        }
    } catch(...) {indexed=false;}
    if(!indexed)bins.clear();
    std::atomic<int> next{0};
    auto run=[&] {
        for(;;) {
            int id=next.fetch_add(1,std::memory_order_relaxed);
            if(id>=nx*ny) break;
            int x0=(id%nx)*tile,y0=(id/nx)*tile;
            int x1=std::min(w,x0+tile),y1=std::min(h,y0+tile);
            const int candidates=indexed?int(bins[id].size()):count;
            for(int candidate=0;candidate<candidates;++candidate) {
                const int i=indexed?bins[id][candidate]:candidate;
                const auto& q=tris[i];const auto& a=q.a;const auto& b=q.b;const auto& c=q.c;
                const auto& p=prepared[i];
                int left=std::max(x0,p.left),right=std::min(x1,p.right);
                int top=std::max(y0,p.top),bottom=std::min(y1,p.bottom);
                if(left>=right||top>=bottom)continue;
                for(int y=top;y<bottom;++y) {
                    float ur=p.uy*(y+.5f-c.y),vr=p.vy*(y+.5f-c.y);
                    for(int x=left;x<right;++x) {
                    float u=p.ux*(x+.5f-c.x)+ur;
                    float v=p.vx*(x+.5f-c.x)+vr;
                    float t=1-u-v;
                    if(u< -1e-8f||v< -1e-8f||t< -1e-8f) continue;
                    float z=u*a.z+v*b.z+t*c.z;
                    int p=y*w+x;
                    if(!std::isfinite(z)||z<=depth[p]) continue;
                    const uint8_t fallback[4]={133,151,168,255};
                    const uint8_t* src=fallback;
                    if(q.texture&&q.tw>0&&q.th>0&&q.tw<=8192&&q.th<=8192) {
                        float su=u*a.u+v*b.u+t*c.u,sv=1-u*a.v-v*b.v-t*c.v;
                        if(!std::isfinite(su)||!std::isfinite(sv)) continue;
                        auto coord=[&](float f,int n){
                            f=q.wrap?f-std::floor(f):std::clamp(f,0.f,1.f);
                            return std::min(n-1,int(f*n));
                        };
                        src=q.texture+4*(coord(sv,q.th)*q.tw+coord(su,q.tw));
                    }
                    if(!src[3]) continue;
                    auto* dst=rgba+4*p;
                    for(int k=0;k<3;++k) dst[k]=uint8_t((src[k]*src[3]+dst[k]*(255-src[3])+127)/255);
                    dst[3]=255;depth[p]=z;picking[p]=q.face;
                    }
                }
            }
        }
    };
    unsigned hw=std::max(1u,std::thread::hardware_concurrency());
    workers=std::clamp(workers>0?workers:int(hw),1,std::min(64,nx*ny));
    std::lock_guard<std::mutex> lock(*call_mutex);
    pool->execute(workers,run);
    return 0;
}

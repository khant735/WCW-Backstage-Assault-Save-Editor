// Standalone CPU raster core. Screen-space triangles; larger Z is nearer.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <thread>
#include <vector>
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
API int wcw_raster(int w,int h,uint8_t* rgba,float* depth,int32_t* picking,
                   const Triangle* tris,int count,int workers) {
    if(w<=0||h<=0||w>8192||h>8192||count<0||!rgba||!depth||!picking||(!tris&&count)) return -1;
    constexpr int tile=32;
    const int nx=(w+tile-1)/tile,ny=(h+tile-1)/tile;
    std::atomic<int> next{0};
    auto run=[&] {
        for(;;) {
            int id=next.fetch_add(1,std::memory_order_relaxed);
            if(id>=nx*ny) break;
            int x0=(id%nx)*tile,y0=(id/nx)*tile;
            int x1=std::min(w,x0+tile),y1=std::min(h,y0+tile);
            for(int i=0;i<count;++i) {
                const auto& q=tris[i];const auto& a=q.a;const auto& b=q.b;const auto& c=q.c;
                if(std::max({a.x,b.x,c.x})<x0||std::min({a.x,b.x,c.x})>=x1||
                   std::max({a.y,b.y,c.y})<y0||std::min({a.y,b.y,c.y})>=y1) continue;
                float den=(b.y-c.y)*(a.x-c.x)+(c.x-b.x)*(a.y-c.y);
                if(!std::isfinite(den)||std::abs(den)<1e-8f) continue;
                for(int y=y0;y<y1;++y) for(int x=x0;x<x1;++x) {
                    float u=((b.y-c.y)*(x+.5f-c.x)+(c.x-b.x)*(y+.5f-c.y))/den;
                    float v=((c.y-a.y)*(x+.5f-c.x)+(a.x-c.x)*(y+.5f-c.y))/den;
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
    };
    unsigned hw=std::max(1u,std::thread::hardware_concurrency());
    workers=std::clamp(workers>0?workers:int(hw),1,std::min(64,nx*ny));
    std::vector<std::thread> pool;
    try { for(int i=1;i<workers;++i) pool.emplace_back(run); }
    catch(...) { /* existing workers and caller finish remaining tiles */ }
    run();
    for(auto& thread:pool) thread.join();
    return 0;
}

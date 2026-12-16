#include "save_icon_preferences.hpp"
#include <iostream>
#ifdef _WIN32
#include <string>
#endif
#define CHECK(x) do { if(!(x)){std::cerr<<"Failed line "<<__LINE__<<"\n";return 1;} } while(false)
int main() {
    using namespace wcw;
    using F=TextureFilter;
    constexpr Pixel white{255,255,255,255};
    CHECK(save_icon_filter_preference(0)==F::Nearest);
    CHECK(save_icon_filter_preference(1)==F::Bilinear);
    CHECK(save_icon_filter_preference(2)==F::Bicubic);
    CHECK(save_icon_filter_preference(3)==F::Nearest);
    CHECK(save_icon_filter_preference(0xffffffffu)==F::Nearest);

    Save save{};
    save[2]=0x13;
    // PS1 CLUT: transparent, red, green, blue, white.
    save[98]=0x1f;save[100]=0xe0;save[101]=3;
    save[102]=0;save[103]=0x7c;save[104]=0xff;save[105]=0x7f;
    for(unsigned f=0;f<3;++f)for(unsigned y=0;y<16;++y)for(unsigned x=0;x<16;x+=2) {
        auto a=(x+y+f)%5,b=(x+1+y+f)%5;
        save[128+128*f+8*y+x/2]=static_cast<std::uint8_t>(a|(b<<4));
    }
    const Save original=save;
    const auto frames=save_icons(save);
    CHECK(frames.size()==3);
    const auto rgb=[](Pixel p){return p[3]?(std::uint32_t(p[0])<<16)|(std::uint32_t(p[1])<<8)|p[2]:0xffffffu;};
    std::vector<std::uint32_t> previous;
    for(auto& frame:frames) {
        const auto pixels=frame.pixels;
        auto nearest=render_save_icon(frame,128,128,F::Nearest,white);
        auto bilinear=render_save_icon(frame,128,128,F::Bilinear,white);
        auto bicubic=render_save_icon(frame,128,128,F::Bicubic,white);
        CHECK(nearest.size()==128*128&&bilinear.size()==nearest.size()&&bicubic.size()==nearest.size());
        CHECK(nearest!=bilinear&&nearest!=bicubic&&bilinear!=bicubic);
        CHECK(nearest!=previous);previous=nearest;
        for(unsigned y=0;y<128;++y)for(unsigned x=0;x<128;++x)
            CHECK(nearest[y*128+x]==rgb(frame.pixels[(y/8)*16+x/8]));
        for(auto mode:{F::Nearest,F::Bilinear,F::Bicubic}) {
            const auto native=render_save_icon(frame,16,16,mode,white);
            for(unsigned i=0;i<256;++i)CHECK(native[i]==rgb(frame.pixels[i]));
            CHECK(render_save_icon(frame,64,64,mode,white).size()==4096);
        }
        CHECK(frame.pixels==pixels);
    }
    CHECK(save==original);
    Save one=save;one[2]=0x11;CHECK(save_icons(one).size()==1);
    one[2]=0x12;CHECK(save_icons(one).size()==2);
    one[2]=0;CHECK(save_icons(one).empty());

    Image edge{16,16,std::vector<Pixel>(256,{0,0,0,255})};
    for(unsigned y=0;y<16;++y)for(unsigned x=8;x<16;++x)edge.pixels[y*16+x]=white;
    auto n=render_save_icon(edge,32,32,F::Nearest,white);
    auto b=render_save_icon(edge,32,32,F::Bilinear,white);
    auto c=render_save_icon(edge,32,32,F::Bicubic,white);
    CHECK(n[15]==0&&n[16]==0xffffff);
    CHECK(b[15]==0x404040&&b[16]==0xbfbfbf);
    CHECK(c[15]==0x343434&&c[16]==0xcbcbcb); // Catmull-Rom at 0.25, 0.75
    Image transparent{16,16,std::vector<Pixel>(256,{255,0,0,0})};
    for(auto mode:{F::Nearest,F::Bilinear,F::Bicubic}) {
        auto out=render_save_icon(transparent,128,128,mode,{23,45,67,255});
        CHECK(std::all_of(out.begin(),out.end(),[](auto p){return p==0x172d43;}));
    }
    try{render_save_icon(edge,0,128,F::Nearest,white);return 2;}catch(const std::invalid_argument&){}
#ifdef _WIN32
    // Isolated temporary preference key; never modify the application key.
    auto key=L"Software\\WCWSaveEditorIconTest-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
    struct Cleanup { std::wstring key; ~Cleanup(){RegDeleteKeyW(HKEY_CURRENT_USER,key.c_str());} } cleanup{key};
    CHECK(load_save_icon_filter(key.c_str())==F::Nearest);
    for(auto mode:{F::Bicubic,F::Bilinear,F::Nearest}) {
        CHECK(store_save_icon_filter(mode,key.c_str()));
        CHECK(load_save_icon_filter(key.c_str())==mode);
    }
    HKEY raw{};CHECK(RegOpenKeyExW(HKEY_CURRENT_USER,key.c_str(),0,KEY_SET_VALUE,&raw)==ERROR_SUCCESS);
    DWORD invalid=42;
    auto written=RegSetValueExW(raw,save_icon_preferences_value,0,REG_DWORD,
        reinterpret_cast<const BYTE*>(&invalid),sizeof(invalid));RegCloseKey(raw);
    CHECK(written==ERROR_SUCCESS&&load_save_icon_filter(key.c_str())==F::Nearest);
#endif
    std::cout<<"Save icon filters, exact nearest scaling, all frame counts, transparency, preferences and byte preservation passed\n";
}

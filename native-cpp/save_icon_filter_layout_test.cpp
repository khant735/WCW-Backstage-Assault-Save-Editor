#include "save_icon_filter_layout.hpp"
#include <array>
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed line "<<__LINE__<<"\n";return 1;}}while(false)
int main(){
    using L=wcw::IconFilterLayout;
    // Group box intentionally contains its radio buttons; other regions
    // must not intersect before or after Windows' display scaling.
    constexpr std::array boxes{L::preview,L::group,L::resolution,L::explanation,L::apply,L::cancel};
    for(int dpi:{100,125,150,175,200,250,300}) {
        for(int fit:{100,85,65}) {
            const int combined=(dpi*fit+50)/100;
            for(std::size_t i=0;i<boxes.size();++i) {
                auto a=L::scaled(boxes[i],combined);
                CHECK(a.x>=0&&a.y>=0&&a.w>0&&a.h>0);
                CHECK(a.x+a.w<=L::px(L::width,combined)&&a.y+a.h<=L::px(L::height,combined));
                for(std::size_t j=i+1;j<boxes.size();++j)
                    CHECK(!wcw::icon_filter_overlap(a,L::scaled(boxes[j],combined)));
            }
            for(int i=0;i<3;++i){
                auto r=L::scaled(L::radio(i),combined),g=L::scaled(L::group,combined);
                CHECK(r.x>=g.x&&r.y>=g.y&&r.x+r.w<=g.x+g.w&&r.y+r.h<=g.y+g.h);
                if(i)CHECK(!wcw::icon_filter_overlap(r,L::scaled(L::radio(i-1),combined)));
            }
        }
    }
    CHECK(L::fit_percent(1280,720)==100);
    CHECK(L::fit_percent(426,240)<100);
    CHECK(L::fit_percent(426,240)>0);
    std::cout<<"Filtering dialog regions do not overlap at 100-300% DPI, including compact work-area scaling\n";
}

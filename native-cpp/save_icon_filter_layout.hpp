#pragma once
#include <algorithm>

namespace wcw {
struct IconFilterBox {
    int x,y,w,h;
};
constexpr bool icon_filter_overlap(IconFilterBox a,IconFilterBox b) {
    return a.x<b.x+b.w&&b.x<a.x+a.w&&a.y<b.y+b.h&&b.y<a.y+a.h;
}
struct IconFilterLayout {
    static constexpr int width=410,height=246;
    static constexpr IconFilterBox preview{14,18,128,128};
    static constexpr IconFilterBox group{160,10,236,116};
    static constexpr IconFilterBox resolution{14,152,382,24};
    static constexpr IconFilterBox explanation{14,180,382,24};
    static constexpr IconFilterBox apply{208,210,90,28};
    static constexpr IconFilterBox cancel{306,210,90,28};
    static constexpr IconFilterBox radio(int n){return {176,34+n*27,202,24};}
    // The application uses logical 96-DPI coordinates. Windows scales that
    // entire surface at higher DPI; only shrink if the logical work area
    // cannot fit the dialog including its caption and borders.
    static constexpr int fit_percent(int work_width,int work_height) {
        return std::max(1,std::min({100,(work_width-24)*100/(width+16),
            (work_height-24)*100/(height+40)}));
    }
    static constexpr int px(int n,int percent){return (n*percent+50)/100;}
    static constexpr IconFilterBox scaled(IconFilterBox b,int p) {
        return {px(b.x,p),px(b.y,p),px(b.x+b.w,p)-px(b.x,p),px(b.y+b.h,p)-px(b.y,p)};
    }
};
}

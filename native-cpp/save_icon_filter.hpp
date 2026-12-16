#pragma once
#include "save_icon.hpp"
#include "../native/vulkan/texture_filter.hpp"
#include <cmath>

namespace wcw {
// Missing or invalid persisted preference is always safe and deterministic.
constexpr TextureFilter save_icon_filter_preference(unsigned value) {
    return valid_texture_filter(value)?static_cast<TextureFilter>(value):TextureFilter::Nearest;
}

// The old prototype used Catmull-Rom cubic weights (a = -0.5). Move that
// sampling into a shared, read-only CPU path for both native icon views.
inline double icon_filter_weight(TextureFilter mode,double x) {
    x=std::abs(x);
    if(mode==TextureFilter::Bilinear)return std::max(0.0,1.0-x);
    return x<=1.0?1.5*x*x*x-2.5*x*x+1.0:
           x<2.0?-.5*x*x*x+2.5*x*x-4.0*x+2.0:0.0;
}

// Return a top-down RGB32 DIB at its final display size. Composite indexed
// transparent texels onto the preview background before interpolation so
// transparent PS1 palette entries cannot bleed arbitrary hidden colours.
inline std::vector<std::uint32_t> render_save_icon(const Image& source,unsigned width,
                                                  unsigned height,TextureFilter mode,Pixel background) {
    if(source.width!=16||source.height!=16||source.pixels.size()!=256||
       !width||!height||width>2048||height>2048||
       !valid_texture_filter(static_cast<unsigned>(mode)))
        throw std::invalid_argument("Invalid save icon preview");
    std::array<std::array<double,3>,256> samples{};
    for(std::size_t i=0;i<samples.size();++i)
        for(int c=0;c<3;++c)
            samples[i][c]=(double(source.pixels[i][c])*source.pixels[i][3]+
                double(background[c])*(255-source.pixels[i][3]))/255.0;
    std::vector<std::uint32_t> result;
    result.reserve(std::size_t(width)*height);
    const auto at=[&](int x,int y)->const std::array<double,3>& {
        return samples[std::clamp(y,0,15)*16+std::clamp(x,0,15)];
    };
    for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x) {
        double sx=(x+.5)*16.0/width-.5,sy=(y+.5)*16.0/height-.5;
        std::array<double,3> rgb{};
        if(mode==TextureFilter::Nearest) {
            rgb=at(int(std::floor(sx+.5)),int(std::floor(sy+.5)));
        } else {
            int ix=int(std::floor(sx)),iy=int(std::floor(sy));
            int first=mode==TextureFilter::Bilinear?0:-1;
            int last=mode==TextureFilter::Bilinear?1:2;
            double sum=0;
            for(int j=first;j<=last;++j)for(int i=first;i<=last;++i) {
                double w=icon_filter_weight(mode,sx-ix-i)*icon_filter_weight(mode,sy-iy-j);
                auto& p=at(ix+i,iy+j);
                for(int c=0;c<3;++c)rgb[c]+=w*p[c];
                sum+=w;
            }
            for(auto& c:rgb)c/=sum;
        }
        auto ch=[&](int n){return static_cast<std::uint32_t>(std::clamp(rgb[n],0.0,255.0)+.5);};
        result.push_back((ch(0)<<16)|(ch(1)<<8)|ch(2));
    }
    return result;
}
}

#pragma once
#include "roster_resources.hpp"
#include "pup_clothing_length.hpp"
namespace wcw {
using ColourSpec=std::pair<int,unsigned>;
inline bool is_skin_detail(const std::string& family){
    return family=="heads0"||family=="abs__0"||family=="abs__1";
}
inline std::optional<ColourSpec> family_colour(const std::string& f){
    static const std::map<std::string,ColourSpec> m={
    {"face_1",{2,12}},{"hair_0",{3,20}},{"hair_1",{3,20}},{"bangs0",{3,20}},{"headb0",{4,15}},{"masks0",{5,25}},{"tatne0",{6,2}},{"glass0",{7,10}},{"tatba0",{9,8}},{"tatch0",{10,8}},{"faceh0",{11,10}},{"earri0",{12,5}},{"neck20",{15,10}},{"neckt0",{16,10}},{"neckt1",{16,10}},{"glove0",{22,22}},{"glove1",{22,22}},{"elbwp0",{24,15}},{"elbwp1",{24,15}},{"armba0",{25,22}},{"armba1",{25,22}},{"belts0",{29,15}},{"belts1",{29,15}},{"pantp0",{30,25}},{"pantp1",{30,25}}};
    if(m.contains(f))return m.at(f);
    if(f.size()!=6)return {};
    int i=f.back()-'0';
    if(i>=0&&i<6&&f.starts_with("tshir"))return ColourSpec{13,i<4?32u:25u};
    if(i>=0&&i<6&&f.starts_with("jacke"))return ColourSpec{14,i<4?32u:25u};
    if(i>=0&&i<3&&f.starts_with("neckl"))return ColourSpec{15,10};
    if(i>=0&&i<4&&f.starts_with("armmi"))return ColourSpec{23,22};
    if(i>=0&&i<3&&f.starts_with("pants"))return ColourSpec{28,25};
    if(i>=0&&i<3&&f.starts_with("boots"))return ColourSpec{38,25};
    return {};
}
inline std::vector<std::optional<ColourSpec>> region_specs(unsigned region,const std::vector<std::string>& names,std::span<const std::uint8_t> preset){
    std::vector<std::optional<ColourSpec>> specs;
    for(auto& n:names){auto f=n.substr(0,6);auto s=family_colour(f);
        if(f=="lgoch0")s=ColourSpec{18,16};
        if(f.starts_with("tatar")&&region>=4&&region<=7)s=ColourSpec{26+int((region-4)%2),5};
        specs.push_back(s);}
    for(auto prefix:{"tatle","kneep"}){
        int group=std::string(prefix)=="tatle"?34:36;unsigned count=group==34?3:7;
        std::vector<std::size_t> positions;
        for(std::size_t i=0;i<names.size();++i)if(names[i].starts_with(prefix))positions.push_back(i);
        if(positions.size()==2){specs[positions[0]]=ColourSpec{group,count};specs[positions[1]]=ColourSpec{group+1,count};}
        else if(positions.size()==1){auto i=positions[0];auto selector=std::stoul(names[i].substr(6,2),nullptr,16);
            bool a=preset[group]==selector,b=preset[group+1]==selector;
            if(a&&(!b||colour_parameters(preset,group)==colour_parameters(preset,group+1)))specs[i]=ColourSpec{group,count};
            else if(b&&!a)specs[i]=ColourSpec{group+1,count};}
    }return specs;
}
// Prepare all colour masks before drawing any part. A costume colour
// selector plus a matching compacted source CLUT is the sharing key.
// Distinct palettes (including upper/lower garments with different counts)
// remain independent; sharing does not depend on the wrestler's identity.
// Retain each PUP's local index map for rendering its own pixel plane.
inline std::vector<Bytes> roster_colour_palettes(const CostumeResources& c,
    const std::vector<LayerSpan>& spans,const std::vector<std::string>& names){
    using Key=std::pair<ColourSpec,std::vector<unsigned>>;
    struct Entry {Key key;PupColourSlots slots;Bytes raw;};
    std::map<Key,PupColourSlots> shared;
    std::vector<std::optional<Entry>> entries(c.textures.size());
    for(unsigned region=0;region<spans.size();++region){
        auto [first,end]=spans[region];
        auto specs=region_specs(region,std::vector<std::string>(names.begin()+first,names.begin()+end),c.preset);
        for(auto i=first;i<end;++i){
            auto spec=specs[i-first];if(!spec)continue;
            auto raw=RosterResources::decoded(c.textures[i].data);
            auto slots=pup_colour_slots(raw,spec->second);
            Key key{*spec,slots.words};
            auto [it,inserted]=shared.try_emplace(key,slots);
            if(!inserted)merge_pup_colour_masks(it->second,slots);
            entries[i]=Entry{std::move(key),std::move(slots),std::move(raw)};
        }
    }
    std::vector<Bytes> out(entries.size());
    for(std::size_t i=0;i<entries.size();++i)if(auto& e=entries[i]){
        e->slots.masks=shared.at(e->key).masks;
        out[i]=render_masked_palette(e->raw,colour_parameters(c.preset,e->key.first.first),e->slots);
    }
    return out;
}
// FLUFF descriptors 9/10/11 specify flag 0x80 for the SECOND
// tattoo/kneepad source. It is not another overlay on the first leg.
// 800EBC44..800EBC70 copies and horizontally reverses the source.
inline bool roster_layer_mirrored(unsigned region,const std::string& family,
    const std::optional<ColourSpec>& spec){
    if(region==3&&family=="lgoch0")return true;
    if(region<8||region>10||!spec)return false;
    return (family.starts_with("tatle")&&spec->first==35)||
           (family.starts_with("kneep")&&spec->first==37);
}
inline void mirror_roster_layer(Image& image){
    for(unsigned y=0;y<image.height;++y)
        std::reverse(image.pixels.begin()+size_t(y)*image.width,
                     image.pixels.begin()+size_t(y+1)*image.width);
}
// FLUFF 800EB460 (torso, flag 2) and 800EB624/800EB584 (sleeve,
// flag 3) clear garment pixels where the mask is nonzero; the mask's
// white palette is not a display colour. In the RGBA preview reveal the
// pre-shirt composite rather than clearing skin to transparent.
inline void reveal_ragged_shirt(Image& garment,const Image& underlying,const Image& mask,unsigned start_row){
    if(garment.width!=underlying.width||garment.height!=underlying.height||
       garment.pixels.size()!=underlying.pixels.size()||garment.width!=mask.width||
       mask.pixels.size()!=size_t(mask.width)*mask.height)
        throw std::runtime_error("Ragged shirt dimensions");
    if(start_row>=garment.height)return;
    auto offset=size_t(start_row)*garment.width,count=garment.pixels.size()-offset;
    if(mask.pixels.size()<count)throw std::runtime_error("Ragged shirt mask bounds");
    for(size_t i=0;i<count;++i)if(mask.pixels[i][3])garment.pixels[offset+i]=underlying.pixels[offset+i];
}
struct CompositedRegion {std::string name;Image image;std::vector<std::string> sources;};
inline std::vector<CompositedRegion> composite_costume(const CostumeResources& c,const SkinResources& skin,std::span<const uint8_t> fluff){
    if(skin.layers.size()!=8)throw std::runtime_error("Skin layer count");
    std::vector<Image> bases;for(auto& r:skin.layers)bases.push_back(render_pup(RosterResources::decoded(r.data),skin.palette));
    std::vector<std::string> names;for(auto& r:c.textures)names.push_back(r.name);
    auto spans=partition_costume_layers(names,c.preset);auto palettes=roster_colour_palettes(c,spans,names);std::vector<CompositedRegion> out;
    for(unsigned region=0;region<spans.size();++region){
        auto [first,end]=spans[region];auto layout=regions_layout[region];
        if(layout.base<0&&first==end)continue;
        std::optional<Image> image,before_shirt;std::vector<std::string> sources;
        if(layout.base>=0){image=bases[layout.base];sources.push_back(skin.layers[layout.base].path);}
        auto specs=region_specs(region,std::vector<std::string>(names.begin()+first,names.begin()+end),c.preset);
        for(auto i=first;i<end;++i){auto& r=c.textures[i];auto raw=RosterResources::decoded(r.data);std::vector<std::uint8_t> pal;
            const bool detail=is_skin_detail(r.name.substr(0,6));
            if(detail)pal=skin_detail_palette(raw,skin.palette);
            else pal=std::move(palettes[i]);
            auto layer=render_pup(raw,pal,true,!detail&&!pal.empty());
            auto family=r.name.substr(0,6);
            if(family.starts_with("tshir")&&region>=2&&region<=7)before_shirt=image;
            if(family.starts_with("ripsh")){
                if(before_shirt&&image){
                    unsigned start=0;
                    if(region>=4&&region<=7){
                        auto boundary=clothing_row_boundary(fluff,clothing_length_selector(fluff,c.preset.at(13)));
                        if(boundary<20)throw std::runtime_error("Ragged sleeve boundary");
                        start=boundary-20;
                    }
                    reveal_ragged_shirt(*image,*before_shirt,layer,start);
                }
                sources.push_back(r.path);continue;
            }
            if(roster_layer_mirrored(region,r.name.substr(0,6),specs[i-first]))mirror_roster_layer(layer);
            if(image)composite_overlay(*image,layer);else image=std::move(layer);sources.push_back(r.path);}
        out.push_back({layout.name,std::move(*image),std::move(sources)});
    }return out;
}
inline Image preview_region(const CompositedRegion& region,bool mirror){
    auto im=region.image;if(mirror)mirror_roster_layer(im);return im;
}
}

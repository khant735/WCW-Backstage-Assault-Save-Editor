#include "roster_model.hpp"
#include <iostream>
#include <set>
using namespace wcw;
static void check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
static void synthetic(){
    // A tiny indexed PUP with local default skin shades, a green cutout,
    // and the observed extra detail colour at index 32.
    constexpr unsigned n=6;
    Bytes raw(0x550+n),pal(512);
    auto put=[](Bytes& b,unsigned pos,unsigned word,unsigned count=2){
        for(unsigned k=0;k<count;++k)b.at(pos+k)=uint8_t(word>>(8*k));
    };
    put(raw,0x310,0x50504853,4);put(raw,0x330,((n+16)<<8)|0x41,4);
    put(raw,0x334,n);put(raw,0x336,1);raw[0x340+n]=0x23;
    std::array<uint8_t,n> indices={0,7,15,30,31,32};
    std::copy(indices.begin(),indices.end(),raw.begin()+0x340);
    auto offset=0x350+n;
    for(unsigned i=0;i<32;++i){put(raw,offset+2*i,0x4a9e);put(pal,2*i,0x1d93);}
    put(raw,offset+2*15,0x83e0);put(pal,2*30,0);put(raw,offset+2*32,0x400);put(pal,2*32,0x7c00);
    auto selected=skin_detail_palette(raw,pal);
    auto detail=render_pup(raw,selected,true);
    check(detail.pixels[0]==psx_color(0x1d93)&&detail.pixels[1]==psx_color(0x1d93)&&detail.pixels[4]==psx_color(0x1d93),"selected skin shades");
    check(detail.pixels[2][3]==0&&detail.pixels[3]==psx_color(0x421),"skin detail transparency and near-black");
    check(tex_le(selected,64,2)==0x400&&detail.pixels[5]==psx_color(0x421),"extra skin detail entry");
    check(is_skin_detail("heads0")&&is_skin_detail("abs__0")&&is_skin_detail("abs__1")&&!is_skin_detail("masks0")&&!is_skin_detail("pants0")&&!is_skin_detail("hair_0"),"skin-only palette families");

    // Two local index layouts share the same two opaque CLUT entries.
    // Each fragment has only one mask entry; the native shared mask union
    // must recolour both, even when green is in a different local slot.
    auto a=raw,b=raw;
    a[0]=b[0]=1;
    put(a,offset,0x18c6);put(a,offset+2,0x03e0);put(a,offset+4,0x6318);
    put(b,offset,0x03e0);put(b,offset+2,0x18c6);put(b,offset+4,0x6318);
    a[16]=255;b[18]=255;
    auto as=pup_colour_slots(a,2),bs=pup_colour_slots(b,2);
    check(as.words==bs.words&&as.local==std::vector<std::uint8_t>{0,2}&&bs.local==std::vector<std::uint8_t>{1,2},"shared CLUT remap");
    auto merged=as;merge_pup_colour_masks(merged,bs);bs.masks=merged.masks;
    const std::array<Pixel,1> yellow={Pixel{255,255,0,128}};
    auto ap=render_masked_palette(a,yellow,merged),bp=render_masked_palette(b,yellow,bs);
    check(tex_le(ap,0,2)==tex_le(bp,2,2)&&tex_le(ap,4,2)==tex_le(bp,4,2),"shared masks across local index maps");
    check(tex_le(ap,4,2)!=0x6318&&tex_le(bp,2,2)!=0x18c6,"both missing masks inherited");
    check(tex_le(ap,2,2)==0x03e0&&tex_le(bp,0,2)==0x03e0,"shared mask preserves cutout");
    auto incompatible=bs;incompatible.words[0]=0x1234;
    bool rejected_merge=false;try{merge_pup_colour_masks(merged,incompatible);}catch(const std::runtime_error&){rejected_merge=true;}
    check(rejected_merge,"incompatible shared palette rejected");

    // Ragged mask is applied at the native start row; a white mask pixel
    // restores the underlying skin and never becomes a white garment texel.
    Image garment{2,3,std::vector<Pixel>(6,Pixel{10,20,30,255})};
    Image under{2,3,std::vector<Pixel>(6,Pixel{90,80,70,255})};
    Image mask{2,2,{Pixel{255,255,255,255},Pixel{0,255,0,0},Pixel{0,255,0,0},Pixel{255,255,255,255}}};
    reveal_ragged_shirt(garment,under,mask,1);
    check(garment.pixels==std::vector<Pixel>{Pixel{10,20,30,255},Pixel{10,20,30,255},Pixel{90,80,70,255},Pixel{10,20,30,255},Pixel{10,20,30,255},Pixel{90,80,70,255}},"ragged sleeve restores only mapped underlying pixels");
    // A closed-shell triangle samples a collapsed last row, while a
    // separate open fringe and a body triangle sample precisely the same UVs.
    // Only the interior hair face may move, with original pixels untouched.
    Image edge_atlas{256,256,std::vector<Pixel>(256*256,Pixel{17,23,31,255})};
    edge_atlas.pixels[127*256+6][3]=0;
    edge_atlas.pixels[126*256+7][3]=0;
    Mesh shell;
    for(unsigned x:{4u,8u,10u})shell.uv.push_back({(x+.5)/256.,1.-127.5/256.});
    shell.uv.push_back({4.5/256.,1.-124.5/256.});
    shell.faces={
        {{{0,0},{1,1},{2,2}},"hair","roster"},
        {{{0,0},{3,3},{1,1}},"hair","roster"},
        {{{1,1},{3,3},{2,2}},"hair","roster"},
        {{{2,2},{3,3},{0,0}},"hair","roster"},
        {{{4,0},{5,1},{6,2}},"hair","roster"},
        {{{7,0},{8,1},{9,2}},"body","roster"}};
    auto original_uv=shell.uv;auto original_texels=edge_atlas.pixels;
    check(repair_roster_hair_edge_uvs(shell,edge_atlas)==1,"only closed shell edge-row triangle repaired");
    check(edge_atlas.pixels==original_texels,"hair repair changes no source texels");
    for(unsigned k=0;k<3;++k){
        auto uv=shell.uv.at(shell.faces[0].corners[k].uv);
        check(uv[0]==original_uv[k][0]&&uv[1]==1.-125.5/256.,"nearest opaque source hair row");
        check(shell.faces[4].corners[k].uv==k&&shell.faces[5].corners[k].uv==k,"open fringe and body unchanged");
    }
    check(std::equal(original_uv.begin(),original_uv.end(),shell.uv.begin()),"shared original UV records unchanged");
    check(repair_roster_hair_edge_uvs(shell,edge_atlas)==0,"hair edge UV repair idempotent");
    auto names=roster_mesh_names({4,6,65536},1,true);
    check(names.body=="caw44.v3o"&&names.hair=="hair61.v3o","native names");
    bool rejected=false;try{roster_mesh_names({1,19,65536});}catch(const std::invalid_argument&){rejected=true;}check(rejected,"invalid hair");
    rejected=false;try{roster_mesh_names({1,0,65536},2,true);}catch(const std::invalid_argument&){rejected=true;}check(rejected,"unsupported alternate");
    std::vector<CompositedRegion> regions;
    for(unsigned i=0;i<std::size(regions_layout);++i){
        auto r=captured_caw_layout[i?i+1:0];
        regions.push_back({regions_layout[i].name,{r.width,r.height,std::vector<Pixel>(r.width*r.height,Pixel{uint8_t(i+1),0,0,255})},{}});
    }
    // Distinguish the two vertically stacked head halves.
    for(size_t i=64*48;i<64*96;++i)regions[0].image.pixels[i][0]=42;
    auto atlas=roster_atlas(regions);
    auto pixel=[&](unsigned x,unsigned y){return atlas.pixels[y*256+x][0];};
    check(atlas.width==256&&atlas.height==256,"atlas dimensions");
    check(pixel(0,16)==1&&pixel(64,16)==42&&pixel(128,16)==42&&pixel(192,16)==42,"head transfers");
    check(pixel(0,64)==2&&pixel(64,64)==3&&pixel(192,64)==4&&pixel(128,64)==11,"upper atlas");
    check(pixel(0,128)==10&&pixel(64,128)==9&&pixel(128,128)==5&&pixel(160,128)==7&&pixel(192,128)==6&&pixel(224,128)==8,"lower atlas and arm side routing");
    Image asym{4,1,{{1,2,3,255},{4,5,6,255},{7,8,9,0},{10,11,12,0}}};
    check(!roster_layer_mirrored(8,"kneep0",ColourSpec{36,7})&&roster_layer_mirrored(8,"kneep0",ColourSpec{37,7}),"kneepad mirror flag");
    check(roster_layer_mirrored(9,"tatle1",ColourSpec{35,3})&&!roster_layer_mirrored(9,"tatle1",ColourSpec{34,3}),"tattoo mirror flag");
    check(roster_layer_mirrored(3,"lgoch0",ColourSpec{18,16})&&!roster_layer_mirrored(2,"lgoch0",ColourSpec{18,16}),"rear logo mirror flag");
    mirror_roster_layer(asym);
    check(asym.pixels[0][0]==10&&asym.pixels[3][0]==1,"mirror preserves RGBA");
    V3OModel body,hair;
    body.vertices={{{1,2,3},0},{{2,4,6},1},{{3,6,9},1},{{4,8,12},1}};
    hair.vertices={{{8,9,10},0},{{4,5,6},0},{{1,2,3},1}};
    V3OPacket p{};p.count=4;p.indices={0,1,2,3};p.tpage=0xba;p.clut=0x40e0;p.uv={{{0,0},{127,255},{50,50},{0,255}}};
    body.polygons.push_back(p);p.secondary=true;body.polygons.push_back(p);
    p.secondary=false;p.count=3;p.indices={0,1,2,0};p.tpage=0xbb;p.clut=0x40a0;hair.polygons.push_back(p);
    SkeletonTransforms bind{};for(auto& j:bind)j.rotation={{{4096,0,0},{0,4096,0},{0,0,4096}}};
    auto m=assemble_roster_model(body,hair,names,{4,6,65536},1,bind,atlas);
    check(m.mesh.vertices.size()==7&&m.mesh.faces.size()==3&&m.secondary_packets==1,"merge counts");
    check(m.mesh.faces[0].corners[1].vertex==3&&m.mesh.faces[2].corners[2].vertex==6,"group indexed remap");
    check(m.mesh.uv[m.mesh.faces[2].corners[1].uv][0]==255.5/256.,"page offset");
    auto payload=make_vulkan_mesh(m.mesh,{{"roster",m.atlas}});
    check(payload.atlas.image.width==256&&payload.atlas.image.height==256,"Vulkan atlas exact size");
    auto old=m.mesh.vertices;bind[0].translation={128,0,0};m.pose(bind);
    check(m.mesh.vertices[0][0]==old[0][0]+128&&m.mesh.vertices[3]==old[3],"pose group binding");
    m.ids.scale_multiplier_q16=32768;m.pose(bind);
    check(m.mesh.vertices[0][0]==(old[0][0]+128)/2,"tiny scale");
    // In bind space the companion is initialized to the same world point.
    // At runtime a 64/128 source weight moves the source halfway toward
    // the companion's separately transformed point.
    std::vector<V3OVertex> linked={{{20,4,6},0},{{0,0,0},1}};
    std::vector<RosterVertexLink> links={{0,1,64}};
    SkeletonTransforms rest{};
    for(auto& j:rest)j.rotation={{{4096,0,0},{0,4096,0},{0,0,4096}}};
    rest[1].translation={10,0,0};
    initialize_roster_links(linked,links,rest);
    check(linked[1].local==std::array<int16_t,3>{10,4,6},"companion bind localization");
    auto verts=roster_pose_vertices(linked,{1,0,65536},rest,links);
    check(verts[0]==verts[1],"bind seam");
    rest[1].translation[0]+=100;
    verts=roster_pose_vertices(linked,{1,0,65536},rest,links);
    check(verts[0][0]==70&&verts[1][0]==120,"runtime weighted seam");
    links[0].weight=128;
    check(roster_pose_vertices(linked,{1,0,65536},rest,links)[0][0]==20,"full source weight");
    std::cout<<"Synthetic native geometry, transfer, UV, pose and scale checks passed\n";
}
// Verify the final atlas against the original selected PAL (not the
// production recolour routine). Skip only pixels covered by later overlays.
static unsigned check_skin_details(const CostumeResources& c,const SkinResources& skin,const Image& atlas){
    std::vector<std::string> names;for(auto& r:c.textures)names.push_back(r.name);
    auto spans=partition_costume_layers(names,c.preset);
    unsigned checked=0;
    for(unsigned region:{0u,2u,3u}){
        auto [first,end]=spans[region];
        auto family=region==0?"heads0":region==2?"abs__0":"abs__1";
        auto source=first;
        while(source<end&&!names[source].starts_with(family))++source;
        if(source==end)continue;
        auto raw=RosterResources::decoded(c.textures[source].data);
        auto detail=pup_pixels(raw);
        auto specs=region_specs(region,std::vector<std::string>(names.begin()+first,names.begin()+end),c.preset);
        std::vector<bool> covered(detail.indices.size());
        for(auto j=source+1;j<end;++j){
            auto next=RosterResources::decoded(c.textures[j].data);auto p=pup_pixels(next);
            check(p.w==detail.w&&p.h==detail.h,"skin detail overlay dimensions");
            bool mirrored=roster_layer_mirrored(region,names[j].substr(0,6),specs[j-first]);
            for(unsigned y=0;y<p.h;++y)for(unsigned x=0;x<p.w;++x){
                auto i=p.indices[y*p.w+(mirrored?p.w-1-x:x)];
                if(!green(tex_le(p.palette,2*i,2)))covered[y*p.w+x]=true;
            }
        }
        for(unsigned r=0;r<captured_caw_layout.size();++r){
            if((r<2?0:r-1)!=region)continue;
            for(auto t:pup_upload_transfers(r,captured_caw_layout[r])){
                unsigned x=(t.x-896)*2,y=t.y-256,w=t.wordWidth*2;
                for(unsigned j=0;j<t.height;++j)for(unsigned k=0;k<w;++k){
                    auto pos=t.byteOffset+j*w+k;
                    if(covered[pos])continue;
                    auto i=detail.indices[pos];auto original=tex_le(detail.palette,2*i,2);
                    if(green(original))continue;
                    auto word=i<32?tex_le(skin.palette,2*i,2):original;
                    if(near_black(word))word=0x421;
                    auto expected=psx_color(word);expected[3]=255;
                    check(atlas.pixels.at((y+j)*256+x+k)==expected,"skin detail atlas palette mismatch");
                    ++checked;
                }
            }
        }
    }
    return checked;
}
// Booker T's camo is a single 25-colour garment across both leg pages.
// The original front and rear files have complementary, incomplete masks.
// Construct the independent expected merged source and verify the final
// atlas rather than merely checking that a texture was present.
static unsigned check_booker_camo(const CostumeResources& c,const Image& atlas){
    std::vector<std::string> names;for(auto& r:c.textures)names.push_back(r.name);
    auto front=std::find(names.begin(),names.end(),"pants041.pup");
    auto back=std::find(names.begin(),names.end(),"pants141.pup");
    check(front!=names.end()&&back!=names.end(),"Booker camo source files");
    auto f=RosterResources::decoded(c.textures[front-names.begin()].data);
    auto b=RosterResources::decoded(c.textures[back-names.begin()].data);
    auto fp=pup_pixels(f),bp=pup_pixels(b);
    check(f[0]==2&&b[0]==2&&std::equal(fp.palette.begin(),fp.palette.begin()+50,bp.palette.begin()),"Booker camo shared palette");
    for(unsigned m=0;m<2;++m)for(unsigned i=0;i<25;++i)
        f[16+m*256+i]|=b[16+m*256+i];
    auto expected=masked_palette(f,colour_parameters(c.preset,28),25);
    check(!expected.empty(),"Booker camo selected colours");
    check(tex_le(expected,48,2)!=0x7fff,"bright camo colour must be recoloured");
    auto spans=partition_costume_layers(names,c.preset);
    unsigned checked=0;
    for(unsigned region:{8u,9u}){
        auto [first,end]=spans[region];
        auto index=region==8?front-names.begin():back-names.begin();
        check(index>=first&&index<end,"Booker camo region");
        auto raw=RosterResources::decoded(c.textures[index].data);
        auto p=pup_pixels(raw);
        auto specs=region_specs(region,std::vector<std::string>(names.begin()+first,names.begin()+end),c.preset);
        std::vector<bool> covered(p.indices.size());
        for(auto j=index+1;j<end;++j){
            auto data=RosterResources::decoded(c.textures[j].data);auto q=pup_pixels(data);
            check(q.w==p.w&&q.h==p.h,"camo overlay dimensions");
            bool mirror=roster_layer_mirrored(region,names[j].substr(0,6),specs[j-first]);
            for(unsigned y=0;y<q.h;++y)for(unsigned x=0;x<q.w;++x)
                if(!green(tex_le(q.palette,2*q.indices[y*q.w+(mirror?q.w-1-x:x)],2)))covered[y*q.w+x]=true;
        }
        auto x0=region==8?64u:0u;
        for(unsigned y=0;y<p.h;++y)for(unsigned x=0;x<p.w;++x){
            auto pos=y*p.w+x;auto i=p.indices[pos];
            if(covered[pos]||i>=25)continue;
            auto word=tex_le(expected,2*i,2);auto pixel=psx_color(word);pixel[3]=255;
            check(atlas.pixels.at((128+y)*256+x0+x)==pixel,"Booker camo shared CLUT mismatch");
            if(region==9&&!raw[16+i]&&!raw[272+i])++checked;
        }
    }
    check(checked>0,"No formerly unmasked rear camouflage pixels verified");
    return checked;
}
// All original compatible fragments must agree on each shared palette
// slot, even when local transparency indices and masks differ.
struct SharedColourAudit {unsigned layers{},changed_layers{},changed_costumes{};std::uint64_t changed_texels{};};
static void audit_shared_colours(const CostumeResources& c,SharedColourAudit& audit){
    std::vector<std::string> names;for(auto& r:c.textures)names.push_back(r.name);
    auto spans=partition_costume_layers(names,c.preset);
    auto palettes=roster_colour_palettes(c,spans,names);
    std::map<std::pair<ColourSpec,std::vector<unsigned>>,std::vector<unsigned>> rendered;
    bool changed=false;
    for(unsigned region=0;region<spans.size();++region){
        auto [first,end]=spans[region];
        auto specs=region_specs(region,std::vector<std::string>(names.begin()+first,names.begin()+end),c.preset);
        for(auto i=first;i<end;++i){
            auto spec=specs[i-first];if(!spec||palettes[i].empty())continue;
            ++audit.layers;
            auto raw=RosterResources::decoded(c.textures[i].data);
            auto slots=pup_colour_slots(raw,spec->second);auto p=pup_pixels(raw);
            std::vector<unsigned> colours;
            for(auto local:slots.local)colours.push_back(tex_le(palettes[i],local*2,2));
            auto [it,inserted]=rendered.try_emplace({*spec,slots.words},colours);
            check(inserted||it->second==colours,"shared CLUT entries disagree");
            auto standalone=masked_palette(raw,colour_parameters(c.preset,spec->first),spec->second);
            unsigned diff=0;
            for(auto ix:p.indices){
                auto word=tex_le(palettes[i],ix*2,2);
                if(green(tex_le(p.palette,ix*2,2)))check(green(word),"shared colour changed a transparent index");
                diff+=word!=tex_le(standalone,ix*2,2);
            }
            if(diff){++audit.changed_layers;audit.changed_texels+=diff;changed=true;}
        }
    }
    audit.changed_costumes+=changed;
}
// Compare the corrected model to unmodified original packet assembly,
// accounting for the entire interval, not only the three UV corners.
static size_t audit_hair_edges(const RosterModel& original,const RosterModel& model){
    check(original.mesh.vertices==model.mesh.vertices&&original.mesh.faces.size()==model.mesh.faces.size(),
          "hair edge repair changed geometry");
    std::map<std::pair<size_t,size_t>,unsigned> edges;
    for(const auto& f:original.mesh.faces)if(f.group=="hair")for(unsigned k=0;k<3;++k)
        ++edges[std::minmax(f.corners[k].vertex,f.corners[(k+1)%3].vertex)];
    size_t changed=0;
    for(size_t i=0;i<original.mesh.faces.size();++i){
        auto& a=original.mesh.faces[i];auto& b=model.mesh.faces[i];
        bool valid=a.group=="hair";int lo=64,hi=-1;bool different=false;
        for(unsigned k=0;k<3;++k){
            auto u=original.mesh.uv.at(a.corners[k].uv),v=model.mesh.uv.at(b.corners[k].uv);
            int x=int(u[0]*256),y=int((1.-u[1])*256);
            check(a.corners[k].vertex==b.corners[k].vertex&&u[0]==v[0],"hair repair touched vertex or U");
            if(x<0||x>=64||y!=127)valid=false;
            if(a.group=="hair"&&edges.at(std::minmax(a.corners[k].vertex,a.corners[(k+1)%3].vertex))!=2)valid=false;
            lo=std::min(lo,x);hi=std::max(hi,x);different|=u!=v;
        }
        auto opaque=[&](int row){for(int x=lo;x<=hi;++x)if(!model.atlas.pixels.at(row*256+x)[3])return false;return true;};
        int target=127;
        if(valid&&!opaque(127))for(int y=126;y>=119;--y)if(opaque(y)){target=y;break;}
        check(different==(target!=127),"unexpected/missing hair repair");
        if(different){
            check(opaque(target),"hair UV interval still samples cutout");
            for(auto c:b.corners)check(model.mesh.uv.at(c.uv)[1]==1.-(target+.5)/256.,"incorrect hair row");
            ++changed;
        }
    }
    check(changed==model.hair_edge_uv_repairs,"hair repair counter");
    return changed;
}
static void disc_test(const char* path){
    PSXDisc disc(path);RosterModelBuilder b(disc);unsigned count=0;
    unsigned meshes_with_links=0,duplicate_triangles=0,total_links=0;
    for(unsigned body=1;body<=7;++body)for(unsigned variant=0;variant<5;++variant){
        auto& mesh=b.member("caw"+std::to_string(body)+std::to_string(variant)+".v3o");
        std::set<std::array<uint16_t,3>> primary;
        auto tri=[](auto& p,unsigned a,unsigned b,unsigned c){std::array<uint16_t,3> t{p.indices[a],p.indices[b],p.indices[c]};std::sort(t.begin(),t.end());return t;};
        for(auto& p:mesh.polygons)if(!p.secondary){primary.insert(tri(p,0,1,2));if(p.count==4)primary.insert(tri(p,2,1,3));}
        unsigned found=0;
        for(auto& p:mesh.polygons)if(p.secondary){check(primary.contains(tri(p,0,1,2)),"secondary not in primary topology");++found;}
        check(found==185&&!mesh.links.empty(),"native link and duplicate counts");
        ++meshes_with_links;duplicate_triangles+=found;total_links+=unsigned(mesh.links.size());
    }
    check(meshes_with_links==35&&duplicate_triangles==6475&&total_links==1925,"native weld inventory");
    std::cout<<meshes_with_links<<" linked body models; "<<total_links<<" vertex pairs; "<<duplicate_triangles<<" duplicate secondary triangles verified\n";
    // The archive contains exactly the valid selection combinations.
    for(unsigned body=1;body<=7;++body)for(unsigned hair=0;hair<=29;++hair){
        if(hair>=15&&hair<20)continue;
        for(unsigned slot=0;slot<3;++slot)for(bool alt:{false,true}){
            if(slot==2&&alt)continue;
            NativeAppearanceIds ids{uint8_t(body),uint8_t(hair),65536};
            auto names=roster_mesh_names(ids,slot,alt);
            auto m=assemble_roster_model(b.member(names.body),b.member(names.hair),names,ids,slot,b.bind,{256,256,std::vector<Pixel>(256*256)});
            check(m.primary_packets[0]>0&&m.primary_packets[1]>0,"native body and hair packets");
            ++count;
        }
    }
    check(count==875,"native combinations");
    std::cout<<count<<" native body/hair/slot combinations verified\n";
    RosterResources resources(disc);
    // Southern Thunder without a shirt: ragged-edge inputs are cut masks,
    // not white clothing. They cannot recolour the exposed waist or hands.
    for(unsigned slot:{0u,2u}){
        auto c=resources.costume(16,slot);check(c.preset[13]==0&&c.preset[20]==1,"Southern Thunder ragged shirtless preset");
        auto no_rip=c;
        std::erase_if(no_rip.textures,[](const auto& t){return t.name.starts_with("ripsh");});
        auto skin=resources.skin(c.preset);
        auto expected=roster_atlas(composite_costume(no_rip,skin,resources.archive("FLUFF.OVR")));
        check(b.build(16,slot).atlas.pixels==expected.pixels,"shirtless ragged-edge masks must not paint skin white");
    }
    // The alternate Southern Thunder preset really has a plain tank.
    // Keep its original garment pixels outside the rip mask and reveal
    // underlying skin only where that original cut mask requests it.
    {
        auto c=resources.costume(16,1);check(c.preset[13]==13&&c.preset[20]==1,"Southern Thunder tank preset");
        auto skin=resources.skin(c.preset);
        const auto& fluff=resources.archive("FLUFF.OVR");
        auto uncut=c,bare=c;
        std::erase_if(uncut.textures,[](const auto& t){return t.name.starts_with("ripsh");});
        std::erase_if(bare.textures,[](const auto& t){return t.name.starts_with("ripsh")||t.name.starts_with("tshir");});
        auto final=composite_costume(c,skin,fluff),original=composite_costume(uncut,skin,fluff),under=composite_costume(bare,skin,fluff);
        unsigned changed=0,retained=0;
        for(unsigned r=0;r<final.size();++r){
            auto& region=final[r];if(region.name!="Torso front"&&region.name!="Torso back")continue;
            auto family=region.name=="Torso front"?"ripsh0":"ripsh1";
            auto it=std::find_if(c.textures.begin(),c.textures.end(),[&](const auto& t){return t.name.starts_with(family);});
            check(it!=c.textures.end(),"Tank rip mask");
            auto p=render_pup(RosterResources::decoded(it->data),{},true);
            for(size_t i=0;i<p.pixels.size();++i){
                auto expected=p.pixels[i][3]?under[r].image.pixels[i]:original[r].image.pixels[i];
                check(region.image.pixels[i]==expected,"ragged tank cut / retain");
                changed+=expected!=original[r].image.pixels[i];
                retained+=expected==original[r].image.pixels[i]&&expected!=under[r].image.pixels[i];
            }
        }
        check(changed&&retained,"tank cut must expose skin and preserve garment");
        std::cout<<"Southern Thunder: two shirtless presets and tank mask ("<<changed<<" revealed / "<<retained<<" retained) verified\n";
    }
    unsigned good=0,shared=0,scalps=0,bangs=0;
    size_t repaired_costumes=0,repaired_faces=0,all_slot_repairs=0;
    SharedColourAudit colour_audit;unsigned camo_texels=0;unsigned skin_texels=0;std::set<std::string> skin_palettes;
    // Check actual geometry coverage and the source texture selected by each
    // costume, not just whether the Vulkan payload is nonempty.
    for(unsigned w=0;w<64;++w)for(unsigned s=0;s<4;++s){
        auto c=resources.costume(w,s);auto ids=c.appearance_ids();
        audit_shared_colours(c,colour_audit);
        auto m=b.build(w,s);
        const auto original=assemble_roster_model(b.member(m.names.body),b.member(m.names.hair),m.names,ids,0,b.bind,{});
        const auto repairs=audit_hair_edges(original,m);
        repaired_costumes+=repairs>0;repaired_faces+=repairs;all_slot_repairs+=repairs;
        if(w==20||w==48)check(repairs==6,"DDP/Flair crown must not stretch cutouts");
        for(unsigned slot=1;slot<3;++slot){
            auto names=roster_mesh_names(ids,slot);
            auto raw=assemble_roster_model(b.member(names.body),b.member(names.hair),names,ids,slot,b.bind,{});
            auto corrected=assemble_roster_model(b.member(names.body),b.member(names.hair),names,ids,slot,b.bind,m.atlas);
            all_slot_repairs+=audit_hair_edges(raw,corrected);
        }
        if(w==4&&s<2)camo_texels+=check_booker_camo(c,m.atlas);
        auto skin=resources.skin(c.preset);skin_palettes.insert(skin.palette_name);
        auto checked=check_skin_details(c,skin,m.atlas);
        check(checked>0,"costume has no checked skin detail texels");
        if(w==4)check(skin.palette_name=="SKINT106.pal","Booker T skin selection");
        skin_texels+=checked;
        if(c.preset[39]&&c.preset[39]!=255){
            auto fringe=std::find_if(c.textures.begin(),c.textures.end(),[](const auto& r){return r.name.starts_with("bangs0");});
            check(fringe!=c.textures.end(),"selected bangs missing");
            if(w==51&&s==0)check(fringe->name=="bangs006.pup","Scott Hall selected fringe");
            ++bangs;
        }
        auto hair=std::find_if(c.textures.begin(),c.textures.end(),[](const auto& r){return r.name.starts_with("hair_0");});
        if(ids.hair!=0&&ids.hair!=20){
            check(hair!=c.textures.end(),"non-bald costume missing shared hair");
            check(std::any_of(m.atlas.pixels.begin()+64*256,m.atlas.pixels.begin()+128*256,[](Pixel p){return p[3]!=0;}),"empty hair atlas region");
            unsigned opaque=0,covered=0;
            for(unsigned y=64;y<128;++y)for(unsigned x=0;x<64;++x)opaque+=m.atlas.pixels[y*256+x][3]!=0;
            for(auto& f:m.mesh.faces)if(f.group=="hair")for(auto k:f.corners){
                auto uv=m.mesh.uv.at(k.uv);unsigned x=unsigned(uv[0]*256),y=unsigned((1.-uv[1])*256);
                if(x<64&&y>=64&&y<128)covered+=m.atlas.pixels[y*256+x][3]!=0;
            }
            check(opaque>0&&covered>0,"shared hair not sampled by actual hair geometry");
            if(w==51&&s==0)check(hair->name=="hair_006.pup"&&m.names.hair=="hair130.v3o","Scott Hall selected shared hair");
            ++shared;
        }else{
            check(hair==c.textures.end(),"bald/scalp model has invented shared hair");
            for(auto& f:m.mesh.faces)if(f.group=="hair")for(auto k:f.corners){
                auto uv=m.mesh.uv.at(k.uv);unsigned x=unsigned(uv[0]*256),y=unsigned((1.-uv[1])*256);
                check(m.atlas.pixels.at(y*256+x)[3]!=0,"scalp vertex samples transparent atlas");
            }
            ++scalps;
        }
        if((w==28||w==51)&&s==0){
            check(c.preset[36]&&c.preset[37],"both knee selectors populated");
            auto it=std::find_if(c.textures.begin(),c.textures.end(),[](const auto& r){return r.name.starts_with("kneep0");});
            check(it!=c.textures.end(),"missing kneepad source");
            auto raw=RosterResources::decoded(it->data);
            for(unsigned side=0;side<2;++side){
                auto palette=masked_palette(raw,colour_parameters(c.preset,36+side),7);
                auto knee=render_pup(raw,palette,true,!palette.empty());
                if(side)mirror_roster_layer(knee);
                unsigned checked=0;
                for(unsigned y=0;y<128;++y)for(unsigned x=0;x<64;++x){
                    auto pixel=knee.pixels[y*64+x];
                    if(pixel[3]){
                        check(m.atlas.pixels[(128+y)*256+64+x]==pixel,"paired kneepad texel mismatch");
                        ++checked;
                    }
                }
                check(checked>0,"empty kneepad layer");
            }
        }
        auto payload=make_vulkan_mesh(m.mesh,{{"roster",m.atlas}});
        check(payload.atlas.image.width==256&&!payload.payload.empty(),"disc render payload");
        check(std::any_of(m.atlas.pixels.begin(),m.atlas.pixels.end(),[](auto p){return p[3]!=0;}),"empty texture atlas");
        if(w==0&&s==0){
            auto dir=std::filesystem::temp_directory_path()/"wcw-roster-model-test";
            if(std::filesystem::create_directory(dir)){
                try{auto obj=dir/"native.obj";export_roster_model(m,obj);auto parsed=load_obj(obj);
                    check(parsed.vertices.size()==m.mesh.vertices.size()&&parsed.faces.size()==m.mesh.faces.size(),"OBJ round trip");
                    std::ifstream img(dir/"native.png",std::ios::binary);std::array<uint8_t,24> bytes{};
                    img.read(reinterpret_cast<char*>(bytes.data()),bytes.size());
                    check(img&&bytes[18]==1&&bytes[19]==0&&bytes[22]==1&&bytes[23]==0,"PNG 256x256");
                }catch(...){std::filesystem::remove_all(dir);throw;}std::filesystem::remove_all(dir);
            }
        }
        ++good;
    }
    check(good==256,"full roster");
    check(repaired_costumes==58&&repaired_faces==332,"hair edge repair inventory");
    std::cout<<repaired_faces<<" interior edge-row hair triangles in "<<repaired_costumes<<" costumes repaired; "<<all_slot_repairs<<" across all 768 runtime slot/costume combinations\n";
    check(colour_audit.layers>1000&&colour_audit.changed_costumes>0,"shared palette audit coverage");
    std::cout<<colour_audit.layers<<" recoloured layers checked; "<<colour_audit.changed_layers<<" layers in "<<colour_audit.changed_costumes<<" costumes / "<<colour_audit.changed_texels<<" source texels changed by sharing\n";
    std::cout<<camo_texels<<" formerly unmasked visible rear camouflage texels verified\n";
    check(skin_palettes.size()==10&&skin_texels>0,"skin palette inventory");
    std::cout<<skin_texels<<" visible skin-detail atlas texels verified across "<<skin_palettes.size()<<" selected palettes\n";
    std::cout<<good<<" original costume geometry + atlas + Vulkan payload checks passed; "<<shared<<" shared hair and "<<scalps<<" scalp and "<<bangs<<" fringe selections verified\n";
}
int main(int argc,char** argv){try{synthetic();if(argc>1)disc_test(argv[1]);return 0;}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}

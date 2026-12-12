#include "roster_model.hpp"
#include "roster_core.hpp"
#include "wrestler_costume_index.hpp"
#include "roster_cat_archive.hpp"
#include <iostream>
#include <set>
using namespace wcw;
static void check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
static void synthetic(){
    // Two collection entries: one valid constant-channel format 6 clip,
    // with trailing non-skeletal payload bytes; one empty record.
    Bytes clip(24);clip[1]=6;clip[4]=8;clip[8]=24;clip[10]=1;clip[14]=2;
    clip[20]=42;
    Bytes b;mesh_u32(b,2);mesh_u32(b,0);mesh_u32(b,36);
    mesh_u32(b,312);mesh_u32(b,28);b.insert(b.end(),clip.begin(),clip.end());mesh_u32(b,1234);
    mesh_u32(b,4);mesh_u32(b,0);
    auto r=roster_cat_records(b);
    check(r.size()==2&&r[0].id==312&&r[0].bytes==28&&r[0].clip_bytes==24&&!r[1].clip_bytes,"CAT collection boundaries");
    auto c=roster_cat_clip(b,r[0]);check(c.duration()==2&&c.channels().size()==1&&c.sample(0,2184)==42,"CAT constant channel");
    bool rejected=false;try{roster_cat_clip(b,r[1]);}catch(const std::runtime_error&){rejected=true;}check(rejected,"non-animation record");
    b[8]=1;rejected=false;try{roster_cat_records(b);}catch(const std::runtime_error&){rejected=true;}check(rejected,"overlapping records");
    std::cout<<"CAT collection offset, payload boundary and constant channel checks passed\n";
}
static void disc_test(const char* path){
    PSXDisc disc(path);RosterModelBuilder builder(disc);RosterClipCatalog catalog(disc);
    RosterResources resource(disc);
    auto pch=resource.member(resource.archive("DATA.BIG"),"DATA.BIG","wrestler.pch").data;
    auto ids=wrestler_pch::costume_indices(pch);
    std::map<std::string,std::set<unsigned>> by_archive;
    for(auto& e:catalog.entries())by_archive[e.archive].insert(e.record.id);
    for(unsigned row=0;row<64;++row){
        check(ids[row]==unsigned(roster_lock_ids[row]),"character ID mismatch");
        auto& available=by_archive.at(catalog.roster_archive(row));
        for(unsigned field=0;field<155;++field){
            auto id=tex_le(pch,12+508*row+(field==154?494:42+2*field),2);
            if(id!=65535&&id)check(available.contains(id)&&!catalog.move_name(id).empty(),"preset animation mismatch");
        }
    }
    check(catalog.roster_archive(30)=="jj.cat"&&catalog.move_name(266)=="GR - The Stroke","Jarrett mapping");
    auto model=builder.build(0,0);unsigned good=0,motion=0;uint64_t frames=0;
    std::set<std::pair<std::string,uint32_t>> unsupported;
    check(catalog.entries().size()==4753,"original CAT catalogue size");
    for(size_t i=0;i<catalog.entries().size();++i){
        try{
            auto cat=catalog.load(i);builder.sample(model,cat,0);auto initial=model.mesh.vertices;
            bool moves=false;
            for(unsigned f=1;f<cat.duration();++f){builder.sample(model,cat,f*2184);moves|=model.mesh.vertices!=initial;++frames;}
            ++good;if(moves)++motion;
        }catch(const std::exception&){
            const auto& r=catalog.entries()[i];unsupported.emplace(r.archive,r.record.id);
        }
    }
    const std::set<std::pair<std::string,uint32_t>> expected={
        {"base.cat",37},{"base.cat",44},{"base.cat",111},{"base.cat",113},{"base.cat",120},
        {"base.cat",122},{"base.cat",131},{"base.cat",142},{"idle.cat",37}};
    check(unsupported==expected&&good==4744&&motion==4738,"original CAT sampling regression");
    std::cout<<good<<" clips sampled successfully ("<<motion<<" with motion); "<<frames<<" additional frame samples; "<<unsupported.size()<<" known unsupported records\n";
}
int main(int argc,char**argv){try{synthetic();if(argc>1)disc_test(argv[1]);return 0;}catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}}

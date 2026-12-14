#include "roster_model.hpp"
#include "roster_core.hpp"
#include "wrestler_costume_index.hpp"
#include "roster_cat_archive.hpp"
#include "roster_cat_csv.hpp"
#include <sstream>
#include "roster_animation_scene.hpp"
#include <iostream>
#include <set>
using namespace wcw;
static void check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
static void synthetic(){
    // Two collection entries: one valid constant-channel format 6 clip,
    // with trailing non-skeletal payload bytes; one empty record.
    Bytes clip(24);clip[1]=6;clip[3]=1;clip[4]=8;clip[8]=24;clip[10]=1;clip[12]=1;clip[14]=2;
    clip[20]=42;
    Bytes b;mesh_u32(b,2);mesh_u32(b,0);mesh_u32(b,40);
    mesh_u32(b,312);mesh_u32(b,32);b.insert(b.end(),clip.begin(),clip.end());mesh_u32(b,1234);mesh_u32(b,5678);
    mesh_u32(b,4);mesh_u32(b,0);
    auto r=roster_cat_records(b);
    check(r.size()==2&&r[0].id==312&&r[0].bytes==32&&r[0].clip_bytes==24&&!r[1].clip_bytes,"CAT collection boundaries");
    auto c=roster_cat_clip(b,r[0]);check(c.duration()==2&&c.channels().size()==1&&c.sample(0,2184)==42,"CAT constant channel");
    check(c.sections().size()==1&&c.sections()[0].events==std::vector<CatEvent>{{1234,0,5678,0}},"CAT event data");
    bool rejected=false;try{roster_cat_clip(b,r[1]);}catch(const std::runtime_error&){rejected=true;}check(rejected,"non-animation record");
    b[8]=1;rejected=false;try{roster_cat_records(b);}catch(const std::runtime_error&){rejected=true;}check(rejected,"overlapping records");
    check(cat_root_component(0)==0&&cat_root_component(31)==0&&cat_root_component(32)==10&&cat_root_component(-1)==-11,"root fixed-point rounding");
    TrigTable query_trig{};query_trig[0]={0,4096};query_trig[1024]={4096,0};query_trig[3072]={-4096,0};
    const CatRootPosition actor{100,200,300},root_delta{10,20,30};
    check(cat_world_position_query(actor,0,0,root_delta,0,query_trig)==actor,"zero-time position query");
    check(cat_world_position_query(actor,0,0,root_delta,2184,query_trig)==CatRootPosition{90,220,270},"position query signs");
    check(cat_world_position_query(actor,1024,0,root_delta,2184,query_trig)==CatRootPosition{130,220,290},"position query yaw");
    check(cat_world_position_query(actor,0,1024,root_delta,2184,query_trig)==CatRootPosition{130,220,290},"position query runtime yaw correction");
    check(cat_world_position_query(CatRootPosition{32767,32767,-32768},0,0,CatRootPosition{-1,1,1},2184,query_trig)==CatRootPosition{-32768,-32768,32767},"position query signed wrapping");
    // Linked actors are composed in their authored shared coordinate system.
    RosterPlayback pa,pb;
    pa.ticks=pb.ticks=2184;
    pa.mesh.vertices={{0,0,0}};pb.mesh.vertices={{0,0,323}};
    pa.bounds.include(pa.mesh.vertices);pb.bounds.include(pb.mesh.vertices);
    pa.textures["roster"]={};pb.textures["roster"]={};
    pa.pose=[v=pa.mesh.vertices](uint32_t){return v;};
    pb.pose=[v=pb.mesh.vertices](uint32_t){return v;};
    auto authored=compare_roster_playback(std::move(pa),std::move(pb));
    check(authored.pose(0)==RosterVertices{{0,0,0},{0,0,323}},"paired root placement must not add a bounding-box gap");
    // Three constant mode-1 root channels with distinct axes.
    Bytes root(40);root[1]=6;root[3]=1;root[4]=8;root[8]=40;root[10]=3;root[14]=2;
    for(unsigned i=0;i<3;++i){
        uint32_t word=(26u<<27)|(i<<25)|(1u<<23);
        for(unsigned j=0;j<4;++j)root[16+i*8+j]=uint8_t(word>>(j*8));
        uint16_t raw=uint16_t(int16_t(32*(int(i)-1)));
        root[20+i*8]=uint8_t(raw);root[21+i*8]=uint8_t(raw>>8);
    }
    CatNative root_clip(root);
    check(sample_cat_root(root_clip,cat_root_channels(root_clip),0)==CatRootPosition{-11,0,10},"root track axes");
    // Two section headers are contiguous; each key stream is followed by
    // its own event records. The second section uses its own frame count.
    Bytes multi(60);multi[1]=6;multi[3]=2;multi[4]=8;multi[6]=24;
    multi[8]=41;multi[10]=1;multi[12]=1;multi[14]=3;
    multi[24]=50;multi[26]=1;multi[28]=1;multi[30]=2;
    auto descriptor=[&](size_t at,unsigned offset){
        uint32_t word=offset|(1u<<18)|(1u<<23);
        for(unsigned j=0;j<4;++j)multi[at+j]=uint8_t(word>>(j*8));
    };
    descriptor(16,40);descriptor(32,49);multi[40]=5;multi[41]=1;multi[43]=3;
    multi[49]=2;multi[50]=1;multi[52]=3;multi[58]=multi[59]=0xcd;
    CatNative two(multi);
    check(two.sections().size()==2&&two.sections()[1].duration==2,"two CAT sections");
    check(two.sample(0,0,0)==8&&two.sample(0,0,2184)==0&&two.sample(0,0,4368)==8,"primary samples");
    check(two.sample(1,0,0)==0&&two.sample(1,0,2184)==8,"secondary samples");
    check(two.sections()[0].events==two.sections()[1].events,"preserve duplicate events");
    std::ostringstream csv;auto result=write_cat_csv(csv,{"example.cat",{1,2,0,60,41}},two);
    check(result.samples==5&&result.events==2&&!result.unavailable,"CAT CSV data counts");
    check(csv.str().find("event,example.cat,2,1,1,2")!=std::string::npos,"CAT CSV secondary events");
    // A 16-bit per-frame key stream cannot read the event bytes as its final key.
    auto truncated=multi;truncated[18]=uint8_t((truncated[18]&3)|(16u<<2)|(1u<<7));
    CatNative partial_section(truncated);
    rejected=false;try{(void)partial_section.sample(0,0,2184);}catch(const std::runtime_error&){rejected=true;}
    check(rejected,"key range cannot consume event");
    std::ostringstream partial_csv;auto partial_result=write_cat_csv(partial_csv,{"example.cat",{1,2,0,60,41}},partial_section);
    check(partial_result.events==2&&partial_result.unavailable==3&&partial_csv.str().find("CAT bounds")!=std::string::npos,"CAT CSV unavailable samples");
    auto bad_sections=multi;bad_sections[6]=8;
    rejected=false;try{CatNative bad(bad_sections);}catch(const std::runtime_error&){rejected=true;}
    check(rejected,"overlapping section descriptors");
    // Minimal valid wrestler.pch layout with explicit duplicate assignment,
    // extra field, move name and link. No game data required for this test.
    constexpr size_t pool=0xd344,table=0x9654;
    Bytes pch(pool+9);
    auto put=[&](size_t p,uint32_t v,unsigned width){for(unsigned j=0;j<width;++j)pch.at(p+j)=uint8_t(v>>(8*j));};
    put(0,0x5248434b,4);put(4,64,4);put(8,508,4);put(table-4,557,4);put(pool-4,9,4);
    for(unsigned w=0;w<64;++w){
        auto at=12+w*508;pch[at+504]='J';pch[at+505]='J';
        for(unsigned j=0;j<155;++j)put(at+(j==154?494:42+2*j),65535,2);
    }
    for(unsigned i=0;i<557;++i){
        put(table+28*i,0,4);put(table+28*i+4,5,4);
        for(unsigned j=0;j<4;++j)put(table+28*i+14+2*j,65535,2);
    }
    const unsigned char strings[]={'M','o','v','e',0,'C','A','T',0};
    std::copy(std::begin(strings),std::end(strings),pch.begin()+pool);
    put(12+42,266,2);put(12+44,266,2);put(12+494,300,2);put(table+28*266+14,267,2);
    auto t=read_roster_move_table(pch);
    check(t.presets[0].archive=="jj.cat"&&t.presets[0].assigned()==std::set<unsigned>{266,300},"preset assignments");
    check(t.moves[266].name=="Move"&&t.moves[266].code=="CAT"&&t.moves[266].links[0]==267,"move strings/links");
    put(table+28*266+14,557,2);rejected=false;
    try{read_roster_move_table(pch);}catch(const std::runtime_error&){rejected=true;}check(rejected,"bad move link");
    put(table+28*266+14,267,2);put(table+28*266+4,9,4);rejected=false;
    try{read_roster_move_table(pch);}catch(const std::runtime_error&){rejected=true;}check(rejected,"bad move name offset");
    std::cout<<"CAT collection offset, payload boundary and constant channel checks passed\n";
}
static void disc_test(const char* path){
    PSXDisc disc(path);RosterModelBuilder builder(disc);RosterClipCatalog catalog(disc);
    RosterResources resource(disc);
    auto pch=resource.member(resource.archive("DATA.BIG"),"DATA.BIG","wrestler.pch").data;
    auto ids=wrestler_pch::costume_indices(pch);
    std::map<std::string,std::set<unsigned>> by_archive;
    for(auto& e:catalog.entries())by_archive[e.archive].insert(e.record.id);
    unsigned assigned_fields=0,assigned_count=0,linked_count=0,animated_costumes=0;
    size_t sampled_poses=0;
    std::set<size_t> assigned_records,linked_records;
    for(unsigned row=0;row<64;++row){
        check(ids[row]==unsigned(roster_lock_ids[row]),"character ID mismatch");
        auto bank=catalog.roster_archive(row);
        auto& available=by_archive.at(bank);
        std::set<unsigned> assigned;
        for(unsigned field=0;field<155;++field){
            auto id=tex_le(pch,12+508*row+(field==154?494:42+2*field),2);
            check(catalog.preset(row).fields[field]==id,"raw assignment field mismatch");
            if(id!=65535&&id){
                check(available.contains(id)&&!catalog.move_name(id).empty()&&!catalog.move_code(id).empty(),"preset animation mismatch");
                assigned.insert(id);++assigned_fields;
            }
        }
        auto clips=catalog.assigned_clips(row);
        std::set<unsigned> actual;
        for(auto index:clips){
            auto& r=catalog.entries().at(index);
            check(r.archive==bank,"wrong wrestler variant");
            actual.insert(r.record.id);
            auto linked=catalog.linked_clips(index);linked_count+=unsigned(linked.size());
            assigned_records.insert(index);for(auto l:linked)linked_records.insert(l.index);
            // Each original link field must resolve to the corresponding
            // exact record in either the selected bank or BASE.
            unsigned expected=0;
            for(unsigned field=14;field<=20;field+=2){
                auto id=tex_le(pch,0x9654+28*r.record.id+field,2);
                if(id==65535)continue;
                ++expected;
                auto n=std::count_if(linked.begin(),linked.end(),[&](auto l){
                    auto& entry=catalog.entries().at(l.index);
                    return l.field==field&&l.id==id&&entry.record.id==id&&(entry.archive==bank||entry.archive=="base.cat");
                });
                check(n==1,"linked record mismatch");
            }
            check(expected==linked.size(),"unexpected linked records");
        }
        check(actual==assigned&&clips.size()==assigned.size(),"assigned clip coverage");
        assigned_count+=unsigned(clips.size());
        // Exercise all four costumes with every distinct assigned animation,
        // using first, midpoint and last frame on each actual body/hair model.
        for(unsigned costume=0;costume<4;++costume){
            auto model=builder.build(row,costume);
            for(auto index:clips){
                auto cat=catalog.load(index);
                for(auto frame:{0u,cat.duration()/2,cat.duration()-1}){
                    builder.sample(model,cat,frame*2184);
                    check(model.mesh.vertices.size()==model.local.size(),"animated roster vertices");
                    for(auto& v:model.mesh.vertices)for(auto x:v)check(std::isfinite(x),"nonfinite animated vertex");
                    ++sampled_poses;
                }
            }
            ++animated_costumes;
        }
    }
    check(assigned_fields==4418&&assigned_count==2365&&linked_count==4459&&animated_costumes==256&&sampled_poses==28380,"all roster coverage counts");
    std::cout<<assigned_fields<<" assignment fields; "<<assigned_count<<" distinct wrestler clips; "<<linked_count<<" exact linked clip references; "<<animated_costumes<<" costumes; "<<sampled_poses<<" pose samples\n";
    check(catalog.roster_archive(30)=="jj.cat"&&catalog.move_name(266)=="GR - The Stroke","Jarrett mapping");
    auto jj=catalog.find("jj.cat",266);
    check(jj.size()==1,"Jarrett Stroke record");
    auto links=catalog.linked_clips(jj[0]);
    check(std::any_of(links.begin(),links.end(),[](auto l){return l.id==267&&l.field==14;}),"Stroke linked defense");
    auto link=*std::find_if(links.begin(),links.end(),[](auto l){return l.id==267&&l.field==14;});
    // Real native seam blend must alter only linked source vertices.
    auto seam=builder.build(30,0);auto stroke=catalog.load(jj[0]);
    auto tr=sampleTransforms(stroke,(stroke.duration()/2)*2184,builder.base,{builder.base[26],{0,0,0}},builder.trig,originalOffsets);
    auto raw=roster_pose_vertices(seam.local,seam.ids,tr);
    auto adjusted=roster_pose_vertices(seam.local,seam.ids,tr,seam.links);
    std::set<size_t> linked_sources;size_t modified=0;
    for(auto l:seam.links){linked_sources.insert(l.source);if(l.weight==128)check(raw[l.source]==adjusted[l.source],"original full source weight");}
    for(size_t i=0;i<raw.size();++i)if(raw[i]!=adjusted[i]){check(linked_sources.contains(i),"unexpected seam change");++modified;}
    check(modified>0,"real animation seam motion");
    // A partial root track must not abort an otherwise supported animation.
    auto partial_indices=catalog.find("jj.cat",489);
    check(partial_indices.size()==1,"partial root reference");
    auto partial=roster_playback(builder.build(30,0),catalog.load(partial_indices[0]),builder);
    check(partial.root_positions(0).at(0).has_value(),"initial root readable");
    check(!partial.root_positions(partial.ticks-2184).at(0).has_value(),"final root unavailable");
    check(partial.pose(partial.ticks-2184).size()==partial.mesh.vertices.size(),"partial root rotation still playable");
    auto last_valid=partial.ticks-2184;
    while(last_valid&&!partial.root_positions(last_valid).at(0))last_valid-=2184;
    auto held=partial.root_positions(last_valid).at(0);
    check(held.has_value(),"readable previous root");
    auto partial_model=builder.build(30,0);
    auto partial_cat=catalog.load(partial_indices[0]);
    builder.sample(partial_model,partial_cat,partial.ticks-2184);
    for(auto& v:partial_model.mesh.vertices)for(unsigned j=0;j<3;++j)v[j]+=(*held)[j];
    check(partial.pose(partial.ticks-2184)==partial_model.mesh.vertices,"partial root holds actual last readable position");

    auto a=roster_playback(builder.build(30,0),catalog.load(jj[0]),builder);
    auto b=roster_playback(builder.build(1,1,0,1),catalog.load(link.index),builder);
    auto na=a.mesh.vertices.size(),nb=b.mesh.vertices.size();
    auto nfaces=a.mesh.faces.size()+b.mesh.faces.size();
    auto ticks=std::max(a.ticks,b.ticks);
    auto pose_a=a.pose,pose_b=b.pose;
    auto pair=compare_roster_playback(std::move(a),std::move(b));
    check(pair.mesh.vertices.size()==na+nb&&pair.mesh.faces.size()==nfaces&&pair.ticks==ticks&&pair.textures.size()==2,"comparison scene");
    check(pair.pose(0)==pair.mesh.vertices,"initial comparison frame");
    check(pair.root_positions(0).size()==2,"two independent root tracks");
    for(uint32_t tick=0;tick<ticks;tick+=2184){
        auto vertices=pair.pose(tick);
        check(vertices.size()==na+nb,"comparison vertex count");
        for(auto v:vertices)for(unsigned j=0;j<3;++j)
            check(v[j]>=pair.bounds.lo[j]&&v[j]<=pair.bounds.hi[j],"comparison envelope");
        auto va=pose_a(tick),vb=pose_b(tick);
        va.insert(va.end(),vb.begin(),vb.end());
        check(vertices==va,"linked pose must preserve authored positions");
    }
    check(pair.textures.at("roster").width==256&&pair.textures.at("linked_roster").width==256,"separate source atlas sizes");
    check(!make_vulkan_mesh(pair.mesh,pair.textures).payload.empty(),"two wrestler Vulkan payload");
    std::cout<<"Jarrett Stroke / linked defense: synchronized comparison and separate 256x256 textures verified\n";
    // User's Rocker Dropper recording: Custom E attacker/defender 236/237.
    // Compare every frame to the independent unplaced skeleton + raw root.
    auto ra=catalog.find("ze.cat",236),rb=catalog.find("ze.cat",237);
    check(ra.size()==1&&rb.size()==1,"Rocker Dropper source clips");
    auto ca=catalog.load(ra[0]),cb=catalog.load(rb[0]);
    check(ca.duration()==169&&cb.duration()==169,"Rocker Dropper duration");
    auto ma=builder.build(16,0),mb=builder.build(16,0,0,1);
    auto ap=roster_playback(ma,ca,builder),bp=roster_playback(mb,cb,builder);
    check(ap.root_positions(0).at(0)==CatRootPosition{-11,302,0}
       &&bp.root_positions(0).at(0)==CatRootPosition{0,302,323},"Rocker Dropper authored starting roots");
    auto rd=compare_roster_playback(std::move(ap),std::move(bp));
    for(uint32_t t=0;t<rd.ticks;t+=2184){
        builder.sample(ma,ca,t);builder.sample(mb,cb,t);
        auto roots=rd.root_positions(t);
        check(roots.size()==2&&roots[0]&&roots[1],"Rocker Dropper root coverage");
        auto expected=ma.mesh.vertices;
        for(auto& v:expected)for(unsigned j=0;j<3;++j)v[j]+=(*roots[0])[j];
        for(auto v:mb.mesh.vertices){for(unsigned j=0;j<3;++j)v[j]+=(*roots[1])[j];expected.push_back(v);}
        check(rd.pose(t)==expected,"Rocker Dropper shared root pose");
    }
    auto first=rd.pose(0);RosterBounds ba,bb;
    ba.include(RosterVertices(first.begin(),first.begin()+ma.local.size()));
    bb.include(RosterVertices(first.begin()+ma.local.size(),first.end()));
    check(std::abs(ba.lo[1]-bb.lo[1])<=2&&ba.hi[2]>=bb.lo[2]&&bb.hi[2]>=ba.lo[2],"Rocker Dropper initial ground and contact envelope");
    std::cout<<"Rocker Dropper: 169 shared-space frames, initial ground/contact envelope verified\n";
    auto model=builder.build(0,0);unsigned good=0,motion=0;uint64_t frames=0;
    std::set<std::pair<std::string,uint32_t>> unsupported;
    unsigned root_tracks=0,partial_roots=0;uint64_t root_frames=0,missing_root_frames=0;
    unsigned two_section=0,aux_complete=0,aux_bad=0,aux_durations_differ=0;
    unsigned event_count=0,aux_events=0,header_refs=0,other_refs=0,invalid_refs=0;
    unsigned anomalous_records=0,anomalous_assigned=0,anomalous_linked=0;
    std::set<std::pair<std::string,uint32_t>> aux_unsupported;
    check(catalog.entries().size()==4753,"original CAT catalogue size");
    for(size_t i=0;i<catalog.entries().size();++i){
        // Root translations are separate from pose channels, including the
        // nine clips that currently have unsupported rotation timing maps.
        auto rootcat=catalog.load(i);auto channels=cat_root_channels(rootcat);
        unsigned anomalies=0;
        for(size_t k=0;k<rootcat.sections().size();++k){
            const auto& s=rootcat.sections()[k];
            event_count+=unsigned(s.events.size());
            for(size_t j=0;j<s.channels.size();++j){
                auto ref=rootcat.timing_reference(k,j);
                header_refs+=ref==CatTimingReference::referenced_header;
                other_refs+=ref==CatTimingReference::referenced_nonbitmap;
                invalid_refs+=ref==CatTimingReference::invalid_index;
                anomalies+=ref==CatTimingReference::referenced_header||ref==CatTimingReference::referenced_nonbitmap||ref==CatTimingReference::invalid_index;
            }
        }
        if(anomalies){++anomalous_records;anomalous_assigned+=assigned_records.contains(i);anomalous_linked+=linked_records.contains(i);}
        if(rootcat.sections().size()==2){
            ++two_section;const auto& a=rootcat.sections()[1];
            check(a.channels.size()==6&&a.events==rootcat.sections()[0].events,"auxiliary section structure");
            aux_events+=unsigned(a.events.size());aux_durations_differ+=a.duration!=rootcat.duration();
            bool complete=true;
            for(unsigned f=0;f<a.duration;++f)for(size_t j=0;j<a.channels.size();++j){
                try{(void)rootcat.sample(1,j,f*2184);}
                catch(const std::exception&){complete=false;++aux_bad;}
            }
            if(complete)++aux_complete;else {auto& r=catalog.entries()[i];aux_unsupported.emplace(r.archive,r.record.id);}
        }else check(rootcat.sections().size()==1,"CAT section count");
        bool partial=false;
        for(unsigned f=0;f<rootcat.duration();++f){
            try{(void)sample_cat_root(rootcat,channels,f*2184);++root_frames;}
            catch(const std::runtime_error& e){
                check(std::string(e.what())=="CAT bounds","unexpected root decoder error");
                partial=true;++missing_root_frames;
            }
        }
        if(partial)++partial_roots;
        ++root_tracks;
        try{
            auto cat=catalog.load(i);builder.sample(model,cat,0);auto initial=model.mesh.vertices;
            bool moves=false;
            for(unsigned f=1;f<cat.duration();++f){builder.sample(model,cat,f*2184);moves|=model.mesh.vertices!=initial;++frames;}
            ++good;if(moves)++motion;
        }catch(const std::exception&){
            const auto& r=catalog.entries()[i];unsupported.emplace(r.archive,r.record.id);
        }
    }
    check(two_section==35&&aux_complete==34&&aux_unsupported==std::set<std::pair<std::string,uint32_t>>{{"base.cat",120}}&&aux_events==76&&aux_durations_differ==2&&event_count==25065,"all CAT sections and events");
    std::cout<<two_section<<" two-section records; "<<aux_complete<<" complete auxiliary tracks, "<<aux_bad<<" unavailable samples; "<<event_count<<" preserved events; "<<header_refs<<" header-backed timing refs; "<<other_refs<<" nonbitmap refs; "<<invalid_refs<<" invalid refs\n";
    check(header_refs==1092&&other_refs==9&&invalid_refs==10&&anomalous_records==417&&anomalous_assigned==130&&anomalous_linked==157,"timing reference audit");
    std::cout<<anomalous_records<<" anomalous records; "<<anomalous_assigned<<" assigned and "<<anomalous_linked<<" linked records (overlap possible)\n";
    check(root_tracks==4753&&partial_roots==43&&root_frames==388845&&missing_root_frames==247,"root track coverage");
    std::cout<<root_tracks<<" root tracks, "<<root_tracks-partial_roots<<" complete; "<<root_frames<<" readable frame samples, "<<missing_root_frames<<" out-of-bounds frames in "<<partial_roots<<" tracks\n";
    const std::set<std::pair<std::string,uint32_t>> expected={
        {"base.cat",37},{"base.cat",44},{"base.cat",111},{"base.cat",113},{"base.cat",120},
        {"base.cat",122},{"base.cat",131},{"base.cat",142},{"idle.cat",37}};
    check(unsupported==expected&&good==4744&&motion==4738,"original CAT sampling regression");
    std::cout<<good<<" clips sampled successfully ("<<motion<<" with motion); "<<frames<<" additional frame samples; "<<unsupported.size()<<" known unsupported records\n";
}
int main(int argc,char**argv){try{synthetic();if(argc>1)disc_test(argv[1]);return 0;}catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}}

#pragma once
#include "roster_cat_archive.hpp"
#include <ostream>
#include <fstream>
#include <array>
namespace wcw {
inline const char* cat_reference_label(CatTimingReference r){
    switch(r){
    case CatTimingReference::not_applicable:return "not_applicable";
    case CatTimingReference::inline_bitmap:return "inline_bitmap";
    case CatTimingReference::referenced_bitmap:return "referenced_bitmap";
    case CatTimingReference::referenced_header:return "header_offset_reference";
    case CatTimingReference::referenced_nonbitmap:return "nonbitmap_reference";
    case CatTimingReference::invalid_index:return "invalid_index";
    }
    return "unknown";
}
struct CatCsvResult {size_t samples{},unavailable{},events{};};
// Use original archive, ID and ordinal as a stable identity. Export raw
// event halfwords and raw decoded channel samples, not guessed event names
// or reconstructed game positions. Missing samples remain empty.
inline CatCsvResult write_cat_csv(std::ostream& out,const RosterClipRef& ref,const CatNative& cat){
    out<<"record,archive,move_id,ordinal,section,section_frames,channel,group,axis,mode,bit_width,offset,base,scale,timing_reference,frame_or_event_word0,tick,decoded_value,event_word1,event_word2,event_word3,status\n";
    CatCsvResult result;
    auto write=[&](const std::array<std::string,22>& row){
        for(size_t i=0;i<row.size();++i){
            if(i)out<<',';
            const auto& field=row[i];
            if(field.find_first_of(",\"\r\n")==std::string::npos)out<<field;
            else{out<<'"';for(char ch:field){if(ch=='"')out<<'"';out<<ch;}out<<'"';}
        }
        out<<'\n';
    };
    for(size_t k=0;k<cat.sections().size();++k){
        const auto& section=cat.sections()[k];
        std::array<std::string,22> common{};
        common[1]=ref.archive;common[2]=std::to_string(ref.record.id);common[3]=std::to_string(ref.record.ordinal);
        common[4]=std::to_string(k);common[5]=std::to_string(section.duration);
        for(size_t i=0;i<section.channels.size();++i){
            auto row=common;const auto& ch=section.channels[i];auto w=ch.word;
            row[0]="sample";row[6]=std::to_string(i);row[7]=std::to_string(w>>27);row[8]=std::to_string((w>>25)&3);
            row[9]=std::to_string((w>>23)&3);row[10]=std::to_string((w>>18)&31);row[11]=std::to_string(w&0x3ffff);
            row[12]=std::to_string(ch.base);row[13]=std::to_string(ch.scale);
            auto timing=cat.timing_reference(k,i);row[14]=cat_reference_label(timing);
            bool anomalous=timing==CatTimingReference::referenced_header||timing==CatTimingReference::referenced_nonbitmap;
            for(unsigned f=0;f<section.duration;++f){
                row[15]=std::to_string(f);row[16]=std::to_string(f*2184);row[17].clear();
                try{row[17]=std::to_string(cat.sample(k,i,f*2184));row[21]=anomalous?"decoded_candidate":"decoded";}
                catch(const std::runtime_error& e){row[21]=e.what();++result.unavailable;}
                ++result.samples;write(row);
            }
        }
        for(auto e:section.events){
            auto row=common;row[0]="event";row[15]=std::to_string(e[0]);row[18]=std::to_string(e[1]);
            row[19]=std::to_string(e[2]);row[20]=std::to_string(e[3]);row[21]="raw_event";write(row);++result.events;
        }
    }
    if(!out)throw std::runtime_error("Cannot write CAT CSV");
    return result;
}
inline CatCsvResult export_cat_csv(const std::filesystem::path& path,const RosterClipRef& ref,const CatNative& cat){
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    if(!out)throw std::runtime_error("Cannot open CAT CSV");
    auto result=write_cat_csv(out,ref,cat);out.close();if(!out)throw std::runtime_error("Cannot close CAT CSV");
    return result;
}
}

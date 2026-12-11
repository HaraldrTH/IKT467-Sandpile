#pragma once
#include "sandpile.hpp"
#include <filesystem>
#include <array>
#include <sstream>
#include <set>
#include <fstream>
#include <iomanip>
#include <map>
#include <stdexcept>
#include <string>

namespace sandpile {
namespace fs = std::filesystem;
struct Frequencies {
    std::map<std::uint64_t,std::uint64_t> duration,distance_squared_x4,topplings,toppled_cells,peak_simultaneous;
    std::uint64_t recorded=0;
    std::array<bool,5> selected{{true,true,true,true,true}};
    void select_metrics(const std::string& csv){
        selected.fill(false);
        if(csv=="all"){selected.fill(true);return;}
        const std::array<std::string,5> names{{"duration","distance","topplings","toppled_cells","peak_topples"}};
        std::stringstream ss(csv);std::string token;int count=0;
        while(std::getline(ss,token,',')){
            auto it=std::find(names.begin(),names.end(),token);
            if(it==names.end())throw std::invalid_argument("unknown selected metric: "+token);
            const auto index=static_cast<std::size_t>(it-names.begin());
            if(selected[index])throw std::invalid_argument("duplicate selected metric: "+token);
            selected[index]=true;++count;
        }
        if(count==0)throw std::invalid_argument("select at least one metric");
    }
    void record(const Outcome& o) {
        if(selected[0])++duration[o.duration];
        if(selected[1])++distance_squared_x4[o.distance_squared_x4];
        if(selected[2])++topplings[o.topplings];
        if(selected[3])++toppled_cells[o.toppled_cells];
        if(selected[4])++peak_simultaneous[o.peak_simultaneous];
        ++recorded;
    }
    void merge(const Frequencies& o) {
        if(selected!=o.selected)throw std::invalid_argument("cannot merge frequencies with different selected metrics");
        auto add=[](auto& a,const auto& b){for(const auto& [key,value]:b)a[key]+=value;};
        add(duration,o.duration);add(distance_squared_x4,o.distance_squared_x4);
        add(topplings,o.topplings);add(toppled_cells,o.toppled_cells);
        add(peak_simultaneous,o.peak_simultaneous);recorded+=o.recorded;
    }
    void export_to(const fs::path& folder) const {
        fs::create_directories(folder);
        const auto write=[&](const char* filename,const char* field,const auto& values){
            std::ofstream f(folder/filename,std::ios::binary);
            if(!f)throw std::runtime_error("cannot write "+(folder/filename).string());
            f<<field<<",frequency\n";
            for(const auto& [key,count]:values) f<<key<<','<<count<<'\n';
            if(!f)throw std::runtime_error("file write failed");
        };
        if(selected[0])write("duration_frequency.csv","duration",duration);
        if(selected[1])write("distance_squared_x4_frequency.csv","distance_squared_x4",distance_squared_x4);
        if(selected[2])write("topplings_frequency.csv","topplings",topplings);
        if(selected[3])write("toppled_cells_frequency.csv","toppled_cells",toppled_cells);
        if(selected[4])write("peak_topples_frequency.csv","peak_simultaneous",peak_simultaneous);
    }
};
inline std::uint64_t splitmix64(std::uint64_t x){
    x+=0x9e3779b97f4a7c15ULL;
    x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;
    x=(x^(x>>27))*0x94d049bb133111ebULL;
    return x^(x>>31);
}
}

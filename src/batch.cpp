#include "experiment.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>
#include <system_error>
#include <csignal>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace sandpile;
namespace fs=std::filesystem;
static volatile std::sig_atomic_t stop_requested=0;
void on_interrupt(int){stop_requested=1;}
struct Options {
    std::vector<GeometryKind> geometries{GeometryKind::Square4};
    std::vector<int> sizes{20};
    std::vector<Stress> thresholds{9};
    std::uint64_t trials=3,additions=1000,base_seed=12345,save_every=1000,max_total_additions=50000000;
    Stress excess_min=1,excess_max=3;
    std::uint64_t max_cells=2000000,progress_trials=250,progress_ms=500,analytics_ms=1500;
    bool live_analytics=false;
    std::string output_mode="compact",algorithm="active",threshold_mode="absolute",metrics="all";
    fs::path output="results/batch_001",stop_file,initial_csv,sequence_csv;
    std::uint64_t max_memory_mib=1024;
};
std::vector<std::string> split(const std::string& s,char ch){
    std::stringstream ss(s);std::string part;std::vector<std::string> a;
    while(std::getline(ss,part,ch)){if(part.empty())throw std::invalid_argument("empty item");a.push_back(part);}
    if(a.empty())throw std::invalid_argument("empty parameter range");return a;
}
std::vector<int> sizes_of(const std::string& text){
    std::vector<int> a;
    for(const auto& piece:split(text,',')){
        if(piece.find(':')==std::string::npos){a.push_back(std::stoi(piece));continue;}
        const auto p=split(piece,':');
        if(p.size()!=3)throw std::invalid_argument("size range must be start:end:step");
        const int lo=std::stoi(p[0]), hi=std::stoi(p[1]), step=std::stoi(p[2]);
        if(lo<3||hi<lo||hi>10000||step<=0||(hi-lo)/step>9999)
            throw std::invalid_argument("invalid sizes range");
        for(int n=lo;n<=hi;n+=step)a.push_back(n);
    }
    if(a.size()>10000)throw std::invalid_argument("too many size values");
    for(int v:a)if(v<3 || v>10000)throw std::invalid_argument("size must be in 3..10000");
    return a;
}
std::vector<Stress> thresholds_of(const std::string& text){
    std::vector<Stress> out;
    for(const auto& piece:split(text,',')){
        if(piece.find(':')==std::string::npos){out.push_back(std::stoll(piece));continue;}
        auto p=split(piece,':');
        if(p.size()!=3)throw std::invalid_argument("threshold range must be start:end:step");
        const Stress first=std::stoll(p[0]),last=std::stoll(p[1]),step=std::stoll(p[2]);
        if(first<1||last<first||last>1000000000||step<1||(last-first)/step>9999)
            throw std::invalid_argument("invalid threshold range");
        for(Stress i=first;i<=last;i+=step)out.push_back(i);
    }
    if(out.size()>10000)throw std::invalid_argument("too many thresholds");
    return out;
}
template<class T> void unique_values(std::vector<T>& v){
    std::set<T> s(v.begin(),v.end());v.assign(s.begin(),s.end());
}
std::string dir_name(const char* tag,std::uint64_t value){
    std::ostringstream os;os<<tag<<'_'<<std::setw(4)<<std::setfill('0')<<value;return os.str();
}
Options parse(int argc,char** argv){
    Options o;
    for(int i=1;i<argc;i+=2){
        if(i+1>=argc)throw std::invalid_argument("each option requires a value");
        const std::string name=argv[i],value=argv[i+1];
        if(name=="--geometries"){o.geometries.clear();for(const auto& g:split(value,','))o.geometries.push_back(parse_geometry(g));}
        else if(name=="--sizes")o.sizes=sizes_of(value);
        else if(name=="--thresholds")o.thresholds=thresholds_of(value);
        else if(name=="--threshold-mode")o.threshold_mode=value;
        else if(name=="--trials")o.trials=std::stoull(value);
        else if(name=="--additions")o.additions=std::stoull(value);
        else if(name=="--initial-excess-min")o.excess_min=std::stoll(value);
        else if(name=="--initial-excess-max")o.excess_max=std::stoll(value);
        else if(name=="--seed")o.base_seed=std::stoull(value);
        else if(name=="--save-every")o.save_every=std::stoull(value);
        else if(name=="--max-cells")o.max_cells=std::stoull(value);
        else if(name=="--max-memory-mib")o.max_memory_mib=std::stoull(value);
        else if(name=="--max-total-additions")o.max_total_additions=std::stoull(value);
        else if(name=="--output")o.output=value;
        else if(name=="--stop-file")o.stop_file=value;
        else if(name=="--progress-trials")o.progress_trials=std::stoull(value);
        else if(name=="--progress-ms")o.progress_ms=std::stoull(value);
        else if(name=="--live-analytics")o.live_analytics=(value=="1");
        else if(name=="--analytics-ms")o.analytics_ms=std::stoull(value);
        else if(name=="--progress-every")o.progress_trials=std::stoull(value); // v9 compatibility
        else if(name=="--output-mode")o.output_mode=value;
        else if(name=="--algorithm")o.algorithm=value;
        else if(name=="--metrics")o.metrics=value;
        else if(name=="--initial-csv")o.initial_csv=value;
        else if(name=="--sequence-csv")o.sequence_csv=value;
        else throw std::invalid_argument("unknown option: "+name);
    }
    unique_values(o.geometries);unique_values(o.sizes);unique_values(o.thresholds);
    if(o.trials==0||o.additions==0||o.save_every==0||o.progress_trials==0||o.progress_ms==0||o.analytics_ms<100||o.max_memory_mib==0)throw std::invalid_argument("counts/intervals and memory budget must be positive");
    if(o.excess_min<1||o.excess_max<o.excess_min)throw std::invalid_argument("initial excess must be positive");
    if(o.geometries.empty()||o.sizes.empty()||o.thresholds.empty())throw std::invalid_argument("empty sweep");
    if(o.threshold_mode!="absolute"&&o.threshold_mode!="relative")throw std::invalid_argument("threshold-mode must be absolute or relative");
    {Frequencies test;test.select_metrics(o.metrics);} // preflight metrics validation
    if(o.max_memory_mib>1048576)throw std::invalid_argument("memory budget too large");
    if(o.output_mode!="compact"&&o.output_mode!="detailed")throw std::invalid_argument("output-mode must be compact or detailed");
    if(o.algorithm!="active"&&o.algorithm!="reference")throw std::invalid_argument("algorithm must be active or reference");
    if(!o.stop_file.empty()&&fs::exists(o.stop_file))throw std::invalid_argument("stop flag already exists");
    if(o.output.empty()||o.output==".")throw std::invalid_argument("choose output directory");
    return o;
}
struct Job {GeometryKind geometry;int side;Stress threshold;};
std::vector<Job> jobs_for(const Options& o){
    std::vector<Job> jobs;
    for(auto kind:o.geometries)for(int side:o.sizes)for(Stress value:o.thresholds){
        Geometry g(kind);
        if(o.threshold_mode=="relative"&&value<1)throw std::invalid_argument("relative threshold offsets must be >= 1");
        if(value>1000000000-g.degree())throw std::invalid_argument("threshold too large");
        const Stress limit=value+(o.threshold_mode=="relative"?g.degree():0);
        if(limit<=g.degree())throw std::invalid_argument(std::string("invalid combination: ")+g.name()+" requires threshold > "+std::to_string(g.degree()));
        if(limit>1000000000-o.excess_max)throw std::invalid_argument("threshold/excess exceeds supported range");
        const auto nn=static_cast<std::uint64_t>(side);
        const auto count=nn*nn*(g.is3d()?nn:1);
        if(count>o.max_cells)throw std::invalid_argument("lattice exceeds --max-cells budget");
        // Includes transient active frontiers, touched lists, and per-round results.
        const auto bytes=count*(o.algorithm=="active"?72ULL:40ULL);
        if(bytes>o.max_memory_mib*1024ULL*1024ULL)throw std::invalid_argument("estimated lattice memory exceeds --max-memory-mib budget");
        jobs.push_back({kind,side,limit});
    }
    if(jobs.size()>o.max_total_additions/o.additions/o.trials)throw std::invalid_argument("batch exceeds --max-total-additions budget");
    return jobs;
}
void write_metadata(const fs::path& path,const Job& job,std::uint64_t seed,std::uint64_t completed,std::uint64_t planned,
                    std::uint64_t lost_init,std::uint64_t lost_during,std::uint64_t total_topplings,
                    std::uint64_t final_stress,const char* status,std::uint64_t base_seed, Stress excess_min, Stress excess_max,const std::string& selected_metrics="all"){
    std::ofstream f(path);if(!f)throw std::runtime_error("cannot write metadata: "+path.string());
    f<<"{\n"
     <<"  \"geometry\": \""<<Geometry(job.geometry).name()<<"\",\n"
     <<"  \"side_length\": "<<job.side<<",\n"
     <<"  \"dimensions\": "<<Geometry(job.geometry).dimension()<<",\n"
     <<"  \"threshold\": "<<job.threshold<<",\n"
     <<"  \"nominal_neighbors\": "<<Geometry(job.geometry).degree()<<",\n"
     <<"  \"geometry_layout\": \""<<(job.geometry==GeometryKind::FCC12 ? "ABC close-packed triangular layers; six in-plane, three above, three below; unit-distance contacts" : "as specified by geometry code")<<"\",\n"
     <<"  \"topple_rule\": \"stress > threshold\",\n"
     <<"  \"boundary\": \"dissipate missing directions\",\n"
     <<"  \"selected_metrics\": \""<<selected_metrics<<"\",\n"
     <<"  \"base_seed\": "<<base_seed<<",\n"
     <<"  \"trial_seed\": "<<seed<<",\n"
     <<"  \"completed_additions\": "<<completed<<",\n"
     <<"  \"planned_additions\": "<<planned<<",\n"
     <<"  \"initial_boundary_loss\": "<<lost_init<<",\n"
     <<"  \"experiment_boundary_loss\": "<<lost_during<<",\n"
     <<"  \"total_topplings\": "<<total_topplings<<",\n"
     <<"  \"final_stress\": "<<final_stress<<",\n"
     <<"  \"distance_encoding\": \"distance_squared_x4; distance=sqrt(value)/2\",\n"
     <<"  \"initialization\": \"uniform integer threshold+excess_min..threshold+excess_max\",\n"
     <<"  \"initial_excess_min\": "<<excess_min<<",\n"
     <<"  \"initial_excess_max\": "<<excess_max<<",\n"
     <<"  \"status\": \""<<status<<"\"\n}\n";
    if(!f)throw std::runtime_error("metadata write failed");
}
void save_record(const fs::path& directory,const Frequencies& freq,const Job& job,std::uint64_t seed,
                 std::uint64_t completed,std::uint64_t planned,std::uint64_t init_loss,std::uint64_t loss,
                 std::uint64_t topplings,std::uint64_t final_stress,const char* status,std::uint64_t base_seed, Stress excess_min, Stress excess_max,const std::string& selected_metrics="all"){
    if(fs::exists(directory))throw std::runtime_error("checkpoint directory already exists: "+directory.string());
    const auto tmp=fs::path(directory.string()+".tmp");
    if(fs::exists(tmp))throw std::runtime_error("temporary checkpoint exists: "+tmp.string());
    fs::create_directories(tmp);
    freq.export_to(tmp);
    write_metadata(tmp/"parameters.json",job,seed,completed,planned,init_loss,loss,topplings,final_stress,status,base_seed,excess_min,excess_max,selected_metrics);
    // On Windows, newly written files/directories may briefly be held open by
    // antivirus or indexers. Retry only transient permission/sharing errors.
    // Do not overwrite an existing final folder, and leave .tmp intact if all
    // attempts fail so the already-written data can be recovered manually.
    constexpr int max_attempts=12;
    for(int attempt=1;attempt<=max_attempts;++attempt){
        if(fs::exists(directory))
            throw std::runtime_error("checkpoint destination appeared during save: "+directory.string()+
                                     "; temporary data remains at "+tmp.string());
        std::error_code ec;
        fs::rename(tmp,directory,ec);
        if(!ec)return;
        // Windows access denied (5), sharing violation (32), and lock violation
        // (33) are commonly transient. On other systems permission_denied is
        // also retryable, while errors such as invalid paths and disk failure aren't.
        const bool transient=(ec==std::errc::permission_denied)
#ifdef _WIN32
            || ec.value()==32 || ec.value()==33
#endif
            ;
        if(!transient || attempt==max_attempts)
            throw std::runtime_error("failed to finalize checkpoint after "+
                std::to_string(attempt)+" rename attempt(s): "+ec.message()+
                "; data preserved at "+tmp.string()+
                "; expected destination "+directory.string());
        std::this_thread::sleep_for(std::chrono::milliseconds(50*attempt));
    }
}
struct InputAddition{int r=0,c=0,z=0; Stress amount=1;};
std::vector<std::string> csv_fields(const std::string& line){return split(line,',');}
std::vector<InputAddition> load_additions(const fs::path& path){
    std::vector<InputAddition> result;
    if(path.empty())return result;
    std::ifstream f(path);if(!f)throw std::runtime_error("cannot read sequence: "+path.string());
    std::string line;std::size_t number=0;
    while(std::getline(f,line)){
        ++number;if(line.empty()||line[0]=='#')continue;
        auto fields=csv_fields(line);
        if(number==1 && (line.find("row")!=std::string::npos||line.find("r,")==0))continue;
        if(fields.size()!=3&&fields.size()!=4)throw std::invalid_argument("sequence CSV: expected row,col,[z,]amount");
        InputAddition a; a.r=std::stoi(fields[0]);a.c=std::stoi(fields[1]);
        if(fields.size()==4){a.z=std::stoi(fields[2]);a.amount=std::stoll(fields[3]);}
        else a.amount=std::stoll(fields[2]);
        if(a.amount<1)throw std::invalid_argument("sequence amount must be positive");
        result.push_back(a);
    }
    if(result.empty())throw std::invalid_argument("empty controlled sequence");return result;
}
std::vector<Stress> load_lattice_values(const fs::path& path,const Job& job){
    if(path.empty())return {};
    const auto n=static_cast<std::size_t>(job.side),count=n*n*(Geometry(job.geometry).is3d()?n:1);
    std::vector<Stress> values(count,-1);
    std::ifstream f(path);if(!f)throw std::runtime_error("cannot read initial CSV: "+path.string());
    std::string line;std::size_t number=0;
    while(std::getline(f,line)){
        ++number;if(line.empty()||line[0]=='#')continue;
        auto fields=csv_fields(line);
        if(number==1 && line.find("row")!=std::string::npos)continue;
        if(fields.size()!=3&&fields.size()!=4)throw std::invalid_argument("initial CSV: expected row,col,[z,]stress");
        int r=std::stoi(fields[0]),c=std::stoi(fields[1]),z=fields.size()==4?std::stoi(fields[2]):0;
        Stress s=std::stoll(fields.back());
        if(r<0||c<0||z<0||r>=job.side||c>=job.side||z>=(Geometry(job.geometry).is3d()?job.side:1)||s<0)
            throw std::invalid_argument("initial CSV invalid coordinate/stress");
        auto idx=(static_cast<std::size_t>(z)*n+r)*n+c;
        if(values[idx]!=-1)throw std::invalid_argument("initial CSV duplicate coordinate");
        values[idx]=s;
    }
    if(std::find(values.begin(),values.end(),-1)!=values.end())throw std::invalid_argument("initial CSV must contain every lattice cell");
    return values;
}
struct Timing {double initialization=0,stabilization=0,avalanches=0,saving=0;};
using Clock=std::chrono::steady_clock;
double elapsed(Clock::time_point then){return std::chrono::duration<double,std::milli>(Clock::now()-then).count();}
void save_compact(const fs::path& folder,const Frequencies& f,const Job& job,
                  const Options& opt,std::uint64_t completed_trials,std::uint64_t additions,
                  const char* status, const Timing& times,std::uint64_t last_seed){
    if(fs::exists(folder))throw std::runtime_error("output exists: "+folder.string());
    // Immutable checkpoints are prepared in staging directories and published
    // only after all files are closed. Windows sharing violations are retried.
    const auto tmp=fs::path(folder.string()+".tmp");
    if(fs::exists(tmp))throw std::runtime_error("temporary checkpoint already exists: "+tmp.string());
    fs::create_directories(tmp);f.export_to(tmp);
    std::ofstream meta(tmp/"parameters.json");
    meta<<"{\n  \"geometry\": \""<<Geometry(job.geometry).name()<<"\",\n  \"side_length\": "<<job.side
        <<",\n  \"threshold\": "<<job.threshold<<",\n  \"threshold_mode\": \""<<opt.threshold_mode
        <<"\",\n  \"algorithm\": \""<<opt.algorithm<<"\",\n  \"output_mode\": \"compact\",\n  \"selected_metrics\": \""<<opt.metrics<<"\",\n  \"base_seed\": "<<opt.base_seed
        <<",\n  \"last_trial_seed\": "<<last_seed<<",\n  \"completed_trials\": "<<completed_trials
        <<",\n  \"completed_additions\": "<<additions<<",\n  \"recorded_additions\": "<<f.recorded
        <<",\n  \"planned_trials\": "<<opt.trials<<",\n  \"planned_additions_per_trial\": "<<opt.additions
        <<",\n  \"initial_excess_min\": "<<opt.excess_min<<",\n  \"initial_excess_max\": "<<opt.excess_max
        <<",\n  \"initial_csv\": \""<<opt.initial_csv.generic_string()<<"\",\n  \"sequence_csv\": \""<<opt.sequence_csv.generic_string()
        <<"\",\n  \"status\": \""<<status<<"\",\n  \"timings_ms\": {\"initialization\": "<<times.initialization
        <<", \"stabilization\": "<<times.stabilization<<", \"avalanches\": "<<times.avalanches
        <<", \"saving\": "<<times.saving<<"}\n}\n";
    if(!meta)throw std::runtime_error("cannot write compact metadata");
    meta.close();
    for(int attempt=1;attempt<=12;++attempt){
        if(fs::exists(folder))throw std::runtime_error("compact destination already exists: "+folder.string());
        std::error_code ec;fs::rename(tmp,folder,ec);
        if(!ec)return;
        const bool transient=(ec==std::errc::permission_denied)
#ifdef _WIN32
            ||ec.value()==32||ec.value()==33
#endif
            ;
        if(!transient||attempt==12)throw std::runtime_error("compact checkpoint finalize failed: "+ec.message()+
            "; already-written files remain in "+tmp.string());
        std::this_thread::sleep_for(std::chrono::milliseconds(50*attempt));
    }
}
// GUI monitoring is optional. Scientific CSVs still contain every frequency bin.
// Limit transmitted point count for responsiveness; display sampling never changes counts.
void emit_live(const Frequencies& f,const Geometry& geo,int side,Stress threshold){
    std::ostringstream ss;
    ss<<"SP_ANALYTICS {\"geometry\":\""<<geo.name()<<"\",\"side\":"<<side
      <<",\"threshold\":"<<threshold<<",\"recorded\":"<<f.recorded<<",\"histograms\":{";
    bool first=true;
    const auto add=[&](const char* name,const auto& bins){
        if(!first)ss<<",";first=false;
        ss<<"\""<<name<<"\":[";
        const std::size_t stride=std::max<std::size_t>(1,(bins.size()+1199)/1200);
        std::size_t i=0;bool firstBin=true;
        for(const auto& kv:bins){
            if(i%stride==0 || i+1==bins.size()){
                if(!firstBin)ss<<",";firstBin=false;
                ss<<"["<<kv.first<<","<<kv.second<<"]";
            }
            ++i;
        }
        ss<<"]";
    };
    if(f.selected[0])add("duration",f.duration);
    if(f.selected[1])add("distance",f.distance_squared_x4);
    if(f.selected[2])add("topplings",f.topplings);
    if(f.selected[3])add("toppled_cells",f.toppled_cells);
    if(f.selected[4])add("peak_topples",f.peak_simultaneous);
    ss<<"},\"sampled\":"<<((f.duration.size()>1200||f.distance_squared_x4.size()>1200||f.topplings.size()>1200||f.toppled_cells.size()>1200||f.peak_simultaneous.size()>1200)?"true":"false")<<"}";
    std::cerr<<ss.str()<<'\n';std::cerr.flush();
}
int main(int argc,char** argv){
    try{
        const auto opt=parse(argc,argv);
        const auto jobs=jobs_for(opt);
        const auto sequence=load_additions(opt.sequence_csv);
        if(!sequence.empty()&&sequence.size()!=opt.additions)throw std::invalid_argument("--additions must equal controlled sequence length");
        // Validate every controlled input against every configuration before creating output.
        std::vector<std::vector<Stress>> prescribed;
        for(const auto& job:jobs){
            prescribed.push_back(load_lattice_values(opt.initial_csv,job));
            for(const auto& a:sequence)
                if(a.r<0||a.r>=job.side||a.c<0||a.c>=job.side||a.z<0||a.z>=(Geometry(job.geometry).is3d()?job.side:1))
                    throw std::invalid_argument("controlled sequence coordinate outside one of the selected lattices");
        }
        if(fs::exists(opt.output))throw std::invalid_argument("output directory exists (no overwrite): "+opt.output.string());
        fs::create_directories(opt.output);
        std::signal(SIGINT,on_interrupt);
        const auto total_trials=static_cast<std::uint64_t>(jobs.size())*opt.trials;
        const auto total_additions=total_trials*opt.additions;
        std::uint64_t global_completed=0,completed_trials_global=0;
        auto last_stop_poll=Clock::now()-std::chrono::seconds(1);
        bool stop_file_seen=false;
        const auto should_stop=[&](){
            if(stop_requested)return true;
            if(opt.stop_file.empty())return false;
            if(stop_file_seen)return true;
            if(elapsed(last_stop_poll)<100.0)return false;
            last_stop_poll=Clock::now();
            stop_file_seen=fs::exists(opt.stop_file);
            return stop_file_seen;
        };
        auto last_report=Clock::now();
        auto last_analytics=Clock::now()-std::chrono::milliseconds(2000);
        auto last_phase_report=Clock::now()-std::chrono::seconds(5);
        const auto phase_report=[&](const char* phase,std::size_t ci,std::uint64_t ti,
                                    std::uint64_t rounds,std::uint64_t topplings,double phase_ms,bool force=false){
            if(!force && elapsed(last_phase_report)<static_cast<double>(opt.progress_ms))return;
            last_phase_report=Clock::now();
            std::cerr<<"SP_PHASE phase="<<phase<<" config="<<(ci+1)
                     <<" configurations="<<jobs.size()<<" trial="<<(ti+1)
                     <<" trials="<<opt.trials<<" rounds="<<rounds
                     <<" topplings="<<topplings<<" elapsed_ms="<<static_cast<std::uint64_t>(phase_ms)
                     <<" side="<<jobs[ci].side<<" degree="<<Geometry(jobs[ci].geometry).degree()<<'\n';
            std::cerr.flush();
        };
        const auto report=[&](std::size_t ci,std::uint64_t ti,std::uint64_t completed,bool force=false){
            if(!force && elapsed(last_report)<static_cast<double>(opt.progress_ms))return;
            last_report=Clock::now();
            std::cerr<<"SP_PROGRESS config="<<(ci+1)<<" configurations="<<jobs.size()
                     <<" trial="<<(ti+1)<<" trials="<<opt.trials<<" current="<<completed
                     <<" current_total="<<opt.additions<<" overall="<<global_completed
                     <<" overall_total="<<total_additions<<'\n';
            std::cerr.flush();
        };
        std::ofstream summary(opt.output/"summary.csv");
        summary<<"config_id,trial,geometry,side,threshold,seed,completed_additions,planned_additions,total_topplings,boundary_loss,status\n";
        std::ofstream timings(opt.output/"timings.csv");
        timings<<"config_id,trial,initialization_ms,stabilization_ms,avalanche_ms,saving_ms,total_ms\n";
        bool stopped=false;
        for(std::size_t ci=0;ci<jobs.size()&&!stopped;++ci){
            const auto& job=jobs[ci];
            const auto config_dir=opt.output/dir_name("configuration",ci+1);
            fs::create_directories(config_dir);
            Frequencies aggregate;aggregate.select_metrics(opt.metrics);
            Timing config_times{};
            std::uint64_t config_completed=0,config_trials=0,checkpoint=0,last_seed=0;
            report(ci,0,0,true);
            for(std::uint64_t ti=0;ti<opt.trials;++ti){
                if(should_stop()){stopped=true;break;}
                const auto started=Clock::now();
                auto clock=started;
                last_seed=splitmix64(opt.base_seed+static_cast<std::uint64_t>(ci)*opt.trials+ti);
                std::mt19937_64 rng(last_seed);
                Lattice lattice(job.side,job.threshold,job.geometry,
                    opt.algorithm=="active"?TopplingAlgorithm::Active:TopplingAlgorithm::Reference,opt.max_cells);
                std::uniform_int_distribution<Stress> init(job.threshold+opt.excess_min,job.threshold+opt.excess_max);
                const auto& cells=prescribed[ci];
                std::size_t index=0;
                for(int z=0;z<(lattice.geometry().is3d()?job.side:1);++z)
                    for(int r=0;r<job.side;++r)for(int c=0;c<job.side;++c){
                        if((index&4095)==0&&should_stop()){stopped=true;break;}
                        lattice.set(r,c,z,cells.empty()?init(rng):cells[index]);++index;
                    }
                if(stopped)break;
                Timing trial_times{};
                trial_times.initialization=elapsed(clock);clock=Clock::now();
                Outcome init_out;
                const auto stabilization_start=Clock::now();
                phase_report("stabilizing",ci,ti,0,0,0.0,true);
                try{
                    init_out=lattice.settle(-1,-1,should_stop,[&](std::uint64_t rounds,std::uint64_t topplings){
                        phase_report("stabilizing",ci,ti,rounds,topplings,elapsed(stabilization_start));
                    });
                }catch(const Cancelled&){stopped=true;break;}
                phase_report("stabilized",ci,ti,init_out.duration,init_out.topplings,elapsed(stabilization_start),true);
                trial_times.stabilization=elapsed(clock);clock=Clock::now();
                std::uniform_int_distribution<int> pick(0,job.side-1);
                Frequencies freq;freq.select_metrics(opt.metrics);
                std::uint64_t lost=0,topples=0;
                for(std::uint64_t a=0;a<opt.additions;++a){
                    if(should_stop()){stopped=true;break;}
                    int r,c,z=0;Stress amount=1;
                    if(sequence.empty()){r=pick(rng);c=pick(rng);if(lattice.geometry().is3d())z=pick(rng);}
                    else {const auto& item=sequence[static_cast<std::size_t>(a)];r=item.r;c=item.c;z=item.z;amount=item.amount;}
                    Outcome out;
                    try{out=lattice.geometry().is3d()?lattice.add_and_settle_3d(r,c,z,amount,should_stop):lattice.add_and_settle(r,c,amount,should_stop);}
                    catch(const Cancelled&){stopped=true;break;}
                    freq.record(out);lost+=out.boundary_loss;topples+=out.topplings;
                    ++global_completed;++config_completed;
                    report(ci,ti,a+1);
                    if(opt.live_analytics && elapsed(last_analytics)>=static_cast<double>(opt.analytics_ms)){
                        Frequencies snapshot=aggregate;snapshot.merge(freq);
                        emit_live(snapshot,lattice.geometry(),job.side,job.threshold);
                        last_analytics=Clock::now();
                    }
                    if(opt.output_mode=="detailed"&&(a+1)%opt.save_every==0&&a+1<opt.additions){
                        const auto saving=Clock::now();
                        save_record(config_dir/dir_name("trial",ti+1)/dir_name("snapshot",a+1),freq,job,last_seed,a+1,opt.additions,init_out.boundary_loss,lost,topples,lattice.total_stress(),"partial",opt.base_seed,opt.excess_min,opt.excess_max,opt.metrics);
                        trial_times.saving+=elapsed(saving);
                    }
                    if(opt.output_mode=="compact"&&config_completed/opt.save_every>checkpoint){
                        // Checkpoint includes the current trial's completed observations.
                        const auto saving=Clock::now();
                        Frequencies partial=aggregate;partial.merge(freq);
                        ++checkpoint;
                        save_compact(config_dir/dir_name("checkpoint",checkpoint),partial,job,opt,config_trials,config_completed,"partial",config_times,last_seed);
                        trial_times.saving+=elapsed(saving);
                    }
                }
                trial_times.avalanches=elapsed(clock)-trial_times.saving;
                clock=Clock::now();
                if(opt.output_mode=="detailed"){
                    save_record(config_dir/dir_name("trial",ti+1)/"final",freq,job,last_seed,freq.recorded,opt.additions,init_out.boundary_loss,lost,topples,lattice.total_stress(),stopped?"interrupted":"complete",opt.base_seed,opt.excess_min,opt.excess_max,opt.metrics);
                }
                aggregate.merge(freq);
                if(!stopped)++config_trials;
                trial_times.saving+=elapsed(clock);
                config_times.initialization+=trial_times.initialization;
                config_times.stabilization+=trial_times.stabilization;
                config_times.avalanches+=trial_times.avalanches;
                config_times.saving+=trial_times.saving;
                summary<<(ci+1)<<','<<(ti+1)<<','<<Geometry(job.geometry).name()<<','<<job.side<<','<<job.threshold<<','<<last_seed<<','<<freq.recorded<<','<<opt.additions<<','<<topples<<','<<lost<<','<<(stopped?"interrupted":"complete")<<'\n';
                timings<<(ci+1)<<','<<(ti+1)<<','<<trial_times.initialization<<','<<trial_times.stabilization<<','<<trial_times.avalanches<<','<<trial_times.saving<<','<<elapsed(started)<<'\n';
                summary.flush();timings.flush();
                if(!stopped)++completed_trials_global;
                report(ci,ti,freq.recorded,stopped||ti+1==opt.trials||completed_trials_global%opt.progress_trials==0);
                if(stopped)break;
            }
            if(opt.live_analytics && aggregate.recorded)emit_live(aggregate,Geometry(job.geometry),job.side,job.threshold);
            if(opt.output_mode=="compact"){
                save_compact(config_dir/"combined_frequency",aggregate,job,opt,config_trials,config_completed,stopped?"interrupted":"complete",config_times,last_seed);
            }else aggregate.export_to(config_dir/"combined_frequency");
        }
        std::cout<<"Status="<<(stopped?"interrupted":"complete")<<" completed_additions="<<global_completed
                 <<" planned_additions="<<total_additions<<" output="<<opt.output.string()<<'\n';
        return stopped?2:0;
    }catch(const std::exception& e){std::cerr<<"Error: "<<e.what()<<'\n';return 1;}
}

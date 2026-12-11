#pragma once
#include "geometry.hpp"
#include <algorithm>
#include <cstdint>
#include <functional>
#include <limits>
#include <stdexcept>
#include <vector>

namespace sandpile {
using Stress=std::int64_t;
enum class TopplingAlgorithm { Active, Reference };
struct Cancelled : std::runtime_error { Cancelled():std::runtime_error("calculation cancelled"){} };
struct RoundResult {std::vector<std::size_t> toppled_indices;std::uint64_t boundary_loss=0;};
struct Outcome {std::uint64_t duration=0,topplings=0,toppled_cells=0,peak_simultaneous=0,distance_squared_x4=0,boundary_loss=0;};
class Lattice {
public:
    Lattice(int side,Stress threshold=5,GeometryKind kind=GeometryKind::Square4,
            TopplingAlgorithm algorithm=TopplingAlgorithm::Active, std::uint64_t max_cells=2000000)
        :n_(side),threshold_(threshold),geometry_(kind),algorithm_(algorithm){
        if(n_<3||n_>10000)throw std::invalid_argument("side must be 3..10000");
        if(threshold_<=geometry_.degree()||threshold_>1000000000)
            throw std::invalid_argument("threshold must be STRICTLY greater than nominal neighbor count and <= 1000000000");
        const auto nn=static_cast<std::uint64_t>(n_);
        const auto count=nn*nn*(geometry_.is3d()?nn:1);
        if(count>max_cells||count>static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()/sizeof(Stress)))
            throw std::invalid_argument("lattice exceeds cell/memory safety limit");
        cells_.assign(static_cast<std::size_t>(count),0);
        marks_.assign(static_cast<std::size_t>(count),0);
        if(algorithm_==TopplingAlgorithm::Reference)next_.assign(static_cast<std::size_t>(count),0);
        else {delta_.assign(static_cast<std::size_t>(count),0);touched_stamp_.assign(static_cast<std::size_t>(count),0);}
    }
    int side()const{return n_;}
    Stress threshold()const{return threshold_;}
    const Geometry& geometry()const{return geometry_;}
    const std::vector<Stress>& cells()const{return cells_;}
    TopplingAlgorithm algorithm()const{return algorithm_;}
    void set(int r,int c,Stress s){set(r,c,0,s);}
    void set(int r,int c,int z,Stress s){check(r,c,z);if(s<0||s>std::numeric_limits<Stress>::max()/4)throw std::invalid_argument("stress out of range");cells_[index(r,c,z)]=s;frontier_ready_=false;stable_known_=false;}
    bool stable()const{
        if(stable_known_)return true;
        return std::all_of(cells_.begin(),cells_.end(),[&](Stress v){return v<=threshold_;});
    }
    RoundResult topple_round(const std::function<bool()>& cancel={}){
        return algorithm_==TopplingAlgorithm::Reference ? reference_round(cancel) : active_round(cancel);
    }
    void add_stress(int r,int c,Stress amount=1){add_stress(r,c,0,amount);}
    void add_stress(int r,int c,int z,Stress amount){
        check(r,c,z);if(!stable())throw std::logic_error("additions require stable lattice");
        if(amount<1)throw std::invalid_argument("addition must be positive");
        auto idx=index(r,c,z);checked_add(cells_[idx],amount);
        if(algorithm_==TopplingAlgorithm::Active){active_.clear();if(cells_[idx]>threshold_)active_.push_back(idx);frontier_ready_=true;}
        stable_known_=(cells_[idx]<=threshold_);
    }
    Outcome settle(int origin_row=-1,int origin_col=-1,const std::function<bool()>& cancel={},
                   const std::function<void(std::uint64_t,std::uint64_t)>& on_round={}){
        return settle_3d(origin_row,origin_col,origin_row<0?-1:0,cancel,on_round);
    }
    Outcome settle_3d(int origin_row=-1,int origin_col=-1,int origin_z=-1,const std::function<bool()>& cancel={},
                      const std::function<void(std::uint64_t,std::uint64_t)>& on_round={}){
        Outcome o;
        if(origin_row!=-1||origin_col!=-1||origin_z!=-1){
            if(origin_row<0||origin_col<0||origin_row>=n_||origin_col>=n_||origin_z<0||origin_z>=(geometry_.is3d()?n_:1))throw std::invalid_argument("invalid origin");
        }
        ++avalanche_id_;if(!avalanche_id_){std::fill(marks_.begin(),marks_.end(),0);avalanche_id_=1;}
        while(true){
            if(cancel&&cancel())throw Cancelled();
            const auto round=topple_round(cancel);
            if(round.toppled_indices.empty())break;
            checked_inc(o.duration);checked_inc(o.topplings,round.toppled_indices.size());checked_inc(o.boundary_loss,round.boundary_loss);
            o.peak_simultaneous=std::max(o.peak_simultaneous,static_cast<std::uint64_t>(round.toppled_indices.size()));
            if(on_round)on_round(o.duration,o.topplings);
            for(auto idx:round.toppled_indices){
                if(marks_[idx]==avalanche_id_)continue;
                marks_[idx]=avalanche_id_;checked_inc(o.toppled_cells);
                if(origin_row>=0){
                    const int z=static_cast<int>(idx/(static_cast<std::size_t>(n_)*n_));
                    const int r=static_cast<int>((idx/n_)%n_),c=static_cast<int>(idx%n_);
                    o.distance_squared_x4=std::max(o.distance_squared_x4,geometry_.distance_squared_x4(origin_row,origin_col,origin_z,r,c,z));
                }
            }
        }
        return o;
    }
    Outcome add_and_settle(int r,int c,Stress amount=1,const std::function<bool()>& cancel={}){
        add_stress(r,c,amount);return settle(r,c,cancel);
    }
    Outcome add_and_settle_3d(int r,int c,int z,Stress amount=1,const std::function<bool()>& cancel={}){
        add_stress(r,c,z,amount);return settle_3d(r,c,z,cancel);
    }
    std::uint64_t total_stress()const{
        std::uint64_t sum=0;
        for(auto v:cells_){if(v<0)throw std::logic_error("negative stress");checked_inc(sum,static_cast<std::uint64_t>(v));}
        return sum;
    }
private:
    int n_;Stress threshold_;Geometry geometry_;TopplingAlgorithm algorithm_;
    std::vector<Stress> cells_,next_,delta_;
    std::vector<std::uint64_t> marks_,touched_stamp_;
    std::vector<std::size_t> active_,touched_;
    std::uint64_t avalanche_id_=0,touch_id_=0;
    bool frontier_ready_=false,stable_known_=false;
    std::size_t index(int r,int c,int z)const{return (static_cast<std::size_t>(z)*n_+r)*n_+c;}
    void check(int r,int c,int z)const{if(r<0||c<0||z<0||r>=n_||c>=n_||z>=(geometry_.is3d()?n_:1))throw std::out_of_range("cell out of bounds");}
    static void checked_add(Stress& x,Stress delta){if(delta<0||x>std::numeric_limits<Stress>::max()-delta)throw std::overflow_error("stress overflow");x+=delta;}
    static void checked_inc(std::uint64_t& x,std::uint64_t inc=1){if(x>std::numeric_limits<std::uint64_t>::max()-inc)throw std::overflow_error("counter overflow");x+=inc;}
    void prepare_frontier(const std::function<bool()>& cancel){
        if(frontier_ready_)return;
        active_.clear();
        for(std::size_t i=0;i<cells_.size();++i){
            if((i&4095)==0 &&cancel&&cancel())throw Cancelled();
            if(cells_[i]>threshold_)active_.push_back(i);
        }
        frontier_ready_=true;stable_known_=active_.empty();
    }
    RoundResult reference_round(const std::function<bool()>& cancel){
        RoundResult result;next_=cells_;
        for(std::size_t idx=0;idx<cells_.size();++idx){
            if((idx&4095)==0&&cancel&&cancel())throw Cancelled();
            if(cells_[idx]<=threshold_)continue;
            const int z=static_cast<int>(idx/(static_cast<std::size_t>(n_)*n_));
            const int r=static_cast<int>((idx/n_)%n_),c=static_cast<int>(idx%n_);
            result.toppled_indices.push_back(idx);next_[idx]-=geometry_.degree();
            for(const auto& d:geometry_.offsets_for_row(r)){
                const int nr=r+d.dr,nc=c+d.dc,nz=z+d.dz;
                if(nr>=0&&nr<n_&&nc>=0&&nc<n_&&nz>=0&&nz<(geometry_.is3d()?n_:1))checked_add(next_[index(nr,nc,nz)],1);
                else checked_inc(result.boundary_loss);
            }
        }
        if(!result.toppled_indices.empty())cells_.swap(next_);
        stable_known_=result.toppled_indices.empty();frontier_ready_=false;
        return result;
    }
    RoundResult active_round(const std::function<bool()>& cancel){
        prepare_frontier(cancel);
        RoundResult result;
        if(active_.empty()){stable_known_=true;return result;}
        // Stage all changes in a sparse delta buffer. No cell is modified until
        // all current-round topplings and cancellations have been checked.
        if(++touch_id_==0){std::fill(touched_stamp_.begin(),touched_stamp_.end(),0);touch_id_=1;}
        touched_.clear();
        auto stage=[&](std::size_t idx,Stress change){
            if(touched_stamp_[idx]!=touch_id_){touched_stamp_[idx]=touch_id_;delta_[idx]=0;touched_.push_back(idx);}
            // A single toppling causes at most +/-26; repeated incoming transfers
            // are bounded by the 26 nominal incoming neighbors.
            delta_[idx]+=change;
        };
        result.toppled_indices.reserve(active_.size());
        for(std::size_t i=0;i<active_.size();++i){
            if((i&1023)==0&&cancel&&cancel()){frontier_ready_=false;throw Cancelled();}
            const auto idx=active_[i];
            const int z=static_cast<int>(idx/(static_cast<std::size_t>(n_)*n_));
            const int r=static_cast<int>((idx/n_)%n_),c=static_cast<int>(idx%n_);
            result.toppled_indices.push_back(idx);stage(idx,-geometry_.degree());
            for(const auto& d:geometry_.offsets_for_row(r)){
                const int nr=r+d.dr,nc=c+d.dc,nz=z+d.dz;
                if(nr>=0&&nr<n_&&nc>=0&&nc<n_&&nz>=0&&nz<(geometry_.is3d()?n_:1))stage(index(nr,nc,nz),1);
                else checked_inc(result.boundary_loss);
            }
        }
        if(cancel&&cancel()){frontier_ready_=false;throw Cancelled();}
        // Prevalidate every resulting cell before applying any changes.
        for(auto idx:touched_){
            const auto d=delta_[idx],s=cells_[idx];
            if((d>0&&s>std::numeric_limits<Stress>::max()-d)||(d<0&&s<-d))throw std::overflow_error("stress overflow/underflow");
        }
        std::vector<std::size_t> next_frontier;
        for(auto idx:touched_){cells_[idx]+=delta_[idx];if(cells_[idx]>threshold_)next_frontier.push_back(idx);}
        active_.swap(next_frontier);stable_known_=active_.empty();frontier_ready_=true;
        return result;
    }
};
}

#include "../src/experiment.hpp"
#include <cassert>
#include <iostream>
#include <random>
#include <vector>
#include <algorithm>
using namespace sandpile;
static bool same(const Outcome& a,const Outcome& b){
    return a.duration==b.duration&&a.topplings==b.topplings&&a.toppled_cells==b.toppled_cells&&
           a.peak_simultaneous==b.peak_simultaneous&&a.distance_squared_x4==b.distance_squared_x4&&a.boundary_loss==b.boundary_loss;
}
int main(){
    const std::vector<GeometryKind> geometries={GeometryKind::Square4,GeometryKind::Square8,GeometryKind::Triangular6,
        GeometryKind::Cubic6,GeometryKind::FCC12,GeometryKind::Cubic26};
    for(auto g:geometries){
        for(int side:{3,4,6}){
            const Stress threshold=Geometry(g).degree()+1;
            Lattice a(side,threshold,g,TopplingAlgorithm::Active);
            Lattice b(side,threshold,g,TopplingAlgorithm::Reference);
            std::mt19937_64 random(1234567+side+Geometry(g).degree()*100);
            std::uniform_int_distribution<Stress> st(threshold+1,threshold+6);
            for(int z=0;z<(Geometry(g).is3d()?side:1);++z)
                for(int r=0;r<side;++r)for(int c=0;c<side;++c){auto value=st(random);a.set(r,c,z,value);b.set(r,c,z,value);}
            const auto total=a.total_stress();
            const auto init_a=a.settle(),init_b=b.settle();
            assert(same(init_a,init_b)); assert(a.cells()==b.cells());
            assert(a.total_stress()+init_a.boundary_loss==total);
            assert(a.stable());
            std::uniform_int_distribution<int> pick(0,side-1);
            for(int i=0;i<120;++i){
                const int r=pick(random),c=pick(random),z=Geometry(g).is3d()?pick(random):0;
                const auto before=a.total_stress();
                auto oa=a.add_and_settle_3d(r,c,z,1);
                auto ob=b.add_and_settle_3d(r,c,z,1);
                assert(same(oa,ob));assert(a.cells()==b.cells());
                assert(a.total_stress()+oa.boundary_loss==before+1);
                assert(a.stable());
            }
        }
    }
    // Verify exact synchronous rounds when two adjacent cells topple at the same time.
    Lattice active(3,5,GeometryKind::Square4,TopplingAlgorithm::Active),ref(3,5,GeometryKind::Square4,TopplingAlgorithm::Reference);
    active.set(1,1,12);ref.set(1,1,12);active.set(1,2,7);ref.set(1,2,7);
    for(int i=0;i<20;++i){
        auto ar=active.topple_round(),br=ref.topple_round();
        assert(ar.toppled_indices==br.toppled_indices);assert(ar.boundary_loss==br.boundary_loss);
        assert(active.cells()==ref.cells());if(ar.toppled_indices.empty())break;
    }
    Frequencies selected;selected.select_metrics("duration,topplings");
    selected.record(Outcome{});
    assert(selected.duration.at(0)==1&&selected.topplings.at(0)==1&&selected.distance_squared_x4.empty());
    bool rejected=false;
    try{selected.select_metrics("does_not_exist");}catch(const std::invalid_argument&){rejected=true;}
    assert(rejected);
    // Cancellation should not record an incomplete avalanche.
    Lattice cancelled(12,5,GeometryKind::Square4,TopplingAlgorithm::Active);
    for(int r=0;r<12;++r)for(int c=0;c<12;++c)cancelled.set(r,c,100);
    bool was_cancelled=false;
    try{cancelled.settle(-1,-1,[]{return true;});}catch(const Cancelled&){was_cancelled=true;}
    assert(was_cancelled);
    std::cout<<"v10 reference parity, stress invariants and cancellation passed\n";
}

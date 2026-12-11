#ifdef NDEBUG
#undef NDEBUG // Keep assertions active in Release test builds.
#endif
#include "../src/sandpile.hpp"
#include "../src/experiment.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandpile;
int main(){
    // Geometry: every nominal neighbor must be exactly one unit distant
    // in triangular6; square8 diagonals must be sqrt(2) units distant.
    for(const auto kind:{GeometryKind::Square4,GeometryKind::Square8,GeometryKind::Triangular6}){
        Geometry g(kind);
        for(int r=1;r<5;++r){
            const auto offsets=g.offsets_for_row(r);
            assert(static_cast<int>(offsets.size())==g.degree());
            for(const auto& o:offsets){
                const auto dist4=g.distance_squared_x4(r,3,r+o.dr,3+o.dc);
                if(kind==GeometryKind::Square8 && o.dr && o.dc)assert(dist4==8);
                else assert(dist4==4);
                const auto reverse=g.offsets_for_row(r+o.dr);
                bool found=false;
                for(const auto& rev:reverse)if(rev.dr==-o.dr && rev.dc==-o.dc)found=true;
                assert(found);
            }
        }
    }
    {Geometry tri(GeometryKind::Triangular6);
     const auto a=tri.position(0,2),b=tri.position(1,2),c=tri.position(1,3);
     assert(std::abs(a.x-2.0)<1e-12 && std::abs(b.x-2.5)<1e-12 && std::abs(c.x-3.5)<1e-12);
     assert(tri.distance_squared_x4(0,2,1,2)==4);
     assert(tri.distance_squared_x4(0,2,1,1)==4);
     assert(tri.distance_squared_x4(0,2,1,3)==12);
     assert(tri.distance_squared_x4(0,2,2,2)==12);
    }
    // Threshold must be greater than the nominal degree.
    for(const auto kind:{GeometryKind::Square4,GeometryKind::Square8,GeometryKind::Triangular6}){
        const int degree=Geometry(kind).degree();
        bool threw=false;try{Lattice invalid(4,degree,kind);}catch(const std::invalid_argument&){threw=true;}
        assert(threw);
        Lattice good(4,degree+1,kind);
        good.set(1,1,degree+1);assert(good.stable());
        auto o=good.add_and_settle(1,1);
        assert(o.duration==1 && o.topplings==1 && o.peak_simultaneous==1);
        assert(good.total_stress()==static_cast<std::uint64_t>(degree+2));
    }
    // No avalanche is a recorded zero observation.
    {Lattice b(3,5);auto o=b.add_and_settle(1,1);assert(o.duration==0 && o.topplings==0 && o.toppled_cells==0);}
    // A cell made unstable during a round cannot topple until the NEXT round.
    {Lattice b(3,5);b.set(1,1,6);b.set(1,2,5);auto o=b.settle(1,1);
     assert(o.duration==2 && o.topplings==2 && o.toppled_cells==2 && o.peak_simultaneous==1);
     assert(o.distance_squared_x4==4 && o.boundary_loss==1);}
    // Two initial unstable cells must topple in the same round.
    {Lattice b(4,5);b.set(1,1,6);b.set(2,2,6);auto o=b.settle(1,1);
     assert(o.duration==1 && o.topplings==2 && o.peak_simultaneous==2 && o.distance_squared_x4==8);}
    // A cell may topple again on the next synchronous round.
    {Lattice b(3,5);b.set(1,1,10);auto o=b.settle(1,1);assert(o.duration==2 && o.topplings==2);}
    // Edge loss uses missing nominal directions, not the actual neighbor count.
    for(auto kind:{GeometryKind::Square4,GeometryKind::Square8,GeometryKind::Triangular6}){
        Geometry g(kind);Lattice b(4,g.degree()+1,kind);
        b.set(0,0,g.degree()+2);
        auto original=b.total_stress();auto o=b.settle(0,0);
        assert(b.total_stress()+o.boundary_loss==original);
        auto nbr=g.offsets_for_row(0);int inside=0;
        for(const auto& d:nbr)if(d.dr>=0&&d.dr<4&&d.dc>=0&&d.dc<4)++inside;
        assert(o.boundary_loss==static_cast<std::uint64_t>(g.degree()-inside));
    }
    // Randomized overloaded initialization, and conservation on complete stabilization.
    for(auto kind:{GeometryKind::Square4,GeometryKind::Square8,GeometryKind::Triangular6}){
        Geometry g(kind);Lattice b(7,g.degree()+1,kind);
        for(int r=0;r<7;++r)for(int c=0;c<7;++c)b.set(r,c,g.degree()+2+(r+c)%4);
        auto start=b.total_stress();auto o=b.settle();
        assert(b.stable());assert(b.total_stress()+o.boundary_loss==start);
    }
    // A visualizer's sequence of single synchronous rounds must match settle().
    for(auto kind:{GeometryKind::Square4,GeometryKind::Square8,GeometryKind::Triangular6}) {
        const int degree=Geometry(kind).degree();
        Lattice automatic(6,degree+2,kind), stepped(6,degree+2,kind);
        for(int r=0;r<6;++r)for(int c=0;c<6;++c) {
            const auto stress=degree+3+(r*5+c*3)%4;
            automatic.set(r,c,stress); stepped.set(r,c,stress);
        }
        const auto initial=stepped.total_stress();
        const auto completed=automatic.settle(3,2);
        std::uint64_t steps=0,topples=0,loss=0,peak=0,distance=0;
        std::vector<bool> visited(36,false);
        std::uint64_t unique=0;
        while(true) {
            const auto round=stepped.topple_round();
            if(round.toppled_indices.empty())break;
            ++steps; topples+=round.toppled_indices.size(); loss+=round.boundary_loss;
            peak=std::max(peak,static_cast<std::uint64_t>(round.toppled_indices.size()));
            for(auto idx:round.toppled_indices)if(!visited[idx]){
                visited[idx]=true;++unique;
                distance=std::max(distance,stepped.geometry().distance_squared_x4(3,2,static_cast<int>(idx/6),static_cast<int>(idx%6)));
            }
        }
        assert(stepped.cells()==automatic.cells() && stepped.stable());
        assert(completed.duration==steps && completed.topplings==topples);
        assert(completed.boundary_loss==loss && completed.peak_simultaneous==peak);
        assert(completed.toppled_cells==unique && completed.distance_squared_x4==distance);
        assert(initial==stepped.total_stress()+loss);
    }
    // Frequencies: each event contributes exactly once to each of the five tables.
    {Frequencies f;Lattice b(3,5);f.record(b.add_and_settle(1,1));f.record(b.add_and_settle(1,1));
     assert(f.recorded==2 && f.duration.at(0)==2 && f.distance_squared_x4.at(0)==2);
     Frequencies combined;combined.merge(f);assert(combined.recorded==2 && combined.topplings.at(0)==2);}
    std::cout<<"All geometry, synchronous-update, conservation and frequency tests passed\n";
}
// 3D cases are exercised in the supplemental test executable (test_3d.cpp).

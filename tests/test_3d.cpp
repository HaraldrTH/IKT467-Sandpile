#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../src/sandpile.hpp"
#include "../src/experiment.hpp"
#include <cassert>
#include <random>
#include <iostream>
using namespace sandpile;
int main(){
    {
        Geometry fcc(GeometryKind::FCC12);
        assert(fcc.degree()==12 && fcc.is3d());
        // Check all parities and stacking layers, including layer boundaries.
        for(int z=1;z<5;++z)for(int r=1;r<6;++r){
            const auto center=fcc.position(r,3,z);
            const auto offsets=fcc.offsets_for_row(r);
            int same=0,above=0,below=0;
            for(const auto& o:offsets){
                if(o.dz==0)++same; else if(o.dz==1)++above; else if(o.dz==-1)++below;
                assert(fcc.distance_squared_x4(r,3,z,r+o.dr,3+o.dc,z+o.dz)==4);
                const auto neighbor=fcc.position(r+o.dr,3+o.dc,z+o.dz);
                const double dx=neighbor.x-center.x,dy=neighbor.y-center.y,dz=neighbor.z-center.z;
                assert(std::abs(dx*dx+dy*dy+dz*dz-1.0)<1e-12);
                const auto opposite=fcc.offsets_for_row(r+o.dr);
                bool found=false;
                for(const auto& back:opposite)if(back.dr==-o.dr&&back.dc==-o.dc&&back.dz==-o.dz)found=true;
                assert(found);
            }
            assert(same==6 && above==3 && below==3);
        }
        // ABC close-packed planes recur after three layers, modulo 2D translations.
        auto p0=fcc.position(0,0,0),p3=fcc.position(1,1,3);
        assert(std::abs(p3.z-p0.z-3*std::sqrt(2.0/3.0))<1e-12);
        assert(std::abs(p3.x-p0.x-3)<1e-12);
        assert(std::abs(p3.y-p0.y-std::sqrt(3.0))<1e-12);
        bool obsolete_rejected=false;
        try{(void)parse_geometry("cubic14");}catch(const std::invalid_argument&){obsolete_rejected=true;}
        assert(obsolete_rejected);
        assert(parse_geometry("fcc12")==GeometryKind::FCC12);
    }
    for(auto kind:{GeometryKind::Cubic6,GeometryKind::FCC12,GeometryKind::Cubic26}){
        Geometry g(kind);assert(g.dimension()==3);
        const auto offsets=g.offsets_for_row(2);
        assert(static_cast<int>(offsets.size())==g.degree());
        for(auto o:offsets){
            const auto& reverse=g.offsets_for_row(2+o.dr);
            bool found=false;
            for(auto rev:reverse)if(rev.dr==-o.dr&&rev.dc==-o.dc&&rev.dz==-o.dz)found=true;
            assert(found);
            const auto d=g.distance_squared_x4(2,2,2,2+o.dr,2+o.dc,2+o.dz);
            const int number=(o.dr!=0)+(o.dc!=0)+(o.dz!=0);
            if(kind==GeometryKind::FCC12)assert(d==4); // close-packed nearest spheres
            else assert(d==static_cast<std::uint64_t>(4*number));
            if(kind==GeometryKind::Cubic6)assert(number==1);
        }
        bool rejected=false;try{Lattice invalid(3,g.degree(),kind);}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
        Lattice lattice(5,g.degree()+1,kind);
        assert(lattice.cells().size()==125);
        lattice.set(2,2,2,g.degree()+2);
        const auto before=lattice.total_stress();const auto middle=lattice.settle_3d(2,2,2);
        assert(middle.duration==1&&middle.topplings==1&&middle.boundary_loss==0);
        assert(lattice.total_stress()==before);
        // Corner topples and loses one unit for every missing nominal direction.
        Lattice corner(5,g.degree()+1,kind);
        corner.set(0,0,0,g.degree()+2);
        int internal=0;for(auto offset:offsets)if(offset.dr>=0&&offset.dc>=0&&offset.dz>=0)++internal;
        auto cornerBefore=corner.total_stress();auto co=corner.settle_3d(0,0,0);
        assert(co.boundary_loss==static_cast<std::uint64_t>(g.degree()-internal));
        assert(corner.total_stress()+co.boundary_loss==cornerBefore);
        if(kind==GeometryKind::FCC12){
            // Arbitrary FCC separation checked against primitive-vector metric:
            // dc=3, dr=2, dz=4, delta_n = 3-(1-0)=2.
            // d² = 2²+2²+4²+(2*2)+(2*4)+(2*4)=44.
            assert(g.distance_squared_x4(0,0,0,2,3,4)==4*44);
        }else{
            assert(g.distance_squared_x4(0,0,0,2,3,4)==4*29);
        }
        // Full random overloaded initialization terminates and conserves sand except boundary loss.
        Lattice random(4,g.degree()+1,kind);
        for(int z=0;z<4;++z)for(int r=0;r<4;++r)for(int c=0;c<4;++c)random.set(r,c,z,g.degree()+2+(r+c+z)%3);
        const auto initial=random.total_stress();const auto result=random.settle();
        assert(random.stable());assert(random.total_stress()+result.boundary_loss==initial);
        // A seeded random 3D deposition is deterministic.
        auto experiment=[&](){Lattice board(4,g.degree()+1,kind);std::mt19937_64 rng(45);std::uniform_int_distribution<int> pick(0,3);
            std::uint64_t checksum=0;for(int i=0;i<100;++i){auto outcome=board.add_and_settle_3d(pick(rng),pick(rng),pick(rng));checksum+=outcome.topplings;}return std::make_pair(board.cells(),checksum);};
        assert(experiment()==experiment());
        std::cout<<g.name()<<" passed\n";
    }
}

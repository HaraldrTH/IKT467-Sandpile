#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>
namespace sandpile {
struct Offset { int dr, dc, dz=0; };
enum class GeometryKind { Square4, Square8, Triangular6, Cubic6, FCC12, Cubic26 };
struct Point { double x,y,z=0; };
class Geometry {
public:
    explicit Geometry(GeometryKind kind): kind_(kind) {}
    GeometryKind kind() const {return kind_;}
    bool is3d() const {return kind_==GeometryKind::Cubic6||kind_==GeometryKind::FCC12||kind_==GeometryKind::Cubic26;}
    int dimension() const {return is3d()?3:2;}
    int degree() const {
        switch(kind_){case GeometryKind::Square4:return 4;case GeometryKind::Square8:return 8;
        case GeometryKind::Triangular6:return 6;case GeometryKind::Cubic6:return 6;
        case GeometryKind::FCC12:return 12;case GeometryKind::Cubic26:return 26;}
        throw std::logic_error("unrecognized geometry");
    }
    const char* name() const {
        switch(kind_){case GeometryKind::Square4:return "square4";case GeometryKind::Square8:return "square8";
        case GeometryKind::Triangular6:return "triangular6";case GeometryKind::Cubic6:return "cubic6";
        case GeometryKind::FCC12:return "fcc12";case GeometryKind::Cubic26:return "cubic26";}
        return "unknown";
    }
    std::vector<Offset> offsets_for_row(int row) const {
        if(kind_==GeometryKind::Square4)return {{-1,0},{1,0},{0,-1},{0,1}};
        if(kind_==GeometryKind::Square8)return {{-1,0},{1,0},{0,-1},{0,1},{-1,-1},{-1,1},{1,-1},{1,1}};
        if(kind_==GeometryKind::Triangular6){
            if(row%2==0)return {{0,-1},{0,1},{-1,-1},{-1,0},{1,-1},{1,0}};
            return {{0,-1},{0,1},{-1,0},{-1,1},{1,0},{1,1}};
        }
        // FCC12 is an ABC-stacked close-packed triangular lattice.  Six
        // nearest neighbors are in this layer; three are above and three below.
        // Row parity changes column-index offsets, but not physical distances.
        if(kind_==GeometryKind::FCC12){
            std::vector<Offset> result = (row%2==0)
                ? std::vector<Offset>{{0,-1,0},{0,1,0},{-1,-1,0},{-1,0,0},{1,-1,0},{1,0,0}}
                : std::vector<Offset>{{0,-1,0},{0,1,0},{-1,0,0},{-1,1,0},{1,0,0},{1,1,0}};
            // Plane above: z+1, z+1 - a, z+1 - b in primitive coordinates.
            result.push_back({0,0,1});
            result.push_back({0,-1,1});
            result.push_back({-1,row%2==0?-1:0,1});
            // Plane below: z-1, z-1 + a, z-1 + b.
            result.push_back({0,0,-1});
            result.push_back({0,1,-1});
            result.push_back({1,row%2==0?0:1,-1});
            return result;
        }
        std::vector<Offset> result;
        for(int dz=-1;dz<=1;++dz)for(int dr=-1;dr<=1;++dr)for(int dc=-1;dc<=1;++dc){
            const int nonzero=(dr!=0)+(dc!=0)+(dz!=0);
            if(nonzero==0)continue;
            if(kind_==GeometryKind::Cubic6 && nonzero!=1)continue;
            result.push_back({dr,dc,dz});
        }
        return result;
    }
    Point position(int row,int col,int depth=0) const {
        if(kind_==GeometryKind::Triangular6)return {col+(row%2?0.5:0.0),row*std::sqrt(3.0)/2.0,0};
        if(kind_==GeometryKind::FCC12){
            // Unit-diameter close-packed sphere centers; ABC ABC layer stacking.
            // The N x N x N array has a staggered physical boundary.
            return {col+(row%2?0.5:0.0)+depth*0.5,
                    row*std::sqrt(3.0)/2.0+depth*std::sqrt(3.0)/6.0,
                    depth*std::sqrt(2.0/3.0)};
        }
        return {static_cast<double>(col),static_cast<double>(row),static_cast<double>(depth)};
    }
    // All geometries have exact distance squared x4 on their embedding coordinates.
    std::uint64_t distance_squared_x4(int r0,int c0,int z0,int r1,int c1,int z1) const {
        const auto dr=static_cast<std::int64_t>(r1)-r0, dc=static_cast<std::int64_t>(c1)-c0;
        const auto dz=static_cast<std::int64_t>(z1)-z0;
        if(kind_==GeometryKind::Triangular6){
            const auto twice_dx=2*dc+((r1%2)-(r0%2));
            return static_cast<std::uint64_t>(twice_dx*twice_dx+3*dr*dr);
        }
        if(kind_==GeometryKind::FCC12){
            // Primitive FCC basis vectors a,b,c all have length 1 and
            // pairwise dot product 1/2. The staggered row index is converted
            // to the primitive horizontal coordinate n = col - floor(row/2).
            const auto floor_half=[](std::int64_t v){return v>=0?v/2:(v-1)/2;};
            const auto dn=dc-(floor_half(r1)-floor_half(r0));
            const auto squared=dn*dn+dr*dr+dz*dz+dn*dr+dn*dz+dr*dz;
            return 4*static_cast<std::uint64_t>(squared);
        }
        return 4*static_cast<std::uint64_t>(dr*dr+dc*dc+dz*dz);
    }
    std::uint64_t distance_squared_x4(int r0,int c0,int r1,int c1) const {
        return distance_squared_x4(r0,c0,0,r1,c1,0);
    }
private: GeometryKind kind_;
};
inline GeometryKind parse_geometry(const std::string& name){
    if(name=="square4")return GeometryKind::Square4;
    if(name=="square8")return GeometryKind::Square8;
    if(name=="triangular6")return GeometryKind::Triangular6;
    if(name=="cubic6")return GeometryKind::Cubic6;
    if(name=="fcc12")return GeometryKind::FCC12;
    if(name=="cubic26")return GeometryKind::Cubic26;
    throw std::invalid_argument("geometry must be square4, square8, triangular6, cubic6, fcc12, or cubic26");
}
}

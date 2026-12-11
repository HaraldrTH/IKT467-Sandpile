#include "../src/sandpile.hpp"
#include <cassert>
#include <iostream>
#include <cstdint>
using namespace sandpile;
int main(){
  for(auto algorithm:{TopplingAlgorithm::Active,TopplingAlgorithm::Reference}){
    Lattice lattice(5,5,GeometryKind::Square4,algorithm);
    lattice.set(2,2,40);
    std::uint64_t prev=0,prev_topples=0,calls=0;
    auto out=lattice.settle(-1,-1,{},[&](std::uint64_t rounds,std::uint64_t topples){
      assert(rounds==prev+1);assert(topples>=prev_topples);
      prev=rounds;prev_topples=topples;++calls;
    });
    assert(out.duration==calls);assert(out.topplings==prev_topples);assert(lattice.stable());
  }
  // Progress callback is informative only and cannot change the scientific result.
  Lattice instrumented(5,5), reference(5,5);
  for(int r=0;r<5;++r)for(int c=0;c<5;++c){
    const auto value=(r+c)*3+6;instrumented.set(r,c,value);reference.set(r,c,value);
  }
  auto a=instrumented.settle(-1,-1,{},[](std::uint64_t,std::uint64_t){});
  auto b=reference.settle();
  assert(instrumented.cells()==reference.cells());
  assert(a.duration==b.duration&&a.topplings==b.topplings&&a.boundary_loss==b.boundary_loss);
  std::cout<<"v11.1 stabilization progress callback preserves exact results\n";
}

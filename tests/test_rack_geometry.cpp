#include "../Source/RackGeometry.h"
#include <cassert>
#include <iostream>
#include <cstdint>
int main(){
    for(bool library:{false,true}){
        std::array<bool,skl::ui::rackgeo::slotCount> empty{};
        for(int n=4;n<=skl::ui::rackgeo::slotCount;++n){
            auto g=skl::ui::rackgeo::pack(library,empty,empty,n);
            assert(g.used==std::max(n,skl::ui::rackgeo::count(library)));
            assert(g.total>=g.view&&g.fullyVisible(g.used-1,g.reveal(g.used-1,0)));
            assert(!g.fullyVisible(g.used,0));
        }
    }
    using skl::ui::rackgeo::binaryPosition;
    for(int size:{43,58,70,86,104}){
        assert(binaryPosition(size*.5f,size*.25f,size,size,false)==0);
        assert(binaryPosition(size*.5f,size*.75f,size,size,false)==1);
        assert(binaryPosition(size*.25f,size*.75f,size,size,true)==0);
        assert(binaryPosition(size*.75f,size*.25f,size,size,true)==1);
        assert(binaryPosition(-1,0,size,size,true)==-1);
        assert(binaryPosition(size,size,size,size,false)==-1);
    }
    assert(skl::ui::rackgeo::edgeScrollDelta(0,1000)<0&&skl::ui::rackgeo::edgeScrollDelta(999,1000)>0&&skl::ui::rackgeo::edgeScrollDelta(500,1000)==0&&skl::ui::rackgeo::edgeScrollDelta(1030,1000)==0);
 using namespace skl::ui::rackgeo;
 int checked=0;
 for(bool library:{false,true}){
  const int w=width(library),n=count(library);
  assert(end(library)==(library?1244:1242));
  assert(sideRailLeft(library)>=chassisLeft(library));
  assert(sideRailLeft(library)+sideRailWidth<=left(library));
  assert(sideRailRight>=end(library)&&sideRailRight+sideRailWidth<chassisRight);
  assert(1252-(end(library)-pad)==(library?12:14));
  for(int f=-2;f<=slotCount+2;++f){
   const int start=clampFirst(f,library);
   assert(firstFromOffset(offset(f,library),library)==start);
   assert(offset(f,library)+viewWidth(library)<=extent(slotCount,w));
   for(int slot=0;slot<slotCount;++slot){
    const int first=firstForSlot(start,slot,library);
    assert(first<=slot && slot<first+n);
    const int x=pad+slot*stride(library)-offset(first,library);
    assert(x>=pad && x+w<=viewWidth(library)-pad);
    ++checked;
   }
  }
 }
 // Exhaust all mixed arrangements, at every possible integer scroll offset
 // sampled by anchors, and verify target visibility in both library modes.
 for(bool library:{false,true})for(int layout=0;layout<8192;++layout){ // deterministic mixed 21-crypt fixtures
  std::uint32_t state=std::uint32_t(layout)+1;std::array<bool,slotCount> narrow{},fixed{};
  for(int i=0;i<slotCount;++i){state=1664525u*state+1013904223u;narrow[i]=state%3==1;fixed[i]=state%3==2;}
  const auto g=pack(library,narrow,fixed);
  for(int i=0;i<slotCount;++i){if(narrow[i])assert(g.w[i]==width(library)-16);else if(fixed[i])assert(g.w[i]==width(library));else assert(g.w[i]>=width(library)&&g.w[i]<=width(library)+16);}
  assert(g.x[0]==pad&&g.total==g.x.back()+g.w.back()+pad);
  for(int i=1;i<slotCount;++i)assert(g.x[i]==g.x[i-1]+g.w[i-1]+gap);
  for(int start=0;start<slotCount;++start){const int off=g.anchor(start);
   for(int target=0;target<slotCount;++target){const int next=g.reveal(target,off);assert(next>=0&&next<=g.maxOffset()&&g.fullyVisible(target,next));++checked;}
   assert(g.nearestAnchor(off)==off);assert(g.nearestAnchor(off+1)>=0&&g.nearestAnchor(off+1)<=g.maxOffset());assert(g.page(1,off,library)>=off);assert(g.page(-1,off,library)<=off);
  }
 }
 // Approved Demon width must not change. Reclaimed SSL space is assigned to
 // the other panels, eliminating the sliver of the next slot at page start.
 for(bool library:{false,true}){
  std::array<bool,slotCount> narrow{},fixed{};narrow[1]=true;fixed[0]=true;
  const auto g=pack(library,narrow,fixed);
  assert(g.w[0]==width(library)&&g.w[1]==width(library)-16);
  assert(g.x[count(library)-1]+g.w[count(library)-1]+pad==g.view);
  assert(g.x[count(library)]==g.view);++checked;
 }
 for(int n=0;n<=slotCount;++n){
  auto g=signalPath(1210,n);
  assert(g.x>=207 && g.cell>=(n>12?12:35) && g.cell<=150);
  assert(g.x+2*g.port+(n+1)*g.arrow+n*g.cell<=1210-18);
  ++checked;
 }
 std::cout<<checked<<" rack viewport, paging, and signal-path geometry cases passed\n";
}

#include "../Source/CoffinGeometry.h"
#include <cassert>
#include <limits>
#include <cstdio>
int main(){using namespace skl::ui::coffin;float prior=1.f;
    for(int j=0;j<=1000;++j){const auto p=project(j*.001f);assert(p.cosine<=prior+1e-6f&&p.cosine>0);prior=p.cosine;
        for(auto v:outline){for(float w:{88.f,106.f})for(float z:{0.f,4.4f}){const auto q=p.point(v.x*w,v.y*w*1.65f,z);assert(std::isfinite(q.x)&&std::isfinite(q.y));assert(q.x>=-4.5f&&q.x<=w);assert(q.y>=-18.f&&q.y<=w*1.65f+2.f);}}
        const auto hinge=p.point(0,0);assert(hinge.x==0&&hinge.y==0);
    }
    assert(project(0).cosine==1&&project(1).cosine<.11f);assert(project(std::numeric_limits<float>::quiet_NaN()).cosine==1);assert(project(-1).cosine==1);assert(project(2).cosine==project(1).cosine);
    std::puts("Coffin projection: 24,024 projected vertices bounded, fixed hinge, finite inputs and endpoints passed");
}

#include "../Source/EmptySlotMotion.h"
#include <cassert>
#include <limits>
#include <cstdio>
using skl::ui::EmptySlotMotion;
int main(){
    EmptySlotMotion m;assert(m.amount()==0);assert(!m.advance(.02f,true,false));
    float last=0;for(int i=0;i<20;++i){m.advance(.016f,true,true);assert(m.amount()>=last&&m.amount()<=1);last=m.amount();}
    assert(m.amount()==1&&!m.advance(.05f,true,true));
    for(int i=0;i<20;++i){m.advance(.016f,true,false);assert(m.amount()<=last&&m.amount()>=0);last=m.amount();}
    assert(m.amount()==0&&!m.advance(.05f,true,false));
    assert(!m.advance(std::numeric_limits<float>::quiet_NaN(),true,true));assert(!m.advance(-1,true,true));
    m.advance(100,true,true);assert(m.amount()>0&&m.amount()<1);m.advance(.02f,false,true);assert(m.amount()==0);
    assert(!m.advance(.05f,false,true));m.advance(.03f,true,true);m.reset();assert(m.amount()==0);
    std::puts("Empty slot motion: bounded steps, monotonic easing, idle and hidden freeze passed");
}

#include "../Source/Dsp.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace skl;
int main(){for(int size:{8,9,16,127,257,4099}){DelayLine line;line.prepare(size);for(int i=0;i<size*4+19;++i){if(i%(size+3)==0)line.clear();line.write(float(i%47-23)*.03125f);for(int d:{-1,0,1,2,3,size/2,size-4,size-3,size-1,size,size+1}){auto a=line.fourBehind(d);for(int j=0;j<4;++j){float b=line.sampleBehind(d+j);assert(std::memcmp(&a[j],&b,sizeof(float))==0);}}}}std::puts("Four-sample delay window: six ring sizes, wrap, warm-up and logical reset parity passed");}

#include "../Source/NewColorModules.h"
#include "NewColorModuleReference.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace skl;
int main(){unsigned long long frames=0;for(int sr:{8000,44100,48000,96000,192000,384000})for(int ch:{1,2})for(bool refined:{false,true})for(int type:{SkellRubyQ,SkellMixHead,SkellDope})for(bool corrected:{false,true}){
    if(type!=SkellDope&&corrected)continue;
    NewColorModule fast(type,corrected,refined);NewColorModuleReference old(type,corrected,refined);fast.prepare(sr,257,ch);old.prepare(sr,257,ch);
    float k[kMaxKnobs]{};for(int j=0;j<info(type).numKnobs;++j)k[j]=defaultNorm(type,j);
    for(int block=0,at=0;block<1000;++block){const int n=1+(block*73)%257;
        if(block%100==0){for(int j=0;j<info(type).numKnobs;++j)k[j]=float((block/100*13+j*29)%101)/100.f;}
        float a[257],b[257],c[257],d[257];for(int i=0;i<n;++i){a[i]=c[i]=.45f*std::sin(.037f*(at+i));b[i]=d[i]=.31f*std::cos(.051f*(at+i));}
        float* l[]={a,b};float* r[]={c,d};juce::AudioBuffer<float> x(l,ch,0,n),y(r,ch,0,n);fast.process(x,k,block%233<190);old.process(y,k,block%233<190);
        if(std::memcmp(a,c,n*sizeof(float))||(ch==2&&std::memcmp(b,d,n*sizeof(float)))||fast.latency()!=old.latency()){std::fprintf(stderr,"color mismatch type=%d rate=%d channels=%d refined=%d corrected=%d block=%d\n",type,sr,ch,refined,corrected,block);return 1;}
        frames+=n;at+=n;if(block==500){fast.reset();old.reset();}
    }
}std::printf("Color settled controls: %llu exact frames, 96 rate/channel/engine cases\n",frames);}

#define SKELL_IR_REVERB_RESEARCH 1
#include "../Source/RackModuleFactory.h"
#include <cassert>
#include <cmath>
#include <vector>
using namespace skl;
int main(){
    for(double fs:{44100.,48000.,96000.,192000.})for(int type:{Reverb,RoomUnified})for(int channels:{1,2}){
        auto m=makeRackModule(type);m->prepare(fs,127,channels);assert(m->latency()==0);
        float k[6]{};for(int j=0;j<info(type).numKnobs;++j)k[j]=defaultNorm(type,j);
        k[1]=toNorm(info(type).knobs[1],0);k[3]=toNorm(info(type).knobs[3],1);
        if(type==RoomUnified)k[4]=0;
        const int n=int(fs*.5);std::vector<float> l(n),r(n);l[0]=.5f;float* ptr[]={l.data(),r.data()};
        for(int i=0;i<n;i+=127){juce::AudioBuffer<float> b(ptr,channels,i,std::min(127,n-i));if(i>n/3&&type==RoomUnified)k[5]=1.f;m->process(b,k,true);}
        double e=0,tail=0;for(int i=0;i<n;++i){assert(std::isfinite(l[i])&&std::isfinite(r[i]));e+=l[i]*l[i]+r[i]*r[i];if(i>n/3)tail+=l[i]*l[i]+r[i]*r[i];}assert(e>1e-7&&tail>1e-10);
        m->reset();std::fill(l.begin(),l.end(),.2f);std::fill(r.begin(),r.end(),-.1f);
        for(int i=0;i<n;i+=127){juce::AudioBuffer<float> b(ptr,channels,i,std::min(127,n-i));m->process(b,k,false);}
        for(int i=0;i<n;++i){assert(l[i]==.2f);if(channels==2)assert(r[i]==-.1f);}
    }
}

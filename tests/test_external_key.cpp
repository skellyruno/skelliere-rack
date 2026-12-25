#include "../Source/VocalCompressor.h"
#include <cassert>
#include <cstdio>
using namespace skl;
static std::vector<float> render(int sr,int block,int mainCh,int keyCh,bool keyOn){
    VocalCompressor comp;comp.prepare(sr,block,mainCh);const int frames=sr*2;
    std::vector<float> l(frames),r(frames),kl(frames,0.f),kr(frames,0.f);
    for(int i=0;i<frames;++i){l[i]=.025f*std::sin(2*kPi*173*i/sr);r[i]=-.5f*l[i];if(keyOn){if(keyCh==1)kl[i]=.7f*std::sin(2*kPi*1000*i/sr);else if(keyCh==2)kr[i]=.7f*std::sin(2*kPi*1000*i/sr);}}
    const auto oldL=kl,oldR=kr;float knobs[6];const float real[]={-24,4,10,120,100,0};for(int j=0;j<6;++j)knobs[j]=toNorm(info(VocalComp).knobs[j],real[j]);float* pp[]={l.data(),r.data()};
    for(int pos=0;pos<frames;pos+=block){juce::AudioBuffer<float> b(pp,mainCh,pos,std::min(block,frames-pos));comp.processKeyed(b,knobs,true,keyCh?kl.data()+pos:nullptr,keyCh==2?kr.data()+pos:nullptr);}
    assert(kl==oldL&&kr==oldR);for(int i=0;i<frames;++i){assert(std::isfinite(l[i]));if(mainCh==2)assert(std::abs(r[i]+.5f*l[i])<1e-7);}
    return l;
}
static double power(const std::vector<float>& x){double p=0;for(size_t i=x.size()/2;i<x.size();++i)p+=double(x[i])*x[i];return p;}
int main(){for(int sr:{32000,44100,48000,88200,96000,192000})for(int mainCh:{1,2}){
    const auto silence=render(sr,257,mainCh,2,false),internal=render(sr,257,mainCh,0,false),keyed=render(sr,257,mainCh,2,true);
    assert(keyed==render(sr,1,mainCh,2,true)&&keyed==render(sr,1024,mainCh,2,true)&&keyed==render(sr,257,mainCh,1,true));
    const double cut=10*std::log10(power(silence)/power(keyed));assert(cut>8&&cut<25);assert(std::abs(power(silence)/power(internal)-1)<1e-5);
    std::printf("External key %d Hz %d main channels: %.2f dB ducking, block identity, silent key and no bleed\n",sr,mainCh,cut);
}}

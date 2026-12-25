#include "../Source/SmartGate.h"
#include "../Source/RackPresets.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace skl;
static std::vector<float> render(const std::vector<float>& input,int rate,int block,const float* k,bool active){
    SmartGateModule gate(NoiseGateUnified);gate.prepare(rate,block,2);assert(gate.latency()==0);
    auto l=input,r=input;for(auto& x:r)x*=.7f;
    float* d[]={l.data(),r.data()};
    for(int i=0;i<int(l.size());i+=block){juce::AudioBuffer<float> b(d,2,i,std::min(block,int(l.size())-i));gate.process(b,k,active);}
    for(size_t i=0;i<l.size();++i){assert(std::isfinite(l[i])&&std::abs(r[i]-.7f*l[i])<1e-6f);}
    return l;
}
static double gain(const std::vector<float>& a,const std::vector<float>& b,int start,int end){double x=0,y=0;for(int i=start;i<end;++i){x+=double(a[i])*a[i];y+=double(b[i])*b[i];}return 10*std::log10(x/y);}
int main(){
    float k[6]{};for(int j=0;j<6;++j)k[j]=defaultNorm(NoiseGateUnified,j);
    for(int p=7;p<21;++p){const auto& g=factory()[p].slots.front();assert(g.type==NoiseGateUnified&&g.on);for(auto [j,v]:g.set){k[j]=toNorm(info(g.type).knobs[j],v);}assert(std::abs(realOf(g.type,0,k)+52)<1e-4&&std::abs(realOf(g.type,1,k)-36)<1e-4);}
    float old[6];std::copy(k,k+6,old);const float values[]={-60,8,120,180,.7f,0};for(int j=0;j<6;++j)old[j]=toNorm(info(NoiseGateUnified).knobs[j],values[j]);
    for(int sr:{32000,44100,48000,88200,96000,192000}){
        std::vector<float>x(4*sr);std::mt19937 rng(42);std::normal_distribution<float> n(0,1);
        for(int i=0;i<int(x.size());++i){const double t=double(i)/sr;x[i]=db2g(-62)*n(rng);if(t>=1&&t<2)x[i]+=.07f*std::sin(2*kPi*173*t)+.025f*std::sin(2*kPi*4111*t);if(t>=2&&t<2.1)x[i]+=.007f*std::sin(2*kPi*230*t);}
        const auto before=render(x,sr,257,old,true),after=render(x,sr,257,k,true);assert(render(x,sr,1,k,true)==after&&render(x,sr,1024,k,true)==after);assert(render(x,sr,257,k,false)==x);
        const auto noiseBefore=gain(before,x,3*sr,4*sr),noiseAfter=gain(after,x,3*sr,4*sr),voice=gain(after,x,int(1.05*sr),2*sr),tail=gain(after,x,2*sr,int(2.1*sr));
        std::printf("%d Hz noise %.2f -> %.2f dB, voice %.4f dB, tail %.4f dB\n",sr,noiseBefore,noiseAfter,voice,tail);
        assert(noiseAfter<-30&&noiseAfter<noiseBefore-20&&voice>-.01&&tail>-.5);
    }
}

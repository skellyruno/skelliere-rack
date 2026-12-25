#include "../Source/RackModuleFactory.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace skl;
static std::vector<float> render(int type,int sr,int block,const float* k,const std::vector<float>& input,bool active=true){
    auto m=makeRackModule(type);m->prepare(sr,block,2);std::vector<float> l=input,r=input;for(auto& x:r)x*=.5f;
    float* channels[]={l.data(),r.data()};for(int pos=0;pos<int(l.size());pos+=block){juce::AudioBuffer<float> b(channels,2,pos,std::min(block,int(l.size())-pos));m->process(b,k,active);}
    for(size_t i=0;i<l.size();++i){assert(std::isfinite(l[i])&&std::isfinite(r[i]));assert(std::abs(r[i]-.5f*l[i])<2e-6f);}return l;
}
static double db(const std::vector<float>& x,int start){double power=0.;for(size_t i=start;i<x.size();++i)power+=double(x[i])*x[i];return 10.*std::log10(std::max(1.e-20,power/(x.size()-start)));}
int main(){
    int cases=0;
    for(int sr:{32000,44100,48000,88200,96000,192000}){
        float knobs[6];const float settings[]={-24.f,3.f,15.f,160.f,100.f,0.f};for(int j=0;j<6;++j)knobs[j]=toNorm(info(VocalComp).knobs[j],settings[j]);
        std::vector<float> x(sr*2);for(int i=0;i<int(x.size());++i)x[i]=.25f*std::sin(2*kPi*173*i/sr);
        const auto a=render(VocalComp,sr,257,knobs,x);assert(a==render(VocalComp,sr,1,knobs,x)&&a==render(VocalComp,sr,1024,knobs,x));
        assert(render(VocalComp,sr,257,knobs,x,false)==x);
        double gr=db(x,sr)-db(a,sr);assert(gr>2.&&gr<12.);
        std::vector<float> louder=x;for(auto& v:louder)v*=2.f;const auto b=render(VocalComp,sr,257,knobs,louder);
        const double rise=db(b,sr)-db(a,sr);assert(rise>1.8&&rise<2.3);
        knobs[1]=toNorm(info(VocalComp).knobs[1],1.f);assert(render(VocalComp,sr,257,knobs,x)==x);
        // Actual RubyQ module output compared to shared response, all frequencies.
        for(int setting=0;setting<4;++setting){
            const float raw[][6]={{0,100,0,1000,0,8000},{-3,130,-2,400,4,6500},{3,80,4,2100,-3,9000},{-8,200,-9,700,8,5000}};
            for(int j=0;j<6;++j)knobs[j]=toNorm(info(SkellRubyQ).knobs[j],raw[setting][j]);
            skl::Biquad filters[3];configureRubyEq(filters,sr,knobs);
            for(double f:{40.,100.,400.,1000.,3200.,8000.,12000.}){
                // Whole cycles in the measurement window for precise RMS.
                std::vector<float> tone(sr);for(int i=0;i<sr;++i)tone[i]=.025f*std::sin(2*kPi*f*i/sr);
                const auto wet=render(SkellRubyQ,sr,257,knobs,tone);double predicted=rubyResponseDb(filters,sr,f),measured=db(wet,sr/2)-db(tone,sr/2);
                assert(std::abs(predicted-measured)<.02);++cases;
            }
        }
        std::printf("%d Hz vocal comp steady GR %.3f dB; 6 dB input rise -> %.3f dB output\n",sr,gr,rise);
    }
    std::printf("RubyQ actual audio response: %d comparisons passed\n",cases);
}

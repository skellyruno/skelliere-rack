#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
namespace skl {
// Fixed two-ms latency. Sliding minimum of required gain followed by a
// causal box average. Every minimum contributing to the delayed sample's
// gain includes that sample, so the steady-parameter ceiling is guaranteed.
// Monotone deque: bounded storage, amortized constant work per sample.
class LookaheadLimiter {
public:
    void prepare(double rate){sr=std::clamp(std::isfinite(rate)?rate:48000.,8000.,384000.);delay=std::max(1,int(std::lround(sr*.002)));size=delay+1;
        for(auto& c:audio){c.resize(size);}mins.resize(size+1);stamps.resize(size+1);gains.resize(size);reset();}
    void reset() noexcept {for(auto& c:audio)std::fill(c.begin(),c.end(),0.f);std::fill(gains.begin(),gains.end(),1.f);sum=size;pos=head=tail=0;clock=0;envelope=1.;}
    int latency() const noexcept{return delay;}
    void process(float* l,float* r,int n,float drive,float ceiling,float releaseMs,bool active) noexcept {
        drive=std::isfinite(drive)?std::clamp(drive,1.f,4.f):1.f;ceiling=std::isfinite(ceiling)?std::clamp(ceiling,.001f,1.f):1.f;
        const double pole=std::exp(-1000./(sr*std::clamp(std::isfinite(releaseMs)?releaseMs:65.f,1.f,2000.f)));
        auto clean=[](float x){return std::isfinite(x)?std::clamp(x,-1.e6f,1.e6f):0.f;};worst=1.f;
        for(int i=0;i<n;++i){const float a=clean(l[i]),b=r?clean(r[i]):a;audio[0][pos]=a;audio[1][pos]=b;
            const float pk=std::max(std::abs(a),std::abs(b))*drive;
            const float need=pk>ceiling?ceiling/pk:1.f;
            const int capacity=size+1;
            while(head!=tail&&clock-stamps[head]>std::uint64_t(delay))head=(head+1)%capacity;
            while(head!=tail){const int prev=(tail+capacity-1)%capacity;if(mins[prev]<need)break;tail=prev;}
            mins[tail]=need;stamps[tail]=clock;tail=(tail+1)%capacity;
            const double target=mins[head];envelope=std::min(target,target+pole*(envelope-target));
            sum+=envelope-gains[pos];gains[pos]=envelope;
            const int read=(pos+1)%size;const float dl=clock>=std::uint64_t(delay)?audio[0][read]:0.f,dr=clock>=std::uint64_t(delay)?audio[1][read]:0.f;
            const float delayedPeak=std::max(std::abs(dl),std::abs(dr))*drive;
            // Also guard the actual delayed sample under moving controls.
            const float g=std::min(float(std::clamp(sum/size,0.,1.)),delayedPeak>ceiling?ceiling/delayedPeak:1.f);
            l[i]=active?dl*drive*g:dl;if(r)r[i]=active?dr*drive*g:dr;
            worst=std::min(worst,active?g:1.f);pos=read;++clock;
        }
    }
    float reduction()const noexcept{return -20.f*std::log10(std::max(worst,1.e-12f));}
private:
    double sr=48000.,sum=0.,envelope=1.;int delay=0,size=1,pos=0,head=0,tail=0;std::uint64_t clock=0;float worst=1.f;
    std::array<std::vector<float>,2> audio;std::vector<float> mins;std::vector<double> gains;std::vector<std::uint64_t> stamps;
};
}

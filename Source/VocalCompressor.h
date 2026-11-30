#pragma once
#include "Dsp.h"
namespace skl {
// Original vocal compressor: short peak path, RMS-weighted detection and
// sustained-energy release memory. One stereo-linked gain, no added latency.
// Existing FET and opto algorithms and presets are deliberately unchanged.
class VocalCompressor final : public ModuleBase {
public:
    void prepare(double rate,int,int) override {
        sr=std::clamp(std::isfinite(rate)?rate:48000.,8000.,384000.);
        step=float(1./(.020*sr));fade=float(1./(.005*sr));
        rmsAttack=onePole(sr,6);rmsRelease=onePole(sr,32);peakRelease=onePole(sr,4);
        memoryAttack=onePole(sr,100);memoryRelease=onePole(sr,320);reset();
    }
    void reset() override {
        hp={};rms=peak=memory=reduction=0.;wet=1.f;seeded=false;dirty=true;tick=0;meterValue.store(0);
    }
    float meter() const override {return meterValue.load(std::memory_order_relaxed);}
    void process(juce::AudioBuffer<float>& b,const float* knobs,bool active) override {
        const int ch=std::min(2,b.getNumChannels()),n=b.getNumSamples();if(ch<1||n<1)return;
        float target[kMaxKnobs];for(int j=0;j<6;++j)target[j]=std::isfinite(knobs[j])?std::clamp(knobs[j],0.f,1.f):defaultNorm(VocalComp,j);
        if(!seeded){std::copy_n(target,6,cur);wet=active?1.f:0.f;seeded=true;dirty=true;}
        auto* l=b.getWritePointer(0);auto* r=ch>1?b.getWritePointer(1):nullptr;
        for(int i=0;i<n;++i){
            for(int j=0;j<6;++j){const float next=cur[j]+std::clamp(target[j]-cur[j],-step,step);dirty|=next!=cur[j];cur[j]=next;}
            if(tick==0){if(dirty){update();dirty=false;}tick=16;}--tick;
            const float a=sane(l[i]),bb=r?sane(r[i]):a;
            const double x=sidechain(0,a),y=r?sidechain(1,bb):x;if(!r)hp[1]=hp[0];
            const double p=std::max(x*x,y*y),c=p>rms?rmsAttack:rmsRelease;
            rms=p+c*(rms-p);peak=std::max(std::max(std::abs(x),std::abs(y)),peak*peakRelease);
            if(rms<1.e-24)rms=0.;
            if(peak<1.e-12)peak=0.;
            const double detector=10.*std::log10(std::max(1.e-24,.85*rms+.15*peak*peak));
            const double over=detector-threshold;constexpr double knee=8.;double want=0.;
            if(over>=knee*.5)want=over*slope;else if(over>-knee*.5){const double q=over+knee*.5;want=slope*q*q/(2.*knee);}
            want=std::min(want,60.);memory=want+(memory-want)*(want>memory?memoryAttack:memoryRelease);
            const double weight=std::clamp(memory/12.,0.,1.);
            const double recovery=shortRelease+weight*(longRelease-shortRelease);
            reduction=want+(reduction-want)*(want>reduction?attack:recovery);if(reduction<1.e-12)reduction=0.;
            wet+=std::clamp((active?1.f:0.f)-wet,-fade,fade);
            const float gain=db2g(makeup-float(reduction));
            l[i]=wet==0.f?a:sane(a+wet*(a*gain-a));if(r)r[i]=wet==0.f?bb:sane(bb+wet*(bb*gain-bb));
        }
        meterValue.store(float(reduction)*wet,std::memory_order_relaxed);
    }
private:
    struct HP {double x=0.,y=0.;};
    double sidechain(int c,float sample) noexcept {
        const double x=std::clamp(double(sample),-64.,64.);auto& s=hp[size_t(c)];
        const double y=hpPole*(s.y+x-s.x);s.x=x;s.y=std::abs(y)<1.e-24?0.:y;return s.y;
    }
    void update() noexcept {
        threshold=realOf(VocalComp,0,cur);slope=1.-1./realOf(VocalComp,1,cur);
        attack=onePole(sr,realOf(VocalComp,2,cur));const float release=realOf(VocalComp,3,cur);
        shortRelease=onePole(sr,release*.70f);longRelease=onePole(sr,release*2.2f);
        hpPole=std::exp(-2.*kPi*realOf(VocalComp,4,cur)/sr);makeup=realOf(VocalComp,5,cur);
    }
    double sr=48000.,rms=0.,peak=0.,memory=0.,reduction=0.,hpPole=0.,threshold=-24.,slope=.6;
    double rmsAttack=0.,rmsRelease=0.,peakRelease=0.,memoryAttack=0.,memoryRelease=0.,attack=0.,shortRelease=0.,longRelease=0.;
    std::array<HP,2> hp{};float cur[kMaxKnobs]{},step=0.,fade=0.,wet=1.,makeup=0.;int tick=0;bool seeded=false,dirty=true;
    std::atomic<float> meterValue{0.f};
};
}

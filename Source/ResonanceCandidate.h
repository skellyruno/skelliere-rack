#pragma once
#include "Dsp.h"
namespace skl {
// Experimental narrow dynamic-notch bank. Local prominence is measured
// against distinct neighbours, and only local maxima are eligible for cuts.
class ResonanceCandidate {
public:
    static constexpr int bands=13;
    void prepare(double sr) noexcept {rate=std::clamp(std::isfinite(sr)?sr:48000.,8000.,384000.);reset();set(.35f,6,2500,4,100,1);}
    void reset() noexcept {for(auto& f:detectors)f.reset();for(auto& f:cuts)f.reset();energy.fill(0);gain.fill(0);desired.fill(0);offset.fill(0);tracked.fill(0);cutActive.fill(false);lastCutCenter.fill(-1.f);lastCutDb.fill(0.f);wide=0;tick=0;coeffValid=false;}
    void set(float a,float r,float focus,float q,float releaseMs,float m) noexcept {
        amount=bounded(a,0.f,1.f,.35f);range=bounded(r,0.f,12.f,6);mix=bounded(m,0.f,1.f,1);sharp=bounded(q,1.f,8.f,4);
        const double center=std::clamp(double(std::isfinite(focus)?focus:2500),100.,rate*.42/std::pow(2.,1.5));
        const float relClamped=bounded(releaseMs,5,2000,100);
        if(!coeffValid||center!=lastCenter||sharp!=lastSharp){
            for(int j=0;j<bands;++j){freq[j]=float(center*std::pow(2.,(j-6)*.25));warped[j]=std::tan(kPi*freq[j]/rate);const double w=2*kPi*freq[j]/rate,alpha=std::sin(w)/(2*std::max(6.f,sharp));detectors[j].set(alpha,0,-alpha,1+alpha,-2*std::cos(w),1-alpha);}
            lastCenter=center;lastSharp=sharp;lastCutCenter.fill(-1.f);
        }
        if(!coeffValid||relClamped!=lastReleaseMs){
            attack=onePole(rate,12);release=onePole(rate,relClamped);detectAttack=onePole(rate,8);detectRelease=onePole(rate,65);trackSlew=std::pow(onePole(rate,30),32.f);
            lastReleaseMs=relClamped;coeffValid=true;
        }
    }
    void setPrecision(bool enabled) noexcept {precision=enabled;}
    float gainReduction() const noexcept {float total=0;for(float g:gain)total+=g;return std::min(total,range);}
    std::array<float,2> process(float x,float y,int channels=2) noexcept {
        return processKeyed(x,y,channels,x,y,channels);
    }
    std::array<float,2> processKeyed(float x,float y,int channels,float keyL,float keyR,int keyChannels) noexcept {
        const int ch=channels==1?1:2;const float in[2]={sane(x),sane(y)};float out[2]={in[0],in[1]};
        const float key[2]={std::clamp(sane(keyL),-1e10f,1e10f),std::clamp(sane(keyR),-1e10f,1e10f)};const bool stereoKey=keyChannels==2;
        const float p=std::max(key[0]*key[0],stereoKey?key[1]*key[1]:0.f);wide=smooth(std::isfinite(wide)?wide:0.f,p,detectAttack,detectRelease);
        for(int j=0;j<bands;++j){const float a=std::clamp(sane(detectors[j].process(0,key[0])),-1e10f,1e10f),b=stereoKey?std::clamp(sane(detectors[j].process(1,key[1])),-1e10f,1e10f):0;const float prevE=std::isfinite(energy[j])?energy[j]:0.f;energy[j]=smooth(prevE,std::max(a*a,b*b),detectAttack,detectRelease);}
        if((tick&7u)==0){std::array<float,bands> logE{};std::array<bool,bands> logValid{};auto getLog=[&](int idx){if(!logValid[idx]){logE[idx]=std::log(energy[idx]+1e-10f);logValid[idx]=true;}return logE[idx];};
            for(int j=0;j<bands;++j){const float e=energy[j];const bool local=(j==0||e>=energy[j-1])&&(j==bands-1||e>=energy[j+1]);
            if(!local||e<=1e-7f){desired[j]=0;continue;}
            float neighbours=0;int n=0;if(j>=2){neighbours+=energy[j-2];++n;}if(j+2<bands){neighbours+=energy[j+2];++n;}neighbours/=float(n);
            const float relative=e/std::max(wide,1e-10f);const float eligibility=std::clamp((relative-.012f)/.04f,0.f,1.f);
            if(eligibility==0){desired[j]=0;continue;}
            const float prominence=10*std::log10((e+1e-10f)/(neighbours+1e-10f));
            const float strength=amount*(1+.3f*std::max(0.f,2*amount-1));desired[j]=local&&e>1e-7f?std::min(range,std::max(0.f,prominence-(4.f+(1-amount)*6.f))*strength*eligibility):0;
            // Refine an eligible local maximum between detector centers using log-power curvature.
            // At the edges or for flat/noisy peaks, keep the detector center.
            if(desired[j]>.15f){float delta=0;if(j>0&&j+1<bands){const float l=getLog(j-1),c=getLog(j),r=getLog(j+1),curvature=l-2*c+r;if(curvature<-.2f)delta=std::clamp(.5f*(l-r)/curvature,-.5f,.5f);
                if(precision&&(tick&31u)==0)delta=refinedOffset(j,delta);else if(precision)delta=offset[j];}offset[j]=delta;}}}
        for(int j=0;j<bands;++j)gain[j]=smooth(gain[j],desired[j],attack,release);
        if((tick++&31u)==0){float total=0;for(float g:gain)total+=g;const float scale=total>range&&total>0?range/total:1.f;for(int j=0;j<bands;++j){tracked[j]=offset[j]+trackSlew*(tracked[j]-offset[j]);const float cut=gain[j]*scale;if(cut<1e-5f){if(cutActive[j])cuts[j].reset();cutActive[j]=false;lastCutCenter[j]=-1.f;continue;}const float center=freq[j]*std::exp2(tracked[j]*.25f);if(!cutActive[j]||center!=lastCutCenter[j]||cut!=lastCutDb[j]){cuts[j].peaking(rate,center,std::max(3.f,sharp*1.5f),-cut);lastCutCenter[j]=center;lastCutDb[j]=cut;}cutActive[j]=true;}}
        for(int c=0;c<ch;++c){for(int j=0;j<bands;++j)if(cutActive[j])out[c]=cuts[j].process(c,out[c]);out[c]=sane(in[c]+mix*(out[c]-in[c]));}return {out[0],ch==2?out[1]:0};
    }
private:
    // Fit the adjacent detector ratio to the bilinear band-pass response.
    // Evaluate only for eligible maxima at the existing control update cadence.
    float refinedOffset(int j,float fallback) const noexcept {
        const int k=energy[j-1]>energy[j+1]?j-1:j+1;
        const double u=warped[j],v=warped[k],q=std::max(6.f,sharp),ratio=std::clamp(double(energy[k])/std::max(1.e-12,double(energy[j])),0.,1.);
        // If neighbouring energy is inconsistent with a single narrow peak,
        // retain the conservative parabolic estimate rather than chase noise.
        auto responseRatio=[&](double x){const double a=q*(x/u-u/x),b=q*(x/v-v/x);return (1.+a*a)/(1.+b*b);};
        const double edge=responseRatio(u);if(ratio<edge*.8)return fallback;
        double a=0.,b=.5;for(int i=0;i<7;++i){const double mid=(a+b)*.5,x=u+(v-u)*mid;if(responseRatio(x)<ratio)a=mid;else b=mid;}
        const double f=std::atan(u+(v-u)*(a+b)*.5)*rate/kPi;
        return float(std::clamp(std::log2(f/freq[j])*4.,-.5,.5));
    }
    static float bounded(float v,float lo,float hi,float def) noexcept{return std::clamp(std::isfinite(v)?v:def,lo,hi);}
    static float smooth(float old,float target,float a,float b) noexcept {return target+(target>old?a:b)*(old-target);}
    double rate=48000,lastCenter=-1;float amount=.35f,range=6,mix=1,sharp=4,wide=0,attack=0,release=0,detectAttack=0,detectRelease=0,trackSlew=0,lastSharp=-1,lastReleaseMs=-1;unsigned tick=0;
    bool precision=false,coeffValid=false;std::array<double,bands> warped{};Biquad detectors[bands],cuts[bands];std::array<float,bands> freq{},energy{},gain{},desired{},offset{},tracked{},lastCutCenter{},lastCutDb{};std::array<bool,bands> cutActive{};
};
}

#pragma once
#include "Dsp.h"
#include <limits>
namespace skl {
// Opt-in engine. Legacy processing and saved parameter mappings are unchanged.
// Six complementary crossover bands and two floating dynamic EQ bands.
class AdvancedMultiband {
public:
    struct Band { float threshold=-24,ratio=2,range=6,attack=15,release=150,makeup=0; bool enabled=true; };
    struct Floating { Band dynamics; float frequency=2500,q=4; bool enabled=false; };
    struct Settings {
        std::array<float,5> crossover{120,350,1000,3000,7500};
        std::array<Band,6> bands{};
        std::array<Floating,2> floating{};
        float mix=1;
        int solo=-1; // detector audition: -1 means full processed mix
    };
    void prepare(double sr) noexcept {
        rate=std::clamp(std::isfinite(sr)?sr:48000.,8000.,384000.);
        const float top=float(rate*.40), spacing=1.2f;
        for(int i=0;i<5;++i)crossUpper[i]=top/std::pow(spacing,float(4-i));
        slew=onePole(rate,20); coefficientSlew=std::pow(slew,32.f); soloSlew=onePole(rate,5);
        lastAttack.fill(-1.f);lastRelease.fill(-1.f);lastThreshold.fill(1000.f);lastRatio.fill(-1.f);
        reset(); set(Settings{});
    }
    void reset() noexcept {
        for(auto& f:split)f.reset();
        for(auto& f:shape)f.reset();
        for(auto& f:detector)f.reset();
        for(auto& f:eq)f.reset();
        for(auto& f:keySplit)f.reset();
        for(auto& f:keyDetector)f.reset();
        externalChannels=0;
        energy.fill(0); reduction.fill(0); applied.fill(0); shapeGain.fill(std::numeric_limits<float>::infinity()); eqGain.fill(std::numeric_limits<float>::infinity()); hz.fill(0); floatHz.fill(0); floatQ.fill(0); tick=0; seeded=false; soloWeights.fill(0); soloWeights[0]=1; cachedHighApplied=0; cachedHighGain=1;
    }
    void set(const Settings& s) noexcept {
        target=s; target.mix=bounded(s.mix,0,1,1); target.solo=std::clamp(s.solo,-1,7);
        // Keep every crossover ordered even with hostile automation or low sample rates.
        const float top=float(rate*.40), spacing=1.2f;
        float previous=30.f/spacing;
        for(int i=0;i<5;++i){const float upper=crossUpper[i];target.crossover[i]=bounded(s.crossover[i],std::min(upper,previous*spacing),upper,upper);previous=target.crossover[i];}
        for(int i=0;i<8;++i){auto& b=i<6?target.bands[i]:target.floating[i-6].dynamics;
            b.threshold=bounded(b.threshold,-80,0,-24);b.ratio=bounded(b.ratio,1,20,2);b.range=bounded(b.range,0,24,6);b.attack=bounded(b.attack,.1f,200,15);b.release=bounded(b.release,5,2000,150);b.makeup=bounded(b.makeup,-12,12,0);
            if(b.attack!=lastAttack[i]){attack[i]=onePole(rate,b.attack);lastAttack[i]=b.attack;}
            if(b.release!=lastRelease[i]){release[i]=onePole(rate,b.release);lastRelease[i]=b.release;}
            if(b.threshold!=lastThreshold[i]){thresholdPower[i]=db2g(2*b.threshold);lastThreshold[i]=b.threshold;}
            if(b.ratio!=lastRatio[i]){ratioFactor[i]=1-1/b.ratio;lastRatio[i]=b.ratio;}
        }
        for(auto& f:target.floating){f.frequency=bounded(f.frequency,40,top,2500);f.q=bounded(f.q,.5f,12,4);}
    }
    std::array<float,8> gainReduction() const noexcept {return reduction;}
    std::array<float,5> crossovers() const noexcept {return target.crossover;}
    std::array<float,2> process(float left,float right,int channels=2) noexcept {
        return processKeyed(left,right,channels,0,0,0);
    }
    std::array<float,2> processKeyed(float left,float right,int channels,float keyL,float keyR,int keyChannels) noexcept {
        keyChannels=std::clamp(keyChannels,0,2);const bool keyChanged=keyChannels!=externalChannels;
        if(keyChanged){for(auto& f:keySplit)f.reset();for(auto& f:keyDetector)f.reset();externalChannels=keyChannels;}
        const int ch=channels==1?1:2; const float input[2]={sane(left),sane(right)};
        if(!seeded){hz=target.crossover;for(int j=0;j<2;++j){floatHz[j]=target.floating[j].frequency;floatQ[j]=target.floating[j].q;} mix=target.mix;soloWeights.fill(0);soloWeights[target.solo+1]=1;seeded=true;}
        if((tick++&31u)==0){
            for(int j=0;j<5;++j){const float next=smooth(hz[j],target.crossover[j],coefficientSlew);const float gain=applied[j]-applied[j+1];if(tick==1||next!=hz[j])split[j].lowPass(rate,next);if(next!=hz[j]||gain!=shapeGain[j]){if(gain==0.f){if(shapeGain[j]!=0.f)shape[j].reset();}else shape[j].lowShelf(rate,next,gain);shapeGain[j]=gain;}hz[j]=next;}
            for(int j=0;j<2;++j){const float f=smooth(floatHz[j],target.floating[j].frequency,coefficientSlew),q=smooth(floatQ[j],target.floating[j].q,coefficientSlew);const bool changed=tick==1||f!=floatHz[j]||q!=floatQ[j];if(changed){const double w=2*kPi*f/rate,alpha=std::sin(w)/(2*q);detector[j].set(alpha,0,-alpha,1+alpha,-2*std::cos(w),1-alpha);}if(changed||eqGain[j]!=applied[6+j]){if(applied[6+j]==0.f){if(eqGain[j]!=0.f)eq[j].reset();}else eq[j].peaking(rate,f,q,applied[6+j]);eqGain[j]=applied[6+j];}floatHz[j]=f;floatQ[j]=q;}
        }
        // Preserve program-filter histories. External filters get the exact
        // same coefficients but independent state; never audition the key bus.
        if(keyChannels&&(keyChanged||((tick-1u)&31u)==0)){for(int j=0;j<5;++j)copyCoefficients(keySplit[j],split[j]);for(int j=0;j<2;++j)copyCoefficients(keyDetector[j],detector[j]);}
        mix=smooth(mix,target.mix,slew);float bands[2][6]{};
        for(int c=0;c<ch;++c){float prev=0;for(int j=0;j<5;++j){const float next=split[j].process(c,input[c]);bands[c][j]=next-prev;prev=next;}bands[c][5]=input[c]-prev;}
        float keyBands[2][6]{};const float keys[]={sane(keyL),sane(keyR)};
        for(int c=0;c<keyChannels;++c){float prev=0;for(int j=0;j<5;++j){const float next=keySplit[j].process(c,keys[c]);keyBands[c][j]=next-prev;prev=next;}keyBands[c][5]=keys[c]-prev;}
        for(int j=0;j<6;++j){const float peak=keyChannels?std::max(std::abs(keyBands[0][j]),std::abs(keyBands[1][j])):std::max(std::abs(bands[0][j]),std::abs(bands[1][j]));advance(j,peak,target.bands[j],target.bands[j].enabled);}
        float output[2]={input[0],input[1]};
        {if(applied[5]!=cachedHighApplied){cachedHighApplied=applied[5];cachedHighGain=db2g(applied[5]);}const float highGain=cachedHighGain;for(int c=0;c<ch;++c){output[c]*=highGain;for(int j=0;j<5;++j)if(shapeGain[j]!=0.f)output[c]=shape[j].process(c,output[c]);}}
        float floatingSignal[2][2]{};
        for(int j=0;j<2;++j){const auto& f=target.floating[j];for(int c=0;c<ch;++c)floatingSignal[c][j]=detector[j].process(c,input[c]);float peak=std::max(std::abs(floatingSignal[0][j]),std::abs(floatingSignal[1][j]));if(keyChannels){const float a=keyDetector[j].process(0,keys[0]),b=keyChannels==2?keyDetector[j].process(1,keys[1]):0;peak=std::max(std::abs(a),std::abs(b));}advance(6+j,peak,f.dynamics,f.enabled&&f.dynamics.enabled);if(eqGain[j]!=0.f)for(int c=0;c<ch;++c)output[c]=eq[j].process(c,output[c]);}
        // Crossfade audition taps; each tap is the actual detector signal, not a
        // second unrelated EQ. Preserve the normal mix when no band is soloed.
        if(target.solo>=0||soloWeights[0]<.99999f){
            for(int j=0;j<9;++j)soloWeights[j]=smooth(soloWeights[j],j==target.solo+1?1.f:0.f,soloSlew);
            for(int c=0;c<ch;++c){float y=soloWeights[0]*(input[c]+mix*(output[c]-input[c]));for(int j=0;j<6;++j)y+=soloWeights[j+1]*bands[c][j];for(int j=0;j<2;++j)y+=soloWeights[j+7]*floatingSignal[c][j];output[c]=y;}
            return {sane(output[0]),ch==2?sane(output[1]):0.f};
        }
        soloWeights.fill(0);soloWeights[0]=1;
        return {sane(input[0]+mix*(output[0]-input[0])),ch==2?sane(input[1]+mix*(output[1]-input[1])):0.f};
    }
private:
    static void copyCoefficients(Biquad& dest,const Biquad& src) noexcept {dest.b0=src.b0;dest.b1=src.b1;dest.b2=src.b2;dest.a1=src.a1;dest.a2=src.a2;}
    static float bounded(float v,float lo,float hi,float fallback) noexcept {return std::clamp(std::isfinite(v)?v:fallback,lo,hi);}
    static float smooth(float old,float want,float p) noexcept {return want+p*(old-want);}
    void advance(int j,float peak,const Band& b,bool enabled) noexcept {
        const float cp=std::min(std::isfinite(peak)?std::fabs(peak):0.f,1e10f);
        const float power=cp*cp;
        const float prevE=std::isfinite(energy[j])?energy[j]:0.f;
        energy[j]=std::min(smooth(prevE,power,power>prevE?attack[j]:release[j]),1e20f);
        const float desired=enabled&&b.range>0&&ratioFactor[j]>0&&energy[j]>thresholdPower[j]?std::min(b.range,std::max(0.f,10.f*std::log10(energy[j])-b.threshold)*ratioFactor[j]):0;
        reduction[j]=smooth(reduction[j],desired,desired>reduction[j]?attack[j]:release[j]);
        applied[j]=smooth(applied[j],enabled?b.makeup-reduction[j]:0,slew);
    }
    double rate=48000;Settings target;Biquad split[5],shape[5],detector[2],eq[2],keySplit[5],keyDetector[2];int externalChannels=0;
    std::array<float,8> energy{},reduction{},applied{},attack{},release{},thresholdPower{},ratioFactor{},lastAttack{},lastRelease{},lastThreshold{},lastRatio{};
    std::array<float,5> hz{},shapeGain{},crossUpper{};std::array<float,2> floatHz{},floatQ{},eqGain{};
    std::array<float,9> soloWeights{};
    float slew=0,coefficientSlew=0,soloSlew=0,mix=1,cachedHighApplied=0,cachedHighGain=1;unsigned tick=0;bool seeded=false;
};
}

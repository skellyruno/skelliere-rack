#pragma once
#include "Dsp.h"
namespace skl {
// Independent optional modules. No changes to existing Rider, Level or Vocal Comp.
// Stereo-linked gain, floor protection, bounded rise and zero added latency.
class DetailDynamics final : public ModuleBase {
public:
    explicit DetailDynamics(int t):type(t){}
    void prepare(double sr,int,int) override {rate=std::clamp(std::isfinite(sr)?sr:48000.,8000.,384000.);step=float(1./(.025*rate));fade=float(1./(.005*rate));detAttack=onePole(rate,type==PhraseRider?45.f:8.f);detRelease=onePole(rate,type==PhraseRider?220.f:65.f);gateAttack=onePole(rate,3.f);gateRelease=onePole(rate,30.f);reset();}
    void reset() override {energy=gateEnergy=boost=0.f;wet=1;seeded=false;dirty=true;tick=0;held=0;}
    void process(juce::AudioBuffer<float>& b,const float* k,bool active) override {
        const int ch=std::min(2,b.getNumChannels()),n=b.getNumSamples();if(ch<1||n<1)return;
        float target[6];for(int j=0;j<6;++j)target[j]=std::isfinite(k[j])?std::clamp(k[j],0.f,1.f):defaultNorm(type,j);
        if(!seeded){std::copy_n(target,6,current);wet=active?1.f:0.f;update();seeded=true;dirty=false;}
        auto* l=b.getWritePointer(0);auto* r=ch>1?b.getWritePointer(1):nullptr;bool moving=!std::equal(target,target+6,current);
        for(int i=0;i<n;++i){
            if(moving){moving=false;for(int j=0;j<6;++j){const float next=current[j]+std::clamp(target[j]-current[j],-step,step);dirty|=next!=current[j];current[j]=next;moving|=next!=target[j];}}
            if((tick++&31u)==0&&dirty){update();dirty=false;}
            const float a=sane(l[i]),z=r?sane(r[i]):a,peak=std::max(std::abs(a),std::abs(z));const float detectorPeak=std::min(peak,64.f);const float power=detectorPeak*detectorPeak;
            energy=power+(power>energy?detAttack:detRelease)*(energy-power);if(energy<1.e-24f)energy=0;
            gateEnergy=power+(power>gateEnergy?gateAttack:gateRelease)*(gateEnergy-power);if(gateEnergy<1.e-24f)gateEnergy=0;
            const float level=10.f*std::log10(std::max(energy,1.e-12f));const float gateLevel=10.f*std::log10(std::max(gateEnergy,1.e-12f));const float eligibility=std::clamp((gateLevel-floorDb)/9.f,0.f,1.f);
            float want=0.f;
            if(type==UpwardComp){want=eligibility*std::clamp((targetDb-level)*ratioFactor,0.f,range);}
            else {
                // Retain the downward correction through short pauses. Do not
                // learn upward gain from silence or amplify a new noise floor.
                if(eligibility>=1.f)held=holdSamples;
                else if(held>0)--held;
                const float correction=std::clamp(targetDb-level,-range,range);
                want=eligibility*correction+(1.f-eligibility)*(held>0?std::min(0.f,boost):0.f);
            }
            const float pole=std::abs(want)>std::abs(boost)?attack:release;boost=want+pole*(boost-want);if(std::abs(boost)<1.e-6f)boost=0;
            wet+=std::clamp((active?1.f:0.f)-wet,-fade,fade);
            // Do not introduce a clipped sample: a pre-existing over-range
            // sample is left at unity or attenuated, not hard clipped.
            const float safeBoost=boost>0.f?boost*eligibility:boost;
            const float gain=std::min(db2g(safeBoost),std::max(1.f,.98f/std::max(peak,1.e-9f)));
            l[i]=wet==0.f?a:sane(a+wet*(a*gain-a));if(r)r[i]=wet==0.f?z:sane(z+wet*(z*gain-z));
        }
    }
private:
    void update() noexcept {
        targetDb=realOf(type,0,current);range=realOf(type,type==UpwardComp?2:1,current);floorDb=std::min(targetDb-9.f,realOf(type,type==UpwardComp?3:2,current));
        if(type==UpwardComp){ratioFactor=1.f-1.f/realOf(type,1,current);attack=onePole(rate,realOf(type,4,current));release=onePole(rate,realOf(type,5,current));}
        else {holdSamples=int(rate*.001*realOf(type,3,current));attack=onePole(rate,realOf(type,4,current));release=onePole(rate,realOf(type,5,current));}
    }
    int type,holdSamples=0,held=0;double rate=48000.;float current[6]{},energy=0,gateEnergy=0,boost=0,wet=1,step=0,fade=0,detAttack=0,detRelease=0,gateAttack=0,gateRelease=0,attack=0,release=0,targetDb=-24,range=6,floorDb=-60,ratioFactor=.5f;unsigned tick=0;bool seeded=false,dirty=true;
};
}

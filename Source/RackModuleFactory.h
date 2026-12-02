#pragma once
#include "SkellayRack.h"
#include "Dsp.h"
#include "QuadResponse.h"
#include "LookaheadLimiter.h"
#include "ExtraRackModules.h"
#include "RackCompressor.h"
#include "RackProgramOpto.h"
#include "VocalCompressor.h"
#include "DetailDynamics.h"
#include "AnalogRackModules.h"
#include "NewColorModules.h"
#include "RecoveredRackModules.h"
#include "SmartGate.h"
#include "ConsolidatedModules.h"
#include "AdvancedRackModule.h"
#include "NativeRackEngines.h"
#include <SkellCore/backends/vocal/SkellAir.h>
#include <SkellCore/backends/vocal/ClassicDeEsser.h>
namespace skl {
inline float slewToward(float value,float target,float step) noexcept {
    return value+std::clamp(target-value,-step,step);
}
// Twenty millisecond full control sweep, five millisecond slot bypass fade.
class SmoothedTone final : public ModuleBase {
public:
    explicit SmoothedTone(int type) : type_(type) {}
    void prepare(double rate,int,int) override {
        sr_=std::isfinite(rate) && rate>=8000 ? rate : 48000;
        controlStep_=static_cast<float>(1/(.020*sr_));
        bypassStep_=static_cast<float>(1/(.005*sr_)); reset();
    }
    void reset() override {
        for(auto& f:filters_) f.reset();
        seeded_=false; dirty_=true; countdown_=0; wet_=1;
    }
    void process(juce::AudioBuffer<float>& buffer,const float* knobs,bool active) override {
        const int channels=std::min(2,buffer.getNumChannels());
        if(channels==0 || buffer.getNumSamples()==0) return;
        const int count=info(type_).numKnobs;
        float targets[kMaxKnobs]{};
        for(int j=0;j<count;++j)
            targets[j]=std::isfinite(knobs[j]) ? std::clamp(knobs[j],0.0f,1.0f) : defaultNorm(type_,j);
        if(!seeded_) {
            for(int j=0;j<count;++j) current_[j]=targets[j];
            wet_=active ? 1.0f : 0.0f; seeded_=true;
        }
        float* audio[2]={buffer.getWritePointer(0),channels>1 ? buffer.getWritePointer(1) : nullptr};
        for(int i=0;i<buffer.getNumSamples();++i) {
            for(int j=0;j<count;++j) {
                float next=slewToward(current_[j],targets[j],controlStep_);
                dirty_=dirty_ || next!=current_[j]; current_[j]=next;
            }
            if(countdown_==0) {
                if(dirty_) { updateFilters(); dirty_=false; }
                countdown_=16;
            }
            --countdown_;
            wet_=slewToward(wet_,active ? 1.0f : 0.0f,bypassStep_);
            for(int c=0;c<channels;++c) {
                const float dry=sane(audio[c][i]); float processed=dry;
                if(type_==Eq) {
                    const float hp=filters_[0].process(c,processed);
                    processed+=hpMix_*(hp-processed);
                    for(int band=1;band<5;++band) processed=filters_[band].process(c,processed);
                } else processed=filters_[0].process(c,processed);
                audio[c][i]=wet_==0 ? dry : dry+wet_*(processed-dry);
            }
        }
    }
private:
    void updateFilters() {
        if(type_==Eq) {
            hpMix_=configureQuadEq(filters_,sr_,current_);
        } else filters_[0].highShelf(sr_,realOf(Air,1,current_),realOf(Air,0,current_));
    }
    int type_,countdown_=0;
    double sr_=48000;
    float controlStep_=1.0f/960,bypassStep_=1.0f/240,current_[kMaxKnobs]{},wet_=1,hpMix_=0;
    bool seeded_=false,dirty_=true;
    Biquad filters_[5];
};
class SkellAirModule final : public ModuleBase {
public:
    void prepare(double rate,int,int) override { core.prepare(rate); }
    void reset() override { core.reset(); }
    void process(juce::AudioBuffer<float>& b,const float* k,bool active) override {
        const int channels=std::min(2,b.getNumChannels());
        if(channels==0)return;
        core.set(active?k[0]:0.f,active?k[1]:0.f,k[2],active?k[3]:.5f);
        auto* l=b.getWritePointer(0);
        auto* r=channels>1?b.getWritePointer(1):nullptr;
        for(int i=0;i<b.getNumSamples();++i) {
            const auto y=core.process(l[i],r?r[i]:l[i]);
            l[i]=y[0];if(r)r[i]=y[1];
        }
    }
private:
    skell::research::SkellAir core;
};
class SkellClassicDeEsserModule final : public ModuleBase {
public:
    void prepare(double rate,int,int) override { core.prepare(rate); }
    void reset() override { core.reset(); reduction.store(0,std::memory_order_relaxed); }
    float meter() const override { return reduction.load(std::memory_order_relaxed); }
    void process(juce::AudioBuffer<float>& b,const float* k,bool active) override {
        const int channels=std::min(2,b.getNumChannels());
        if(channels==0)return;
        const int det=int(realOf(SkellDeEsserFX,5,k));
        core.set(realOf(SkellDeEsserFX,0,k),realOf(SkellDeEsserFX,1,k),
                 active?realOf(SkellDeEsserFX,2,k):0.f,realOf(SkellDeEsserFX,3,k),
                 realOf(SkellDeEsserFX,4,k)>.5f,(det&1)!=0,active && det>=2);
        auto* l=b.getWritePointer(0);
        auto* r=channels>1?b.getWritePointer(1):nullptr;
        for(int i=0;i<b.getNumSamples();++i) {
            const auto y=core.process(l[i],r?r[i]:l[i]);
            l[i]=y[0];if(r)r[i]=y[1];
        }
        reduction.store(core.reductionDb(),std::memory_order_relaxed);
    }
private:
    skell::research::ClassicDeEsser core;
    std::atomic<float> reduction{0};
};
// Missing owner-source dependency: retain the slot state and bypass.
class UnavailableNativeModule final:public ModuleBase {
public:void prepare(double,int,int) override{} void reset() override{} void process(juce::AudioBuffer<float>&,const float*,bool) override{}
};
class LookaheadBrick final:public ModuleBase {
public:
    void prepare(double sr,int,int) override {core.prepare(sr);reset();}
    void reset() override {core.reset();meterValue.store(0);}
    int latency() const override{return core.latency();}
    float meter() const override{return meterValue.load(std::memory_order_relaxed);}
    void process(juce::AudioBuffer<float>& b,const float* k,bool active) override {
        if(b.getNumChannels()==0)return;
        core.process(b.getWritePointer(0),b.getNumChannels()>1?b.getWritePointer(1):nullptr,b.getNumSamples(),db2g(realOf(LookaheadLimit,0,k)),db2g(realOf(LookaheadLimit,1,k)),realOf(LookaheadLimit,2,k),active);
        meterValue.store(core.reduction(),std::memory_order_relaxed);
    }
private: LookaheadLimiter core;std::atomic<float> meterValue{0};
};
inline std::unique_ptr<ModuleBase> makeRackModule(int type) {
    if(type==Skellay)return std::make_unique<SkellayRack>();
    if(type==UpwardComp||type==PhraseRider)return std::make_unique<DetailDynamics>(type);
    if(type==VocalComp)return std::make_unique<VocalCompressor>();
    if(type==LookaheadLimit)return std::make_unique<LookaheadBrick>();
#if SKELLIERE_NATIVE_IMPORTS || SKELLIERE_SHARED_FLANG
    if(type==FlangNative)return std::make_unique<NativeFlangRack>();
#endif
#if SKELLIERE_NATIVE_IMPORTS
    if(type==DelayNative)return std::make_unique<NativeDelayRack>();
    if(type==GlitchNative)return std::make_unique<NativeGlitchRack>();
#else
    if(importedType(type))return std::make_unique<UnavailableNativeModule>();
#endif
    if(type==SkellDemon)return std::make_unique<RecoveredDemon>();
    if(type==SkellSSL)return std::make_unique<RecoveredSSL>();
    if(type==SmartGate||type==NoiseGateUnified)return std::make_unique<SmartGateModule>(type);
    if(hasAdvancedEngine(type))return std::make_unique<AdvancedRackModule>(type);
    if(type>=VoxRider&&type<kNumRackTypes)return std::make_unique<ConsolidatedModule>(type);
    if(type==SkellNoise)return std::make_unique<RackNoiseReducer>();
    if(type==SkellDope){
#if defined(SKELLIERE_CORRECTED_DOPE) && SKELLIERE_CORRECTED_DOPE
        return std::make_unique<NewColorModule>(type,true);
#else
        return std::make_unique<NewColorModule>(type);
#endif
    }
    if(type==SkellMixHead||type==SkellRubyQ)return std::make_unique<NewColorModule>(type);
    if(type==SkellDeEsserFX)return std::make_unique<SkellClassicDeEsserModule>();
    if(type==SkellAirFX)return std::make_unique<SkellAirModule>();
    if(type==Eq || type==Air) return std::make_unique<SmoothedTone>(type);
    if(type==Tilt || type==Stereo) return std::make_unique<ExtraRackModule>(type);
    if(type==FastComp) return std::make_unique<FetCompressor>();
    if(type==BusComp) return std::make_unique<RackCompressor>(type);
    if(type==ProgramOpto) return std::make_unique<RackProgramOpto>(analogAudition);
    if(type>=Gate && type<kNumRackTypes) return std::make_unique<AnalogRackModule>(type);
    return makeModule(type);
}
} // namespace skl


#pragma once
#include "Dsp.h"
#include "SharedSkellay/Delay.h"
#include <atomic>
#include <memory>
namespace skl {
// Separate, append-only Crypt. Both native wet paths run during a mode
// transition; inactive history is logically cleared before reactivation.
// When lazyPrepare is enabled by the processor, Delay2/Delay3 engines (~8.8 MiB/slot @ 48 kHz)
// are allocated only when a slot actually uses Skellay (never on the audio thread).
class SkellayRack final:public ModuleBase {
public:
    void setLazyPrepare(bool lazy) noexcept { lazyPrepare=lazy; }
    void ensureAllocated() {
        if (classicLive.load(std::memory_order_acquire) && modernLive.load(std::memory_order_acquire)) {
            needAlloc.store(false, std::memory_order_release);
            return;
        }
        const double sr=std::clamp(std::isfinite(rate)?rate:48000.,8000.,384000.);
        const double bpm=std::clamp(tempo.load(std::memory_order_relaxed),30.,300.);
        if (!classicOwned) {
            SKELLrackdelay::Delay2State initial{SKELLrackdelay::delay2Default};
            auto c=std::make_unique<SKELLrackdelay::Delay2Engine>(initial,sr,bpm,1,true);
            c->prepareRackTiming(30.);
            classicOwned=std::move(c);
            classicLive.store(classicOwned.get(),std::memory_order_release);
        }
        if (!modernOwned) {
            auto m=std::make_unique<SKELLrackdelay::Delay3Engine>(sr,true);
            modernOwned=std::move(m);
            modernLive.store(modernOwned.get(),std::memory_order_release);
        }
        needAlloc.store(false, std::memory_order_release);
    }
    bool needsAllocation() const noexcept { return needAlloc.load(std::memory_order_acquire); }
    void prepare(double sr,int,int) override {
        rate=std::clamp(std::isfinite(sr)?sr:48000.,8000.,384000.);
        classicLive.store(nullptr,std::memory_order_release);
        modernLive.store(nullptr,std::memory_order_release);
        classicOwned.reset();
        modernOwned.reset();
        needAlloc.store(false,std::memory_order_release);
        reset();
        if (!lazyPrepare) ensureAllocated();
    }
    void reset() override {seeded=false;modeMix=0;wet=0;classicReady=modernReady=false;lastTempo=-1;}
    void setTempo(double bpm) noexcept override {tempo.store(std::clamp(std::isfinite(bpm)?bpm:120.,30.,300.),std::memory_order_relaxed);}
    void process(juce::AudioBuffer<float>& b,const float* k,bool active) override {
        auto* classic=classicLive.load(std::memory_order_acquire);
        auto* modern=modernLive.load(std::memory_order_acquire);
        if(!classic||!modern){
            needAlloc.store(true,std::memory_order_release);
            return; // pass audio through dry until non-RT provisioning completes
        }
        if(b.getNumChannels()==0||b.getNumSamples()==0)return;
        const double curTempo=tempo.load(std::memory_order_relaxed);
        float p[6];for(int j=0;j<6;++j)p[j]=std::isfinite(k[j])?std::clamp(k[j],0.f,1.f):defaultNorm(Skellay,j);
        const int mode=p[0]>=.5f?1:0;
        const float beats=realOf(Skellay,1,p),fb=realOf(Skellay,2,p),cut=realOf(Skellay,3,p),offset=realOf(Skellay,4,p);
        SKELLrackdelay::Delay2State c{SKELLrackdelay::delay2Default};c.v[2]=0;c.v[3]=int(std::lround(fb*128));c.v[4]=std::clamp(int(std::lround(beats*192)),1,768);c.v[5]=int(std::lround(offset*512));c.v[7]=int(std::lround(cut*128));
        SKELLrackdelay::Delay3State d{SKELLrackdelay::delay3Default};d.v[2]=1;d.v[3]=1;d.v[4]=c.v[4];d.v[5]=int(std::lround(3000+offset*3000));d.v[14]=int(std::lround(fb*4800));d.v[16]=int(std::lround(cut*6000));d.v[23]=6000;d.v[25]=0;
        if(!seeded){modeMix=float(mode);wet=active?p[5]:0;seeded=true;}
        bool useClassic=mode==0||modeMix<1.f,useModern=mode==1||modeMix>0.f;
        if(useClassic){if(!classicReady){classic->resetRack(c,curTempo);classicReady=true;}else if(c.v!=lastClassic.v||curTempo!=lastTempo)classic->set(c,curTempo);lastClassic=c;}
        if(useModern){if(!modernReady){modern->resetRack();modern->setTempo(curTempo);for(int j=0;j<26;++j)modern->setParameter(j,SKELLrackdelay::delay3EngineValue(j,d.v[j]));modern->settle();modernReady=true;}else{modern->setTempo(curTempo);for(int j=0;j<26;++j)if(d.v[j]!=lastModern.v[j])modern->setParameter(j,SKELLrackdelay::delay3EngineValue(j,d.v[j]));}lastModern=d;}
        lastTempo=curTempo;
        auto* l=b.getWritePointer(0);auto* r=b.getNumChannels()>1?b.getWritePointer(1):nullptr;
        const float modeStep=float(1./(.020*rate)),wetStep=float(1./(.005*rate));
        if(useModern&&!useClassic){
            constexpr int tileSize=64;
            float modernL[tileSize],modernR[tileSize];
            const float target=active?p[5]:0.f;
            for(int start=0;start<b.getNumSamples();){
                const int n=std::min(tileSize,b.getNumSamples()-start);
                for(int j=0;j<n;++j){modernL[j]=sane(l[start+j]);modernR[j]=r?sane(r[start+j]):modernL[j];}
                modern->process(modernL,modernR,n);
                if(wet==target){
                    for(int j=0;j<n;++j){
                        const int i=start+j;
                        const float x=sane(l[i]),y=r?sane(r[i]):x;
                        l[i]=wet==0.f?x:sane(x+wet*(0.f+modernL[j]));
                        if(r)r[i]=wet==0.f?y:sane(y+wet*(0.f+modernR[j]));
                    }
                }else for(int j=0;j<n;++j){
                    const int i=start+j;
                    const float x=sane(l[i]),y=r?sane(r[i]):x;
                    wet+=std::clamp(target-wet,-wetStep,wetStep);
                    l[i]=wet==0.f?x:sane(x+wet*(0.f+modernL[j]));
                    if(r)r[i]=wet==0.f?y:sane(y+wet*(0.f+modernR[j]));
                }
                start+=n;
            }
        }else{
            for(int i=0;i<b.getNumSamples();++i){
                const float x=sane(l[i]),y=r?sane(r[i]):x;float a=x,bv=y,cx=x,cy=y;
                if(useClassic)classic->process(&a,&bv,1);else a=bv=0;
                if(useModern)modern->process(&cx,&cy,1);else cx=cy=0;
                modeMix+=std::clamp(float(mode)-modeMix,-modeStep,modeStep);
                wet+=std::clamp((active?p[5]:0.f)-wet,-wetStep,wetStep);
                l[i]=wet==0.f?x:sane(x+wet*(a+(cx-a)*modeMix));if(r)r[i]=wet==0.f?y:sane(y+wet*(bv+(cy-bv)*modeMix));
            }
        }
        if(modeMix==1.f)classicReady=false;
        if(modeMix==0.f)modernReady=false;
    }
private:
    bool lazyPrepare=false;
    double rate=48000.,lastTempo=-1.;
    std::atomic<double> tempo{120.};
    float modeMix=0,wet=0;bool seeded=false,classicReady=false,modernReady=false;
    std::unique_ptr<SKELLrackdelay::Delay2Engine> classicOwned;
    std::unique_ptr<SKELLrackdelay::Delay3Engine> modernOwned;
    std::atomic<SKELLrackdelay::Delay2Engine*> classicLive{nullptr};
    std::atomic<SKELLrackdelay::Delay3Engine*> modernLive{nullptr};
    std::atomic<bool> needAlloc{false};
    SKELLrackdelay::Delay2State lastClassic{};SKELLrackdelay::Delay3State lastModern{};
};
}

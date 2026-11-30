#include "../Source/RackModuleFactory.h"
#include "../Source/OutputPeakGuard.h"
#include "../Source/CryptBlend.h"
#include <cstdio>
#include <random>
#include <cassert>
using namespace skl;
int main(){
    constexpr int block=257,sourceFrames=8192;
    std::mt19937 rng(29421);std::uniform_real_distribution<float> unit(0,1);
    std::vector<int> types;for(int t=1;t<kNumRackTypes;++t)if(catalogVisible(t)&&t!=Tune)types.push_back(t);
    int total=0,overs=0,quiet=0,unexpectedQuiet=0;float worst=0.f;
    for(int sr:{48000,96000,44100,192000})for(int trial=0;trial<32;++trial){
        std::array<std::unique_ptr<ModuleBase>,kNumSlots> rack;
        std::array<CryptBlend,kNumSlots> blends;
        std::array<std::array<float,kMaxKnobs>,kNumSlots> knobs{};
        std::array<float,kNumSlots> wet{},gain{};
        int latency=0;std::array<int,kNumSlots> order{};std::array<double,kNumSlots> stageEnergy{};
        for(int s=0;s<kNumSlots;++s){const int t=order[s]=types[rng()%types.size()];auto& mod=rack[s];mod=makeRackModule(t);assert(mod);mod->prepare(sr,block,2);mod->setTempo(90+trial%4*20);blends[s].prepare(sr,block,mod->latency());latency+=mod->latency();
            for(int k=0;k<info(t).numKnobs;++k)knobs[s][k]=.65f*defaultNorm(t,k)+.35f*unit(rng);
            wet[s]=trial%3==0?1.f:.4f+.6f*unit(rng);gain[s]=-3.f+3.f*unit(rng);
        }
        // Render the complete delayed signal, not just the first source block.
        const int frames=sourceFrames+latency+sr/5;
        if(sr==96000&&trial==2)std::printf("96 kHz trial 2: cumulative reported latency %d, source frames %d\n",latency,sourceFrames);
        float peak=0;double energy=0;
        auto isGate=[](int t){return t==NoiseGateUnified||t==SmartGate||t==Gate;};
        auto render=[&](bool bypassGates){
        for(int s=0;s<kNumSlots;++s){rack[s]->reset();blends[s].reset();}
        OutputPeakGuard guard;guard.prepare(sr);peak=0;energy=0;stageEnergy.fill(0);
        for(int start=0;start<frames;start+=block){float l[block],r[block];float* d[]={l,r};const int n=std::min(block,frames-start);
            for(int i=0;i<n;++i){double t=double(start+i)/sr;float env=start+i<514||start+i>=sourceFrames?0.f:float(.2+.8*std::pow(std::sin(2*kPi*7*t),2));l[i]=float(env*(.15*std::sin(2*kPi*173*t)+.04*std::sin(2*kPi*519*t)+.02*std::sin(2*kPi*4200*t)));r[i]=.8f*l[i];}
            juce::AudioBuffer<float> b(d,2,0,n);for(int s=0;s<kNumSlots;++s){auto& m=*rack[s];bool active=(trial+s)%11!=0&&!(bypassGates&&isGate(order[s]));blends[s].begin(l,r,n,m.latency(),wet[s],gain[s],active);m.process(b,knobs[s].data(),active);blends[s].finish(l,r,n);for(int j=0;j<n;++j){assert(std::isfinite(l[j])&&std::isfinite(r[j]));stageEnergy[s]+=double(l[j])*l[j]+double(r[j])*r[j];}}
            for(int i=0;i<n;++i){peak=std::max({peak,std::abs(l[i]),std::abs(r[i])});guard.process(l[i],r[i],true);assert(std::abs(l[i])<=OutputPeakGuard::ceiling+1e-6f&&std::abs(r[i])<=OutputPeakGuard::ceiling+1e-6f);energy+=double(l[i])*l[i]+double(r[i])*r[i];}
        }
        };
        render(false);
        const double originalEnergy=energy;const float originalPeak=peak;
        if(energy<1.e-8){
            std::printf("Quiet rack: rate %d trial %d latency %d energy %.9g\n",sr,trial,latency,energy);
            for(int s=0;s<kNumSlots;++s)std::printf("  crypt %d %s wet %.3f gain %.2f active %d energy %.9g\n",s+1,displayName(order[s]),wet[s],gain[s],int((trial+s)%11!=0),stageEnergy[s]);
            render(true);
            const double ratio=energy/std::max(originalEnergy,1.e-30);
            std::printf("  Gate-bypass replay: energy %.9g, recovery %.2f dB\n",energy,10.*std::log10(ratio));
            // Only classify silence as intentional when removing gate processing
            // alone actually restores substantial signal in an otherwise identical run.
            if(energy<1.e-6||ratio<100.)++unexpectedQuiet;
        }
        ++total;overs+=originalPeak>1.f;quiet+=originalEnergy<1.e-8;worst=std::max(worst,originalPeak);
    }
    assert(total==128);
    printf("Random rack: %d 21-crypt chains; %d pre-guard overs, %d nearly silent (%d unexplained); max sample peak %.5f; finite / guard passed\n",total,overs,quiet,unexpectedQuiet,worst);
    // Gate-heavy chains may be legitimately quiet, but every delayed fixture
    // is reported with per-stage energy to distinguish muting from faults.
    assert(unexpectedQuiet==0);
}

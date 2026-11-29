#include "../Source/RackModuleFactory.h"
#include "../Source/RackPresets.h"
#include "../Source/OutputPeakGuard.h"
#include <cassert>
#include <cstdio>
using namespace skl;
// Original 61033df limiter input values for the seven adlib recipes.
constexpr std::array<float,7> oldGain{3,4,4,3,0,0,1.5f};
constexpr std::array<float,7> newGain{7,7.5f,7.5f,6.2f,3.5f,3,5.5f};
static std::vector<float> render(const FPreset& p,double sr,int block,float amplitude,float gain){
    const int n=int(sr*1.1);std::vector<float> l(n),r(n);
    for(int i=0;i<n;++i){const double t=i/sr;const float env=float(.5+.4*std::sin(2*kPi*3*t));l[i]=amplitude*env*float(.75*std::sin(2*kPi*180*t)+.25*std::sin(2*kPi*1900*t));r[i]=.91f*l[i];}
    std::vector<std::unique_ptr<ModuleBase>> modules;std::vector<std::array<float,kMaxKnobs>> settings;
    for(const auto& s:p.slots){auto m=makeRackModule(s.type);assert(m);m->prepare(sr,block,2);m->reset();m->setTempo(120.);std::array<float,kMaxKnobs> k{};for(int j=0;j<info(s.type).numKnobs;++j)k[j]=defaultNorm(s.type,j);for(auto [j,v]:s.set)k[j]=toNorm(info(s.type).knobs[j],s.type==Limiter&&j==0?gain:v);if(s.type==Tune)static_cast<SkellyTune*>(m.get())->setReferenceA(440.f);modules.push_back(std::move(m));settings.push_back(k);}
    OutputPeakGuard guard;guard.prepare(sr);float* data[]{l.data(),r.data()};
    for(int i=0;i<n;i+=block){const int len=std::min(block,n-i);juce::AudioBuffer<float> b(data,2,i,len);for(size_t j=0;j<modules.size();++j)modules[j]->process(b,settings[j].data(),p.slots[j].on);for(int j=i;j<i+len;++j){guard.process(l[j],r[j],true);assert(std::isfinite(l[j])&&std::isfinite(r[j]));assert(std::abs(l[j])<=OutputPeakGuard::ceiling&&std::abs(r[j])<=OutputPeakGuard::ceiling);}}
    l.insert(l.end(),r.begin(),r.end());return l;
}
int main(){int pairs=0;for(int j=0;j<7;++j){const auto& p=factory().at(size_t(14+j));assert(p.slots.back().type==Limiter&&p.slots.back().on);float actual=-1;for(auto [k,v]:p.slots.back().set)if(k==0)actual=v;assert(std::abs(actual-newGain[j])<1e-6f);assert(p.slots[0].type==NoiseGateUnified&&p.slots[1].type==Tune&&!p.slots[1].on);for(double sr:{44100.,48000.,96000.}){const auto before=render(p,sr,257,.06f,oldGain[j]);const auto after=render(p,sr,257,.06f,actual);const double g=db2g(actual-oldGain[j]);double e=0,energy=0;for(size_t i=0;i<before.size();++i){const double err=after[i]-g*before[i];e+=err*err;energy+=double(after[i])*after[i];}assert(energy>1e-8&&e/energy<1e-8);++pairs;render(p,sr,127,1.2f,actual);}}std::printf("Recording calibration: %d gain-only quiet pairs and %d hot headroom renders passed\n",pairs,pairs);}

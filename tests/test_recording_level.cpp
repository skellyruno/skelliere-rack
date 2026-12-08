#include "../Source/RackModuleFactory.h"
#include "../Source/RackPresets.h"
#include "../Source/OutputPeakGuard.h"
#include <cassert>
#include <cstdio>
using namespace skl;
static std::vector<float> render(const FPreset& p,double sr,int block,float amplitude,float gain){
    const int n=int(sr*1.1);std::vector<float> l(n),r(n);
    for(int i=0;i<n;++i){const double t=i/sr;const float env=float(.5+.4*std::sin(2*kPi*3*t));l[i]=amplitude*env*float(.75*std::sin(2*kPi*180*t)+.25*std::sin(2*kPi*1900*t));r[i]=.91f*l[i];}
    std::vector<std::unique_ptr<ModuleBase>> modules;std::vector<std::array<float,kMaxKnobs>> settings;
    for(const auto& s:p.slots){auto m=makeRackModule(s.type);assert(m);m->prepare(sr,block,2);m->reset();m->setTempo(120.);std::array<float,kMaxKnobs> k{};for(int j=0;j<info(s.type).numKnobs;++j)k[j]=defaultNorm(s.type,j);for(auto [j,v]:s.set)k[j]=toNorm(info(s.type).knobs[j],s.type==Limiter&&j==0?gain:v);if(s.type==Tune)static_cast<SkellyTune*>(m.get())->setReferenceA(440.f);modules.push_back(std::move(m));settings.push_back(k);}
    OutputPeakGuard guard;guard.prepare(sr);float* data[]{l.data(),r.data()};
    for(int i=0;i<n;i+=block){const int len=std::min(block,n-i);juce::AudioBuffer<float> b(data,2,i,len);for(size_t j=0;j<modules.size();++j)modules[j]->process(b,settings[j].data(),p.slots[j].on);for(int j=i;j<i+len;++j){guard.process(l[j],r[j],true);assert(std::isfinite(l[j])&&std::isfinite(r[j]));assert(std::abs(l[j])<=OutputPeakGuard::ceiling&&std::abs(r[j])<=OutputPeakGuard::ceiling);}}
    l.insert(l.end(),r.begin(),r.end());return l;
}
int main(){int cases=0;for(int j=0;j<14;++j){const auto& p=factory().at(size_t(7+j));assert(p.slots.back().type==Limiter&&p.slots.back().on);float actual=-1,ceiling=0;for(auto [k,v]:p.slots.back().set){if(k==0)actual=v;if(k==1)ceiling=v;}assert(actual>=0.f&&actual<=3.f);if(j==0||j==1||j==4){assert(std::abs(actual-.4f)<1.e-6f&&std::abs(ceiling+4.1f)<1.e-6f);}assert(p.slots[0].type==NoiseGateUnified&&p.slots[1].type==Tune&&!p.slots[1].on);for(double sr:{44100.,48000.,96000.}){for(float amplitude:{.035f,.06f,1.2f}){const auto a=render(p,sr,257,amplitude,actual);const auto b=render(p,sr,127,amplitude,actual);double e=0,energy=0;for(size_t i=0;i<a.size();++i){const double d=a[i]-b[i];e+=d*d;energy+=double(a[i])*a[i];}assert(energy>1e-9&&e/energy<1e-5);++cases;}}}std::printf("Revised recording catalog: %d quiet/normal/hot block-invariance and peak-safety renders passed\n",cases);}

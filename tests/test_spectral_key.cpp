#include "../Source/AdvancedRackModule.h"
#include <cassert>
#include <cstdio>
using namespace skl;
static std::vector<float> render(int type,bool advanced,int sr,int block,int keyMode,bool active=true){
    std::unique_ptr<ModuleBase> m=type==Resonance?std::unique_ptr<ModuleBase>(new AdvancedRackModule(type)):std::unique_ptr<ModuleBase>(new ConsolidatedModule(type));
    m->prepare(sr,257,1);if(type==Resonance){auto ext=advancedDefaults();ext[advMode]=advanced?1.f:0.f;static_cast<AdvancedRackModule*>(m.get())->setExtended(ext);}
    float k[6]{};for(int j=0;j<info(type).numKnobs;++j)k[j]=defaultNorm(type,j);
    k[0]=toNorm(info(type).knobs[0],type==DynamicEQ?3000.f:1.f);if(type==DynamicEQ){k[1]=toNorm(info(type).knobs[1],4);k[2]=toNorm(info(type).knobs[2],-36);k[3]=toNorm(info(type).knobs[3],-12);}else{k[1]=toNorm(info(type).knobs[1],12);k[2]=toNorm(info(type).knobs[2],3000);}
    std::vector<float> x(sr),key(sr),zero(sr);for(int i=0;i<sr;++i){x[i]=.02f*std::sin(2*kPi*3000*i/sr);key[i]=.7f*std::sin(2*kPi*(keyMode==2?3000:150)*i/sr);}
    auto original=key;float* p[]={x.data()};
    for(int i=0;i<sr;i+=block){juce::AudioBuffer<float>b(p,1,i,std::min(block,sr-i));const float*l=keyMode?zero.data()+i:nullptr;const float*r=keyMode?key.data()+i:nullptr;
        if(type==Resonance)static_cast<AdvancedRackModule*>(m.get())->processKeyed(b,k,active,l,r);else static_cast<ConsolidatedModule*>(m.get())->processKeyed(b,k,active,l,r);}
    assert(key==original);for(float v:x)assert(std::isfinite(v));return x;
}
static double power(const std::vector<float>& v){double p=0;for(size_t i=v.size()/2;i<v.size();++i)p+=double(v[i])*v[i];return p;}
int main(){for(int sr:{32000,44100,48000,88200,96000,192000})for(int mode=0;mode<3;++mode){int t=mode?Resonance:DynamicEQ;bool adv=mode==2;auto on=render(t,adv,sr,257,2);auto off=render(t,adv,sr,257,1);assert(on==render(t,adv,sr,1,2));assert(on==render(t,adv,sr,1024,2));assert(render(t,adv,sr,257,2,false)==render(t,adv,sr,257,1,false));double delta=10*std::log10(power(on)/power(off));printf("%d Hz %s advanced=%d on-band/off-band %.4f dB\n",sr,info(t).name,adv,delta);assert(delta< -1.);}}

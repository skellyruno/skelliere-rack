#include "../Source/SmartGate.h"
#include "../Source/ConsolidatedModules.h"
#include <cassert>
#include <cstdio>
using namespace skl;
static std::vector<float> render(int type,int sr,int block,int keyChannels,bool loud){
    std::unique_ptr<ModuleBase> m=type==SmartGate||type==NoiseGateUnified?std::unique_ptr<ModuleBase>(new SmartGateModule(type)):std::unique_ptr<ModuleBase>(new ConsolidatedModule(type));m->prepare(sr,block,1);
    float k[6]{};for(int j=0;j<info(type).numKnobs;++j)k[j]=defaultNorm(type,j);
    const bool gate=type==SmartGate||type==NoiseGateUnified;
    if(gate){k[0]=toNorm(info(type).knobs[0],-38);k[1]=toNorm(info(type).knobs[1],36);if(type==NoiseGateUnified)k[5]=0;}
    else {k[3]=1;k[4]=1;if(type==EchoUnified){k[0]=toNorm(info(type).knobs[0],200);k[1]=.5f;k[5]=0;}}
    const int n=sr;std::vector<float> x(n),key(n),zero(n);for(int i=0;i<n;++i){x[i]=(gate?.003f:.06f)*std::sin(2*kPi*440*i/sr);key[i]=loud?.8f*std::sin(2*kPi*713*i/sr):0;}
    const auto originalKey=key;float* p[]={x.data()};
    for(int i=0;i<n;i+=block){juce::AudioBuffer<float> b(p,1,i,std::min(block,n-i));const float* l=keyChannels==1?key.data()+i:keyChannels==2?zero.data()+i:nullptr;const float* r=keyChannels==2?key.data()+i:nullptr;if(gate)static_cast<SmartGateModule*>(m.get())->processKeyed(b,k,true,l,r);else static_cast<ConsolidatedModule*>(m.get())->processKeyed(b,k,true,l,r);}
    assert(key==originalKey);for(float v:x)assert(std::isfinite(v));return x;
}
static double energy(const std::vector<float>& x,int sr,bool residual){double p=0;for(int i=sr/2;i<sr;++i){double v=x[i];if(residual)v-=.06f*std::sin(2*kPi*440*i/sr);p+=v*v;}return p;}
int main(){for(int sr:{32000,44100,48000,88200,96000,192000})for(int t:{SmartGate,NoiseGateUnified,EchoUnified,RoomUnified}){
    const auto quiet=render(t,sr,257,2,false),loud=render(t,sr,257,2,true);assert(loud==render(t,sr,1024,2,true));assert(loud==render(t,sr,1,2,true));
    const bool gate=t==SmartGate||t==NoiseGateUnified;const bool echo=t==EchoUnified;
    const double ratio=10*std::log10(energy(loud,sr,echo)/energy(quiet,sr,echo));assert(gate?ratio>15:ratio< -3);
    printf("%d Hz %s external key delta %.3f dB, block identity, no key mutation\n",sr,info(t).name,ratio);
}}

#include "../Source/AdvancedRackModule.h"
#include <cassert>
#include <cstdio>
using namespace skl;
static std::vector<float> run(int sr,int block,bool advanced,int mainCh,int keyCh,float freq,bool silent=false,bool internal=false){
    AdvancedRackModule m(Multiband);m.prepare(sr,257,mainCh);auto ext=advancedDefaults();ext[advMode]=advanced?1.f:0.f;m.setExtended(ext);
    float k[6]{};for(int j=0;j<6;++j)k[j]=defaultNorm(Multiband,j);k[0]=toNorm(info(Multiband).knobs[0],-32);k[1]=toNorm(info(Multiband).knobs[1],4);k[2]=toNorm(info(Multiband).knobs[2],18);k[3]=toNorm(info(Multiband).knobs[3],5);k[4]=toNorm(info(Multiband).knobs[4],70);k[5]=1.f;
    std::vector<float> x(sr),y(sr),left(sr),right(sr);for(int i=0;i<sr;++i){float v=silent?0.f:.015f*std::sin(2*kPi*1200*i/sr);x[i]=v;y[i]=-v*.7f;float key=.65f*std::sin(2*kPi*freq*i/sr);left[i]=keyCh==1?key:0;right[i]=key;}
    auto l=left,r=right;float* audio[]={x.data(),y.data()};for(int i=0;i<sr;i+=block){juce::AudioBuffer<float>b(audio,mainCh,i,std::min(block,sr-i));if(internal)m.process(b,k,true);else m.processKeyed(b,k,true,left.data()+i,keyCh==2?right.data()+i:nullptr);}
    assert(left==l&&right==r);for(int i=0;i<sr;++i){assert(std::isfinite(x[i])&&std::isfinite(y[i]));if(silent)assert(x[i]==0.f&&y[i]==0.f);}return x;
}
static double energy(const std::vector<float>& x){double p=0;for(size_t i=x.size()/2;i<x.size();++i)p+=double(x[i])*x[i];return p;}
int main(){for(int sr:{32000,44100,48000,88200,96000,192000})for(bool adv:{false,true})for(int main:{1,2})for(int key:{1,2}){auto on=run(sr,257,adv,main,key,1200);auto off=run(sr,257,adv,main,key,80);assert(on==run(sr,1,adv,main,key,1200));assert(on==run(sr,1024,adv,main,key,1200));run(sr,257,adv,main,key,1200,true);const auto delta=10*std::log10(energy(on)/energy(off));if(delta>=-1){printf("FAIL %d %d %d %d %.4f\n",sr,adv,main,key,delta);return 1;}printf("%d adv=%d main=%d key=%d suppression %.3f dB\n",sr,adv,main,key,delta);}std::puts("48 six-rate external multiband cases, no key bleed and block-size parity passed");}

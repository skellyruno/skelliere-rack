#include "../Source/ConsolidatedModules.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace skl;
static std::vector<float> render(int sr,int block,int ch,int mode,bool right,bool swap,bool change=false){
    ConsolidatedModule echo(EchoUnified);echo.prepare(sr,block,ch);echo.setTempo(120);echo.setEchoRightFirst(right);float real[]={50,.5f,7000,.25f,.3f,float(mode)},k[6];for(int j=0;j<6;++j)k[j]=toNorm(info(EchoUnified).knobs[j],real[j]);if(mode==4)k[0]=0;int n=sr*2;std::vector<float> l(n),r(n);l[0]=.35f;r[0]=.55f;for(int i=0;i<n/16;++i){l[i]+=.15f*std::sin(2*kPi*317*i/sr);r[i]+=.13f*std::sin(2*kPi*421*i/sr);}
    if(swap){l.swap(r);}
    float* p[]={l.data(),r.data()};for(int i=0;i<n;){int len=std::min(block,n-i);if(change&&i<sr/20&&i+len>sr/20)len=sr/20-i;if(change&&i==sr/20)echo.setEchoRightFirst(!right);juce::AudioBuffer<float>b(p,ch,i,len);echo.process(b,k,true);i+=len;}if(swap){l.swap(r);}
    std::vector<float> out;out.reserve(n*ch);for(int i=0;i<n;++i){assert(std::isfinite(l[i])&&std::isfinite(r[i]));out.push_back(l[i]);if(ch==2)out.push_back(r[i]);}return out;
}
int main(){for(int sr:{32000,44100,48000,88200,96000,192000}){for(int mode:{0,1,2,3,4}){auto a=render(sr,257,2,mode,false,false),b=render(sr,257,2,mode,true,false);auto c=render(sr,257,2,mode,false,true);assert(b==(mode==1||mode==4?c:a));assert(b==render(sr,113,2,mode,true,false));assert(render(sr,257,1,mode,false,false)==render(sr,257,1,mode,true,false));}
 auto a=render(sr,257,2,1,false,false),sw=render(sr,257,2,1,false,false,true); // direction change does not discard the left first repeat
 const int i=sr/20;assert(std::memcmp(a.data(),sw.data(),sizeof(float)*2*i)==0);double left=0;for(int j=i;j<i+sr/50;++j)left+=double(sw[2*j])*sw[2*j];assert(left>1e-7);}
 std::puts("Six rates: all five modes, mirror parity, mono, block partition, live direction change passed");}

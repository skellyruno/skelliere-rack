#include "VocalCompressor.h"
#include <cstdio>
#include <cassert>
#include <fstream>
using namespace skl;
static std::vector<float> render(const std::vector<float>& input,int sr,int block,int profile,bool automate,bool active=true,bool unity=false){
 auto l=input,r=input;for(auto& x:r)x*=-.5f;VocalCompressor comp;comp.prepare(sr,block,2);float knobs[6];const float real[]={-24.f,unity?1.f:4.f,12.f,120.f,100.f,0.f};for(int j=0;j<6;++j)knobs[j]=toNorm(info(VocalComp).knobs[j],real[j]);float* ptr[]={l.data(),r.data()};
 for(int i=0;i<int(l.size());){const int segment=sr/4;int n=std::min({block,int(l.size())-i,segment-i%segment});comp.setCharacter(automate?(profile+i/segment)%3:profile);juce::AudioBuffer<float> b(ptr,2,i,n);comp.process(b,knobs,active);i+=n;}
 for(size_t i=0;i<l.size();++i){assert(std::isfinite(l[i])&&std::abs(r[i]+.5f*l[i])<1e-7f);if(!active||unity)assert(std::abs(l[i]-input[i])<1e-7f);}return l;
}
static double rms(const std::vector<float>& v,int start,int count){double p=0;for(int i=start;i<start+count;++i)p+=double(v[i])*v[i];return std::sqrt(p/count);}
int main(int argc,char** argv){for(int sr:{32000,44100,48000,88200,96000,192000}){std::vector<float> x(sr);for(int i=0;i<sr;++i)x[i]=(i%(sr/4)<sr/50?.75f:.12f)*std::sin(2*kPi*1000*i/sr);auto a=render(x,sr,257,0,false),b=render(x,sr,257,1,false),c=render(x,sr,257,2,false);assert(rms(b,0,sr/50)<rms(a,0,sr/50)&&rms(c,0,sr/50)>rms(a,0,sr/50));for(int p=0;p<3;++p){auto v=render(x,sr,257,p,true);assert(v==render(x,sr,1,p,true)&&v==render(x,sr,1024,p,true));render(x,sr,257,p,true,false);render(x,sr,257,p,true,true,true);}printf("%d Hz: burst Peak %.2f dB / Smooth %+.2f dB relative Balanced; exact block/automation, stereo, bypass and unity\n",sr,20*log10(rms(b,0,sr/50)/rms(a,0,sr/50)),20*log10(rms(c,0,sr/50)/rms(a,0,sr/50)));}
 if(argc==2){std::ifstream f(argv[1],std::ios::binary);std::vector<float> input;float x,y;while(f.read(reinterpret_cast<char*>(&x),4)&&f.read(reinterpret_cast<char*>(&y),4))input.push_back(x);if(input.empty())return 2;auto a=render(input,44100,257,0,false);for(int p=0;p<3;++p){auto b=render(input,44100,257,p,false);const double ar=rms(a,0,int(a.size())),br=rms(b,0,int(b.size())),gain=ar/br;double res=0,peak=0;for(size_t i=0;i<b.size();++i){res+=std::pow(b[i]*gain-a[i],2);peak=std::max(peak,double(std::abs(b[i])));}printf("Vocal mode=%d frames=%zu RMS %.3f dBFS peak %.3f dBFS matched residual %.3f dB\n",p,b.size(),20*log10(br),20*log10(peak),10*log10(std::max(1e-30,res/(b.size()*ar*ar))));}}
}

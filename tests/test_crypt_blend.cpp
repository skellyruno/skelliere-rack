#include "../Source/CryptBlend.h"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace skl;
static std::vector<float> render(int sr,int block,int delay,float wet,float db){
    CryptBlend blend;blend.prepare(sr,block,256);std::vector<float> out(8192),l(block),r(block);
    for(int start=0;start<int(out.size());start+=block){const int n=std::min(block,int(out.size())-start);
        for(int i=0;i<n;++i){l[i]=.1f*std::sin(float(start+i)*.025f);r[i]=-.5f*l[i];}
        blend.begin(l.data(),r.data(),n,delay,wet,db,true);
        for(int i=0;i<n;++i){l[i]=start+i>=delay?.2f*std::sin(float(start+i-delay)*.025f):0.f;r[i]=-.5f*l[i];}
        blend.finish(l.data(),r.data(),n);
        for(int i=0;i<n;++i){out[start+i]=l[i];assert(std::isfinite(l[i])&&std::abs(r[i]+.5f*l[i])<1e-7f);}
    }return out;
}
int main(){
    for(int sr:{32000,44100,48000,88200,96000,192000})for(int delay:{0,12,132,256})for(float mix:{0.f,.5f,1.f})for(float gain:{-6.f,0.f,6.f}){
        auto result=render(sr,257,delay,mix,gain);assert(result==render(sr,1,delay,mix,gain)&&result==render(sr,1024,delay,mix,gain));
        for(int i=0;i<int(result.size());++i){const float expected=i>=delay?.1f*std::sin(float(i-delay)*.025f)*(1.f+mix)*std::pow(10.f,gain*.05f):0.f;assert(std::abs(result[i]-expected)<1e-6f);}
    }
    CryptBlend b;b.prepare(48000,512,132);std::vector<float> x(512,.1f);float prev=.2f;
    b.begin(x.data(),nullptr,512,0,1.f,0.f,true);std::fill(x.begin(),x.end(),.2f);b.finish(x.data(),nullptr,512);
    for(int j=0;j<10;++j){std::fill(x.begin(),x.end(),.1f);b.begin(x.data(),nullptr,512,0,0.f,-6.f,true);std::fill(x.begin(),x.end(),.2f);b.finish(x.data(),nullptr,512);for(auto v:x){assert(std::abs(v-prev)<.002f);prev=v;}}
    assert(std::abs(prev-.1f*std::pow(10.f,-.3f))<1e-5f);
    std::puts("Crypt blend: six rates, 216 wet/gain/delay combinations, block identity, linked stereo and smoothing passed");
}

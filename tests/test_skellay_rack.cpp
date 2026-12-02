#include "../Source/SkellayRack.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace skl;
static std::vector<float> render(int sr,int block,int mode,bool active=true,bool automation=false){
    SkellayRack effect;effect.prepare(sr,block,1);effect.setTempo(120);
    float k[kMaxKnobs]{};for(int j=0;j<6;++j)k[j]=defaultNorm(Skellay,j);
    k[0]=float(mode);k[1]=toNorm(info(Skellay).knobs[1],.5f);k[2]=toNorm(info(Skellay).knobs[2],.35f);k[3]=1.f;k[5]=1.f;
    std::vector<float> audio(size_t(sr*3),0.f);audio[0]=.25f;audio[size_t(sr)]=.18f;
    float* channels[]={audio.data()};
    for(int at=0;at<int(audio.size());){
        if(automation){k[0]=at>=sr?float(1-mode):float(mode);effect.setTempo(at>=2*sr?90.:120.);}
        int n=std::min({block,int(audio.size())-at, sr-(at%sr)});
        juce::AudioBuffer<float> b(channels,1,at,n);effect.process(b,k,active);at+=n;
    }
    for(float x:audio)assert(std::isfinite(x)&&std::abs(x)<4.f);
    return audio;
}
static double peak(const std::vector<float>& a,int start,int end){double m=0;for(int i=start;i<end;++i)m=std::max(m,std::abs(double(a[size_t(i)])));return m;}
int main(){
    static_assert(Skellay==57&&DelayNative==51&&EchoUnified==44&&FlangNative==50,"Skellay must append, never reassign old effects");
    for(int sr:{32000,44100,48000,96000,192000}){
        const auto c=render(sr,257,0),m=render(sr,257,1),dry=render(sr,257,0,false);
        assert(dry[0]==.25f&&dry[size_t(sr)]==.18f);for(int i=1;i<sr*3;++i)if(i!=sr)assert(dry[size_t(i)]==0.f);
        assert(peak(c,sr/4-2,sr/4+5)>.05);
        assert(peak(m,sr/4-20,sr/4+20)>.05);
        assert(c!=m);
        for(int mode=0;mode<2;++mode){assert(render(sr,1,mode)==render(sr,1024,mode));assert(render(sr,63,mode,true,true)==render(sr,1024,mode,true,true));}
        std::printf("%d Hz: Delay 2/3 echoes %.6f / %.6f; bypass, tempo/mode automation, odd block identity passed\n",sr,peak(c,sr/4-2,sr/4+5),peak(m,sr/4-20,sr/4+20));
    }
}

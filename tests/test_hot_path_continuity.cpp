#include "../Source/VocalCompressor.h"
#include "../Source/CryptBlend.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace skl;

// Exercise the settled fast paths and the exact samples at which they switch
// back to smoothing, with block sizes that do not divide the automation grid.
static std::vector<float> render(int sr,int block,int channels){
    constexpr int segment=1024,segments=11;
    constexpr int frames=segment*segments+17;
    VocalCompressor comp;CryptBlend blend;
    comp.prepare(sr,block,channels);blend.prepare(sr,block,256);
    std::vector<float> l(frames),r(frames);
    for(int i=0;i<frames;++i){
        const float s=i/segment==5?0.f:float(.24*std::sin(2*kPi*173*i/sr)+.05*std::sin(2*kPi*5300*i/sr));
        l[i]=s;r[i]=-.7f*s;
    }
    const float mixes[]={1.f,.45f,.45f,0.f,0.f,.8f,1.f,1.f,.25f,.25f,1.f};
    const float gains[]={0.f,-3.f,-3.f,6.f,6.f,0.f,-9.f,-9.f,3.f,3.f,0.f};
    float* data[]={l.data(),r.data()};
    for(int pos=0;pos<frames;){
        const int k=std::min(pos/segment,segments-1);
        const int n=std::min({block,frames-pos,segment-pos%segment});
        const bool active=k!=4&&k!=7;
        float knobs[6];for(int j=0;j<6;++j)knobs[j]=defaultNorm(VocalComp,j);
        if(k>=2&&k<6){knobs[0]=.71f;knobs[1]=.49f;knobs[2]=.27f;knobs[3]=.64f;knobs[4]=.42f;knobs[5]=.23f;}
        juce::AudioBuffer<float> b(data,channels,pos,n);
        auto* x=b.getWritePointer(0);auto* y=channels==2?b.getWritePointer(1):nullptr;
        blend.begin(x,y,n,0,mixes[k],gains[k],active);
        comp.process(b,knobs,active);blend.finish(x,y,n);
        pos+=n;
    }
    for(float v:l)assert(std::isfinite(v));
    if(channels==2){for(float v:r)assert(std::isfinite(v));l.insert(l.end(),r.begin(),r.end());}
    return l;
}
int main(){
    for(int sr:{32000,44100,48000,88200,96000,192000})for(int channels:{1,2}){
        const auto a=render(sr,1,channels);
        assert(a==render(sr,257,channels));assert(a==render(sr,1024,channels));
    }
    std::puts("Hot-path continuity: six rates, mono/stereo, 11 automation segments, block identity passed");
}

#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include <array>
namespace skl {
// Per-crypt linear parallel blend and post-blend gain. All allocation is in
// prepare(). Reported module latency is also applied to the dry branch.
class CryptBlend {
public:
    void prepare(double rate,int maxBlock,int maxDelay){
        size=std::max(1,maxDelay+1);for(auto& h:history)h.assign(size,0.f);
        for(auto& d:dry)d.resize(std::max(1,maxBlock));
        pole=float(std::exp(-1./(.005*std::max(1.,rate))));reset();
    }
    void reset() noexcept {pos=valid=0;seeded=false;previousDelay=-1;mix=targetMix=1.f;gain=targetGain=1.f;}
    void begin(const float* l,const float* r,int n,int latency,float wet,float db,bool active) noexcept {
        const int delay=std::clamp(latency,0,size-1);
        if(previousDelay!=delay){pos=valid=0;previousDelay=delay;}
        targetMix=active&&std::isfinite(wet)?std::clamp(wet,0.f,1.f):1.f;
        targetGain=active&&db!=0.f&&std::isfinite(db)?std::pow(10.f,std::clamp(db,-24.f,12.f)*.05f):1.f;
        if(!seeded){mix=targetMix;gain=targetGain;seeded=true;}
        blending=mix!=1.f||targetMix!=1.f;
        // Keep latency history warm even at 100% wet, without copying
        // zero-latency stages at unity. The host bounds n to maxBlock.
        if(delay&&!blending){
            if(n<=0)return;
            if(n>=size){const int skip=n-size;pos=int((static_cast<long long>(pos)+skip)%size);l+=skip;if(r)r+=skip;n=size;}
            const int first=std::min(n,size-pos);const float* right=r?r:l;
            std::copy_n(l,first,history[0].data()+pos);std::copy_n(right,first,history[1].data()+pos);
            if(n>first){std::copy_n(l+first,n-first,history[0].data());std::copy_n(right+first,n-first,history[1].data());}
            pos=int((static_cast<long long>(pos)+n)%size);valid+=std::min(n,size-valid);
        }else if(delay){for(int i=0;i<n;++i){
            const float a=l[i],b=r?r[i]:a;history[0][pos]=a;history[1][pos]=b;
            const int read=pos>=delay?pos-delay:pos+size-delay;
            if(blending){dry[0][i]=valid>=delay?history[0][read]:0.f;dry[1][i]=valid>=delay?history[1][read]:0.f;}
            if(++pos==size)pos=0;
            if(valid<size)++valid;
        }}else if(blending){std::copy_n(l,n,dry[0].begin());if(r)std::copy_n(r,n,dry[1].begin());}
    }
    void finish(float* l,float* r,int n) noexcept {
        if(!blending&&gain==1.f&&targetGain==1.f)return;
        // Once the two controls have settled, advance() returns the same
        // values exactly. Avoid two dependent smoothing recurrences per sample
        // in the common static parallel/makeup path. Keep the original math
        // and order of operations (including the exact dry/wet endpoints).
        if(mix==targetMix&&gain==targetGain){
            if(!blending||mix==1.f){
                if(gain!=1.f){for(int i=0;i<n;++i)l[i]*=gain;if(r)for(int i=0;i<n;++i)r[i]*=gain;}
            }else if(mix==0.f){
                std::copy_n(dry[0].begin(),n,l);if(r)std::copy_n(dry[1].begin(),n,r);
                if(gain!=1.f){for(int i=0;i<n;++i)l[i]*=gain;if(r)for(int i=0;i<n;++i)r[i]*=gain;}
            }else {
                for(int i=0;i<n;++i){l[i]=dry[0][i]+mix*(l[i]-dry[0][i]);if(gain!=1.f)l[i]*=gain;}
                if(r)for(int i=0;i<n;++i){r[i]=dry[1][i]+mix*(r[i]-dry[1][i]);if(gain!=1.f)r[i]*=gain;}
            }
            return;
        }
        for(int i=0;i<n;++i){
            mix=advance(mix,targetMix);gain=advance(gain,targetGain);
            if(blending){if(mix==0.f){l[i]=dry[0][i];if(r)r[i]=dry[1][i];}else if(mix!=1.f){l[i]=dry[0][i]+mix*(l[i]-dry[0][i]);if(r)r[i]=dry[1][i]+mix*(r[i]-dry[1][i]);}}
            if(gain!=1.f){l[i]*=gain;if(r)r[i]*=gain;}
        }
    }
private:
    float advance(float current,float target) const noexcept {const float next=target+pole*(current-target);return std::abs(next-target)<1.e-5f?target:next;}
    std::array<std::vector<float>,2> history,dry;int size=1,pos=0,valid=0,previousDelay=-1;
    float pole=0,mix=1,targetMix=1,gain=1,targetGain=1;bool seeded=false,blending=false;
};
}

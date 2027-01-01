#pragma once
#include <cmath>
#include <algorithm>
namespace skl {
// Optimized scalar tape implementation: preserves exact reference math,
// Blackman-sinc filter, and 12-sample latency using mirrored wrap-free rings,
// contiguous polyphase taps, and symmetric 49-tap downsample folding.
class AlignedTape4x {
public:
    static constexpr int delay=12;
    void prepare() noexcept {
        constexpr double kPi=3.14159265358979323846;
        double sum=0;for(int i=0;i<49;++i){const double t=i-24,fc=.1125;const double w=.42-.5*std::cos(2*kPi*i/48)+.08*std::cos(4*kPi*i/48);const double v=w*(t==0?2*fc:std::sin(2*kPi*fc*t)/(kPi*t));h[i]=float(v);sum+=v;}
        for(auto& v:h)v=float(v/sum);
        for(int j=0;j<4;++j){int m=0;for(int k=j;k<49;k+=4,++m)hp[j][m]=h[k];phaseLen[j]=m;}
        reset();
    }
    void reset() noexcept {for(auto& c:channels)c={};}
    struct Result {float dry,color;};
    Result process(int c,float x,float input,float amount,float drive,float bias,float biasZero,bool hard=false) noexcept {
        auto& s=channels[c];
        const int w=s.w;
        s.history[w]=x;
        s.history[w+16]=x;
        const float dry=s.history[w+16-delay];
        float color=0;
        if(amount>0.f){
            const float* hist=s.history+(w+16);
            const float scaleIn=4.f*input;
            const float invDrive=1.f/drive;
            // Phase 0 (13 taps)
            {
                float v=0.f;
                const float* t=hp[0];
                for(int m=0;m<13;++m)v+=t[m]*hist[-m];
                v*=scaleIn;
                const float res=hard?std::clamp(v,-1.f,1.f)-v:(std::tanh(drive*v+bias)-biasZero)*invDrive-v;
                const int r=s.r;
                s.residual[r]=res;
                s.residual[r+64]=res;
                // Linear-phase symmetric 49-tap downsample (h[k] == h[48-k]).
                const float* rp=s.residual+(r+64);
                float acc=h[24]*rp[-24];
                for(int k=0;k<24;++k)acc+=h[k]*(rp[-k]+rp[k-48]);
                color=acc;
                s.r=(r+1)&63;
            }
            // Phases 1..3 (12 taps each)
            for(int j=1;j<4;++j){
                float v=0.f;
                const float* t=hp[j];
                for(int m=0;m<12;++m)v+=t[m]*hist[-m];
                v*=scaleIn;
                const float res=hard?std::clamp(v,-1.f,1.f)-v:(std::tanh(drive*v+bias)-biasZero)*invDrive-v;
                const int r=s.r;
                s.residual[r]=res;
                s.residual[r+64]=res;
                s.r=(r+1)&63;
            }
            s.zeroCount=0;
        } else if (s.zeroCount < 64) {
            for(int j=0;j<4;++j){
                const int r=s.r;
                s.residual[r]=0.f;
                s.residual[r+64]=0.f;
                s.r=(r+1)&63;
            }
            s.zeroCount+=4;
        } else {
            s.r=(s.r+4)&63;
        }
        s.w=(w+1)&15;
        return {dry,color};
    }
private:
    struct Channel {float history[32]{},residual[128]{};int w=0,r=0,zeroCount=64;};
    Channel channels[2];
    float h[49]{},hp[4][13]{};
    int phaseLen[4]{};
};
}

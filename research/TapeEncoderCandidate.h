#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace skl::research {
// Original noise-reduction-encoder-inspired dynamic brightening. No nonlinear
// waveshaper, no commercial filter coefficients, no claimed hardware parity.
// Two overlapping high-pass bands; the gain follows linked envelope power.
// All state is fixed-size. Both profiles are warm when switching 361/180.
class TapeEncoderCandidate {
public:
    void prepare(double sampleRate) noexcept {
        const double fs=std::clamp(std::isfinite(sampleRate)?sampleRate:48000.,8000.,384000.);
        const double freq[3]={2800.,7800.,4700.};
        for(int j=0;j<3;++j){const double f=std::min(freq[j],.40*fs),g=std::tan(3.141592653589793*f/fs),d=1./(1.+std::sqrt(2.)*g+g*g);coeff[j]={d,-2*d,d,2*(g*g-1)*d,(1.-std::sqrt(2.)*g+g*g)*d};}
        attack=float(std::exp(-1./(.006*fs)));release=float(std::exp(-1./(.095*fs)));smooth=float(std::exp(-1./(.008*fs)));reset();
    }
    void reset() noexcept { state={};env={};gain={}; }
    struct Stereo {float l,r;};
    Stereo process(float left,float right,float model,float comp) noexcept {
        const auto clean=[](float x){return std::isfinite(x)&&std::abs(x)>=1.e-30f?std::clamp(x,-64.f,64.f):0.f;};
        const float x[]={clean(left),clean(right)};
        float band[3][2]{};for(int j=0;j<3;++j)for(int c=0;c<2;++c){auto& a=state[j][c][0];auto& b=state[j][c][1];const auto& k=coeff[j];const double h=k[0]*x[c]+a;a=k[1]*x[c]-k[3]*h+b;b=k[2]*x[c]-k[4]*h;if(std::abs(a)<1.e-30)a=0;if(std::abs(b)<1.e-30)b=0;band[j][c]=float(h);}
        comp=std::clamp(std::isfinite(comp)?comp:0.f,0.f,1.f);model=std::clamp(std::isfinite(model)?model:0.f,0.f,1.f);
        constexpr float boost[3]={.65f,.8f,1.4f};const float threshold[3]={.025f,.018f,.022f};
        for(int j=0;j<3;++j){const float peak=std::max(std::abs(band[j][0]),std::abs(band[j][1]));env[j]=peak+(peak>env[j]?attack:release)*(env[j]-peak);const float strength=j==2?1.f:comp;const float desired=boost[j]*strength/(1.f+env[j]/threshold[j]);gain[j]=desired+smooth*(gain[j]-desired);if(env[j]<1.e-30f)env[j]=0;if(gain[j]<1.e-30f)gain[j]=0;}
        float y[2];for(int c=0;c<2;++c){const float a=x[c]+gain[0]*band[0][c]+gain[1]*band[1][c];const float b=x[c]+gain[2]*band[2][c];// Preserve exact independent endpoints across compiler contraction settings.
            y[c]=model==0.f?a:model==1.f?b:a+model*(b-a);}return {y[0],y[1]};
    }
    // Reference-style independent paths: the wet control is a complete
    // encoded signal, not only the difference from the input. Retain the
    // old residual convention in production until migration is designed.
    Stereo blend(float l,float r,float model,float comp,float dry,float wet,float trimDb) noexcept {
        l=std::isfinite(l)?l:0.f;r=std::isfinite(r)?r:0.f;
        const auto e=process(l,r,model,comp);
        dry=std::clamp(std::isfinite(dry)?dry:0.f,0.f,1.f);wet=std::clamp(std::isfinite(wet)?wet:0.f,0.f,1.f);
        const float gain=std::exp(std::clamp(std::isfinite(trimDb)?trimDb:0.f,-12.f,12.f)*.11512925465f);
        return {gain*(dry*l+wet*e.l),gain*(dry*r+wet*e.r)};
    }
private:
    std::array<float,3> env{},gain{};
    std::array<std::array<double,5>,3> coeff{};
    std::array<std::array<std::array<double,2>,2>,3> state{};
    float attack=0,release=0,smooth=0;
};
}

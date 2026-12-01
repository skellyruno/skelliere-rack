#pragma once
#include "Dsp.h"
namespace skl {
// Experimental voicings are build-time opt-in. No project/state IDs change.
#if defined(SKELLIERE_ANALOG_AUDITION) && SKELLIERE_ANALOG_AUDITION
inline constexpr bool analogAudition=true;
#else
inline constexpr bool analogAudition=false;
#endif
// Stereo-linked transient detector; advance once for each delayed sample pair.
struct TapeTransientGuard {
    float fast=0,slow=0,attack=0,release=0,bed=0,amount=1;
    void prepare(double sr) noexcept {attack=onePole(sr,.35f);release=onePole(sr,8);bed=onePole(sr,45);reset();}
    void reset() noexcept {fast=slow=0;amount=1;}
    float process(float l,float r) noexcept {
        const float p=std::min(16.f,std::max(std::abs(l),std::abs(r)));
        fast=p+(p>fast?attack:release)*(fast-p);slow=p+bed*(slow-p);
        const float crest=std::clamp((fast-1.8f*slow)/std::max(.04f,fast),0.f,1.f);
        const float want=1-.45f*crest;amount=want+(want<amount?attack:release)*(amount-want);return amount;
    }
};
// Low-drive asymmetric coloration. Integrate the nonlinear residual using
// the interval midpoint for close values; DC removal acts on residual only.
// This is an original soft-knee model, not a claim of circuit matching.
struct ConsoleResidual {
    double previous[2]{},integral[2]{};float dc[2]{},dcCoeff=0;bool valid[2]{};
    void prepare(double sr) noexcept {dcCoeff=onePole(sr,20);reset();}
    void reset() noexcept {for(int i=0;i<2;++i){previous[i]=integral[i]=dc[i]=0;valid[i]=false;}}
    static double primitive(double x) noexcept { // f(x) = x/(1+abs(x)) - x + .12*x*x/(1+x*x)
        const double a=std::abs(x);return a-std::log1p(a)-.5*x*x+.12*(x-std::atan(x));
    }
    static double residual(double x) noexcept {return x/(1+std::abs(x))-x+.12*x*x/(1+x*x);}
    float process(int c,float x,float drive,float blend) noexcept {
        // Fixed drive per model; the smooth blend is controlled independently.
        const double z=std::clamp(double(sane(x))*drive,-32.,32.),p=valid[c]?previous[c]:z,f=primitive(z),d=z-p;
        const double old=valid[c]?integral[c]:f;const float v=float((std::abs(d)<1e-5?residual((z+p)*.5):(f-old)/d)/drive);
        previous[c]=z;integral[c]=f;valid[c]=true;dc[c]=v+dcCoeff*(dc[c]-v);return sane(x+blend*(v-dc[c]));
    }
};
}

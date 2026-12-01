#pragma once
#include "Dsp.h"
#include <complex>
namespace skl {
// Coefficients shared by the audio module and its frequency response display.
inline float configureQuadEq(Biquad (&filters)[5],double sr,const float* knobs) {
    const float hp=realOf(Eq,0,knobs);
    filters[0].highPass(sr,hp);
    filters[1].lowShelf(sr,100,realOf(Eq,1,knobs));
    filters[2].peaking(sr,400,1,realOf(Eq,2,knobs));
    filters[3].peaking(sr,3000,1,realOf(Eq,3,knobs));
    filters[4].highShelf(sr,10000,realOf(Eq,4,knobs));
    return std::clamp((hp-20)*.5f,0.f,1.f);
}
inline void configureRubyEq(Biquad (&filters)[3],double sr,const float* knobs,bool passiveInteraction=false) {
    const float mid=realOf(SkellRubyQ,2,knobs);
    const float low=realOf(SkellRubyQ,0,knobs),high=realOf(SkellRubyQ,4,knobs);
    const double lowHz=realOf(SkellRubyQ,1,knobs),midHz=realOf(SkellRubyQ,3,knobs),highHz=realOf(SkellRubyQ,5,knobs);
    // Approximate passive loading only in the experimental voicing: nearby
    // same-direction bands interact; opposed cuts/boosts remain independent.
    const auto overlap=[](double a,double b){return std::exp(-std::abs(std::log2(a/b)));};
    const double load=passiveInteraction?1.-.20*(low*mid>0?std::abs(low)/12.*overlap(lowHz,midHz):0.)-.20*(high*mid>0?std::abs(high)/12.*overlap(highHz,midHz):0.):1.;
    filters[0].lowShelf(sr,lowHz,low);
    filters[1].peaking(sr,midHz,.62+.20*std::abs(mid)/12.,mid*load);
    filters[2].highShelf(sr,highHz,high);
}
inline double rubyResponseDb(const Biquad (&filters)[3],double sr,double frequency) {
    const auto z=std::polar(1.,-2.*kPi*frequency/sr),z2=z*z;
    std::complex<double> h(1.,0.);
    for(const auto& b:filters)h*=(b.b0+b.b1*z+b.b2*z2)/(1.+b.a1*z+b.a2*z2);
    return 20.*std::log10(std::max(1.e-12,std::abs(h)));
}
inline double quadResponseDb(const Biquad (&filters)[5],float hpMix,double sr,double frequency) {
    const auto z=std::polar(1.,-2.*kPi*frequency/sr),z2=z*z;
    auto response=[&](const Biquad& b){return (b.b0+b.b1*z+b.b2*z2)/(1.+b.a1*z+b.a2*z2);};
    auto h=1.-double(hpMix)+double(hpMix)*response(filters[0]);
    for(int j=1;j<5;++j)h*=response(filters[j]);
    return 20.*std::log10(std::max(1.e-12,std::abs(h)));
}
}

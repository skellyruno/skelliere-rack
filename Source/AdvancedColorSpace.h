#pragma once
#include "Dsp.h"
#include "AlignedTape4x.h"
namespace skl {
// Opt-in advanced color and space processors; legacy mode is unchanged.
// ADAA residual: integrate tanh(z)-z analytically to suppress nonlinear aliases.
class ExciterCandidate {
public:
    void prepare(double sr) noexcept {rate=std::clamp(std::isfinite(sr)?sr:48000.,8000.,384000.);reset();set(3500,6,.2f,12000);}
    void reset() noexcept {hp.reset();lp.reset();previous.fill(0);previousPrimitive.fill(0);}
    void set(float freq,float drive,float amount,float tone) noexcept {
        hp.highPass(rate,bounded(freq,1000,10000,3500));lp.lowPass(rate,bounded(tone,3000,18000,12000));pre=db2g(bounded(drive,0,18,6));mix=bounded(amount,0,1,.2f);
    }
    float process(int ch,float x) noexcept {
        const float h=hp.process(ch,sane(x));const double z=std::clamp(double(h)*pre,-64.,64.),p=previous[ch];previous[ch]=z;
        const double d=z-p,mid=(z+p)*.5;
        const double nextPrimitive=stablePrimitive(z);
        const double r=std::abs(d)<1e-5?std::tanh(mid)-mid:(nextPrimitive-previousPrimitive[ch])/d;previousPrimitive[ch]=nextPrimitive;
        float residual=float(r/pre);
        return sane(x+mix*lp.process(ch,residual));
    }
private:
    static float bounded(float v,float lo,float hi,float def) noexcept{return std::clamp(std::isfinite(v)?v:def,lo,hi);}
    static double primitive(double x) noexcept {const double a=std::abs(x);return a+std::log1p(std::exp(-2*a))-std::log(2.)-.5*x*x;}
    // The exact expression subtracts nearly equal terms at quiet levels.
    // Horner series of log(cosh(x))-x^2/2 retains the small residual and
    // avoids two transcendental calls. At |x|<=1/8 the omitted term is <4e-19.
    static double stablePrimitive(double x) noexcept {
        if(std::abs(x)>.125)return primitive(x);
        const double q=x*x;
        return q*q*(-1./12+q*(1./45+q*(-17./2520+q*(31./14175+q*(-691./935550+q*(10922./42567525))))));
    }
    double rate=48000;float pre=1,mix=.2f;Biquad hp,lp;std::array<double,2>previous{},previousPrimitive{};
};
// Four-times FIR oversampled residual with explicitly aligned dry path.
// Not selectable in production until rack latency and bypass contracts are tested.
class ExciterOversampledCandidate {
public:
    static constexpr int latency=AlignedTape4x::delay;
    void prepare(double sr) noexcept {rate=std::clamp(std::isfinite(sr)?sr:48000.,8000.,384000.);oversample.prepare();reset();set(3500,6,.2f,12000);}
    void reset() noexcept {hp.reset();lp.reset();oversample.reset();history={};position={};}
    void set(float freq,float drive,float amount,float tone) noexcept {
        hp.highPass(rate,bounded(freq,1000,10000,3500));lp.lowPass(rate,bounded(tone,3000,18000,12000));pre=db2g(bounded(drive,0,18,6));mix=bounded(amount,0,1,.2f);
    }
    float process(int c,float x) noexcept {
        x=sane(x);auto& w=position[c];history[c][w]=x;const float dry=history[c][(w-latency)&15];w=(w+1)&15;
        const auto residual=oversample.process(c,hp.process(c,x),pre,1,1,0,0).color/pre;
        return sane(dry+mix*lp.process(c,residual));
    }
private:
    static float bounded(float v,float lo,float hi,float def) noexcept{return std::clamp(std::isfinite(v)?v:def,lo,hi);}
    double rate=48000;float pre=1,mix=.2f;Biquad hp,lp;AlignedTape4x oversample;
    std::array<std::array<float,16>,2> history{};std::array<int,2> position{};
};
// Two independent constant-ratio wet voices. Dual delay heads crossfade over
// one complete sweep, preserving an uninterrupted, undelayed dry path.
class PitchDoublerCandidate {
public:
    struct Voice { float delayMs=18,cents=8,pan=-1,gain=1; };
    void prepare(double sr){rate=std::clamp(std::isfinite(sr)?sr:48000.,8000.,384000.);for(auto& l:lines)l.prepare(int(rate*.14)+8);set(18,8,.8f,.25f);reset();}
    void reset() noexcept {for(auto& l:lines)l.clear();phase={0.,.25};seeded=false;settled=false;}
    void set(float delayMs,float cents,float width,float mix) noexcept {
        const float c=bounded(cents,0,20,8),w=bounded(width,0,1,.8f);
        setVoices({Voice{delayMs,c,-w,1},Voice{delayMs,-c,w,1}},mix);
    }
    void setVoices(const std::array<Voice,2>& voices,float mix,float sweepMs=32) noexcept {
        targetWet=bounded(mix,0,1,.25f);
        const auto maxSpan=rate*.001*bounded(sweepMs,8,45,32);
        for(int j=0;j<2;++j){const auto& v=voices[j];auto& t=target[j];t.base=bounded(v.delayMs,8,65,18)*rate*.001;t.span=std::min(maxSpan,t.base*.85);t.slope=1-std::pow(2.,bounded(v.cents,-35,35,j? -8:8)/1200.);t.pan=bounded(v.pan,-1,1,j?.8f:-.8f);t.gain=bounded(v.gain,0,1,1);}
        slew=onePole(rate,20);settled=false;
    }
    std::array<float,2> process(float x,float y,int channels=2) noexcept {
        x=sane(x);y=sane(y);// Dual-mono remains identical; stereo side information no longer cancels before the wet voices.
        lines[0].write(x);lines[1].write(channels==1?x:y);
        if(!seeded){current=target;wet=targetWet;seeded=true;settled=false;}
        if(!settled){wet=blend(wet,targetWet,slew);bool done=wet==targetWet;
            for(int j=0;j<2;++j){auto& c=current[j];const auto& t=target[j];c.base=blend(c.base,t.base,slew);c.span=blend(c.span,t.span,slew);c.slope=blend(c.slope,t.slope,slew,1e-4);c.pan=blend(c.pan,t.pan,slew);c.gain=blend(c.gain,t.gain,slew);
                step[j]=c.slope/c.span;panL[j]=float((1-c.pan)*.5);panR[j]=float((1+c.pan)*.5);gainL[j]=float(c.gain*(1-c.pan)*.5);gainR[j]=float(c.gain*(1+c.pan)*.5);done=done&&c.base==t.base&&c.span==t.span&&c.slope==t.slope&&c.pan==t.pan&&c.gain==t.gain;}
            normalizer=1/std::max(1.f,std::max(gainL[0]+gainL[1],gainR[0]+gainR[1]));
            settled=done;
        }
        float l=0,r=0;
        for(int j=0;j<2;++j){const auto& c=current[j];
            double span=c.span;
            const double p=phase[j],q=p<.5?p+.5:p-.5;float voice;
            {const float a=float(.5-.5*std::cos(2*kPi*p));voice=(a*readCubic(lines[j],float(c.base+span*p))+(1-a)*readCubic(lines[j],float(c.base+span*q)))*float(c.gain);}
            phase[j]+=step[j];// The bounded cents and minimum delay span make each increment < 1.
            if(phase[j]<0.)phase[j]+=1.;else if(phase[j]>=1.)phase[j]-=1.;l+=voice*panL[j];r+=voice*panR[j];}
        l*=normalizer;r*=normalizer;
        return {sane(x*(1-wet)+wet*(channels==1?.5f*(l+r):l)),channels==1?0.f:sane(y*(1-wet)+wet*r)};
    }
private:
    // Four-point interpolation improves high-frequency detail. Limit to the local
    // sample extrema so a hot input cannot overshoot during interpolation.
    static float readCubic(const DelayLine& l,float d) noexcept {
        const int n=l.size();d=std::clamp(d,2.f,float(n-3));const int i=int(d);const float t=d-float(i);
        const auto points=l.fourBehind(i-1);const float a=points[0],b=points[1],c=points[2],e=points[3];
        const float v=b+.5f*t*(c-a+t*(2*a-5*b+4*c-e+t*(3*(b-c)+e-a)));
        return std::clamp(v,std::min({a,b,c,e}),std::max({a,b,c,e}));
    }
    struct State {double base=864,span=768,slope=0,pan=0,gain=1;};
    static float bounded(float v,float lo,float hi,float def) noexcept{return std::clamp(std::isfinite(v)?v:def,lo,hi);}
    template<class T>static T blend(T old,T want,float p,double epsilon=1e-4) noexcept{return std::abs(old-want)<T(epsilon)?want:want+T(p)*(old-want);}
    double rate=48000;float wet=.25f,targetWet=.25f,slew=0;bool seeded=false,settled=false;std::array<double,2>phase{},step{};float normalizer=1.f;std::array<float,2>panL{},panR{},gainL{},gainR{};std::array<State,2> target{},current{};std::array<DelayLine,2> lines;
};
}

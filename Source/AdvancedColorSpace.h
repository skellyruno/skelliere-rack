#pragma once
#include "Dsp.h"
#include "AnalogRefinement.h"
#include "AlignedTape4x.h"
namespace skl {
// Opt-in advanced color and space processors; legacy mode is unchanged.
// ADAA residual: integrate tanh(z)-z analytically to suppress nonlinear aliases.
class ExciterCandidate {
public:
    explicit ExciterCandidate(bool audition=analogAudition):aliasGuard(audition){}
    void prepare(double sr) noexcept {rate=std::clamp(std::isfinite(sr)?sr:48000.,8000.,384000.);guardCoeff=onePole(rate,3);adapt=1-onePole(rate,.8f);reset();set(3500,6,.2f,12000);}
    void reset() noexcept {hp.reset();lp.reset();previous.fill(0);previousPrimitive.fill(0);power={};difference={};last={};projectionPower={};projectionCross={};taps={};weights={};}
    void set(float freq,float drive,float amount,float tone) noexcept {
        hp.highPass(rate,bounded(freq,1000,10000,3500));lp.lowPass(rate,bounded(tone,3000,18000,12000));pre=db2g(bounded(drive,0,18,6));mix=bounded(amount,0,1,.2f);
    }
    float process(int ch,float x) noexcept {
        const float h=hp.process(ch,sane(x));const double z=std::clamp(double(h)*pre,-64.,64.),p=previous[ch];previous[ch]=z;
        const double d=z-p,mid=(z+p)*.5;
        const double nextPrimitive=aliasGuard?stablePrimitive(z):primitive(z);
        const double r=std::abs(d)<1e-5?std::tanh(mid)-mid:(nextPrimitive-previousPrimitive[ch])/d;previousPrimitive[ch]=nextPrimitive;
        float residual=float(r/pre);
        if(aliasGuard){
            // Difference-to-signal energy estimates proximity to the upper
            // digital band. Suppress the nonlinear residual only, never dry.
            // This is a bounded alias/colour tradeoff, not full oversampling.
            const float u=std::clamp(h,-16.f,16.f),d0=u-last[ch],middle=.5f*(u+last[ch]);last[ch]=u;
            power[ch]=u*u+guardCoeff*(power[ch]-u*u);difference[ch]=d0*d0+guardCoeff*(difference[ch]-d0*d0);
            const float risk=std::clamp((difference[ch]/std::max(1.e-8f,power[ch])-.85f)/1.2f,0.f,1.f);
            const float protection=1-.80f*risk*risk*(3-2*risk);
            // Keep the part correlated with the input midpoint. Suppressing
            // the entire residual also changes the wanted fundamental.
            // The residual projection is a bounded slow scalar, not an
            // unbounded adaptive EQ or a promise of zero aliases.
            projectionPower[ch]=middle*middle+guardCoeff*(projectionPower[ch]-middle*middle);
            const float cross=middle*std::clamp(residual,-16.f,16.f);
            projectionCross[ch]=cross+guardCoeff*(projectionCross[ch]-cross);
            const float scale=std::clamp(projectionCross[ch]/std::max(1.e-8f,projectionPower[ch]),-1.2f,.2f);
            auto& zt=taps[ch];auto& wt=weights[ch];for(int j=3;j>0;--j)zt[j]=zt[j-1];zt[0]=middle;
            float linear=middle*scale,norm=1e-5f;for(int j=0;j<4;++j){linear+=wt[j]*zt[j];norm+=zt[j]*zt[j];}
            // Bounded normalized least-mean-squares correction. Leak towards
            // the scalar projection to avoid poorly conditioned fits.
            const float err=std::clamp(residual-linear,-4.f,4.f),step=adapt*err/norm;
            for(int j=0;j<4;++j)wt[j]=std::clamp(wt[j]*(1-adapt*.01f)+step*zt[j],-.5f,.5f);
            if(protection!=1.f)residual+=(1-protection)*(linear-residual);
        }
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
    const bool aliasGuard;double rate=48000;float pre=1,mix=.2f,guardCoeff=0,adapt=0;std::array<std::array<float,4>,2>taps{},weights{};Biquad hp,lp;std::array<double,2>previous{},previousPrimitive{};std::array<float,2> power{},difference{},last{},projectionPower{},projectionCross{};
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
    explicit PitchDoublerCandidate(bool audition=analogAudition):preserveEnvelope(audition){}
    struct Voice { float delayMs=18,cents=8,pan=-1,gain=1; };
    void prepare(double sr){rate=std::clamp(std::isfinite(sr)?sr:48000.,8000.,384000.);for(auto& l:lines)l.prepare(int(rate*.14)+8);set(18,8,.8f,.25f);if(preserveEnvelope){tracker=std::make_unique<skelly::CausalPitchTracker>();tracker->prepare(rate);pitchRouter.prepare(rate);spanAlpha=onePole(rate,100);wetRelease=onePole(rate,15);envelopeCoeff=onePole(rate,160);envelopeFollow=1-std::pow(envelopeCoeff,256.f);for(int b=0;b<5;++b){frequency[b]=float(350*std::pow(12.,b/4.));const double w=2*kPi*Biquad::clampF(rate,frequency[b])/rate,a=std::sin(w)/3.;correctionAlpha[b]=a;correctionCos[b]=-2*std::cos(w);for(int c=0;c<2;++c){analysis[c][b].set(a,0,-a,1+a,correctionCos[b],1-a);setCorrection(c,b,0);}}}reset();}
    void reset() noexcept {for(auto& l:lines)l.clear();phase={0.,.25};seeded=false;settled=false;if(tracker)tracker->reset();pitchRouter.reset();syncSpan={};wantSpan={};wetSafety=1.f;envelopeTick=0;envelope={};correctionDb={};if(preserveEnvelope)for(int c=0;c<2;++c)for(int b=0;b<5;++b){analysis[c][b].reset();correction[c][b].reset();setCorrection(c,b,0);}}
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
            for(int j=0;j<2;++j){auto& c=current[j];const auto& t=target[j];c.base=blend(c.base,t.base,slew);c.span=blend(c.span,t.span,slew);c.slope=blend(c.slope,t.slope,slew,preserveEnvelope?1e-8:1e-4);c.pan=blend(c.pan,t.pan,slew);c.gain=blend(c.gain,t.gain,slew);
                step[j]=c.slope/c.span;panL[j]=float((1-c.pan)*.5);panR[j]=float((1+c.pan)*.5);gainL[j]=float(c.gain*(1-c.pan)*.5);gainR[j]=float(c.gain*(1+c.pan)*.5);done=done&&c.base==t.base&&c.span==t.span&&c.slope==t.slope&&c.pan==t.pan&&c.gain==t.gain;}
            normalizer=1/std::max(1.f,std::max(gainL[0]+gainL[1],gainR[0]+gainR[1]));
            if(preserveEnvelope)for(int j=0;j<2;++j){float a=std::clamp(1.f-float(std::abs(current[j].slope))*10000.f,0.f,1.f);straightMix[j]=a*a*(3-2*a);}
            settled=done;
        }
        if(preserveEnvelope){
            const float in[]={x,channels==1?x:y};
            for(int c=0;c<2;++c)for(int b=0;b<5;++b){const float v=std::clamp(analysis[c][b].process(0,in[c]),-16.f,16.f);envelope[c][b]=v*v+envelopeCoeff*(envelope[c][b]-v*v);}
            if((envelopeTick++&255u)==0)for(int c=0;c<2;++c){
                const float maxPower=*std::max_element(envelope[c].begin(),envelope[c].end()),floor=std::max(1.e-9f,maxPower*1.e-4f);
                const double shift=std::log(std::max(.5,1-current[c].slope))/std::log(12.)*4.;
                for(int b=0;b<5;++b){const int lo=std::max(0,b-1),hi=std::min(4,b+1);
                    const float slope=10*std::log10(std::max(floor,envelope[c][hi])/std::max(floor,envelope[c][lo]))/float(hi-lo);
                    const float want=maxPower>1.e-7f?std::clamp(float(shift*slope),-.75f,.75f):0.f;
                    correctionDb[c][b]+=envelopeFollow*(want-correctionDb[c][b]);setCorrection(c,b,correctionDb[c][b]);
                }
            }
        }
        skelly::PitchEstimate estimate;
        // Analyze the linked stereo signal (including near-inverted sources).
        // No added transport delay: only the spacing of the wet read heads
        // changes, slowly, when a confident pitch can align the handoff.
        const bool hop=tracker&&tracker->push(channels==1?x:pitchRouter.push(x,y),estimate);
        float l=0,r=0;
        for(int j=0;j<2;++j){const auto& c=current[j];
            double span=c.span;
            if(preserveEnvelope){
                if(syncSpan[j]==0)syncSpan[j]=wantSpan[j]=c.span;
                if(hop){wantSpan[j]=c.span;if(estimate.valid&&estimate.confidence>.85f){const double period=rate/estimate.hertz;const double aligned=2*period*std::max(1.,std::round(c.span/(2*period)));if(aligned>=.75*c.span&&aligned<=1.25*c.span)wantSpan[j]=aligned;}}
                syncSpan[j]=wantSpan[j]+spanAlpha*(syncSpan[j]-wantSpan[j]);span=syncSpan[j];
            }
            const double p=phase[j],q=p<.5?p+.5:p-.5;float voice;
            if(preserveEnvelope){
                // Shorter C1-continuous handoffs reduce destructive overlap.
                // Outside the overlap there is only one interpolated read.
                float w; // avoid cosine outside the handoff, with conservative bounds
                if(p<=.2||p>=.8)w=0;else if(p>=.3&&p<=.7)w=1;else {const float a=float(.5-.5*std::cos(2*kPi*p));w=std::clamp((a-.5f)*4.f+.5f,0.f,1.f);w=w*w*(3-2*w);}
                // At zero detune use the requested stationary delay rather
                // than mixing two frozen heads. Smoothly approach it near zero.
                const float straight=straightMix[j];
                if(straight==1.f)voice=readCubic(lines[j],float(c.base));
                else {voice=w==0.f?readCubic(lines[j],float(c.base+span*q)):w==1.f?readCubic(lines[j],float(c.base+span*p)):w*readCubic(lines[j],float(c.base+span*p))+(1-w)*readCubic(lines[j],float(c.base+span*q));
                    if(straight>0)voice+=straight*(readCubic(lines[j],float(c.base))-voice);}
                voice*=float(c.gain);
            }else {const float a=float(.5-.5*std::cos(2*kPi*p));voice=(a*readCubic(lines[j],float(c.base+span*p))+(1-a)*readCubic(lines[j],float(c.base+span*q)))*float(c.gain);}
            if(preserveEnvelope)for(auto& f:correction[j])voice=f.process(0,voice);
            phase[j]+=preserveEnvelope?c.slope/span:step[j];// The bounded cents and minimum delay span make each increment < 1.
            if(phase[j]<0.)phase[j]+=1.;else if(phase[j]>=1.)phase[j]-=1.;l+=voice*panL[j];r+=voice*panR[j];}
        l*=normalizer;r*=normalizer;
        if(preserveEnvelope){
            // Link wet-only protection before the mono fold. No change to dry
            // or quiet wet signals, no lookahead and no added latency.
            constexpr float ceiling=.9885531f; // -0.1 dBFS sample peak
            const float peak=std::max(std::abs(l),std::abs(r));
            const float want=peak>ceiling?ceiling/peak:1.f;
            if(want<wetSafety)wetSafety=want;
            else if(wetSafety!=1.f){wetSafety=want+wetRelease*(wetSafety-want);if(wetSafety>1.f-1e-6f)wetSafety=1.f;}
            if(wetSafety!=1.f){l*=wetSafety;r*=wetSafety;}
        }
        return {sane(x*(1-wet)+wet*(channels==1?.5f*(l+r):l)),channels==1?0.f:sane(y*(1-wet)+wet*r)};
    }
private:
    // The band frequency and Q never change between prepare calls. Keep
    // the identical RBJ arithmetic but remove repeated sin/cos evaluation
    // from each envelope update on the audio thread.
    void setCorrection(int channel,int band,double db) noexcept {
        const double A=std::pow(10.,db/40),a=correctionAlpha[band],c=correctionCos[band];
        correction[channel][band].set(1+a*A,c,1-a*A,1+a/A,c,1-a/A);
    }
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
    std::unique_ptr<skelly::CausalPitchTracker> tracker;skelly::StereoPitchRouter pitchRouter;float spanAlpha=0;std::array<double,2> syncSpan{},wantSpan{};const bool preserveEnvelope;unsigned envelopeTick=0;float envelopeCoeff=0,envelopeFollow=0,wetRelease=0,wetSafety=1;std::array<float,5>frequency{};std::array<double,5>correctionAlpha{},correctionCos{};std::array<std::array<float,5>,2>envelope{},correctionDb{};std::array<std::array<Biquad,5>,2>analysis{},correction{};double rate=48000;float wet=.25f,targetWet=.25f,slew=0;bool seeded=false,settled=false;std::array<double,2>phase{},step{};float normalizer=1.f;std::array<float,2>straightMix{},panL{},panR{},gainL{},gainR{};std::array<State,2> target{},current{};std::array<DelayLine,2> lines;
};
}

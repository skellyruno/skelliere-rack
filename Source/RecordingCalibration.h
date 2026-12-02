#pragma once
#include <algorithm>
#include <cmath>
namespace skl {
// Bounded, linked recording trim. Fixed-time detector, no allocation or lookahead.
// Estimate the strong syllables rather than normalizing every quiet syllable.
class RecordingCalibration {
public:
    void prepare(double sr) noexcept {
        sr=std::clamp(std::isfinite(sr)?sr:48000.,1000.,384000.);
        frame=std::max(1,int(sr*.05));
        rise=1.-std::exp(-1./(sr*1.2)); fall=1.-std::exp(-1./(sr*.025));
        fastRise=1.-std::exp(-1./(sr*.40));
        peakDecay=std::exp(-.05/20.); reset();
    }
    void reset() noexcept {count=active=0;energy=peak=held=0.;target=0.;trim=0.;}
    float input(float l,float r,bool enabled) noexcept {
        if(!enabled){
            if(trim==0.&&count==0&&active==0&&held==0.)return 1.f;
            count=active=0;energy=peak=held=0.;target=0.;
            // Disabling (including solo) fades the learned trim, but a new
            // loud take must not be clipped by that remaining boost.
            if(trim>0.){
                const double a=std::isfinite(l)?std::abs(double(l)):0.;
                const double b=std::isfinite(r)?std::abs(double(r)):0.;
                const double p=std::max(a,b);
                capCombinedTrim(p);
            }
        }
        else {
            const double a=std::isfinite(l)?std::min(16.,std::abs(double(l))):0.;
            const double b=std::isfinite(r)?std::min(16.,std::abs(double(r))):0.;
            const double p=std::max(a,b);
            // A sudden loud take must not be overdriven by previously learned boost.
            capCombinedTrim(p);
            // Respond quickly to a louder take; never derive gain from silence.
            if(p>held){held=p;if(qualified())target=desired(held);}
            peak=std::max(peak,p);energy+=(a*a+b*b)*.5;
            if(++count==frame){
                if(energy/frame>1.584893192e-5){ // -48 dBFS RMS
                    active=std::min(6,active+1);held=std::max(peak,held*peakDecay);
                    if(qualified())target=desired(held);
                }
                count=0;energy=peak=0.;
            }
        }
        trim+=(target-trim)*(target<trim?fall:(held<.16?fastRise:rise));
        if(!enabled&&trim<1.e-6)trim=0.;
        return float(1.+trim);
    }
    // Small final trim proportional to learned input correction. Applied before
    // the existing output guard, not inside the preset's compressor/limiter.
    float output() const noexcept {return float(1.+std::min(.122018454,trim*outputSlope));}
    float gain() const noexcept {return float(1.+trim);}
    bool idle() const noexcept {return trim==0.&&count==0&&active==0&&held==0.;}
private:
    static constexpr double outputSlope=.015;
    // (1+t)(1+s*t) = 1+t*(1+s*(1+t)); using the old t
    // in the denominator bounds the smaller new t as well. The desired
    // target for a qualified new peak is below this cap, so smoothing
    // cannot restore the excess gain on that sample.
    void capCombinedTrim(double p) noexcept {
        if(p>0.&&p*(1.+trim)*(1.+outputSlope*trim)>1.)
            trim=std::min(trim,std::max(0.,1./p-1.)/(1.+outputSlope*(1.+trim)));
    }
    bool qualified() const noexcept {return active>=6||(active>=3&&held<.16);}
    static double desired(double p) noexcept {return std::clamp(.630957344/std::max(p,1.e-9)-1.,0.,2.981071706);}
    int frame=2400,count=0,active=0;
    double energy=0.,peak=0.,held=0.,target=0.,trim=0.,rise=.00001736,fall=.000833,fastRise=.00005208,peakDecay=.997503;
};
}

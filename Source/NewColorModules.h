#pragma once
#include "Dsp.h"
#include "AnalogRefinement.h"
#include "QuadResponse.h"
#include "AlignedTape4x.h"
#include "Recovered/core/Spectral4.h"
#include "../research/TapeEncoderCandidate.h"
namespace skl {
class NewColorModule final : public ModuleBase {
public:
    explicit NewColorModule(int t,bool correctedDope=false,bool audition=analogAudition):type(t),useCorrectedDope(correctedDope),refined(audition){}
    void prepare(double rate,int,int) override {
        sr=std::isfinite(rate)&&rate>=8000?rate:48000;step=float(1/(.02*sr));fade=float(1/(.005*sr));
        if(type==SkellDope&&useCorrectedDope)encoder.prepare(sr);
        if(type==SkellDope&&!useCorrectedDope){spectral[0].prepare(sr,{230,2200,7400},{0,0,3.5,5.5},-20);spectral[1].prepare(sr,{320,4700,9300},{0,0,2,8},-23);for(auto& m:spectral)m.setDepthWeights({0,0,.7,1});}
        if(type==SkellMixHead)tape.prepare();
        if(refined){transient.prepare(sr);tube.prepare(sr);}
        reset();
    }
    int latency() const override{return type==SkellMixHead?AlignedTape4x::delay:0;}
    void reset() override {for(auto& f:filters)f.reset();for(auto& m:spectral)m.reset();encoder.reset();tape.reset();transient.reset();tube.reset();wet=1;seed=false;dirty=true;countdown=0;for(auto& d:dc)d=0;}
    void process(juce::AudioBuffer<float>& b,const float* knobs,bool active) override {
        const int ch=std::min(2,b.getNumChannels()),n=b.getNumSamples();if(ch==0||n==0)return;
        const int nk=info(type).numKnobs;float targets[kMaxKnobs]{};
        for(int j=0;j<nk;++j)targets[j]=std::isfinite(knobs[j])?std::clamp(knobs[j],0.f,1.f):defaultNorm(type,j);
        if(!seed){for(int j=0;j<nk;++j)current[j]=targets[j];wet=active?1.f:0.f;seed=true;dirty=true;countdown=0;}
        float* data[2]={b.getWritePointer(0),ch==2?b.getWritePointer(1):nullptr};
        // Once controls settle, preserve the update cadence and all DSP histories
        // without repeatedly evaluating identical slew arithmetic.
        bool moving=!std::equal(targets,targets+nk,current);
        for(int i=0;i<n;++i){
            if(moving){moving=false;for(int j=0;j<nk;++j){const float next=current[j]+std::clamp(targets[j]-current[j],-step,step);dirty=dirty||next!=current[j];current[j]=next;moving|=next!=targets[j];}}
            if(countdown==0){if(dirty){update();dirty=false;}countdown=16;}--countdown;
            wet+=std::clamp((active?1.f:0.f)-wet,-fade,fade);
            float x[2]={sane(data[0][i]),ch==2?sane(data[1][i]):sane(data[0][i])},y[2]={x[0],x[1]};
            if(type==SkellDope&&useCorrectedDope){
                // Independent dry and complete encoded wet paths. Intentional
                // gain change; enabled only in an explicit audition build.
                const auto e=encoder.process(x[0],x[1],current[0],current[3]);
                y[0]=(current[1]*x[0]+current[2]*e.l)*out;
                y[1]=(current[1]*x[1]+current[2]*e.r)*out;
            }else if(type==SkellDope){
                const auto a=spectral[0].process({x[0],x[1]}),b4=spectral[1].process({x[0],x[1]});
                const double c[2]={a.l+current[0]*(b4.l-a.l),a.r+current[0]*(b4.r-a.r)};
                for(int cidx=0;cidx<ch;++cidx)y[cidx]=(v[1]*x[cidx]+v[2]*float(c[cidx]-x[cidx]))*out;
            }else if(type==SkellRubyQ){
                for(int c=0;c<ch;++c){for(auto& f:filters)y[c]=f.process(c,y[c]);if(refined)y[c]=tube.process(c,y[c],.65f,.10f);}
            }else{
                float residual[2]{};for(int c=0;c<ch;++c){const auto z=tape.process(c,x[c],input,v[1],drive,bias,biasZero);x[c]=z.dry;dc[c]+=(z.color-dc[c])*dcStep;residual[c]=z.color-dc[c];}
                const float protect=refined?transient.process(x[0],ch==2?x[1]:x[0]):1.f;
                for(int c=0;c<ch;++c)y[c]=filters[0].process(c,x[c]*input+v[1]*protect*residual[c])*out;
            }
            for(int c=0;c<ch;++c)data[c][i]=wet==0.f?x[c]:sane(x[c]+wet*(y[c]-x[c]));
        }
    }
private:
    void update(){
        for(int j=0;j<info(type).numKnobs;++j)v[j]=realOf(type,j,current);
        if(type==SkellDope){if(!useCorrectedDope)for(auto& m:spectral)m.setDepth(2.5*v[3]);out=db2g(v[4]);}
        else if(type==SkellRubyQ){
            // Smooth broad tube-EQ style curves; shape varies with cut vs boost.
            configureRubyEq(filters,sr,current,refined);
        }else{input=db2g(v[0]);out=db2g(v[3]);drive=1.f+5.f*v[1];bias=.12f*(1.f-current[5])*v[1];biasZero=std::tanh(bias);dcStep=1.f-onePole(sr,12);filters[0].highShelf(sr,3500.f+2500.f*current[4],v[2]-2.f*(1.f-current[4])*v[1]);}
    }
    const int type;const bool useCorrectedDope,refined;double sr=48000;int countdown=0;bool seed=false,dirty=true;
    float step=1.f/960,fade=1.f/240,current[kMaxKnobs]{},v[kMaxKnobs]{},wet=1,input=1,out=1,drive=1,bias=0,biasZero=0,dcStep=0,dc[2]{};
    TapeTransientGuard transient;ConsoleResidual tube;Biquad filters[3];AlignedTape4x tape;research::TapeEncoderCandidate encoder;skell_lab::Spectral4 spectral[2];
};
}

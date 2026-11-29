#include "../Source/QuadResponse.h"
#include <cassert>
#include <cstdio>
using namespace skl;
int main(){
    for(double sr:{32000.,44100.,48000.,88200.,96000.,192000.}){
        for(int setting=0;setting<4;++setting){
            float knobs[5];for(int j=0;j<5;++j)knobs[j]=defaultNorm(Eq,j);
            if(setting==1){knobs[0]=.7f;knobs[1]=.8f;knobs[3]=.25f;}
            if(setting==2){knobs[0]=.001f;knobs[2]=.2f;knobs[4]=.8f;}
            if(setting==3){knobs[0]=1.f;knobs[1]=.1f;knobs[2]=.8f;knobs[3]=.9f;knobs[4]=.25f;}
            for(double f:{30.,100.,400.,1000.,3000.,10000.}){
                Biquad filters[5];const float mix=configureQuadEq(filters,sr,knobs);
                double sumIn=0,sumOut=0;
                const int n=int(sr*.4),start=n/2;
                for(int i=0;i<n;++i){float x=float(.02*std::sin(2*kPi*f*i/sr)),y=x+mix*(filters[0].process(0,x)-x);for(int j=1;j<5;++j)y=filters[j].process(0,y);if(i>=start){sumIn+=x*x;sumOut+=y*y;}}
                const double predicted=quadResponseDb(filters,mix,sr,f),measured=10*std::log10(sumOut/sumIn);
                assert(std::isfinite(predicted)&&std::abs(predicted-measured)<.075);
            }
        }
    }
    std::puts("Quad EQ response agrees with sine measurements at six rates (144 cases)");
}

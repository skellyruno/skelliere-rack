#include "../Source/NativeRackEngines.h"
#include <cassert>
#include <cstdio>
using namespace skl;
int main(){for(int sr:{44100,48000,96000,192000}){
    NativeFlangRack mono,stereo;mono.prepare(sr,257,1);stereo.prepare(sr,257,2);float k[kMaxKnobs]{};for(int j=0;j<6;++j)k[j]=defaultNorm(FlangNative,j);k[5]=1;k[4]=1;
    double maxError=0;float maxPeak=0;int count=0;for(int mode:{0,2,1,3,2,0}){k[0]=mode/3.f;for(int b=0;b<48;++b){juce::AudioBuffer<float> m(1,257),s(2,257);for(int i=0;i<257;++i){float x=.25f*std::sin(float(2*kPi*673*count++/sr));m.getWritePointer(0)[i]=x;s.getWritePointer(0)[i]=x;s.getWritePointer(1)[i]=x;}mono.process(m,k,true);stereo.process(s,k,true);for(int i=0;i<257;++i){float y=m.getWritePointer(0)[i],fold=.5f*(s.getWritePointer(0)[i]+s.getWritePointer(1)[i]);assert(std::isfinite(y)&&std::isfinite(fold));maxError=std::max(maxError,double(std::abs(y-fold)));maxPeak=std::max(maxPeak,std::abs(y));}}}
    // Two identical histories, then opposite direct inputs on the switch.
    // The old absolute-sample hold almost erased this difference.
    NativeFlangRack a,b;a.prepare(sr,257,2);b.prepare(sr,257,2);k[0]=0;
    for(int j=0;j<40;++j){juce::AudioBuffer<float> u(2,257),v(2,257);for(int c=0;c<2;++c)for(int i=0;i<257;++i)u.getWritePointer(c)[i]=v.getWritePointer(c)[i]=.1f*std::sin(float((j*257+i)*.071));a.process(u,k,true);b.process(v,k,true);}
    k[0]=2.f/3;juce::AudioBuffer<float> u(2,1),v(2,1);for(int c=0;c<2;++c){u.getWritePointer(c)[0]=.2f;v.getWritePointer(c)[0]=-.2f;}a.process(u,k,true);b.process(v,k,true);
    const float tracking=u.getWritePointer(0)[0]-v.getWritePointer(0)[0];assert(tracking>.39f&&tracking<.41f);printf("%d Hz switch direct tracking %.6f (expected .4)\n",sr,tracking);
    assert(maxError<2.e-6&&maxPeak<2.f);printf("%d Hz mono vs dual-mono fold max error %.9g, peak %.6f\n",sr,maxError,maxPeak);
}puts("Flang four-mode mono fold-down and switches passed");}

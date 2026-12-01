#include "../Source/ProgramOptoCore.h"
#include "../Source/RackProgramOpto.h"
#include <cstdio>
#include <cassert>
#include <vector>
using namespace skl;
struct Measurement {double before,after;};
static Measurement recovery(int sr,int ms,bool candidate){ProgramOptoCore c(candidate);c.prepare(sr);c.configure(-32,4,3,110,70,0);float l=0,r=0;for(int i=0;i<sr*ms/1000;++i){float x=.5f*std::sin(2*kPi*800*i/sr);c.processPair(x,-x,true,l,r);assert(std::isfinite(l)&&std::abs(l+r)<1e-7f);}double before=c.gainReductionDb();for(int i=0;i<sr/10;++i)c.processPair(0,0,true,l,r);return {before,c.gainReductionDb()};}
static std::vector<float> wrapper(int sr,int block,bool candidate,bool active){RackProgramOpto m(candidate);m.prepare(sr,block,2);float k[kMaxKnobs]{};for(int j=0;j<6;++j)k[j]=defaultNorm(ProgramOpto,j);std::vector<float> l(sr),r(sr);for(int i=0;i<sr;++i){l[i]=(i%(sr/5)<sr/50?.5f:.04f)*std::sin(2*kPi*800*i/sr);r[i]=-l[i];}float* ptr[]={l.data(),r.data()};auto input=l;for(int i=0;i<sr;i+=block){juce::AudioBuffer<float> b(ptr,2,i,std::min(block,sr-i));m.process(b,k,active);}for(int i=0;i<sr;++i){assert(std::isfinite(l[i])&&std::abs(l[i]+r[i])<1e-7f);if(!active)assert(l[i]==input[i]);}return l;}
int main(){for(int sr:{32000,44100,48000,96000,192000}){auto oldShort=recovery(sr,20,false),newShort=recovery(sr,20,true),oldLong=recovery(sr,900,false),newLong=recovery(sr,900,true);printf("%d Hz: 20 ms burst recovery %.3f -> %.3f dB; 900 ms sustain %.3f -> %.3f dB; steady %.3f -> %.3f dB\n",sr,oldShort.after,newShort.after,oldLong.after,newLong.after,oldLong.before,newLong.before);assert(newShort.after<oldShort.after-.5);assert(newLong.after>newShort.after+1);assert(std::abs(oldLong.before-newLong.before)<.02);assert(std::abs(oldLong.after-newLong.after)<.8);assert(wrapper(sr,31,true,true)==wrapper(sr,257,true,true));wrapper(sr,257,true,false);}puts("Opto duration-aware audition: five rates, faster short recovery, sustained leveling, exact block partition and bypass");}

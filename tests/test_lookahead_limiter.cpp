#include "../Source/LookaheadLimiter.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace skl;
static std::vector<float> run(int sr,int block,bool active){LookaheadLimiter p;p.prepare(sr);const int delay=p.latency();std::vector<float> a(sr+delay),b(a.size()),ref(a.size());for(int i=0;i<sr;++i){a[i]=ref[i]=.81f*std::sin(float(6.283185307179586*173*i/sr));b[i]=-.5f*a[i];if(i==sr/2){a[i]=ref[i]=2.f;b[i]=-1.f;}}
for(int i=0;i<int(a.size());i+=block)p.process(a.data()+i,b.data()+i,std::min(block,int(a.size())-i),1.4f,.75f,35,active);
for(int i=0;i<int(a.size());++i){assert(std::isfinite(a[i])&&std::abs(b[i]+.5f*a[i])<1e-6f);if(active)assert(std::abs(a[i])<=.750001f);else assert(a[i]==(i>=delay?ref[i-delay]:0.f));}return a;}
int main(){for(int sr:{32000,44100,48000,88200,96000,192000}){auto a=run(sr,257,true);assert(a==run(sr,1,true)&&a==run(sr,1024,true));run(sr,257,false);}puts("Lookahead: six rates, exact bypass delay, stereo link, ceiling, block invariance passed");}

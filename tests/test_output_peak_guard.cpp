#include "../Source/OutputPeakGuard.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <array>
#include <cstring>
using skl::OutputPeakGuard;
static void check(bool ok,const char* msg){if(!ok){std::fprintf(stderr,"FAIL %s\n",msg);std::exit(1);}}
static void blockParity(){
    constexpr int n=257;
    for(int sr:{8000,44100,48000,96000,192000,384000})for(bool stereo:{false,true}){
        OutputPeakGuard scalar,block;scalar.prepare(sr);block.prepare(sr);
        for(int k=0;k<900;++k){
            std::array<float,n> l{},r{},a{},b{};
            const int count=1+(k*79)%n;const bool enabled=(k%180)<35;
            for(int i=0;i<count;++i){const int j=k*n+i;
                l[i]=j%113==0?std::numeric_limits<float>::quiet_NaN():j%127==0?std::numeric_limits<float>::infinity():(enabled?24.f:.7f)*std::sin(.021f*j);
                r[i]=j%131==0?-std::numeric_limits<float>::infinity():j%137==0?-0.f:9.f*std::cos(.039f*j);
                auto clean=[](float x){return std::clamp(std::isfinite(x)?x:0.f,-16.f,16.f);};
                a[i]=clean(l[i]);b[i]=stereo?clean(r[i]):a[i];scalar.process(a[i],b[i],enabled);
            }
            block.processBlock(l.data(),stereo?r.data():nullptr,count,enabled);
            check(std::memcmp(l.data(),a.data(),count*sizeof(float))==0,"block guard left exact");
            if(stereo)check(std::memcmp(r.data(),b.data(),count*sizeof(float))==0,"block guard right exact");
            if(k==450){scalar.reset();block.reset();}
        }
    }
    std::puts("Block guard: 12 rate/channel cases, nonfinite sanitation, automation, reset and odd-block bit parity passed");
}
int main(){blockParity();for(int sr:{32000,44100,48000,96000,192000}){OutputPeakGuard g;g.prepare(sr);float l=3,r=-.75f;g.process(l,r,false);check(l==3&&r==-.75f,"default off exact");l=.1f;r=-.25f;g.process(l,r,true);check(l==.1f&&r==-.25f,"below ceiling exact");l=11.934f;r=-3.f;g.process(l,r,true);check(l<=g.ceiling&&std::abs(r/l+3.f/11.934f)<1e-6f,"linked overload protection");float prior=0;for(int i=0;i<sr*2;++i){l=.5f;r=-.25f;g.process(l,r,true);check(l>=prior&&l<=.5f&&r==-.5f*l,"monotonic linked release");prior=l;}check(l==.5f,"unity restored");g.reset();for(int i=0;i<sr;++i){l=8.f*std::sin(.073f*i);r=12.f*std::cos(.044f*i);g.process(l,r,true);check(std::max(std::abs(l),std::abs(r))<=g.ceiling,"automated peak bound");}g.reset();l=2;r=-2;g.process(l,r,false);check(l==2&&r==-2,"reset off exact");}std::puts("Output peak guard: five rates, default bypass exact, stereo link, -1 dBFS sample ceiling and release passed");}

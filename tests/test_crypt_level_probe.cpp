#include "../Source/CryptLevelProbe.h"
#include <cassert>
#include <cstdio>
#include <limits>
#include <vector>
using namespace skl;
int main(){
    for(int sr:{32000,44100,48000,88200,96000,192000}){
        CryptLevelProbe p;CryptLevelProbe::Result r;assert(!p.read(2,r));p.select(20);const auto token=p.request();
        std::vector<float> l(257,.1f),rr(257,-.2f),ol(257,.2f),orr(257,-.4f);
        for(int offset=0;offset<sr/5+257;offset+=257){CryptEnergy a,b;a.add(l.data(),rr.data(),257);b.add(ol.data(),orr.data(),257);p.finish(token,2,sr,a,b);}
        assert(p.read(2,r)&&r.slot==20&&std::abs(r.inDb-10*std::log10(.025))<1e-5&&std::abs(r.outDb-r.inDb-20*std::log10(2.))<1e-5&&std::abs(r.peakDb-20*std::log10(.4))<1e-5);
        assert(std::abs(r.inputPeakDb-20*std::log10(.2))<1e-5&&std::abs(r.correlation+1.f)<1e-6f);assert(!p.read(3,r));p.select(20);assert(!p.read(2,r));CryptEnergy a,b;a.add(l.data(),nullptr,257);b.add(ol.data(),nullptr,257);p.finish(token,2,sr,a,b);assert(!p.read(2,r));
        const auto next=p.request();for(int i=0;i<sr/5+257;i+=257)p.finish(next,3,sr,a,b);assert(p.read(3,r)&&std::abs(r.inDb+20)<1e-5&&std::abs(r.correlation-1.f)<1e-6f);
        l[0]=std::numeric_limits<float>::quiet_NaN();CryptEnergy bad;bad.add(l.data(),nullptr,257);p.finish(next,3,sr,bad,b);assert(!p.read(3,r));
        p.select(-1);assert(p.selected()==-1&&!p.read(3,r));
    }
    std::puts("Crypt level probe: six rates, gain, stereo/mono, stale selection and nonfinite rejection passed");
}

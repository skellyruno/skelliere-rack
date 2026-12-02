#include "../Source/SharedSkellay/Delay.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
using namespace SKELLrackdelay;
int main(){
 for(int sr:{32000,48000,96000,192000,384000}){
    Delay3Engine full(sr), bounded(sr,true);
    auto configure=[](Delay3Engine& e){Delay3State d{delay3Default};d.v[2]=1;d.v[3]=1;d.v[4]=768;d.v[5]=6000;d.v[14]=4416;d.v[16]=6000;d.v[23]=6000;d.v[25]=0;e.resetRack();e.setTempo(30.);for(int j=0;j<26;++j)e.setParameter(j,delay3EngineValue(j,d.v[j]));e.settle();};
    configure(full);configure(bounded);const auto caps=Delay3Engine::rackHistorySizes(sr);assert(caps[0]>2.*sr&&caps[1]>8.*sr);
    float maxWet=0;for(int at=0;at<sr*12;){
        if(at==sr*11){full.setTempo(123);bounded.setTempo(123);full.setParameter(5,0.f);bounded.setParameter(5,0.f);}
        const int n=std::min(257,(at<sr*11?sr*11:sr*12)-at);
        float l[257]{},r[257]{},a[257]{},b[257]{};
        for(int j=0;j<n;++j){const int t=at+j;l[j]=a[j]=t%11731==0?.2f:0.f;r[j]=b[j]=t%15323==0?-.17f:0.f;}
        full.process(l,r,n);bounded.process(a,b,n);
        assert(!std::memcmp(l,a,n*sizeof(float))&&!std::memcmp(r,b,n*sizeof(float)));
        for(int j=0;j<n;++j){assert(std::isfinite(a[j])&&std::isfinite(b[j]));maxWet=std::max({maxWet,std::abs(a[j]),std::abs(b[j])});}at+=n;
    }
    assert(maxWet>.001f);const unsigned long long bytes=8ull*(caps[0]+caps[1]);
    std::printf("%d Hz: full/bounded exact stereo parity, max delay 4 beats at 30 BPM; main+pre capacity %.2f MiB\n",sr,bytes/1048576.);
 }
}

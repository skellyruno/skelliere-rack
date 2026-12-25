#include "../Source/IdentitySignal.h"
#include <cassert>
#include <cstdio>
#include <limits>
#include <thread>
using namespace skl::ui;
int main(){
    constexpr int n=IdentitySignalFrame::size;float x[n],y[n];IdentitySignalCapture cap;IdentitySignalFrame f;
    for(float rate:{8000.f,44100.f,48000.f,96000.f,192000.f}){
        cap.reset();int bin=int(6500.f*n/rate);bin=std::clamp(bin,1,n/2-1);float hz=rate*bin/n;
        for(int i=0;i<n;++i){x[i]=.5f*std::sin(6.28318530718f*bin*i/n);y[i]=-x[i];}
        for(int i=0;i<n;i+=37)cap.feed(x+i,y+i,std::min(37,n-i),rate,42,19);
        assert(cap.read(f,42,19,0));assert(!cap.read(f,42,20,0));assert(!cap.read(f,41,19,0));assert(!cap.read(f,42,19,f.sequence));
        for(int i=0;i<n;++i)assert(f.l[i]==x[i]&&f.r[i]==y[i]);
        const auto b=identitySpectrum(f);const int k=int(std::max_element(b.begin(),b.end())-b.begin());float top=std::min(20000.f,rate*.5f),low=200*std::pow(top/200.f,float(k)/f.bands),high=200*std::pow(top/200.f,float(k+1)/f.bands);
        assert(hz>=low-rate/n&&hz<=high+rate/n);assert(std::abs(b[k]+6.02f)<.2f);
        cap.reset();assert(!cap.read(f,42,19,0));
    }
    cap.reset();for(int i=0;i<n;++i)x[i]=i%2?std::numeric_limits<float>::infinity():.25f;cap.feed(x,nullptr,n,48000,42,8);assert(cap.read(f,42,8,0));for(int i=0;i<n;++i){assert(std::isfinite(f.l[i]));assert(f.l[i]==f.r[i]);}
    IdentitySignalDisplay d;for(int i=0;i<60;++i)d.accept(f,true);assert(d.filled==40&&d.head==20);d.clear();assert(d.frame.type==0&&d.filled==0);
    // Concurrent publish/read stress: no mixed frames, no invalid payloads.
    cap.reset();std::atomic<bool> done{false};std::thread producer([&]{float a[n],b[n];for(int j=1;j<3000;++j){float v=float(j%15+1);std::fill_n(a,n,v);std::fill_n(b,n,-v);cap.feed(a,b,n,12800,42,7);}done.store(true,std::memory_order_release);});uint32_t seq=0;int seen=0;while(!done.load(std::memory_order_acquire)){if(cap.read(f,42,7,seq)){seq=f.sequence;++seen;for(int i=0;i<n;++i)assert(f.l[i]==f.l[0]&&f.r[i]==-f.l[0]);}}producer.join();assert(cap.read(f,42,7,0));std::printf("Identity telemetry: five rates, odd chunks, mono, antiphase FFT and %d coherent concurrent frames passed\n",seen);
}

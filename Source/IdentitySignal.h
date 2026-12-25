#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
namespace skl::ui {
// Bounded, UI-only samples. Audio never waits for the editor. Publish a small
// stereo frame at <=25 Hz; a reader discards an interrupted snapshot. No heap.
struct IdentitySignalFrame {
    static constexpr int size=512, bands=24;
    std::array<float,size> l{},r{};
    float rate=48000; uint32_t revision=0,sequence=0; int type=0;
};
class IdentitySignalCapture {
public:
    void reset() noexcept { count=skip=0;lastType=0; if(type.load(std::memory_order_relaxed)!=0){begin();type.store(0,std::memory_order_relaxed);end();} }
    void feed(const float* l,const float* r,int n,float fs,int t,uint32_t rev) noexcept {
        if(!l||n<=0||!std::isfinite(fs)||fs<1000.f)return;
        if(t!=lastType||rev!=lastRevision){reset();lastType=t;lastRevision=rev;}
        if(skip>0){const int k=std::min(n,skip);l+=k;if(r)r+=k;n-=k;skip-=k;}
        const int take=std::min(n,IdentitySignalFrame::size-count);
        for(int i=0;i<take;++i){const float x=clean(l[i]);left[count+i]=x;right[count+i]=r?clean(r[i]):x;}
        count+=take;
        if(count==IdentitySignalFrame::size){begin();for(int i=0;i<count;++i){publishedL[i].store(left[i],std::memory_order_relaxed);publishedR[i].store(right[i],std::memory_order_relaxed);}rate.store(fs,std::memory_order_relaxed);revision.store(rev,std::memory_order_relaxed);type.store(t,std::memory_order_relaxed);end();count=0;skip=std::max(0,int(std::min(fs,768000.f)/25.f)-IdentitySignalFrame::size-(n-take));}
    }
    bool read(IdentitySignalFrame& out,int expected,uint32_t rev,uint32_t after) const noexcept {
        const auto a=seq.load(std::memory_order_acquire);if((a&1u)||a==after||type.load(std::memory_order_relaxed)!=expected||revision.load(std::memory_order_relaxed)!=rev)return false;
        IdentitySignalFrame f;f.type=expected;f.revision=rev;f.sequence=a;f.rate=rate.load(std::memory_order_relaxed);
        for(int i=0;i<f.size;++i){f.l[i]=publishedL[i].load(std::memory_order_relaxed);f.r[i]=publishedR[i].load(std::memory_order_relaxed);}
        std::atomic_thread_fence(std::memory_order_acquire);if(seq.load(std::memory_order_acquire)!=a)return false;out=f;return true;
    }
private:
    static_assert(std::atomic<float>::is_always_lock_free&&std::atomic<uint32_t>::is_always_lock_free,"UI telemetry must be lock-free");
    static float clean(float x)noexcept{return std::isfinite(x)?std::clamp(x,-16.f,16.f):0.f;}
    void begin()noexcept{seq.fetch_add(1,std::memory_order_acq_rel);} void end()noexcept{seq.fetch_add(1,std::memory_order_release);}
    std::array<float,IdentitySignalFrame::size> left{},right{};
    std::array<std::atomic<float>,IdentitySignalFrame::size> publishedL{},publishedR{};
    std::atomic<uint32_t> seq{0},revision{0};std::atomic<int> type{0};std::atomic<float> rate{48000};
    int count=0,skip=0,lastType=0;uint32_t lastRevision=0;
};
// Hann-windowed stereo FFT, exclusively on the message thread. Bands are
// logarithmic 200 Hz–min(20 kHz, Nyquist); no invented spectral energy.
inline std::array<float,IdentitySignalFrame::bands> identitySpectrum(const IdentitySignalFrame& f) noexcept {
    constexpr int n=IdentitySignalFrame::size,b=IdentitySignalFrame::bands;constexpr float pi=3.14159265358979323846f;
    std::array<float,n/2+1> power{};
    for(const auto* channel:{&f.l,&f.r}){
        std::array<std::complex<float>,n> a{};
        for(int i=0,j=0;i<n;++i){a[j]=(*channel)[i]*(.5f-.5f*std::cos(2*pi*i/(n-1)));int bit=n>>1;for(;bit&&(j&bit);bit>>=1)j^=bit;j^=bit;}
        for(int m=2;m<=n;m*=2){const std::complex<float> w(std::cos(-2*pi/m),std::sin(-2*pi/m));for(int k=0;k<n;k+=m){std::complex<float> z(1,0);for(int j=0;j<m/2;++j){auto u=a[k+j],v=a[k+j+m/2]*z;a[k+j]=u+v;a[k+j+m/2]=u-v;z*=w;}}}
        for(int i=0;i<=n/2;++i)power[i]+=.5f*std::norm(a[i])*(16.f/(n*n));
    }
    const float fs=std::clamp(std::isfinite(f.rate)?f.rate:48000.f,1000.f,768000.f),top=std::min(20000.f,fs*.5f);std::array<float,b> out{};
    for(int j=0;j<b;++j){const float low=200.f*std::pow(top/200.f,float(j)/b),high=200.f*std::pow(top/200.f,float(j+1)/b);int first=std::clamp(int(std::ceil(low*n/fs)),1,n/2),last=std::clamp(int(std::floor(high*n/fs)),first,n/2);float peak=0;for(int k=first;k<=last;++k)peak=std::max(peak,power[k]);out[j]=std::clamp(10.f*std::log10(std::max(1e-8f,peak)),-80.f,6.f);}
    return out;
}
struct IdentitySignalDisplay {
    static constexpr int columns=40;
    IdentitySignalFrame frame;std::array<std::array<float,IdentitySignalFrame::bands>,columns> history{};int head=0,filled=0;
    void clear() noexcept {frame={};head=filled=0;}
    void accept(const IdentitySignalFrame& f,bool spectrum){frame=f;if(spectrum){history[head]=identitySpectrum(f);head=(head+1)%columns;filled=std::min(columns,filled+1);}}
};
}

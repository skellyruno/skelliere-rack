#pragma once
#include "Dsp.h"
#include <complex>
#include <memory>
namespace skl {
// Selected-Crypt analysis only. Audio thread writes a bounded SPSC frame;
// the message thread performs the FFT. No locks, allocation or FFT in process().
class CryptSpectrum {
public:
    struct Result {float lufs=-120.f;std::array<float,4> bands{{-120,-120,-120,-120}};};
    void reset() noexcept {if(token)epoch.fetch_add(1,std::memory_order_release);token=0;count=0;capturing=false;power=0;shelf.reset();hp.reset();}
    void begin(std::uint64_t t,std::uint32_t rev,double sr) noexcept {
        if(token==t&&revision==rev&&rate==sr)return;
        reset();token=t;revision=rev;rate=std::clamp(std::isfinite(sr)?sr:48000.,8000.,384000.);
        length=std::clamp(int(std::round(.4*rate)),1,153600);
        fftLength=2048;while(fftLength<8192&&double(fftLength)<rate*.042)fftLength*=2;
        // BS.1770 K-weighting: pre-filter high shelf and RLB high pass.
        const double k=std::tan(kPi*1681.974450955533/rate),q=.7071752369554196;
        const double vh=std::pow(10.,3.999843853973347/20.),vb=std::pow(vh,.4996667741545416),a0=1.+k/q+k*k;
        shelf.set(vh+vb*k/q+k*k,2.*(k*k-vh),vh-vb*k/q+k*k,a0,2.*(k*k-1.),1.-k/q+k*k);
        const double h=std::tan(kPi*38.13547087602444/rate),hq=.5003270373238773,ha=1.+h/hq+h*h;
        hp.set(ha,-2.*ha,ha,ha,2.*(h*h-1.),1.-h/hq+h*h);
    }
    void feed(const float* l,const float* r,int n) noexcept {
        if(!token||n<=0)return;
        for(int i=0;i<n;++i){
            if(count==0)capturing=!ready.load(std::memory_order_acquire);
            const float a=sane(l[i]),b=r?sane(r[i]):0.f;
            const float x=hp.process(0,shelf.process(0,a)),y=r?hp.process(1,shelf.process(1,b)):0.f;
            power+=double(x)*x+double(y)*y;
            if(capturing&&count>=length-fftLength){const auto i=size_t(count-(length-fftLength));frame->left[i]=a;frame->right[i]=b;}
            if(++count==length){
                if(capturing){frame->token=token;frame->revision=revision;frame->epoch=epoch.load(std::memory_order_relaxed);frame->rate=rate;frame->n=fftLength;frame->channels=r?2:1;frame->lufs=float(-.691+10.*std::log10(std::max(1.e-12,power/length)));ready.store(true,std::memory_order_release);}
                count=0;power=0;capturing=false;
            }
        }
    }
    // Single message-thread consumer. Release the frame even if it is stale.
    bool read(std::uint64_t t,std::uint32_t rev,Result& result) {
        if(!ready.load(std::memory_order_acquire))return false;
        const auto before=epoch.load(std::memory_order_acquire);const bool match=frame->token==t&&frame->revision==rev&&frame->epoch==before;
        if(match){
            Result out;out.lufs=std::max(-120.f,frame->lufs);std::array<double,4> sum{};
            for(int c=0;c<frame->channels;++c){
                const auto& src=c?frame->right:frame->left;const int n=frame->n;
                std::vector<std::complex<double>> x(size_t(n),std::complex<double>{});double windowPower=0;
                for(int i=0;i<n;++i){const double w=.5-.5*std::cos(2*kPi*i/n);windowPower+=w*w;x[size_t(i)]=src[size_t(i)]*w;}
                for(int i=1,j=0;i<n;++i){int bit=n>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j)std::swap(x[size_t(i)],x[size_t(j)]);}
                for(int len=2;len<=n;len*=2){const auto base=std::polar(1.,-2*kPi/len);for(int i=0;i<n;i+=len){std::complex<double> w(1.,0.);for(int j=0;j<len/2;++j){const auto a=x[size_t(i+j)],b=w*x[size_t(i+j+len/2)];x[size_t(i+j)]=a+b;x[size_t(i+j+len/2)]=a-b;w*=base;}}}
                for(int i=1;i<=n/2;++i){const double f=frame->rate*i/n;if(f<20||f>20000)continue;const int band=f<250?0:f<2000?1:f<6000?2:3;sum[size_t(band)]+=(i==n/2?1.:2.)*std::norm(x[size_t(i)])/(n*windowPower*frame->channels);}
            }
            for(int i=0;i<4;++i)out.bands[size_t(i)]=float(10.*std::log10(std::max(1.e-12,sum[size_t(i)])));
            result=out;
        }
        ready.store(false,std::memory_order_release);return match&&epoch.load(std::memory_order_acquire)==before;
    }
private:
    struct Frame {std::array<float,8192>left{},right{};std::uint64_t token=0;std::uint32_t revision=0,epoch=0;int n=0,channels=0;double rate=0;float lufs=0;};
    std::unique_ptr<Frame> frame=std::make_unique<Frame>();std::atomic<bool> ready{false};std::atomic<std::uint32_t> epoch{0};
    std::uint64_t token=0;std::uint32_t revision=0;double rate=0,power=0;int length=0,fftLength=0,count=0;bool capturing=false;Biquad shelf,hp;
};
}

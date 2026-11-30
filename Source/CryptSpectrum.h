#pragma once
#include "Dsp.h"
#include <complex>
#include <memory>
namespace skl {
// Selected-Crypt analysis only. Audio thread writes a bounded SPSC frame;
// the message thread performs the FFT. No locks, allocation or FFT in process().
class CryptSpectrum {
public:
    static constexpr int graphBins=32;
    struct Result {float lufs=-120.f,integrated=-120.f;std::array<float,4> bands{{-120,-120,-120,-120}};std::array<float,graphBins> graph{};};
    void reset() noexcept {if(!token)return;epoch.fetch_add(1,std::memory_order_release);token=0;count=0;capturing=false;power=0;blocks={};blockCount=0;blockPos=0;histPower={};histCount={};totalPower=0;totalCount=0;lowBin=binCount;highBin=-1;shelf.reset();hp.reset();}
    void begin(std::uint64_t t,std::uint32_t rev,double sr) noexcept {
        if(token==t&&revision==rev&&rate==sr)return;
        reset();token=t;revision=rev;rate=std::clamp(std::isfinite(sr)?sr:48000.,8000.,384000.);
        length=std::clamp(int(std::round(.1*rate)),1,38400);
        fftLength=2048;while(fftLength<8192&&double(fftLength)<rate*.042)fftLength*=2;while(fftLength>length)fftLength/=2;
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
                blocks[size_t(blockPos)]=power/length;blockPos=(blockPos+1)%4;blockCount=std::min(4,blockCount+1);
                if(blockCount==4){double mean=0;for(double v:blocks)mean+=v*.25;const float momentary=loudness(mean);record(mean,momentary);
                    if(capturing){frame->token=token;frame->revision=revision;frame->epoch=epoch.load(std::memory_order_relaxed);frame->rate=rate;frame->n=fftLength;frame->channels=r?2:1;frame->lufs=momentary;frame->integrated=integrated();ready.store(true,std::memory_order_release);}}
                count=0;power=0;capturing=false;
            }
        }
    }
    // Single message-thread consumer. Release the frame even if it is stale.
    bool read(std::uint64_t t,std::uint32_t rev,Result& result) {
        if(!ready.load(std::memory_order_acquire))return false;
        const auto before=epoch.load(std::memory_order_acquire);const bool match=frame->token==t&&frame->revision==rev&&frame->epoch==before;
        if(match){
            Result out;out.lufs=std::max(-120.f,frame->lufs);out.integrated=frame->integrated;std::array<double,4> sum{};std::array<double,graphBins> graph{};
            for(int c=0;c<frame->channels;++c){
                const auto& src=c?frame->right:frame->left;const int n=frame->n;
                std::vector<std::complex<double>> x(size_t(n),std::complex<double>{});double windowPower=0;
                for(int i=0;i<n;++i){const double w=.5-.5*std::cos(2*kPi*i/n);windowPower+=w*w;x[size_t(i)]=src[size_t(i)]*w;}
                for(int i=1,j=0;i<n;++i){int bit=n>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j)std::swap(x[size_t(i)],x[size_t(j)]);}
                for(int len=2;len<=n;len*=2){const auto base=std::polar(1.,-2*kPi/len);for(int i=0;i<n;i+=len){std::complex<double> w(1.,0.);for(int j=0;j<len/2;++j){const auto a=x[size_t(i+j)],b=w*x[size_t(i+j+len/2)];x[size_t(i+j)]=a+b;x[size_t(i+j+len/2)]=a-b;w*=base;}}}
                for(int i=1;i<=n/2;++i){const double f=frame->rate*i/n;if(f<20||f>20000)continue;const int band=f<250?0:f<2000?1:f<6000?2:3;const double energy=(i==n/2?1.:2.)*std::norm(x[size_t(i)])/(n*windowPower*frame->channels);sum[size_t(band)]+=energy;const int bin=std::clamp(int(graphBins*std::log(f/20.)/std::log(1000.)),0,graphBins-1);graph[size_t(bin)]+=energy;}
            }
            for(int i=0;i<4;++i)out.bands[size_t(i)]=float(10.*std::log10(std::max(1.e-12,sum[size_t(i)])));
            for(int i=0;i<graphBins;++i)out.graph[size_t(i)]=float(10.*std::log10(std::max(1.e-12,graph[size_t(i)])));
            result=out;
        }
        ready.store(false,std::memory_order_release);return match&&epoch.load(std::memory_order_acquire)==before;
    }
private:
    // 400 ms blocks with 75% overlap. Absolute gate -70 LUFS, relative gate
    // -10 LU. Fixed 0.1 LU bins approximate only the relative gate boundary;
    // sums retain the exact linear energy of each accepted block.
    static constexpr int binCount=1201;
    static float loudness(double v) noexcept{return float(-.691+10.*std::log10(std::max(1.e-12,v)));}
    void record(double v,float lu) noexcept {if(lu< -70.f)return;const int i=std::clamp(int((lu+70.f)*10.f),0,binCount-1);histPower[size_t(i)]+=v;++histCount[size_t(i)];totalPower+=v;++totalCount;lowBin=std::min(lowBin,i);highBin=std::max(highBin,i);}
    float integrated() const noexcept {if(!totalCount)return -120.f;const float threshold=std::max(-70.f,loudness(totalPower/double(totalCount))-10.f);const int first=std::max(lowBin,std::clamp(int(std::ceil((threshold+70.f)*10.f-.5f)),0,binCount-1));double sum=0;std::uint64_t n=0;for(int i=first;i<=highBin;++i){sum+=histPower[size_t(i)];n+=histCount[size_t(i)];}return n?loudness(sum/double(n)):-120.f;}
    std::array<double,4> blocks{};int blockCount=0,blockPos=0;std::array<double,binCount> histPower{};std::array<std::uint64_t,binCount> histCount{};double totalPower=0;std::uint64_t totalCount=0;int lowBin=binCount,highBin=-1;
    struct Frame {std::array<float,8192>left{},right{};std::uint64_t token=0;std::uint32_t revision=0,epoch=0;int n=0,channels=0;double rate=0;float lufs=0,integrated=-120.f;};
    std::unique_ptr<Frame> frame=std::make_unique<Frame>();std::atomic<bool> ready{false};std::atomic<std::uint32_t> epoch{0};
    std::uint64_t token=0;std::uint32_t revision=0;double rate=0,power=0;int length=0,fftLength=0,count=0;bool capturing=false;Biquad shelf,hp;
};
}

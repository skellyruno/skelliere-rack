#pragma once
// Offline, bounded key inference. No allocation or FFT on the audio callback.
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>
#include <cstddef>
namespace skl {
struct KeySuggestion {
    enum class Status { insufficientAudio, insufficientVariety, ambiguous, suggestion };
    struct Candidate { int root=-1, mode=-1; double score=0; };
    Status status=Status::insufficientAudio;
    std::array<Candidate,3> candidates{}; double margin=0; int frames=0;
};
class KeyAnalyzer {
public:
    explicit KeyAnalyzer(double sr):rate(sr) {
        if(!std::isfinite(rate)||rate<8000||rate>384000)return;
        n=1;while(n<rate*.5)n*=2;
        window.resize(n); work.resize(n); power.resize(n/2+1);
        for(int i=0;i<n;++i)window[i]=.5-.5*std::cos(2*pi*i/(n-1));
    }
    int windowSize() const noexcept{return n;}
    // Independent channel spectra: opposite-polarity stereo must not cancel.
    bool add(const float* left,const float* right=nullptr){
        if(n==0||!left)return false;
        std::fill(power.begin(),power.end(),0.); double energy=0;
        for(const float* src:{left,right}){
            if(!src)continue;
            for(int i=0;i<n;++i){if(!std::isfinite(src[i]))return false;energy+=double(src[i])*src[i];work[i]=double(src[i])*window[i];}
            fft();for(int i=0;i<=n/2;++i)power[i]+=std::norm(work[i]);
        }
        if(energy/(n*(right?2.:1.))<1.e-10)return true;
        for(auto& p:power)p=std::sqrt(p/(right?2.:1.));
        const auto threshold=std::max(1.e-12,*std::max_element(power.begin(),power.end())*.025);
        std::array<double,12> frame{}; double sum=0;
        const int low=std::max(1,int(std::ceil(55*n/rate))),high=std::min(n/2,int(std::ceil(std::min(2200.,rate*.45)*n/rate)));
        for(int k=low;k<high;++k){if(power[k]<=threshold||power[k]<=power[k-1]||power[k]<power[k+1])continue;
            const double a=std::log(std::max(power[k-1],1.e-15)),b=std::log(std::max(power[k],1.e-15)),c=std::log(std::max(power[k+1],1.e-15));
            const double delta=std::clamp(.5*(a-c)/std::min(a-2*b+c,-1.e-12),-.5,.5);
            const double midi=69+12*std::log2((k+delta)*rate/(n*440.));const int note=int(std::lround(midi));const double d=midi-note;
            const double w=std::pow(power[k],.7)*std::exp(-3*d*d);frame[(note%12+12)%12]+=w;sum+=w;
        }
        if(sum>0){for(int i=0;i<12;++i)chroma[i]+=frame[i]/sum;++frames;}return true;
    }
    KeySuggestion result() const{
        KeySuggestion out;out.frames=frames;if(frames<4)return out;
        int variety=0;double norm=0;std::array<double,12> center{};
        for(int i=0;i<12;++i){const double x=chroma[i]/frames;variety+=x>.045;center[i]=x-1./12;norm+=center[i]*center[i];}
        if(variety<4||norm<1.e-16){out.status=KeySuggestion::Status::insufficientVariety;return out;}
        constexpr double profiles[2][12]={{6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88},{6.33,2.68,3.52,5.38,2.60,3.53,2.54,4.75,3.98,2.69,3.34,3.17}};
        std::array<KeySuggestion::Candidate,24> scores{};
        for(int mode=0;mode<2;++mode){double mean=0;for(double p:profiles[mode])mean+=p/12;for(int root=0;root<12;++root){double dot=0,pnorm=0;for(int i=0;i<12;++i){const double p=profiles[mode][(i-root+12)%12]-mean;dot+=p*center[i];pnorm+=p*p;}scores[mode*12+root]={root,mode,dot/std::sqrt(norm*pnorm)};}}
        std::stable_sort(scores.begin(),scores.end(),[](const auto& a,const auto& b){return a.score>b.score;});for(int i=0;i<3;++i)out.candidates[i]=scores[i];out.margin=scores[0].score-scores[1].score;
        out.status=out.margin>=.05&&scores[0].score>=.5?KeySuggestion::Status::suggestion:KeySuggestion::Status::ambiguous;return out;
    }
private:
    void fft(){for(int i=1,j=0;i<n;++i){int bit=n>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j)std::swap(work[i],work[j]);}for(int len=2;len<=n;len*=2){const auto base=std::polar(1.,-2*pi/len);for(int i=0;i<n;i+=len){std::complex<double>w(1.,0.);for(int j=0;j<len/2;++j){const auto a=work[i+j],b=w*work[i+j+len/2];work[i+j]=a+b;work[i+j+len/2]=a-b;w*=base;}}}}
    static constexpr double pi=3.14159265358979323846;double rate;int n=0,frames=0;std::array<double,12>chroma{};std::vector<double>window,power;std::vector<std::complex<double>>work;
};
}

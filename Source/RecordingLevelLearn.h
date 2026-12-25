#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace skl {
// Analysis-only, isolated-vocal capture. No changes to the audio, no locks,
// allocations or reference audio. The user decides when the entire take has
// played and explicitly applies a fixed Input setting. Not a voice detector.
class RecordingLevelLearn {
public:
    static constexpr int inactive=-3, invalid=-2, waiting=-1;
    void prepare(double sr) noexcept {
        cancel();
        rate=std::clamp(std::isfinite(sr)?sr:48000.,8000.,384000.);
        frame=std::max(1,int(rate*.05));
        resetAudio(0);
    }
    struct Result {std::uint32_t generation=0;int tenths=inactive;bool updating=false;};
    // One packed atomic carries both generation and recommendation. An
    // audio-thread publish can never overwrite a cancel/new capture/apply.
    void begin() noexcept {
        auto old=state.load(std::memory_order_relaxed);
        while(!state.compare_exchange_weak(old,pack(std::uint32_t(old>>32)+1u,waiting),std::memory_order_acq_rel)){}
    }
    void cancel() noexcept {
        auto old=state.load(std::memory_order_relaxed);
        while(!state.compare_exchange_weak(old,pack(std::uint32_t(old>>32)+1u,inactive),std::memory_order_acq_rel)){}
    }
    Result result() const noexcept {return unpack(state.load(std::memory_order_acquire));}
    // Based on completed callbacks. Apply after stopping playback; an old
    // popup cannot commit a superseded recommendation.
    int consume(Result expected) noexcept {
        if(expected.tenths<0||expected.tenths>120)return waiting;
        auto old=pack(expected.generation,expected.tenths);
        if(!state.compare_exchange_strong(old,pack(expected.generation+1u,inactive),std::memory_order_acq_rel))return waiting;
        return expected.tenths;
    }
    // Audio thread only. Sample-rate dependent frames, fixed histogram with
    // 0.1 dB bins. Scan only after a frame changes or a new peak arrives.
    void observe(const float* l,const float* r,int count) noexcept {
        auto old=state.load(std::memory_order_acquire);
        const auto current=unpack(old);
        if(current.tenths==inactive||current.tenths==invalid||count<=0)return;
        // Reserve this callback while measuring. Apply may consume only an
        // idle completed result; a late peak in flight cannot be bypassed by
        // a click on an older popup. Begin/cancel can still invalidate us.
        const auto busy=old|busyBit;
        if(!state.compare_exchange_strong(old,busy,std::memory_order_acq_rel))return;
        old=busy;
        const auto generation=current.generation;
        if(audioGeneration!=generation)resetAudio(generation);
        if(!failed){
            for(int i=0;i<count;++i){
                const double a=l[i],b=r?r[i]:a;
                if(!std::isfinite(a)||!std::isfinite(b)||std::abs(a)>=1.||std::abs(b)>=1.||++total>std::uint64_t(rate*120.)) {failed=true;break;}
                peak=std::max(peak,std::max(std::abs(a),std::abs(b)));
                energy+=(a*a+b*b)*.5;
                if(++used==frame){
                    const double rms=std::sqrt(energy/used);
                    if(rms>=1.e-4){
                        const int bin=std::clamp(int(std::lround(200.*std::log10(rms)))+800,0,800);
                        ++hist[std::size_t(bin)];highest=std::max(highest,bin);
                        dirty=true;
                    }
                    used=0;energy=0.;
                }
            }
        }
        if(dirty){updateUpper();dirty=false;}
        int code=waiting;
        if(failed)code=invalid;
        else if(total>=std::uint64_t(rate*3.)&&active>=20&&peak>0.){
            const double maxBoost=std::max(0.,std::min({12.,-15.06-upperDb,-1.-20.*std::log10(peak)}));
            code=std::clamp(int(std::floor(maxBoost*10.+1.e-9)),0,120);
        }
        state.compare_exchange_strong(old,pack(generation,code),std::memory_order_acq_rel);
    }
private:
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free,
                  "Recording measurement requires lock-free atomics");
    static constexpr std::uint64_t busyBit=std::uint64_t(1)<<31;
    static constexpr std::uint64_t pack(std::uint32_t generation,int code) noexcept {
        return (std::uint64_t(generation)<<32)|std::uint32_t(code+3);
    }
    static constexpr Result unpack(std::uint64_t v) noexcept {return {std::uint32_t(v>>32),int(std::uint32_t(v&~busyBit))-3,(v&busyBit)!=0};}
    void resetAudio(std::uint32_t generation) noexcept {
        audioGeneration=generation;hist.fill(0);total=0;used=0;highest=0;active=0;
        energy=peak=0.;upperDb=0.;dirty=false;failed=false;
    }
    void updateUpper() noexcept {
        const int gate=std::max(0,highest-200);active=0;
        for(int i=gate;i<=highest;++i)active+=hist[std::size_t(i)];
        if(active==0)return;
        const double rank=.9*(active-1);const int lo=int(rank),hi=int(std::ceil(rank));
        int count=0,lower=gate,upper=gate;bool foundLower=false;
        for(int i=gate;i<=highest;++i){
            count+=hist[std::size_t(i)];
            if(!foundLower&&count>lo){lower=i;foundLower=true;}
            if(count>hi){upper=i;break;}
        }
        // Match linear RMS interpolation rather than interpolating dB.
        const double a=std::pow(10.,(lower-800)/200.),b=std::pow(10.,(upper-800)/200.);
        upperDb=20.*std::log10(a+(b-a)*(rank-lo));
    }
    std::atomic<std::uint64_t> state{0};
    std::uint32_t audioGeneration=0;
    std::uint64_t total=0;
    std::array<int,801> hist{};
    int frame=2400,used=0,highest=0,active=0;
    double rate=48000.,energy=0.,peak=0.,upperDb=0.;
    bool dirty=false,failed=false;
};
}

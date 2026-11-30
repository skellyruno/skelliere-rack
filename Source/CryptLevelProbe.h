#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include "RackCapacity.h"

namespace skl {
// Optional diagnostic for one crypt. No signal modification, dynamic memory,
// blocking, or file I/O. Accumulate actual input/output energy on the audio
// thread; publish completed windows to the editor with a coherent stamp.
struct CryptEnergy {
    double sum=0.,left=0.,right=0.,cross=0.;std::uint64_t samples=0;float peak=0.f;bool valid=true;
    void add(const float* l,const float* r,int frames) noexcept {
        for(int i=0;i<frames;++i){
            const float a=l[i],b=r?r[i]:a;
            if(!std::isfinite(a)||!std::isfinite(b)){valid=false;continue;}
            left+=double(a)*a;right+=double(b)*b;cross+=double(a)*b;sum+=double(a)*a+double(b)*b;samples+=2;
            peak=std::max(peak,std::max(std::abs(a),std::abs(b)));
        }
    }
    void append(const CryptEnergy& e) noexcept {sum+=e.sum;left+=e.left;right+=e.right;cross+=e.cross;samples+=e.samples;peak=std::max(peak,e.peak);valid=valid&&e.valid;}
};
class CryptLevelProbe {
public:
    struct Result {int slot=-1;std::uint32_t revision=0,sequence=0;float inDb=-120.f,outDb=-120.f,peakDb=-120.f,correlation=0.f,inputPeakDb=-120.f;};
    static int slot(std::uint64_t request) noexcept {return int(std::uint32_t(request))-1;}
    std::uint64_t request() const noexcept {return selection.load(std::memory_order_acquire);}
    int selected() const noexcept {return slot(request());}
    void select(int s) noexcept {
        s=s>=0&&s<kNumSlots?s:-1;
        auto old=request();
        while(!selection.compare_exchange_weak(old,((old>>32)+1u)<<32|std::uint32_t(s+1),std::memory_order_acq_rel)){}
    }
    // Audio thread or stopped processor only.
    void reset() noexcept {
        windowIn={};windowOut={};audioToken=0;audioRevision=0;
        if(publishedToken.load(std::memory_order_relaxed)!=0)publish(0,0,{},{});
    }
    void finish(std::uint64_t token,std::uint32_t rev,double sr,const CryptEnergy& in,const CryptEnergy& out) noexcept {
        if(slot(token)<0||request()!=token||!in.valid||!out.valid||in.samples==0||in.samples!=out.samples){reset();return;}
        if(audioToken!=token||audioRevision!=rev){reset();audioToken=token;audioRevision=rev;}
        windowIn.append(in);windowOut.append(out);
        // Stereo-equivalent count even for a mono input. Completed callback
        // windows may exceed 200 ms by at most one host block.
        if(double(windowIn.samples)>=.4*sr){publish(token,rev,windowIn,windowOut);windowIn={};windowOut={};}
    }
    bool read(std::uint32_t expectedRevision,Result& result) const noexcept {
        const auto token=request();if(slot(token)<0)return false;
        const auto a=sequence.load(std::memory_order_acquire);if(a&1u)return false;
        if(publishedToken.load(std::memory_order_relaxed)!=token||revision.load(std::memory_order_relaxed)!=expectedRevision)return false;
        Result next{slot(token),expectedRevision,a,inDb.load(std::memory_order_relaxed),outDb.load(std::memory_order_relaxed),peakDb.load(std::memory_order_relaxed),correlation.load(std::memory_order_relaxed),inputPeakDb.load(std::memory_order_relaxed)};
        std::atomic_thread_fence(std::memory_order_acquire);
        if(sequence.load(std::memory_order_acquire)!=a||request()!=token)return false;
        result=next;return true;
    }
private:
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free&&std::atomic<float>::is_always_lock_free,"Crypt telemetry must be lock-free");
    static float rmsDb(const CryptEnergy& e) noexcept {return e.samples?float(10.*std::log10(std::max(1.e-12,e.sum/double(e.samples)))):-120.f;}
    void publish(std::uint64_t token,std::uint32_t rev,const CryptEnergy& in,const CryptEnergy& out) noexcept {
        sequence.fetch_add(1,std::memory_order_acq_rel);
        publishedToken.store(token,std::memory_order_relaxed);revision.store(rev,std::memory_order_relaxed);
        inDb.store(rmsDb(in),std::memory_order_relaxed);outDb.store(rmsDb(out),std::memory_order_relaxed);
        peakDb.store(20.f*std::log10(std::max(1.e-6f,out.peak)),std::memory_order_relaxed);
        inputPeakDb.store(20.f*std::log10(std::max(1.e-6f,in.peak)),std::memory_order_relaxed);
        const double denom=std::sqrt(out.left*out.right);correlation.store(denom>1.e-18?float(std::clamp(out.cross/denom,-1.,1.)):0.f,std::memory_order_relaxed);
        sequence.fetch_add(1,std::memory_order_release);
    }
    std::atomic<std::uint64_t> selection{0},publishedToken{0};
    std::atomic<std::uint32_t> sequence{0},revision{0};
    std::atomic<float> inDb{-120.f},outDb{-120.f},peakDb{-120.f},correlation{0.f},inputPeakDb{-120.f};
    std::uint64_t audioToken=0;std::uint32_t audioRevision=0;
    CryptEnergy windowIn,windowOut;
};
}

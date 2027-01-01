#pragma once
// Skelliere Rack DSP. One class per module, all real-time safe: every allocation happens
// in prepare(), nothing allocates, locks or logs inside process().
// Knob values arrive normalised 0..1 and are converted with the table in Modules.h.
#include <JuceHeader.h>
#include <SkellCore/Core.h>
#include <SkellCore/backends/SkellyTuneBackend.h>
#if defined(SKELLIERE_SNAP_TRIAL)
#include <SnapCore.h>
#endif
#include <SkellCore/backends/deesser/PhraseAwareDetector.h>
#include "Modules.h"
#include "SlotDelayStorage.h"
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace skl {

constexpr double kPi = 3.14159265358979323846;
inline float db2g(float d) { return std::exp(d * 0.11512925465f); }
inline float g2db(float g) { return 20.0f * std::log10(std::max(g, 1.0e-6f)); }
inline float sane(float v) { return std::isfinite(v) ? v : 0.0f; }
inline float onePole(double sr, float ms) { return (float) std::exp(-1.0 / (std::max(0.05, (double) ms) * 0.001 * sr)); }

// ---------------------------------------------------------------- filters
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] = {0, 0}, z2[2] = {0, 0};
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    void set(double nb0, double nb1, double nb2, double a0, double na1, double na2) {
        b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
    }
    static double clampF(double sr, double f) { return std::clamp(f, 10.0, sr * 0.45); }
    void lowPass(double sr, double f, double q = 0.70710678) {
        const double w = 2 * kPi * clampF(sr, f) / sr, c = std::cos(w), s = std::sin(w), al = s / (2 * q);
        set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highPass(double sr, double f, double q = 0.70710678) {
        const double w = 2 * kPi * clampF(sr, f) / sr, c = std::cos(w), s = std::sin(w), al = s / (2 * q);
        set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void peaking(double sr, double f, double q, double dB) {
        const double A = std::pow(10.0, dB / 40), w = 2 * kPi * clampF(sr, f) / sr, c = std::cos(w), s = std::sin(w), al = s / (2 * q);
        set(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowShelf(double sr, double f, double dB) {
        const double A = std::pow(10.0, dB / 40), w = 2 * kPi * clampF(sr, f) / sr, c = std::cos(w), s = std::sin(w);
        const double beta = 2 * std::sqrt(A) * (s / std::sqrt(2.0));
        set(A * ((A + 1) - (A - 1) * c + beta), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - beta),
            (A + 1) + (A - 1) * c + beta, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - beta);
    }
    void highShelf(double sr, double f, double dB) {
        const double A = std::pow(10.0, dB / 40), w = 2 * kPi * clampF(sr, f) / sr, c = std::cos(w), s = std::sin(w);
        const double beta = 2 * std::sqrt(A) * (s / std::sqrt(2.0));
        set(A * ((A + 1) + (A - 1) * c + beta), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - beta),
            (A + 1) - (A - 1) * c + beta, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - beta);
    }
    inline float process(int ch, float x) {
        const double in = x, y = b0 * in + z1[ch];
        z1[ch] = b1 * in - a1 * y + z2[ch];
        z2[ch] = b2 * in - a2 * y;
        return (float) y;
    }
};

// Each slot can reuse its delay history allocation between mutually exclusive
// modules. All lines belonging to one module receive disjoint slices; no
// allocation or ownership changes occur in the audio callback.
struct DelayLine {
    void prepare(int size) {
        count=std::max(8,size);
        if(auto* arena=preparingSlotDelayArena){storage=arena->storage;offset=arena->reserve(std::size_t(count));}
        else {storage=std::make_shared<SlotDelayArena::Storage>(std::size_t(count),0.f);offset=0;}
        clear();
    }
    // History is invalid until overwritten after a reset. This is equivalent
    // to clearing every sample but avoids large callback-time memset spikes.
    void clear() noexcept {w=0;valid=0;}
    int size() const noexcept {return count;}
    inline void write(float x) noexcept {(*storage)[offset+std::size_t(w)]=x;if(++w>=count)w=0;if(valid<count)++valid;}
    // Preserve the newest complete ring even if the incoming block exceeds it.
    void writeBlock(const float* input,int n) noexcept {
        if(n<=0)return;
        if(n>=count){const int skipped=n-count;w=int((std::int64_t(w)+skipped)%count);input+=skipped;n=count;}
        const int first=std::min(n,count-w);
        auto* data=storage->data()+offset;
        std::copy_n(input,first,data+w);
        if(n>first)std::copy_n(input+first,n-first,data);
        w=int((std::int64_t(w)+n)%count);valid+=std::min(n,count-valid);
    }
    inline float sampleBehind(int d) const noexcept {
        if(d<0||d>=valid)return 0.f;
        int p=w-1-d;if(p<0)p+=count;return (*storage)[offset+std::size_t(p)];
    }
    // Contiguous four-point read for pitch-shift interpolation. Keep the
    // original logical-clear semantics near the warm-up and wrap boundaries.
    inline std::array<float,4> fourBehind(int d) const noexcept {
        if(d>=0 && d<=valid-4){
            int p=w-1-d;if(p<0)p+=count;
            if(p>=3){const auto* end=storage->data()+offset+std::size_t(p);return {end[0],end[-1],end[-2],end[-3]};}
        }
        return {sampleBehind(d),sampleBehind(d+1),sampleBehind(d+2),sampleBehind(d+3)};
    }
    inline float read(float d) const noexcept {
        d=std::clamp(d,1.f,float(count-2));const int i=int(d);const float fr=d-float(i);
        return sampleBehind(i)*(1-fr)+sampleBehind(i+1)*fr;
    }
private:
    std::shared_ptr<SlotDelayArena::Storage> storage;std::size_t offset=0;int count=0,w=0,valid=0;
};

// ---------------------------------------------------------------- latency-aligned rack bypass
// Keeps a shadow copy of the untouched input running even while the rack is active.
// Bypass All can then output the same host-compensated latency as the Tune path,
// without allocations or reconfiguring the delay line inside the audio callback.
class LatencyAlignedBypass {
public:
    void prepare(int maximumDelaySamples) {
        maxDelay = std::max(0, maximumDelaySamples);
        for (auto& line : lines) line.prepare(maxDelay + 8);
    }
    void reset() { for (auto& line : lines) line.clear(); }
    void process(juce::AudioBuffer<float>& b, int delaySamples, bool bypass) {
        const int delay = std::clamp(delaySamples, 0, maxDelay);
        const int channels = std::min(2, b.getNumChannels());
        for (int ch = 0; ch < channels; ++ch) {
            auto& line = lines[ch];
            float* data = b.getWritePointer(ch);
            if(!bypass||delay==0){
                for(int i=0;i<b.getNumSamples();++i)line.write(std::isfinite(data[i])?data[i]:0.f);
                continue;
            }
            for (int i = 0; i < b.getNumSamples(); ++i) {
                const float input = std::isfinite(data[i])?data[i]:0.f;
                line.write(input);
                if (bypass)
                    data[i] = delay == 0 ? input : line.read((float) delay);
            }
        }
    }
private:
    DelayLine lines[2];
    int maxDelay = 0;
};

// ---------------------------------------------------------------- base
class ModuleBase {
public:
    virtual ~ModuleBase() = default;
    virtual void prepare(double sr, int maxBlock, int channels) = 0;
    virtual void reset() = 0;
    // k = six normalised knob values. active=false means the slot is switched off.
    virtual void process(juce::AudioBuffer<float>& b, const float* k, bool active) = 0;
    virtual float meter() const { return 0.0f; }   // gain reduction in dB, read by the UI thread
    virtual int latency() const { return 0; }
    virtual void setTempo(double) noexcept {}
    virtual void setTransport(double bpm,double,int,int,bool) noexcept {setTempo(bpm);}
};

// ---------------------------------------------------------------- Quad EQ
class QuadEq final : public ModuleBase {
public:
    void prepare(double s, int, int) override { sr = s; reset(); }
    void reset() override { for (auto& f : f_) f.reset(); }
    void process(juce::AudioBuffer<float>& b, const float* k, bool active) override {
        if (!active) return;
        const float hpf = realOf(Eq, 0, k);
        useHp = hpf > 22.0f;
        if (useHp) f_[0].highPass(sr, hpf);
        f_[1].lowShelf(sr, 100.0, realOf(Eq, 1, k));
        f_[2].peaking(sr, 400.0, 1.0, realOf(Eq, 2, k));
        f_[3].peaking(sr, 3000.0, 1.0, realOf(Eq, 3, k));
        f_[4].highShelf(sr, 10000.0, realOf(Eq, 4, k));
        const int n = b.getNumSamples();
        for (int c = 0; c < std::min(2, b.getNumChannels()); ++c) {
            float* d = b.getWritePointer(c);
            for (int i = 0; i < n; ++i) {
                float x = d[i];
                if (useHp) x = f_[0].process(c, x);
                for (int s = 1; s < 5; ++s) x = f_[s].process(c, x);
                d[i] = x;
            }
        }
    }
private:
    double sr = 48000; bool useHp = false; Biquad f_[5];
};

// ---------------------------------------------------------------- Compressor
class Compressor final : public ModuleBase {
public:
    void prepare(double s, int, int) override { sr = s; reset(); }
    void reset() override { gr = 0; pk = 0; meterV.store(0); }
    void process(juce::AudioBuffer<float>& b, const float* k, bool active) override {
        if (!active) { meterV.store(0); return; }
        const float thresh = realOf(Comp, 0, k), ratio = realOf(Comp, 1, k);
        const float att = onePole(sr, realOf(Comp, 2, k)), rel = onePole(sr, realOf(Comp, 3, k));
        const float makeup = realOf(Comp, 4, k), slope = 1.0f - 1.0f / std::max(1.0f, ratio);
        const float follow = onePole(sr, 8.0f);   // peak follower: instant attack, 8 ms fall, so low notes don't ripple the gain
        const int n = b.getNumSamples(), ch = std::min(2, b.getNumChannels());
        float* d[2] = {b.getWritePointer(0), ch > 1 ? b.getWritePointer(1) : nullptr};
        for (int i = 0; i < n; ++i) {
            const float raw0 = d[0][i];
            float in = std::isfinite(raw0) ? std::fabs(raw0) : 0.0f;
            if (ch > 1) {
                const float raw1 = d[1][i];
                if (std::isfinite(raw1)) in = std::max(in, std::fabs(raw1));
            }
            pk = std::min(1e10f, std::max(in, pk * follow));
            const float over = g2db(pk) - thresh;
            float tgt;
            if (over <= -3.0f) tgt = 0.0f;
            else if (over >= 3.0f) tgt = over * slope;
            else { const float x = over + 3.0f; tgt = slope * x * x / 12.0f; }
            gr = tgt > gr ? att * gr + (1 - att) * tgt : rel * gr + (1 - rel) * tgt;
            const float g = db2g(makeup - gr);
            for (int c = 0; c < ch; ++c) d[c][i] *= g;
        }
        meterV.store(gr);
    }
    float meter() const override { return meterV.load(); }
private:
    double sr = 48000; float gr = 0, pk = 0; std::atomic<float> meterV{0};
};

// ---------------------------------------------------------------- De-esser
// Split-band (Linkwitz-Riley 4th order). The high band is turned down only when its level
// exceeds what the phrase-aware detector learned as "normal" sibilance for the current phrase.
class DeEsser final : public ModuleBase {
public:
    void prepare(double s, int, int) override { sr = s; det.prepare(s); reset(); }
    void reset() override { for (auto& f : lp) f.reset(); for (auto& f : hp) f.reset(); det.reset(); env = 0; gr = 0; meterV.store(0); }
    void process(juce::AudioBuffer<float>& b, const float* k, bool active) override {
        if (!active) { meterV.store(0); return; }
        const float freq = realOf(DeEss, 0, k), thr = realOf(DeEss, 1, k), ratio = realOf(DeEss, 2, k);
        for (int s = 0; s < 2; ++s) { lp[s].lowPass(sr, freq); hp[s].highPass(sr, freq); }
        const float slope = 1.0f - 1.0f / std::max(1.0f, ratio);
        const float envA = onePole(sr, 2.0f), envR = onePole(sr, 16.0f), grA = onePole(sr, 1.0f), grR = onePole(sr, 40.0f);
        const int n = b.getNumSamples(), ch = std::min(2, b.getNumChannels());
        float* d[2] = {b.getWritePointer(0), ch > 1 ? b.getWritePointer(1) : nullptr};
        for (int i = 0; i < n; ++i) {
            float low[2] = {0, 0}, high[2] = {0, 0};
            double broad = 0, det_ = 0;
            for (int c = 0; c < ch; ++c) {
                const float x = d[c][i];
                low[c] = lp[1].process(c, lp[0].process(c, x));
                high[c] = hp[1].process(c, hp[0].process(c, x));
                broad = std::max(broad, (double) std::fabs(x));
                det_ = std::max(det_, (double) std::fabs(high[c]));
            }
            const float da = (float) det_;
            env = da > env ? envA * env + (1 - envA) * da : envR * env + (1 - envR) * da;
            const auto dec = det.process(broad, det_, thr, 6.0);
            const float level = g2db(env);
            // Before the first S of a phrase is learned, fall back to the Thresh knob as an absolute level.
            const float limit = dec.eligible ? (float) dec.thresholdDb : (dec.ready ? 1.0e9f : thr);
            const float tgt = std::max(0.0f, (level - limit) * slope);
            gr = tgt > gr ? grA * gr + (1 - grA) * tgt : grR * gr + (1 - grR) * tgt;
            const float g = db2g(-gr);
            for (int c = 0; c < ch; ++c) d[c][i] = low[c] + high[c] * g;
        }
        meterV.store(gr);
    }
    float meter() const override { return meterV.load(); }
private:
    double sr = 48000; Biquad lp[2], hp[2]; skellcore::deesser::PhraseAwareDetector det;
    float env = 0, gr = 0; std::atomic<float> meterV{0};
};

// ---------------------------------------------------------------- Saturation
class Saturator final : public ModuleBase {
public:
    void prepare(double s, int, int) override { sr = s; reset(); }
    void reset() override { lp[0] = lp[1] = 0; xp[0] = xp[1] = yp[0] = yp[1] = 0; }
    void process(juce::AudioBuffer<float>& b, const float* k, bool active) override {
        if (!active) return;
        const float pre = db2g(realOf(Sat, 0, k)), tone = realOf(Sat, 1, k), mix = realOf(Sat, 2, k);
        const float a = (float) std::exp(-2.0 * kPi * tone / sr), wetG = 0.5f / std::sqrt(pre), off = std::tanh(0.2f);
        const int n = b.getNumSamples();
        for (int c = 0; c < std::min(2, b.getNumChannels()); ++c) {
            float* d = b.getWritePointer(c);
            for (int i = 0; i < n; ++i) {
                const float x = d[i];
                float y = (std::tanh(2.0f * x * pre + 0.2f) - off) / 0.97f;
                // remove the DC the asymmetric curve creates
                const float hpOut = y - xp[c] + 0.995f * yp[c]; xp[c] = y; yp[c] = hpOut; y = hpOut;
                lp[c] = (1 - a) * y + a * lp[c];
                d[i] = x * (1 - mix) + lp[c] * wetG * mix;
            }
        }
    }
private:
    double sr = 48000; float lp[2] = {0, 0}, xp[2] = {0, 0}, yp[2] = {0, 0};
};

// ---------------------------------------------------------------- Air
class AirShelf final : public ModuleBase {
public:
    void prepare(double s, int, int) override { sr = s; reset(); }
    void reset() override { f.reset(); }
    void process(juce::AudioBuffer<float>& b, const float* k, bool active) override {
        if (!active) return;
        f.highShelf(sr, realOf(Air, 1, k), realOf(Air, 0, k));
        const int n = b.getNumSamples();
        for (int c = 0; c < std::min(2, b.getNumChannels()); ++c) { float* d = b.getWritePointer(c); for (int i = 0; i < n; ++i) d[i] = f.process(c, d[i]); }
    }
private:
    double sr = 48000; Biquad f;
};

// ---------------------------------------------------------------- Chorus
class TwinChorus final : public ModuleBase {
public:
    void prepare(double s, int, int) override { sr = s; for (auto& d : dl) d.prepare((int) (s * 0.06) + 8); reset(); }
    void reset() override { for (auto& d : dl) d.clear(); ph[0] = 0.0f; ph[1] = 0.33f; }
    void process(juce::AudioBuffer<float>& b, const float* k, bool active) override {
        if (!active) return;
        const float rate = realOf(Chorus, 0, k), depth = realOf(Chorus, 1, k), mix = realOf(Chorus, 2, k);
        const int n = b.getNumSamples(), ch = std::min(2, b.getNumChannels());
        const float inc = (float) (rate / sr), sec = (float) sr;
        float endP0 = ph[0], endP1 = ph[1];
        for (int c = 0; c < ch; ++c) {
            float* d = b.getWritePointer(c);
            float p0 = ph[0] + (c ? 0.25f : 0.0f), p1 = ph[1] + (c ? 0.25f : 0.0f);
            for (int i = 0; i < n; ++i) {
                const float x = d[i];
                dl[c].write(x);
                const float d0 = (0.018f + depth * 0.006f * std::sin(6.2831853f * p0)) * sec;
                const float d1 = (0.024f + depth * 0.006f * std::sin(6.2831853f * p1)) * sec;
                const float wet = 0.7f * (dl[c].read(d0) + dl[c].read(d1));
                d[i] = x * (1 - mix) + wet * mix;
                p0 += inc; if (p0 >= 1) p0 -= 1;
                p1 += inc * 1.17f; if (p1 >= 1) p1 -= 1;
            }
            if (c == 0) { endP0 = p0; endP1 = p1; }
        }
        ph[0] = endP0;
        ph[1] = endP1;
    }
private:
    double sr = 48000; DelayLine dl[2]; float ph[2] = {0, 0.33f};
};

// ---------------------------------------------------------------- Delay
class TapeEcho final : public ModuleBase {
public:
    void prepare(double s, int, int) override { sr = s; for (auto& d : dl) d.prepare((int) (s * 1.05) + 8); reset(); }
    void reset() override { for (auto& d : dl) d.clear(); lp[0] = lp[1] = 0; cur = -1; }
    void process(juce::AudioBuffer<float>& b, const float* k, bool active) override {
        if (!active) return;
        const float target = realOf(Delay, 0, k) * 0.001f * (float) sr, fb = realOf(Delay, 1, k), tone = realOf(Delay, 2, k), mix = realOf(Delay, 3, k);
        if (cur < 0) cur = target;
        const float a = (float) std::exp(-2.0 * kPi * tone / sr);
        const int n = b.getNumSamples(), ch = std::min(2, b.getNumChannels());
        for (int c = 0; c < ch; ++c) {
            float* d = b.getWritePointer(c); float t = cur;
            for (int i = 0; i < n; ++i) {
                t += (target - t) * 0.0008f;
                const float x = d[i], echo = dl[c].read(t);
                lp[c] = (1 - a) * echo + a * lp[c];
                dl[c].write(sane(x + lp[c] * fb));
                d[i] = x * (1 - mix) + lp[c] * mix;
            }
            if (c == ch - 1) cur = t;
        }
    }
private:
    double sr = 48000; DelayLine dl[2]; float lp[2] = {0, 0}, cur = -1;
};

// ---------------------------------------------------------------- Reverb (SkellCore FDN)
class PlateRoom final : public ModuleBase {
public:
    void prepare(double s, int, int) override { sr = s; fdn.prepare(s); for (auto& d : pre) d.prepare((int) (s * 0.11) + 8); reset(); }
    void reset() override { fdn.reset(); for (auto& d : pre) d.clear(); }
    void process(juce::AudioBuffer<float>& b, const float* k, bool active) override {
        if (!active) return;
        const float decay = realOf(Reverb, 0, k), preMs = realOf(Reverb, 1, k), dampHz = realOf(Reverb, 2, k), mix = realOf(Reverb, 3, k);
        const float damping = std::clamp(0.9f * (1.0f - std::log(dampHz / 2000.0f) / std::log(8.0f)), 0.0f, 0.95f);
        fdn.setParameters(decay, damping, 1.0f);  // wet only; dry/wet is mixed here so pre-delay never delays the dry
        const float pd = preMs * 0.001f * (float) sr;
        const int n = b.getNumSamples(), ch = std::min(2, b.getNumChannels());
        float* d0 = b.getWritePointer(0); float* d1 = ch > 1 ? b.getWritePointer(1) : nullptr;
        for (int i = 0; i < n; ++i) {
            const float l = d0[i], r = d1 ? d1[i] : l;
            pre[0].write(l); pre[1].write(r);
            const auto w = fdn.processFrame(pre[0].read(pd + 1.0f), pre[1].read(pd + 1.0f));
            d0[i] = l * (1 - mix) + w[0] * mix * 2.4f;
            if (d1) d1[i] = r * (1 - mix) + w[1] * mix * 2.4f;
        }
    }
private:
    double sr = 48000; skellcore::FDNReverbStorage<SlotHistoryVector> fdn; DelayLine pre[2];
};


// ---------------------------------------------------------------- Limiter (zero latency)
class Brick final : public ModuleBase {
public:
    void prepare(double s, int, int) override { sr = s; reset(); }
    void reset() override { g = 1; meterV.store(0); }
    void process(juce::AudioBuffer<float>& b, const float* k, bool active) override {
        if (!active) { meterV.store(0); return; }
        const float in = db2g(realOf(Limiter, 0, k)), ceil = db2g(realOf(Limiter, 1, k)), rel = onePole(sr, realOf(Limiter, 2, k));
        const int n = b.getNumSamples(), ch = std::min(2, b.getNumChannels());
        float* d[2] = {b.getWritePointer(0), ch > 1 ? b.getWritePointer(1) : nullptr};
        float worst = 1.0f;
        for (int i = 0; i < n; ++i) {
            float pk = 0;
            for (int c = 0; c < ch; ++c) { d[c][i] *= in; pk = std::max(pk, std::fabs(d[c][i])); }
            const float tgt = pk > ceil ? ceil / pk : 1.0f;
            g = tgt < g ? tgt : rel * g + (1 - rel) * tgt;
            for (int c = 0; c < ch; ++c) d[c][i] *= g;
            worst = std::min(worst, g);
        }
        meterV.store(-g2db(worst));
    }
    float meter() const override { return meterV.load(); }
private:
    double sr = 48000; float g = 1; std::atomic<float> meterV{0};
};

// ---------------------------------------------------------------- Trim
class TrimGain final : public ModuleBase {
public:
    void prepare(double, int, int) override { reset(); }
    void reset() override { pl = pr = -1; }
    void process(juce::AudioBuffer<float>& b, const float* k, bool active) override {
        if (!active) return;
        const float g = db2g(realOf(Trim, 0, k)), pan = realOf(Trim, 1, k);
        const int ch = std::min(2, b.getNumChannels()), n = b.getNumSamples();
        const float ang = (pan + 1.0f) * 0.25f * 3.14159265f;
        const float gl = ch > 1 ? g * std::cos(ang) * 1.41421356f : g, gr = ch > 1 ? g * std::sin(ang) * 1.41421356f : g;
        if (pl < 0) { pl = gl; pr = gr; }
        for (int c = 0; c < ch; ++c) {
            float* d = b.getWritePointer(c); const float from = c ? pr : pl, to = c ? gr : gl;
            for (int i = 0; i < n; ++i) d[i] *= from + (to - from) * (float) (i + 1) / (float) n;
        }
        pl = gl; pr = gr;
    }
private:
    float pl = -1, pr = -1;
};

// ---------------------------------------------------------------- Tune (SkellyTune backend)
class SkellyTune final : public ModuleBase {
public:
    void prepare(double s, int maxBlock, int channels) override {
        maxBlock_ = std::max(1, maxBlock); ch_ = std::clamp(channels, 1, 2);
#if defined(SKELLIERE_SNAP_TRIAL)
        snapEngine.prepare(s, ch_);
        // Match SkellyTune Playground's Classic 1 ms (Ultra) profile:
        // exact 44 / 48 / 96 / 192-sample delay with full 0.75 ms transient lookahead.
        snapSettings.mode = SKELLIERE_SNAP_TRIAL;
        snapSettings.latencyMs = 1.0;
        snapEngine.setParams(snapSettings);
        lat = snapEngine.actualDelaySamples();
        for (auto& line : dry) line.prepare(lat + 1);
        // Port skelltune-playground's automatic Transient Protection (zero extra PDC:
        // lookahead is clamped inside the existing 44/48/96/192-sample delay ring).
        attackMarks_.assign(std::size_t(lat + 1), 0);
        attackHoldSamples_ = std::max(1, int(std::lround(s * 0.002)));
        attackAdvance_ = std::min(lat, std::max(1, int(std::lround(s * 0.00075))));
        attackMeter_ = 1.0 - std::exp(-1.0 / (s * 0.03));
        attackEntry_ = 1.0 - std::exp(-1.0 / (s * 0.00012));
        attackRelease_ = std::exp(-1.0 / (s * 0.003));
        fadeStep_ = 1.0 / double(std::max(1, int(std::lround(s * 0.006))));
        reset();
#else
        tuner.prepare(s, ch_);
        lat = tuner.latencySamples(); lastValid = false;
#endif
    }
    void reset() override {
#if defined(SKELLIERE_SNAP_TRIAL)
        snapEngine.reset();
        for (auto& line : dry) line.clear();
        std::fill(attackMarks_.begin(), attackMarks_.end(), std::uint8_t(0));
        attackPrevious_[0] = attackPrevious_[1] = 0.0;
        attackPower_ = attackDiffPower_ = attackBlend_ = 0.0;
        attackHold_ = attackCursor_ = 0;
        mixGain_ = 0.0;
        mixPrimed_ = false;
#else
        tuner.reset(); lastValid = false;
#endif
    }
    int latency() const override { return lat; }
    void setReferenceA(float hz) noexcept { referenceA=std::clamp(std::isfinite(hz)?hz:440.f,400.f,480.f); }
    void setHumanize(float v) noexcept { humanize=std::isfinite(v)?std::clamp(v,0.f,1.f):0.f; }
    void process(juce::AudioBuffer<float>& b, const float* k, bool active) override {
        const int ch = std::min(ch_, b.getNumChannels());
        skelly::Parameters p{};
        p.speedMs = realOf(Tune, 0, k);
        p.referenceA=referenceA;
        p.amount = realOf(Tune, 1, k);
        p.vibratoPreservation=humanize;
        p.flexCents=35.f*humanize;
        p.mix = active ? realOf(Tune, 2, k) : 0.0f;   // off = fixed dry path, so latency never changes
        const int key = (int) realOf(Tune, 3, k), scale = (int) realOf(Tune, 4, k);
        p.pitchClasses = mask(key, scale);
#if defined(SKELLIERE_SNAP_TRIAL)
        auto settings = snapSettings;
        settings.retuneMs = p.speedMs;
        settings.amount = p.amount;
        settings.humanize = p.flexCents;
        settings.refHz = p.referenceA;
        settings.mask = p.pitchClasses;
        snapEngine.setParams(settings);
        const double mixTarget = (p.mix == 0.f || p.amount == 0.f) ? 0.0 : double(p.mix);
        if (!mixPrimed_) { mixGain_ = mixTarget; mixPrimed_ = true; }
        const int cap = std::max(1, int(attackMarks_.size()));
        float* io[2] = {b.getWritePointer(0), ch > 1 ? b.getWritePointer(1) : nullptr};
        for (int i = 0; i < b.getNumSamples(); ++i) {
            float raw[2]{0.f, 0.f};
            double power = 0.0, derivative = 0.0;
            for (int c = 0; c < ch; ++c) {
                const float x = std::clamp(sane(io[c][i]), -32.f, 32.f);
                io[c][i] = x;
                raw[c] = x;
                dry[c].write(x);
                const double dx = double(x);
                power = std::max(power, dx * dx);
                derivative = std::max(derivative, std::abs(dx - attackPrevious_[c]));
                attackPrevious_[c] = dx;
            }
            const double diff = derivative * derivative;
            const bool sharp = diff > std::max({0.000025, 3.0 * attackPower_, 64.0 * attackDiffPower_});
            attackPower_ += attackMeter_ * (std::min(power, 4.0) - attackPower_);
            attackDiffPower_ += attackMeter_ * (std::min(diff, 1.0) - attackDiffPower_);
            if (sharp) attackHold_ = attackHoldSamples_;
            attackMarks_[std::size_t(attackCursor_)] = attackHold_ > 0 ? 1 : 0;
            if (attackHold_ > 0) --attackHold_;
            const int dr = (attackCursor_ + 1 == cap) ? 0 : (attackCursor_ + 1);
            int look = dr + attackAdvance_;
            if (look >= cap) look -= cap;
            if (attackMarks_[std::size_t(dr)]) attackBlend_ = 1.0;
            else if (attackAdvance_ > 0 && attackMarks_[std::size_t(look)])
                attackBlend_ += (1.0 - attackBlend_) * attackEntry_;
            else attackBlend_ *= attackRelease_;
            if (attackBlend_ < 1.0e-9) attackBlend_ = 0.0;
            if (++attackCursor_ == cap) attackCursor_ = 0;
            mixGain_ += std::clamp(mixTarget - mixGain_, -fadeStep_, fadeStep_);
            const float blend = float(mixGain_ * (1.0 - attackBlend_));
            float* frame[2] = {io[0]+i, ch > 1 ? io[1]+i : nullptr};
            snapEngine.process(frame, ch, 1);
            for (int c = 0; c < ch; ++c) {
                const float delayed = dry[c].sampleBehind(lat);
                io[c][i] = blend <= 0.f ? delayed
                    : blend >= 1.f ? sane(io[c][i])
                    : sane(delayed + blend * (sane(io[c][i]) - delayed));
            }
        }
#else
        if (!lastValid || p.referenceA != last.referenceA || p.speedMs != last.speedMs || p.amount != last.amount || p.mix != last.mix || p.pitchClasses != last.pitchClasses || p.vibratoPreservation != last.vibratoPreservation || p.flexCents != last.flexCents) {
            tuner.setParameters(p); last = p; lastValid = true;
        }
        const int total = b.getNumSamples();
        for (int start = 0; start < total; start += maxBlock_) {
            const int n = std::min(maxBlock_, total - start);
            // RealtimeTuner explicitly supports aliasing: capture both input
            // channels for each frame before writing either output channel.
            float* out[2] = {b.getWritePointer(0) + start, ch > 1 ? b.getWritePointer(1) + start : nullptr};
            const float* in[2] = {out[0],out[1]};
            tuner.processBlock(in, out, n, ch);
        }
#endif
    }
    static std::uint16_t mask(int key, int scale) {
        static const int major[7] = {0, 2, 4, 5, 7, 9, 11}, minor[7] = {0, 2, 3, 5, 7, 8, 10};
        if (scale <= 0) return 0x0fff;
        std::uint16_t m = 0; const int* iv = scale == 1 ? major : minor;
        for (int i = 0; i < 7; ++i) m = (std::uint16_t) (m | (1u << ((key + iv[i]) % 12)));
        return m;
    }
private:
#if defined(SKELLIERE_SNAP_TRIAL)
    static_assert(SKELLIERE_SNAP_TRIAL == 0 || SKELLIERE_SNAP_TRIAL == 1);
    snap::Engine snapEngine;
    snap::Params snapSettings;
    DelayLine dry[2];
    std::vector<std::uint8_t> attackMarks_;
    double attackPrevious_[2]{0.0, 0.0};
    double attackPower_ = 0.0, attackDiffPower_ = 0.0, attackBlend_ = 0.0;
    double attackMeter_ = 0.0, attackEntry_ = 0.0, attackRelease_ = 0.0;
    int attackHold_ = 0, attackHoldSamples_ = 1, attackAdvance_ = 0, attackCursor_ = 0;
    double mixGain_ = 0.0, fadeStep_ = 0.004;
    bool mixPrimed_ = false;
#else
    skellcore::backends::SkellyTuneBackend tuner;
#endif
    float humanize=0.f, referenceA=440.f;
    skelly::Parameters last{}; bool lastValid = false; int maxBlock_ = 512, ch_ = 2, lat = 0;
};

// ---------------------------------------------------------------- factory
inline std::unique_ptr<ModuleBase> makeModule(int type) {
    switch (type) {
        case Eq: return std::make_unique<QuadEq>();
        case Comp: return std::make_unique<Compressor>();
        case DeEss: return std::make_unique<DeEsser>();
        case Sat: return std::make_unique<Saturator>();
        case Air: return std::make_unique<AirShelf>();
        case Chorus: return std::make_unique<TwinChorus>();
        case Delay: return std::make_unique<TapeEcho>();
        case Reverb: return std::make_unique<PlateRoom>();
        case Limiter: return std::make_unique<Brick>();
        case Trim: return std::make_unique<TrimGain>();
        case Tune: return std::make_unique<SkellyTune>();
        default: return nullptr;
    }
}

} // namespace skl

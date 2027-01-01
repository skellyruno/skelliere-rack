#include "VoiceShiftCore.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

#include "core/VocalPitch.h"

namespace skelly::voiceshift
{
double pitchSemitones (float v) noexcept { return -12.0 + 24.0 * (double) std::clamp (v, 0.0f, 1.0f); }
double formantSemitones (float v) noexcept { return pitchSemitones (v); }
float semitoneValue (double st) noexcept { return (float) std::clamp ((st + 12.0) / 24.0, 0.0, 1.0); }
Mode modeOf (float v) noexcept { return (Mode) std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * 2.0f), 0, 2); }
double driveAmount (float v) noexcept { return 10.0 * (double) std::clamp (v, 0.0f, 1.0f); }

int midiChannelIndex (float v) noexcept
{
    const auto k = (int) std::lround (std::clamp (v, 0.0f, 1.0f) * 128.0f);
    return k <= 0 ? -1 : k - 1;
}
float midiChannelValue (int channel) noexcept { return channel < 0 ? 0.0f : (float) std::clamp (channel + 1, 0, 128) / 128.0f; }

// Low-latency floor matching Crystal Tune tier (0.20 ms -> 9 / 10 / 20 / 39 samples
// at 44.1 / 48 / 96 / 192 kHz; down from 1264 / 1376 / 2747 / 5490 samples).
int latencyFor (double sampleRate) noexcept
{
    const double sr = std::clamp (std::isfinite (sampleRate) && sampleRate > 0.0 ? sampleRate : 44100.0, 8000.0, 192000.0);
    return std::max (4, (int) std::ceil (0.0002 * sr));
}

// Preserved biased tube saturation curve (1.72 dB/step pre-gain, make-down, H2/H3 balance).
struct DriveParams
{
    float g = 1.0f, ceiling = 1.0f, invCeiling = 1.0f, tanhBias = 0.0f, invDenom = 1.0f, w = 0.0f;
    static DriveParams make (double amount) noexcept
    {
        DriveParams d;
        if (amount <= 0.0) return d;
        d.g = (float) std::pow (10.0, 1.72 * amount / 20.0);
        d.ceiling = (float) std::pow (10.0, (2.4 - 1.46 * amount - 0.025 * amount * amount) / 20.0);
        d.invCeiling = 1.0f / d.ceiling;
        constexpr float bias = 0.15f;
        d.tanhBias = std::tanh (bias);
        d.invDenom = 1.0f / (1.0f - d.tanhBias * d.tanhBias);
        d.w = (float) std::min (1.0, amount);
        return d;
    }
    inline float apply (float x) const noexcept
    {
        constexpr float bias = 0.15f;
        const auto shaped = ceiling * (std::tanh (g * x * invCeiling + bias) - tanhBias) * invDenom;
        return x + w * (shaped - x);
    }
};

float driveCurve (float x, double amount) noexcept
{
    if (amount <= 0.0)
        return x;
    return DriveParams::make (amount).apply (x);
}

static double dbToGain (double db) noexcept { return std::pow (10.0, db / 20.0); }

double tiltDb (double semitones) noexcept
{
    const auto x = std::clamp (semitones, -36.0, 36.0);
    return x >= 0.0 ? 3.2 * std::tanh (x / 4.0) : 0.43 * x;
}

namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr double rightLagMs = 1.25;

// In-place iterative radix-2 Cooley-Tukey FFT (power-of-two n <= 512, zero allocations).
void fftRadix2 (float* re, float* im, int n, bool inverse) noexcept
{
    for (int i = 1, j = 0; i < n; ++i)
    {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
        {
            std::swap (re[i], re[j]);
            std::swap (im[i], im[j]);
        }
    }
    const float sign = inverse ? 1.0f : -1.0f;
    for (int len = 2; len <= n; len <<= 1)
    {
        const double ang = sign * (2.0 * kPi / (double) len);
        const float wlenRe = (float) std::cos (ang);
        const float wlenIm = (float) std::sin (ang);
        const int half = len >> 1;
        for (int i = 0; i < n; i += len)
        {
            float wRe = 1.0f, wIm = 0.0f;
            for (int j = 0; j < half; ++j)
            {
                const int u = i + j, v = u + half;
                const float tRe = re[v] * wRe - im[v] * wIm;
                const float tIm = re[v] * wIm + im[v] * wRe;
                re[v] = re[u] - tRe;
                im[v] = im[u] - tIm;
                re[u] += tRe;
                im[u] += tIm;
                const float nwRe = wRe * wlenRe - wIm * wlenIm;
                wIm = wRe * wlenIm + wIm * wlenRe;
                wRe = nwRe;
            }
        }
    }
    if (inverse)
    {
        const float inv = 1.0f / (float) n;
        for (int i = 0; i < n; ++i)
        {
            re[i] *= inv;
            im[i] *= inv;
        }
    }
}

// Strictly causal LPC + real-cepstrum minimum-phase formant-ratio FIR filter.
// Adds ZERO algorithmic bulk delay (minimum-phase energy concentrates at tap 0..5).
// Automatically bypassed to identity when formantTotal matches pitchRatio.
class CausalFormantFilter
{
public:
    static constexpr int kLpcOrder = 16;
    static constexpr int kEnvFft = 128;       // covers decimated 0..~8 kHz
    static constexpr int kEnvWin = 256;       // ~16 ms causal window @ ~16 kHz
    static constexpr int kEnvRing = 512;      // power of 2
    static constexpr int kMaxFft = 512;       // up to 192 kHz
    static constexpr int kMaxFir = kMaxFft / 2;
    static constexpr int kAudioRing = 512;    // power of 2

    CausalFormantFilter()
        : envRing (kEnvRing, 0.0f), hann (kEnvWin, 0.0f), winBuf (kEnvWin, 0.0f),
          hist (kAudioRing, 0.0f), curH (kMaxFir, 0.0f), prevH (kMaxFir, 0.0f),
          prevLogF (kMaxFft / 2 + 1, 0.0f)
    {
        for (int i = 0; i < kEnvWin; ++i)
            hann[(std::size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * kPi * i / (kEnvWin - 1)));
    }

    void prepare (double sampleRate) noexcept
    {
        sr = std::clamp (sampleRate, 8000.0, 192000.0);
        dec = std::max (1, (int) std::lround (sr / 16000.0));
        fsd = sr / (double) dec;
        fftN = sr > 110000.0 ? 512 : 256;
        firLen = fftN / 2;
        hop = std::max (64, (int) std::lround (256.0 * sr / 48000.0)); // ~5.3 ms update cadence
        fadeLen = std::max (32, hop / 4);                               // ~1.3 ms crossfade (75% single-FIR)
        const double fc = std::min (0.38 * fsd, 6200.0);
        aaA = (float) (1.0 - std::exp (-2.0 * kPi * fc / sr));
        reset();
    }

    void reset() noexcept
    {
        std::fill (envRing.begin(), envRing.end(), 0.0f);
        std::fill (hist.begin(), hist.end(), 0.0f);
        std::fill (curH.begin(), curH.end(), 0.0f);
        std::fill (prevH.begin(), prevH.end(), 0.0f);
        std::fill (prevLogF.begin(), prevLogF.end(), 0.0f);
        curH[0] = prevH[0] = 1.0f;
        aaZ = preZ = 0.0f;
        decPhase = envWritten = hopCount = audioPos = 0;
        fadePos = fadeLen;
        active = false;
        wetMix = 0.0f;
        hasEnv = false;
        lastRatio = lastFormant = 1.0;
    }

    // Feed raw input sample (before pitch shift) for strictly causal envelope analysis.
    void pushAnalysis (float x) noexcept
    {
        const float pre = x - 0.90f * preZ;
        preZ = x;
        aaZ += aaA * (pre - aaZ);
        if (! (std::abs (aaZ) > 1e-25f)) aaZ = 0.0f;
        if (++decPhase >= dec)
        {
            decPhase = 0;
            envRing[(std::size_t) (envWritten & (kEnvRing - 1))] = aaZ;
            ++envWritten;
        }
    }

    // Process one pitch-shifted sample through the causal minimum-phase formant filter.
    float process (float x, double pitchRatio, double formantTotal) noexcept
    {
        const double ratio = std::clamp (pitchRatio, 0.25, 4.0);
        const double fTotal = std::clamp (formantTotal, 0.25, 4.0);
        const double relLog = std::abs (std::log2 (fTotal / ratio));
        const bool needed = relLog > 0.004;

        lastRatio = ratio;
        lastFormant = fTotal;

        const std::size_t w = (std::size_t) (audioPos & (kMaxFir - 1));
        const float cleanX = std::isfinite (x) ? x : 0.0f;
        // Mirrored ring buffer allows contiguous SIMD-friendly FIR convolution (zero masking in inner loop).
        hist[w] = cleanX;
        hist[w + kMaxFir] = cleanX;

        if (++hopCount >= hop)
        {
            hopCount = 0;
            if (needed)
                updateFilter (ratio, fTotal);
            else
            {
                std::swap (prevH, curH);
                std::fill (curH.begin(), curH.begin() + firLen, 0.0f);
                curH[0] = 1.0f;
                fadePos = 0;
                hasEnv = false;
                std::fill (prevLogF.begin(), prevLogF.end(), 0.0f);
            }
        }

        // Smooth bypass crossfade avoids both click and idle FIR cost when alpha == 1.
        const float targetMix = needed ? 1.0f : 0.0f;
        const float mixStep = 1.0f / (float) std::max (1, fadeLen);
        wetMix += std::clamp (targetMix - wetMix, -mixStep, mixStep);

        float out = cleanX;
        if (wetMix > 1e-5f || fadePos < fadeLen)
        {
            const float* xp = hist.data() + w + kMaxFir;
            const float* ch = curH.data();
            float yCur = 0.0f;
            for (int k = 0; k < firLen; ++k)
                yCur += ch[k] * xp[-k];

            float y = yCur;
            if (fadePos < fadeLen)
            {
                const float* ph = prevH.data();
                float yPrev = 0.0f;
                for (int k = 0; k < firLen; ++k)
                    yPrev += ph[k] * xp[-k];
                const float t = (float) fadePos / (float) fadeLen;
                y = yPrev + t * (yCur - yPrev);
                ++fadePos;
            }
            if (! std::isfinite (y)) y = cleanX;
            out = cleanX + wetMix * (y - cleanX);
            active = true;
        }
        else
        {
            active = false;
        }
        ++audioPos;
        return out;
    }

private:
    void updateFilter (double ratio, double fTotal) noexcept
    {
        std::swap (prevH, curH);
        fadePos = 0;

        // Gather strictly causal past window (zero future lookahead).
        const std::int64_t avail = std::min<std::int64_t> (envWritten, kEnvWin);
        if (avail < kLpcOrder + 8)
        {
            std::fill (curH.begin(), curH.begin() + firLen, 0.0f);
            curH[0] = 1.0f;
            return;
        }
        double energy = 0.0;
        const std::int64_t start = envWritten - kEnvWin;
        for (int i = 0; i < kEnvWin; ++i)
        {
            const float s = (i >= kEnvWin - avail) ? envRing[(std::size_t) ((start + i) & (kEnvRing - 1))] : 0.0f;
            const float w = s * hann[(std::size_t) i];
            winBuf[(std::size_t) i] = w;
            energy += (double) w * w;
        }
        if (energy < 1e-9)
        {
            // Near silence: gently relax toward identity without noise explosions.
            for (int k = 0; k <= fftN / 2; ++k)
                prevLogF[(std::size_t) k] *= 0.7f;
            synthesizeMinPhase();
            return;
        }

        // Autocorrelation lags 0..kLpcOrder with slight white-noise floor for stability.
        double r[kLpcOrder + 1] {};
        for (int lag = 0; lag <= kLpcOrder; ++lag)
        {
            double sum = 0.0;
            const int lim = kEnvWin - lag;
            for (int i = 0; i < lim; ++i)
                sum += (double) winBuf[(std::size_t) i] * winBuf[(std::size_t) (i + lag)];
            r[lag] = sum;
        }
        r[0] *= 1.015;

        // Levinson-Durbin recursion -> guaranteed-stable LPC predictor A(z).
        double a[kLpcOrder + 1] {};
        double tmp[kLpcOrder + 1] {};
        a[0] = 1.0;
        double err = r[0];
        for (int m = 1; m <= kLpcOrder; ++m)
        {
            double acc = r[m];
            for (int j = 1; j < m; ++j)
                acc += a[j] * r[m - j];
            double km = err > 1e-18 ? -acc / err : 0.0;
            if (! std::isfinite (km)) km = 0.0;
            km = std::clamp (km, -0.97, 0.97);
            tmp[m] = km;
            for (int j = 1; j < m; ++j)
                tmp[j] = a[j] + km * a[m - j];
            for (int j = 1; j <= m; ++j)
                a[j] = tmp[j];
            err *= (1.0 - km * km);
            if (err < 1e-18) break;
        }

        // Compute log vocal-tract envelope over 0..fsd/2 using 128-pt FFT of A(z).
        float envRe[kEnvFft] {}, envIm[kEnvFft] {};
        for (int j = 0; j <= kLpcOrder; ++j)
            envRe[j] = (float) a[j];
        fftRadix2 (envRe, envIm, kEnvFft, false);
        float logEnv[kEnvFft / 2 + 1] {};
        for (int k = 0; k <= kEnvFft / 2; ++k)
        {
            const float mag2 = std::max (1e-5f, envRe[k] * envRe[k] + envIm[k] * envIm[k]);
            logEnv[k] = -0.5f * std::log (mag2);
        }

        auto sampleEnv = [&] (double hz) -> float {
            const double maxHz = 0.5 * fsd;
            if (hz <= 0.0) return logEnv[0];
            if (hz >= maxHz) return logEnv[kEnvFft / 2];
            const double pos = (hz / maxHz) * (double) (kEnvFft / 2);
            const int i0 = std::clamp ((int) pos, 0, kEnvFft / 2 - 1);
            const float frac = (float) (pos - (double) i0);
            return logEnv[i0] + frac * (logEnv[i0 + 1] - logEnv[i0]);
        };

        // Target log-ratio: |Env(f / fTotal)| / |Env(f / ratio)| with smooth HF taper
        // and gentle energy-preserving DC centering so FORMANT -12..+12 keeps even loudness.
        const int halfN = fftN / 2;
        const float blend = hasEnv ? 0.55f : 1.0f;
        const double taperLo = 6000.0;
        const double taperHi = std::min (9500.0, 0.44 * sr);
        float wantBuf[kMaxFft / 2 + 1] {};
        double sumW = 0.0, sumLog = 0.0;
        for (int k = 0; k <= halfN; ++k)
        {
            const double hz = (double) k * sr / (double) fftN;
            double taper = 1.0;
            if (hz >= taperHi)
                taper = 0.0;
            else if (hz > taperLo && taperHi > taperLo)
                taper = 0.5 + 0.5 * std::cos (kPi * (hz - taperLo) / (taperHi - taperLo));

            const float wv = (float) std::clamp ((double) (sampleEnv (hz / fTotal) - sampleEnv (hz / ratio)) * taper, -2.2, 2.0);
            wantBuf[k] = wv;
            if (hz >= 180.0 && hz <= 3800.0)
            {
                const double wgt = std::exp (std::clamp ((double) sampleEnv (hz), -4.0, 4.0));
                sumW += wgt;
                sumLog += wgt * (double) wv;
            }
        }
        const float normShift = sumW > 1e-6 ? (float) std::clamp (-sumLog / sumW * 0.55, -0.6, 0.6) : 0.0f;
        for (int k = 0; k <= halfN; ++k)
        {
            const double hz = (double) k * sr / (double) fftN;
            double taper = 1.0;
            if (hz >= taperHi)
                taper = 0.0;
            else if (hz > taperLo && taperHi > taperLo)
                taper = 0.5 + 0.5 * std::cos (kPi * (hz - taperLo) / (taperHi - taperLo));
            const float want = std::clamp (wantBuf[k] + normShift * (float) taper, -2.4f, 2.2f);
            prevLogF[(std::size_t) k] += blend * (want - prevLogF[(std::size_t) k]);
        }
        hasEnv = true;
        synthesizeMinPhase();
    }

    void synthesizeMinPhase() noexcept
    {
        float re[kMaxFft] {}, im[kMaxFft] {};
        const int halfN = fftN / 2;
        for (int k = 0; k <= halfN; ++k)
            re[k] = prevLogF[(std::size_t) k];
        for (int k = 1; k < halfN; ++k)
            re[fftN - k] = re[k];

        // Real cepstrum.
        fftRadix2 (re, im, fftN, true);
        // Causal minimum-phase lifter.
        for (int k = 1; k < halfN; ++k)
            re[k] *= 2.0f;
        for (int k = halfN + 1; k < fftN; ++k)
            re[k] = 0.0f;
        std::fill (im, im + fftN, 0.0f);

        // Exponentiate complex cepstrum -> minimum-phase frequency response.
        fftRadix2 (re, im, fftN, false);
        for (int k = 0; k < fftN; ++k)
        {
            const float mag = std::exp (std::clamp (re[k], -4.0f, 3.0f));
            const float ph = im[k];
            re[k] = mag * std::cos (ph);
            im[k] = mag * std::sin (ph);
        }
        // Back to causal FIR taps with short tail fade to eliminate truncation ringing.
        fftRadix2 (re, im, fftN, true);
        const int tailFade = std::min (12, firLen / 4);
        for (int k = 0; k < firLen; ++k)
        {
            float w = 1.0f;
            if (k >= firLen - tailFade)
                w = (float) (0.5 + 0.5 * std::cos (kPi * (double) (k - (firLen - tailFade)) / (double) tailFade));
            const float t = re[k] * w;
            curH[(std::size_t) k] = std::isfinite (t) ? t : (k == 0 ? 1.0f : 0.0f);
        }
    }

    double sr = 48000.0, fsd = 16000.0;
    int dec = 3, fftN = 128, firLen = 64, hop = 256, fadeLen = 64;
    int decPhase = 0, hopCount = 0, fadePos = 64;
    std::int64_t envWritten = 0, audioPos = 0;
    float aaA = 0.5f, aaZ = 0.0f, preZ = 0.0f, wetMix = 0.0f;
    bool active = false, hasEnv = false;
    double lastRatio = 1.0, lastFormant = 1.0;
    std::vector<float> envRing, hann, winBuf, hist, curH, prevH, prevLogF;
};

// Strictly causal two-head period-synchronous delay-line pitch shifter.
class DualHeadShifter
{
public:
    static constexpr int kRingSize = 16384; // power of 2 (~85 ms @ 192 kHz, ~340 ms @ 48 kHz)
    static constexpr double kMinDelay = 3.0;

    DualHeadShifter() : buf (kRingSize, 0.0f) {}

    void prepare (double sampleRate, int latencySamples) noexcept
    {
        sr = std::clamp (sampleRate, 8000.0, 192000.0);
        baseLatency = std::max (4, latencySamples);
        reset();
    }

    void reset() noexcept
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        writePos = 0;
        leadDelay = trailDelay = (double) baseLatency;
        xfade = 1.0;
        xfadeInvLen = 1.0;
        xfadeVoiced = false;
        smoothPeriod = sr / 180.0;
        jitterState = 0x13579BDFu;
    }

    void setPeriod (double periodSamples, bool isVoiced) noexcept
    {
        voiced = isVoiced && periodSamples >= sr / maxHz && periodSamples <= sr / minHz;
        if (voiced)
        {
            if (std::abs (periodSamples - smoothPeriod) < 0.25 * smoothPeriod)
                smoothPeriod += 0.35 * (periodSamples - smoothPeriod);
            else
                smoothPeriod = periodSamples;
        }
    }

    float process (float x, double ratio) noexcept
    {
        buf[(std::size_t) (writePos & (kRingSize - 1))] = std::isfinite (x) ? x : 0.0f;
        ++writePos;

        const double maxDelay = (double) (kRingSize - 8);
        const double r = std::clamp (ratio, 0.25, 4.0);

        if (std::abs (r - 1.0) < 1e-4)
        {
            // Pitch-neutral (e.g. FORMANT-only shift): smoothly park at exact baseLatency.
            const double target = (double) baseLatency;
            const double maxPull = voiced ? 0.001 : 0.05;
            leadDelay += std::clamp (target - leadDelay, -maxPull, maxPull);
            leadDelay = std::clamp (leadDelay, kMinDelay, maxDelay);
            if (xfade < 1.0)
            {
                trailDelay = std::clamp (trailDelay, kMinDelay, maxDelay);
                return renderCrossfade();
            }
            return readCubic (leadDelay);
        }

        // Advance active read head(s) relative to writePos.
        const double delta = 1.0 - r;
        leadDelay += delta;
        if (xfade < 1.0)
            trailDelay = std::clamp (trailDelay + delta, kMinDelay, maxDelay);

        // Compute jump period (real vocal period when voiced; jittered ~18 ms grain when unvoiced).
        double P = smoothPeriod;
        if (! voiced)
        {
            jitterState = jitterState * 1664525u + 1013904223u;
            const double jit = 0.85 + 0.30 * (double) (jitterState >> 16) / 65535.0;
            P = std::clamp (0.018 * sr * jit, 48.0, 0.032 * sr);
        }
        P = std::clamp (P, sr / maxHz, std::min (sr / minHz, maxDelay * 0.4));

        if (xfade >= 1.0)
        {
            if (delta > 0.0)
            {
                // Pitch down: delay grows; jump forward by ~1 period when crossing upper bound.
                const double dHi = (double) baseLatency + P * (voiced ? 1.25 : 1.0);
                if (leadDelay >= dHi)
                {
                    const double dTarget = std::clamp (leadDelay - P, kMinDelay, maxDelay - P);
                    const double dBest = voiced ? alignDelay (leadDelay, dTarget, P) : dTarget;
                    startCrossfade (dBest, P, delta);
                }
            }
            else
            {
                // Pitch up: jump back BEFORE the outgoing head can ever reach kMinDelay
                // during the crossfade (eliminates +12 st clamp/freeze crackling!).
                const double xLenEst = std::clamp (P * (voiced ? 0.35 : 0.45), 24.0, 0.012 * sr);
                const double dLo = kMinDelay + 2.0 + xLenEst * (-delta);
                if (leadDelay <= dLo)
                {
                    const double dTarget = std::clamp (leadDelay + P, dLo + 2.0, maxDelay - 4.0);
                    const double dBest = voiced ? alignDelay (leadDelay, dTarget, P) : dTarget;
                    startCrossfade (dBest, P, delta);
                }
            }
        }

        // Hard safety clamp ensures zero out-of-range / future reads.
        if (leadDelay < kMinDelay || leadDelay > maxDelay)
        {
            const double dSafe = std::clamp ((double) baseLatency + 0.5 * P, kMinDelay, maxDelay);
            if (xfade >= 1.0) startCrossfade (dSafe, P, delta);
            else leadDelay = dSafe;
        }

        return xfade < 1.0 ? renderCrossfade() : readCubic (leadDelay);
    }

private:
    void startCrossfade (double newDelay, double P, double delta) noexcept
    {
        trailDelay = std::clamp (leadDelay, kMinDelay, (double) (kRingSize - 8));
        leadDelay = std::clamp (newDelay, kMinDelay, (double) (kRingSize - 8));
        xfade = 0.0;
        double xLen = std::clamp (P * (voiced ? 0.35 : 0.45), 24.0, 0.012 * sr);
        if (delta < -1e-6)
        {
            const double maxFit = std::max (8.0, (trailDelay - kMinDelay - 1.0) / (-delta));
            xLen = std::min (xLen, maxFit);
        }
        xfadeInvLen = 1.0 / xLen;
        xfadeVoiced = voiced;
    }

    float renderCrossfade() noexcept
    {
        const float yLead = readCubic (leadDelay);
        const float yTrail = readCubic (trailDelay);
        const double t = std::clamp (xfade, 0.0, 1.0);
        float wIn, wOut;
        if (xfadeVoiced)
        {
            // Coherent raised-cosine crossfade for voiced audio (no +3 dB bulge).
            wIn = (float) (0.5 - 0.5 * std::cos (kPi * t));
            wOut = 1.0f - wIn;
        }
        else
        {
            // Equal-power crossfade for breaths/fricatives (no -3 dB dip).
            wIn = (float) std::sin (0.5 * kPi * t);
            wOut = (float) std::cos (0.5 * kPi * t);
        }
        xfade = std::min (1.0, xfade + xfadeInvLen);
        return wOut * yTrail + wIn * yLead;
    }

    // Normalized cross-correlation (NCC) aligns incoming head near dTarget against
    // outgoing head at dRef without biasing toward higher-energy segments on decays/transients.
    double alignDelay (double dRef, double dTarget, double P) const noexcept
    {
        const int search = std::max (2, (int) (0.16 * P));
        const int span = std::clamp ((int) (0.75 * P), 24, 512);
        const int step = std::max (1, span / 32);
        const int maxD = kRingSize - span - 8;
        const int cMin = std::max ((int) std::ceil (kMinDelay), (int) std::lround (dTarget) - search);
        const int cMax = std::min (maxD, (int) std::lround (dTarget) + search);
        if (cMin >= cMax) return std::clamp (dTarget, kMinDelay, (double) maxD);

        const std::int64_t refBase = (writePos - 1) - (std::int64_t) std::llround (dRef);
        const std::int64_t mask = kRingSize - 1;
        double eRef = 0.0;
        for (int k = 0; k < span; k += step)
        {
            const double rv = (double) buf[(std::size_t) ((refBase - k) & mask)];
            eRef += rv * rv;
        }
        if (! (eRef > 1e-12))
            return std::clamp (dTarget, kMinDelay, (double) maxD);
        const int stride = std::max (1, (cMax - cMin) / 24);
        double bestScore = -1e30;
        int bestD = (int) std::lround (dTarget);
        auto scoreLag = [&] (int cand) noexcept -> double {
            const std::int64_t cBase = (writePos - 1) - cand;
            double acc = 0.0, eCand = 0.0;
            for (int k = 0; k < span; k += step)
            {
                const double rv = (double) buf[(std::size_t) ((refBase - k) & mask)];
                const double cv = (double) buf[(std::size_t) ((cBase - k) & mask)];
                acc += rv * cv;
                eCand += cv * cv;
            }
            const double den = std::sqrt (std::max (1e-18, eRef * eCand));
            return acc / den;
        };
        for (int cand = cMin; cand <= cMax; cand += stride)
        {
            const double sc = scoreLag (cand);
            if (sc > bestScore) { bestScore = sc; bestD = cand; }
        }
        const int fMin = std::max (cMin, bestD - stride);
        const int fMax = std::min (cMax, bestD + stride);
        for (int cand = fMin; cand <= fMax; ++cand)
        {
            const double sc = scoreLag (cand);
            if (sc > bestScore) { bestScore = sc; bestD = cand; }
        }
        return (double) bestD;
    }

    // 4-point Catmull-Rom cubic interpolation (always reads strictly past samples).
    inline float readCubic (double delay) const noexcept
    {
        const double d = std::clamp (delay, kMinDelay, (double) (kRingSize - 8));
        const double pos = (double) (writePos - 1) - d;
        const std::int64_t idx = (std::int64_t) std::floor (pos);
        const float t = (float) (pos - (double) idx);
        const int mask = kRingSize - 1;
        const float y0 = buf[(std::size_t) ((idx - 1) & mask)];
        const float y1 = buf[(std::size_t) (idx & mask)];
        const float y2 = buf[(std::size_t) ((idx + 1) & mask)];
        const float y3 = buf[(std::size_t) ((idx + 2) & mask)];
        const float a = -0.5f * y0 + 1.5f * y1 - 1.5f * y2 + 0.5f * y3;
        const float b = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c = -0.5f * y0 + 0.5f * y2;
        return ((a * t + b) * t + c) * t + y1;
    }

    double sr = 48000.0;
    int baseLatency = 10;
    std::vector<float> buf;
    std::int64_t writePos = 0;
    double leadDelay = 10.0, trailDelay = 10.0, xfade = 1.0, xfadeInvLen = 1.0, smoothPeriod = 266.0;
    bool voiced = false, xfadeVoiced = false;
    std::uint32_t jitterState = 0x13579BDFu;
};

class Shifter final : public VoiceShiftCore
{
public:
    Shifter() : dry ((std::size_t) (2 * dryRing), 0.0f), lagLine ((std::size_t) lagRing, 0.0f) {}

    void prepare (double sampleRate) noexcept override
    {
        sr = std::clamp (std::isfinite (sampleRate) && sampleRate > 0.0 ? sampleRate : 44100.0, 8000.0, 192000.0);
        hop = std::max (32, (int) std::lround (220.0 * sr / 44100.0));
        latency = std::min (latencyFor (sr), dryRing - 1);
        for (auto& v : voices)
        {
            v.det.prepare (sr, minHz, maxHz, hop);
            v.det.setThreshold (0.15f);
            v.det.setHarmonicGuard (true);
            v.shifter.prepare (sr, latency);
            v.formant.prepare (sr);
        }
        rightLag = std::clamp ((int) std::lround (rightLagMs * 0.001 * sr), 0, lagRing - 1);
        dcA = (float) std::exp (-2.0 * kPi * 10.0 / sr);
        glide = 1.0 - std::exp (-1.0 / (0.002 * sr));
        fade = 1.0 - std::exp (-1.0 / (0.015 * sr));
        reset();
    }

    void reset() noexcept override
    {
        for (auto& v : voices)
        {
            v.det.reset();
            v.shifter.reset();
            v.formant.reset();
            v.sung = -1.0;
            v.wanted = v.shift = 0.0;
            v.unvoicedFor = 1e9;
            v.target = -1;
        }
        std::fill (dry.begin(), dry.end(), 0.0f);
        std::fill (lagLine.begin(), lagLine.end(), 0.0f);
        dryPos = lagPos = dualMonoSamples = 0;
        ch0DetReady = wasSharePitch = false;
        still = 1.0;
        apart = 0.0;
        dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0f;
    }

    void process (float* l, float* r, int n, const float* p) noexcept override
    {
        constexpr double robotAt = robotNote;
        const auto pitchSt = pitchSemitones (p[pitch]);
        const auto formantSt = formantSemitones (p[formant]);
        const auto linked = p[link] >= 0.5f;
        const auto md = modeOf (p[mode]);
        const auto amount = driveAmount (p[drive]);
        const auto wet = std::clamp (p[mix], 0.0f, 1.0f);
        const auto stereo = r != nullptr && r != l;
        const int channels = stereo ? 2 : 1;
        const auto fShift = std::exp2 (formantSt / 12.0);
        const auto driveParams = DriveParams::make (amount);
        const auto fixedSemis = std::clamp (pitchSt, -24.0, 24.0);
        const auto fixedRatio = std::exp2 (fixedSemis / 12.0);
        const auto fixedFormantTotal = linked ? fixedSemis + formantSt : formantSt;
        const auto fixedFormantFactor = std::exp2 (fixedFormantTotal / 12.0);
        const auto fixedTiltGain = (float) dbToGain (tiltDb (fixedSemis - fixedFormantTotal));
        const double targetStill = (md != Mode::transpose)
            ? 0.0
            : std::clamp (1.0 - std::max ({ std::abs (pitchSt), std::abs (formantSt), amount }), 0.0, 1.0);
        // Bit-exact dual-mono check for this block (only shares pitch detection if L==R continuously).
        bool blockDualMono = stereo;
        if (blockDualMono)
            for (int i = 0; i < n; ++i)
                if (l[i] != r[i]) { blockDualMono = false; break; }
        if (blockDualMono)
            dualMonoSamples = std::min<std::int64_t> (dualMonoSamples + n, 1000000);
        else
            dualMonoSamples = 0;
        const bool sharePitch = blockDualMono && dualMonoSamples > (std::int64_t) std::ceil (0.04 * sr);
        if (wasSharePitch && ! sharePitch && stereo)
            voices[1].det.copyFrom (voices[0].det);
        wasSharePitch = sharePitch;

        for (int i = 0; i < n; ++i)
        {
            auto clean = [] (float v) { return std::isfinite (v) ? v : 0.0f; };
            const float xin[2] { clean (l[i]), clean (stereo ? r[i] : l[i]) };
            float y[2] { 0.0f, 0.0f };
            double shifted = 0.0;

            for (int c = 0; c < channels; ++c)
            {
                auto& v = voices[(std::size_t) c];
                v.formant.pushAnalysis (xin[c]);
                bool detReady = false;
                if (c == 1 && sharePitch)
                {
                    // Reuse voices[0] pitch estimate on proven dual-mono audio at the exact same hop rate
                    // (preserves L/R symmetry and skips redundant YIN detection on channel 1).
                    if (ch0DetReady)
                    {
                        const auto& e0 = voices[0].det.estimate();
                        v.shifter.setPeriod (e0.voiced && e0.hz > 0.0 ? e0.period : 0.0, e0.voiced && e0.hz > 0.0);
                        v.sung = voices[0].sung;
                        v.target = voices[0].target;
                        v.wanted = voices[0].wanted;
                        v.unvoicedFor = voices[0].unvoicedFor;
                    }
                }
                else
                {
                    detReady = v.det.push (xin[c]);
                    if (c == 0) ch0DetReady = detReady;
                }
                if (detReady)
                {
                    const auto& e = v.det.estimate();
                    if (e.voiced && e.hz > 0.0)
                    {
                        v.shifter.setPeriod (e.period, true);
                        v.sung = vocal::hzToNote (e.hz);
                        v.unvoicedFor = 0.0;
                        if (md == Mode::quantize)
                        {
                            v.target = vocal::nearestNote (v.sung, 0xfff, v.target, 0.03);
                            v.wanted = (double) v.target - v.sung;
                        }
                        else if (md == Mode::robot)
                        {
                            v.target = (int) robotAt;
                            v.wanted = robotAt - v.sung;
                        }
                        else
                        {
                            v.target = -1;
                            v.wanted = 0.0;
                        }
                    }
                    else
                    {
                        v.shifter.setPeriod (0.0, false);
                        v.unvoicedFor += (double) hop / sr;
                        if (v.unvoicedFor > 0.06)
                        {
                            v.sung = -1.0;
                            v.target = -1;
                        }
                    }
                }

                if (md == Mode::transpose)
                {
                    v.target = -1;
                    v.wanted = 0.0;
                }
                v.shift += (md == Mode::transpose ? 1.0 : glide) * (v.wanted - v.shift);
                const bool useFixed = md == Mode::transpose && v.shift == 0.0;
                const auto semis = useFixed ? fixedSemis : std::clamp (v.shift + pitchSt, -24.0, 24.0);
                const auto ratio = useFixed ? fixedRatio : std::exp2 (semis / 12.0);
                const auto formantTotal = useFixed ? fixedFormantTotal : (linked ? semis + formantSt : formantSt);
                const auto formantFactor = useFixed ? fixedFormantFactor : (linked ? ratio * fShift : fShift);

                const float pitched = v.shifter.process (xin[c], ratio);
                float shaped = v.formant.process (pitched, ratio, formantFactor);
                // CausalFormantFilter preserves energy across formant shifts; avoid double-dipping
                // with TD-PSOLA's old tilt compensation (which swung F-12..+12 by ~10 dB).
                y[c] = std::isfinite (shaped) ? shaped : 0.0f;
                shifted = std::max (shifted, std::abs (semis) + std::abs (formantTotal));
            }

            const auto w = (std::size_t) (dryPos & (dryRing - 1));
            const auto rd = (std::size_t) ((dryPos - latency) & (dryRing - 1));
            dry[w] = xin[0];
            dry[w + dryRing] = xin[1];
            const auto d0 = dry[rd], d1 = dry[rd + dryRing];
            ++dryPos;

            still += (targetStill - still) * fade;
            if (still > 1e-6)
            {
                y[0] = (float) (y[0] + still * (d0 - y[0]));
                y[1] = (float) (y[1] + still * (d1 - y[1]));
            }
            if (stereo)
            {
                apart += (std::min (1.0, shifted / 0.5) * (1.0 - still) - apart) * fade;
                lagLine[(std::size_t) (lagPos & (lagRing - 1))] = y[1];
                const auto late = lagLine[(std::size_t) ((lagPos - rightLag) & (lagRing - 1))];
                ++lagPos;
                y[1] = (float) (y[1] + apart * (late - y[1]));
            }
            if (amount > 0.0)
                for (int c = 0; c < channels; ++c)
                {
                    const auto sh = driveParams.apply (y[c]);
                    dcY[c] = sh - dcX[c] + dcA * dcY[c];
                    dcX[c] = sh;
                    y[c] = dcY[c];
                }

            // Neutral default (Shift, P=0, F=0, Drive=0) fades cleanly to unity 1.0 (0.00 dB) so
            // toggling Bypass/On produces zero volume jump. Shifted Demon keeps -2.7 dB trim.
            constexpr float wetTrim = 0.733f;
            const float effectiveTrim = wetTrim + (float) still * (1.0f - wetTrim);
            l[i] = d0 + wet * (effectiveTrim * y[0] - d0);
            if (stereo)
                r[i] = d1 + wet * (effectiveTrim * y[1] - d1);
        }
        const auto& v0 = voices[0];
        meterSung.store ((float) v0.sung, std::memory_order_relaxed);
        meterOut.store (v0.sung > 0.0 ? (float) (v0.sung + v0.shift + pitchSt) : -1.0f, std::memory_order_relaxed);
    }

    int latencySamples() const noexcept override { return latency; }

private:
    struct Voice
    {
        vocal::PitchDetector det;
        DualHeadShifter shifter;
        CausalFormantFilter formant;
        double sung = -1.0, wanted = 0.0, shift = 0.0, unvoicedFor = 1e9;
        int target = -1;
    };
    static constexpr int dryRing = 16384, lagRing = 1024;
    double sr = 44100.0;
    int hop = 160, latency = 9, rightLag = 60;
    std::array<Voice, 2> voices;
    std::vector<float> dry, lagLine;
    std::int64_t dryPos = 0, lagPos = 0, dualMonoSamples = 0;
    bool ch0DetReady = false, wasSharePitch = false;
    double still = 1.0, apart = 0.0, glide = 1.0, fade = 1.0;
    float dcA = 0.999f, dcX[2] {}, dcY[2] {};
    std::atomic<float> meterSung { -1.0f }, meterOut { -1.0f };
};
} // namespace

std::unique_ptr<VoiceShiftCore> make()
{
    return std::make_unique<Shifter>();
}
} // namespace skelly::voiceshift

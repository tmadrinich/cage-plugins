#pragma once
// The Cage — shared metering DSP.
// LoudnessMeter: ITU-R BS.1770-4 / EBU R128 (momentary, short-term, gated integrated).
// TruePeakMeter: 4x polyphase oversampled peak detector (dBTP).
// CorrelationMeter: smoothed L/R phase correlation.
// SampleTap: lock-free audio -> GUI sample feed for spectrum analysers.
// All process() calls are real-time safe (no allocation, no locks).

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace cage
{
static constexpr float kSilenceDb = -100.0f;

inline float energyToLufs (double meanSquare)
{
    if (meanSquare <= 1.0e-12)
        return kSilenceDb;
    return (float) (-0.691 + 10.0 * std::log10 (meanSquare));
}

//==============================================================================
class LoudnessMeter
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        designKWeighting();
        samplesPerSub = juce::jmax (1, (int) std::lround (sr * 0.1)); // 100 ms
        reset();
    }

    void reset()
    {
        for (auto* f : { &shelf, &highpass })
            f->reset();
        subAcc = 0.0;
        subCount = 0;
        ring.fill (0.0);
        ringPos = 0;
        ringFilled = 0;
        histEnergy.fill (0.0);
        histCount.fill (0);
        momentary.store (kSilenceDb);
        shortTerm.store (kSilenceDb);
        integrated.store (kSilenceDb);
    }

    // right may be nullptr for a mono source.
    void process (const float* left, const float* right, int numSamples)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            double l = highpass.process (shelf.process ((double) left[i], 0), 0);
            double e = l * l;
            if (right != nullptr)
            {
                double r = highpass.process (shelf.process ((double) right[i], 1), 1);
                e += r * r;
            }
            subAcc += e;

            if (++subCount >= samplesPerSub)
                finishSubBlock();
        }
    }

    float getMomentary() const  { return momentary.load(); }
    float getShortTerm() const  { return shortTerm.load(); }
    float getIntegrated() const { return integrated.load(); }

private:
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double z1[2] {}, z2[2] {};

        inline double process (double x, int ch)
        {
            const double y = b0 * x + z1[ch];
            z1[ch] = b1 * x - a1 * y + z2[ch];
            z2[ch] = b2 * x - a2 * y;
            return y;
        }
        void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0.0; }
    };

    void designKWeighting()
    {
        // Stage 1: high-shelf (head effects). Coefficients valid at any sample rate.
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K  = std::tan (juce::MathConstants<double>::pi * f0 / sr);
            const double Vh = std::pow (10.0, G / 20.0);
            const double Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            shelf.b0 = (Vh + Vb * K / Q + K * K) / a0;
            shelf.b1 = 2.0 * (K * K - Vh) / a0;
            shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
            shelf.a1 = 2.0 * (K * K - 1.0) / a0;
            shelf.a2 = (1.0 - K / Q + K * K) / a0;
        }
        // Stage 2: RLB high-pass.
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K  = std::tan (juce::MathConstants<double>::pi * f0 / sr);
            const double a0 = 1.0 + K / Q + K * K;
            highpass.b0 = 1.0;
            highpass.b1 = -2.0;
            highpass.b2 = 1.0;
            highpass.a1 = 2.0 * (K * K - 1.0) / a0;
            highpass.a2 = (1.0 - K / Q + K * K) / a0;
        }
    }

    void finishSubBlock()
    {
        ring[(size_t) ringPos] = subAcc / (double) samplesPerSub;
        ringPos = (ringPos + 1) % kRing;
        ringFilled = juce::jmin (ringFilled + 1, kRing);
        subAcc = 0.0;
        subCount = 0;

        auto meanOfLast = [this] (int count)
        {
            double sum = 0.0;
            for (int k = 1; k <= count; ++k)
                sum += ring[(size_t) ((ringPos - k + kRing) % kRing)];
            return sum / (double) count;
        };

        // Momentary (400 ms) — also the gating block for integrated (75% overlap).
        if (ringFilled >= 4)
        {
            const double blockE = meanOfLast (4);
            const float  blockL = energyToLufs (blockE);
            momentary.store (blockL);

            if (blockL > -70.0f) // absolute gate
            {
                const int bin = juce::jlimit (0, kBins - 1, (int) ((blockL + 70.0f) * 10.0f));
                histEnergy[(size_t) bin] += blockE;
                histCount[(size_t) bin] += 1;
            }
            updateIntegrated();
        }

        // Short-term (3 s); shows a partial window until 3 s have elapsed.
        shortTerm.store (energyToLufs (meanOfLast (ringFilled)));
    }

    void updateIntegrated()
    {
        double sum = 0.0;
        uint64_t count = 0;
        for (int b = 0; b < kBins; ++b)
        {
            sum += histEnergy[(size_t) b];
            count += histCount[(size_t) b];
        }
        if (count == 0)
        {
            integrated.store (kSilenceDb);
            return;
        }

        const float relativeGate = energyToLufs (sum / (double) count) - 10.0f;
        const int firstBin = juce::jlimit (0, kBins, (int) std::ceil ((relativeGate + 70.0f) * 10.0f));

        double gatedSum = 0.0;
        uint64_t gatedCount = 0;
        for (int b = firstBin; b < kBins; ++b)
        {
            gatedSum += histEnergy[(size_t) b];
            gatedCount += histCount[(size_t) b];
        }
        integrated.store (gatedCount > 0 ? energyToLufs (gatedSum / (double) gatedCount) : kSilenceDb);
    }

    static constexpr int kRing = 30;  // 30 x 100 ms = 3 s
    static constexpr int kBins = 800; // -70 .. +10 LUFS in 0.1 dB bins

    double sr = 48000.0;
    Biquad shelf, highpass;
    int samplesPerSub = 4800, subCount = 0;
    double subAcc = 0.0;
    std::array<double, kRing> ring {};
    int ringPos = 0, ringFilled = 0;
    std::array<double, kBins> histEnergy {};
    std::array<uint32_t, kBins> histCount {};
    std::atomic<float> momentary { kSilenceDb }, shortTerm { kSilenceDb }, integrated { kSilenceDb };
};

//==============================================================================
class TruePeakMeter
{
public:
    TruePeakMeter()
    {
        // 48-tap windowed-sinc interpolator, split into 4 phases of 12 taps.
        constexpr int N = kPhases * kTaps;
        for (int n = 0; n < N; ++n)
        {
            const double t = ((double) n - (N - 1) * 0.5) / (double) kPhases;
            const double sinc = std::abs (t) < 1.0e-9 ? 1.0
                                  : std::sin (juce::MathConstants<double>::pi * t) / (juce::MathConstants<double>::pi * t);
            const double w = 0.42 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * n / (N - 1))
                                  + 0.08 * std::cos (4.0 * juce::MathConstants<double>::pi * n / (N - 1));
            coeffs[(size_t) (n % kPhases)][(size_t) (n / kPhases)] = (float) (sinc * w);
        }
        reset();
    }

    void reset()
    {
        for (auto& h : history)
            h.fill (0.0f);
        maxPeak.store (kSilenceDb);
        resetMax = true;
    }

    void process (const float* left, const float* right, int numSamples)
    {
        float peak = 0.0f;
        const float* chans[2] = { left, right };
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* x = chans[ch];
            if (x == nullptr)
                continue;
            auto& h = history[(size_t) ch];
            for (int i = 0; i < numSamples; ++i)
            {
                for (int k = kTaps - 1; k > 0; --k)
                    h[(size_t) k] = h[(size_t) (k - 1)];
                h[0] = x[i];

                peak = juce::jmax (peak, std::abs (x[i]));
                for (int p = 0; p < kPhases; ++p)
                {
                    float y = 0.0f;
                    for (int k = 0; k < kTaps; ++k)
                        y += coeffs[(size_t) p][(size_t) k] * h[(size_t) k];
                    peak = juce::jmax (peak, std::abs (y));
                }
            }
        }

        const float db = peak > 1.0e-6f ? juce::Decibels::gainToDecibels (peak) : kSilenceDb;
        if (resetMax || db > maxPeak.load())
        {
            maxPeak.store (db);
            resetMax = false;
        }
    }

    float getMaxDb() const { return maxPeak.load(); }

private:
    static constexpr int kPhases = 4, kTaps = 12;
    std::array<std::array<float, kTaps>, kPhases> coeffs {};
    std::array<std::array<float, kTaps>, 2> history {};
    std::atomic<float> maxPeak { kSilenceDb };
    bool resetMax = true;
};

//==============================================================================
class CorrelationMeter
{
public:
    void prepare (double sampleRate)
    {
        coeff = std::exp (-1.0 / (0.3 * sampleRate)); // ~300 ms
        lr = ll = rr = 0.0;
    }

    void process (const float* left, const float* right, int numSamples)
    {
        if (right == nullptr)
        {
            value.store (1.0f);
            return;
        }
        const double a = coeff, b = 1.0 - coeff;
        for (int i = 0; i < numSamples; ++i)
        {
            lr = a * lr + b * (double) left[i] * right[i];
            ll = a * ll + b * (double) left[i] * left[i];
            rr = a * rr + b * (double) right[i] * right[i];
        }
        const double denom = std::sqrt (ll * rr);
        value.store (denom > 1.0e-10 ? (float) juce::jlimit (-1.0, 1.0, lr / denom) : 1.0f);
    }

    float get() const { return value.load(); }

private:
    double coeff = 0.9999, lr = 0, ll = 0, rr = 0;
    std::atomic<float> value { 1.0f };
};

//==============================================================================
// Single-producer (audio thread) / single-consumer (GUI) mono sample feed.
class SampleTap
{
public:
    void push (const float* left, const float* right, int numSamples)
    {
        int start1, size1, start2, size2;
        fifo.prepareToWrite (numSamples, start1, size1, start2, size2);
        auto write = [&] (int dest, int count, int srcOffset)
        {
            for (int i = 0; i < count; ++i)
            {
                const int s = srcOffset + i;
                buffer[(size_t) (dest + i)] = right != nullptr ? 0.5f * (left[s] + right[s]) : left[s];
            }
        };
        write (start1, size1, 0);
        write (start2, size2, size1);
        fifo.finishedWrite (size1 + size2); // drops samples if GUI is not reading
    }

    // Returns number of samples copied into dest (up to maxSamples).
    int pull (float* dest, int maxSamples)
    {
        int start1, size1, start2, size2;
        fifo.prepareToRead (maxSamples, start1, size1, start2, size2);
        std::copy_n (buffer.data() + start1, size1, dest);
        std::copy_n (buffer.data() + start2, size2, dest + size1);
        fifo.finishedRead (size1 + size2);
        return size1 + size2;
    }

private:
    static constexpr int kSize = 32768;
    juce::AbstractFifo fifo { kSize };
    std::array<float, kSize> buffer {};
};

} // namespace cage

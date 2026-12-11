#pragma once
// The Cage — GUI-side FFT analyser fed by a cage::SampleTap.
// Call update() from a GUI timer; read smoothed power per FFT bin.

#include <juce_dsp/juce_dsp.h>
#include "CageMeters.h"

namespace cage
{
class SpectrumAnalyser
{
public:
    static constexpr int order = 12;
    static constexpr int size  = 1 << order; // 4096
    static constexpr int numBins = size / 2;

    SpectrumAnalyser() : fft (order), window (size, juce::dsp::WindowingFunction<float>::hann, false)
    {
        fast.fill (1.0e-12f);
        slow.fill (1.0e-12f);
    }

    // Returns true if new audio arrived.
    bool update (SampleTap& tap)
    {
        std::array<float, 8192> incoming;
        int got = 0, n;
        while ((n = tap.pull (incoming.data(), (int) incoming.size())) > 0)
        {
            // keep only the newest `size` samples in the rolling buffer
            const int take = juce::jmin (n, size);
            const int keep = size - take;
            std::memmove (rolling.data(), rolling.data() + take, sizeof (float) * (size_t) keep);
            std::copy_n (incoming.data() + (n - take), take, rolling.data() + keep);
            got += n;
        }
        if (got == 0)
            return false;

        std::fill (work.begin(), work.end(), 0.0f);
        std::copy (rolling.begin(), rolling.end(), work.begin());

        float rms = 0.0f;
        for (int i = 0; i < size; ++i)
            rms += rolling[(size_t) i] * rolling[(size_t) i];
        rms = std::sqrt (rms / (float) size);
        const bool active = rms > 0.001f; // about -60 dBFS

        window.multiplyWithWindowingTable (work.data(), size);
        fft.performFrequencyOnlyForwardTransform (work.data(), true);

        // Hann window coherent gain 0.5 -> normalise so a full-scale sine reads ~0 dB.
        const float norm = 2.0f / ((float) size * 0.5f);
        for (int b = 0; b < numBins; ++b)
        {
            const float mag = work[(size_t) b] * norm;
            const float p = mag * mag + 1.0e-12f;
            fast[(size_t) b] = 0.65f * fast[(size_t) b] + 0.35f * p;
            if (active)
                slow[(size_t) b] = 0.985f * slow[(size_t) b] + 0.015f * p; // ~2 s average
        }
        return true;
    }

    float fastPower (int bin) const { return fast[(size_t) bin]; }
    float slowPower (int bin) const { return slow[(size_t) bin]; }

    // Average power (dB) of slow spectrum between two frequencies.
    float bandDb (float loHz, float hiHz, double sampleRate) const
    {
        const double binHz = sampleRate / (double) size;
        const int lo = juce::jlimit (1, numBins - 1, (int) std::floor (loHz / binHz));
        const int hi = juce::jlimit (lo + 1, numBins, (int) std::ceil (hiHz / binHz));
        double sum = 0.0;
        for (int b = lo; b < hi; ++b)
            sum += slow[(size_t) b];
        return (float) (10.0 * std::log10 (sum + 1.0e-12));
    }

    void reset()
    {
        fast.fill (1.0e-12f);
        slow.fill (1.0e-12f);
        rolling.fill (0.0f);
    }

private:
    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    std::array<float, size> rolling {};
    std::array<float, size * 2> work {};
    std::array<float, numBins> fast {}, slow {};
};
} // namespace cage

// Checks the shared meters against EBU Tech 3341 style signals.
#include <juce_core/juce_core.h>
#include "CageMeters.h"
#include <cstdio>

static bool check (const char* name, float got, float want, float tol)
{
    const bool ok = std::abs (got - want) <= tol;
    std::printf ("%-44s got %7.2f  want %7.2f  %s\n", name, got, want, ok ? "PASS" : "FAIL");
    return ok;
}

int main()
{
    bool ok = true;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("-- %.0f Hz\n", sr);
        const int n = (int) (sr * 20);
        std::vector<float> s ((size_t) n);
        // 1 kHz sine at -23 dBFS on both channels -> -23 LUFS
        const float amp = juce::Decibels::decibelsToGain (-23.0f);
        for (int i = 0; i < n; ++i) s[(size_t) i] = amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * i / sr);
        cage::LoudnessMeter lm; lm.prepare (sr);
        lm.process (s.data(), s.data(), n);
        ok &= check ("integrated, -23 dBFS 1k sine stereo", lm.getIntegrated(), -23.0f, 0.1f);
        ok &= check ("short-term", lm.getShortTerm(), -23.0f, 0.1f);
        ok &= check ("momentary", lm.getMomentary(), -23.0f, 0.1f);

        // Gating: 10 s at -36 then 10 s at -23 (Tech 3341 case 3-ish) -> about -23
        std::vector<float> g ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const float a = juce::Decibels::decibelsToGain (i < n / 2 ? -36.0f : -23.0f);
            g[(size_t) i] = a * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * i / sr);
        }
        cage::LoudnessMeter lg; lg.prepare (sr);
        lg.process (g.data(), g.data(), n);
        ok &= check ("integrated w/ relative gate (-36 then -23)", lg.getIntegrated(), -23.0f, 0.2f);

        // True peak: fs/4 sine at 45 deg phase, sample peak 0.707 but true peak 1.0 -> 0 dBTP
        std::vector<float> t (4096);
        for (int i = 0; i < 4096; ++i)
            t[(size_t) i] = 0.5f * (float) std::sin (juce::MathConstants<double>::pi * 0.5 * i + juce::MathConstants<double>::pi * 0.25);
        cage::TruePeakMeter tp; tp.process (t.data(), t.data(), 4096);
        ok &= check ("true peak, fs/4 sine, samples at -9 dBFS", tp.getMaxDb(), -6.02f, 0.6f);
    }
    std::printf (ok ? "ALL PASS\n" : "SOME FAILED\n");
    return ok ? 0 : 1;
}

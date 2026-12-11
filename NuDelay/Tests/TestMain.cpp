//==============================================================================
/** Duke's bench for NuDelay v1.0.0. Checks:
      1.  Bypass bit-exact; DELAY ON off bit-exact.
      2.  Latency: reported 0, dry impulse lands at sample 0.
      3.  Tempo grid: delay samples EXACT (API) and the first repeat
          lands within +/-4 samples of the grid at six BPM/division
          combinations (dotted, triplet, half, sixteenth included).
      4.  Free time: SYNC off, 375 ms = 18000 samples, same landing.
      5.  Feedback decay: repeat ratios track the FEEDBACK knob;
          FEEDBACK 0 gives exactly one repeat.
      6.  Ducking: at DUCKING 60 the repeats sit -7.2 dB (spec amount)
          under a continuous loud vocal, recover (bloom) in the gaps,
          and DUCKING 0 shows no dip.
      7.  Tone: repeat HF/LF balance moves Dark < Neutral < Bright.
      8.  Mix law: MIX 0 is bit-exact dry; MIX 50 is half of MIX 100.
      9.  Soak: 20 s of noise with every control being swept —
          finite, bounded, no runaway.
      10. State save/load roundtrip.
    Exit code 0 = all pass. Prints one line per check with numbers. */
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Source/PluginProcessor.h"
#include <cmath>
#include <cstdio>

namespace
{
    int failures = 0;
    void check (bool ok, const juce::String& name, const juce::String& detail = {})
    {
        std::printf ("%s  %s%s%s\n", ok ? "PASS" : "FAIL", name.toRawUTF8(),
                     detail.isEmpty() ? "" : "  [", detail.isEmpty() ? "" : (detail + "]").toRawUTF8());
        if (! ok) ++failures;
    }

    constexpr double SR = 48000.0;
    constexpr int BLOCK = 512;

    struct Proc
    {
        NuDelayProcessor p;
        Proc()
        {
            p.setPlayConfigDetails (2, 2, SR, BLOCK);
        }
        void prepare() { p.prepareToPlay (SR, BLOCK); }
        void run (juce::AudioBuffer<float>& buf)
        {
            juce::MidiBuffer midi;
            const int total = buf.getNumSamples();
            for (int pos = 0; pos < total; pos += BLOCK)
            {
                const int n = juce::jmin (BLOCK, total - pos);
                juce::AudioBuffer<float> sub (buf.getArrayOfWritePointers(), 2, pos, n);
                p.processBlock (sub, midi);
            }
        }
    };

    juce::AudioBuffer<float> makeBuf (double seconds)
    {
        return juce::AudioBuffer<float> (2, (int) (seconds * SR));
    }

    void fillImpulse (juce::AudioBuffer<float>& b, float amp = 0.8f)
    {
        b.clear();
        b.setSample (0, 0, amp);
        b.setSample (1, 0, amp);
    }

    void fillSine (juce::AudioBuffer<float>& b, double freq, float amp, double loudUntilSec = -1.0)
    {
        const int total = b.getNumSamples();
        const int loudN = loudUntilSec < 0.0 ? total : (int) (loudUntilSec * SR);
        for (int i = 0; i < total; ++i)
        {
            const float s = i < loudN ? amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * freq * i / SR)
                                      : 0.0f;
            b.setSample (0, i, s);
            b.setSample (1, i, s * 0.92f);
        }
    }

    void fillNoise (juce::AudioBuffer<float>& b, float amp, unsigned int seed)
    {
        unsigned int lcg = seed;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            lcg = lcg * 1664525u + 1013904223u;
            const float s = (float) (((double) (lcg >> 8) / 16777216.0) * 2.0 - 1.0) * amp;
            b.setSample (0, i, s);
            b.setSample (1, i, s * 0.9f);
        }
    }

    double rmsRange (const juce::AudioBuffer<float>& b, int ch, double t0, double t1)
    {
        const int i0 = (int) (t0 * SR), i1 = juce::jmin (b.getNumSamples(), (int) (t1 * SR));
        double acc = 0.0;
        for (int i = i0; i < i1; ++i) { const double s = b.getSample (ch, i); acc += s * s; }
        return std::sqrt (acc / juce::jmax (1, i1 - i0));
    }

    double peakRange (const juce::AudioBuffer<float>& b, int from, int to)
    {
        double pk = 0.0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = from; i < juce::jmin (to, b.getNumSamples()); ++i)
                pk = juce::jmax (pk, (double) std::abs (b.getSample (ch, i)));
        return pk;
    }

    int firstAbove (const juce::AudioBuffer<float>& b, int from, float thr)
    {
        for (int i = from; i < b.getNumSamples(); ++i)
            if (std::abs (b.getSample (0, i)) > thr || std::abs (b.getSample (1, i)) > thr)
                return i;
        return -1;
    }

    double goertzel (const juce::AudioBuffer<float>& b, int ch, double t0, double t1, double freq)
    {
        const int i0 = (int) (t0 * SR), i1 = juce::jmin (b.getNumSamples(), (int) (t1 * SR));
        const int N = i1 - i0;
        const double w = 2.0 * juce::MathConstants<double>::pi * freq / SR;
        const double coeff = 2.0 * std::cos (w);
        double s0 = 0.0, s1 = 0.0, s2 = 0.0;
        for (int i = i0; i < i1; ++i) { s0 = b.getSample (ch, i) + coeff * s1 - s2; s2 = s1; s1 = s0; }
        return std::sqrt (juce::jmax (0.0, s1 * s1 + s2 * s2 - coeff * s1 * s2)) / N;
    }

    void setStd (NuDelayProcessor& p, float fb, float duck, float tone, float mix)
    {
        p.feedbackParam->store (fb);
        p.duckingParam->store (duck);
        p.toneParam->store (tone);
        p.mixParam->store (mix);
        p.outputParam->store (0.0f);
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    std::printf ("NuDelay bench (48 kHz, block 512)\n");

    // 1. Bypass / DELAY OFF bit-exact -------------------------------------
    {
        Proc a, b;
        a.p.bypassParam->store (1.0f);
        b.p.delayOnParam->store (0.0f);
        a.prepare(); b.prepare();
        auto inA = makeBuf (0.5); fillNoise (inA, 0.7f, 424242u);
        auto inB = inA;
        auto ref = inA;
        a.run (inA); b.run (inB);
        bool exactA = true, exactB = true;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < inA.getNumSamples(); ++i)
            {
                if (inA.getSample (ch, i) != ref.getSample (ch, i)) exactA = false;
                if (inB.getSample (ch, i) != ref.getSample (ch, i)) exactB = false;
            }
        check (exactA, "1a. Bypass bit-exact (random stereo, sample-identical)");
        check (exactB, "1b. DELAY ON off = bit-exact dry");
    }

    // 2. Latency ------------------------------------------------------------
    {
        Proc a;
        setStd (a.p, 0.0f, 0.0f, 0.0f, 30.0f);
        a.prepare();
        auto buf = makeBuf (0.1); fillImpulse (buf, 0.8f);
        a.run (buf);
        const int reported = a.p.getLatencySamples();
        check (reported == 0 && std::abs (buf.getSample (0, 0) - 0.8f) < 1.0e-6f,
               "2. Latency 0 samples; dry impulse lands at sample 0",
               "reported " + juce::String (reported) + ", out[0] " + juce::String (buf.getSample (0, 0), 4));
    }

    // 3. Tempo grid ---------------------------------------------------------
    {
        struct Case { double bpm; int div; int expected; const char* name; };
        const Case cases[] = {
            { 120.0, 3, 24000, "120 BPM 1/4" },
            { 120.0, 7, 18000, "120 BPM 1/8." },
            {  90.0, 3, 32000, "90 BPM 1/4" },
            {  60.0, 0, 96000, "60 BPM 1/2" },
            { 120.0, 5, 16000, "120 BPM 1/4T" },
            { 100.0, 9,  7200, "100 BPM 1/16" },
        };
        bool allOk = true;
        juce::String detail;
        for (const auto& c : cases)
        {
            Proc a;
            a.p.manualBpmParam->store ((float) c.bpm);
            a.p.timeDivisionParam->store ((float) c.div);
            setStd (a.p, 0.0f, 0.0f, 0.0f, 100.0f);
            a.prepare();
            const int apiSamples = a.p.getDelaySamples();
            auto buf = makeBuf ((c.expected + 8192) / SR + 0.05);
            fillImpulse (buf);
            a.run (buf);
            const int found = firstAbove (buf, 100, 0.05f);
            const double early = peakRange (buf, 100, c.expected - 5);
            const bool ok = apiSamples == c.expected
                         && found > 0 && std::abs (found - c.expected) <= 4
                         && early < 0.01;
            if (! ok) allOk = false;
            detail += juce::String (c.name) + ": api " + juce::String (apiSamples)
                    + " found " + juce::String (found) + "; ";
        }
        check (allOk, "3. Tempo grid exact (API) + first repeat within +/-4 samples, no early leak", detail);
    }

    // 4. Free time ----------------------------------------------------------
    {
        Proc a;
        a.p.syncParam->store (0.0f);
        a.p.timeMsParam->store (375.0f);
        setStd (a.p, 0.0f, 0.0f, 0.0f, 100.0f);
        a.prepare();
        auto buf = makeBuf (0.6); fillImpulse (buf);
        a.run (buf);
        const int found = firstAbove (buf, 100, 0.05f);
        check (a.p.getDelaySamples() == 18000 && found > 0 && std::abs (found - 18000) <= 4,
               "4. Free time 375 ms = 18000 samples, repeat lands on it",
               "api " + juce::String (a.p.getDelaySamples()) + " found " + juce::String (found));
    }

    // 5. Feedback decay -------------------------------------------------------
    {
        Proc a;
        setStd (a.p, 35.0f, 0.0f, 0.0f, 100.0f);
        a.prepare();
        auto buf = makeBuf (2.2); fillImpulse (buf);
        a.run (buf);
        const double p1 = peakRange (buf, 24000 - 200, 24000 + 200);
        const double p2 = peakRange (buf, 48000 - 200, 48000 + 200);
        const double p3 = peakRange (buf, 72000 - 200, 72000 + 200);
        const double r1 = p2 / p1, r2 = p3 / p2;
        check (r1 > 0.27 && r1 < 0.43 && r2 > 0.27 && r2 < 0.43,
               "5a. Feedback 35%: repeat ratios ~0.35 per step",
               "p1 " + juce::String (p1, 3) + " r1 " + juce::String (r1, 3) + " r2 " + juce::String (r2, 3));

        Proc b;
        setStd (b.p, 0.0f, 0.0f, 0.0f, 100.0f);
        b.prepare();
        auto buf2 = makeBuf (2.2); fillImpulse (buf2);
        b.run (buf2);
        const double q1 = peakRange (buf2, 24000 - 200, 24000 + 200);
        const double q2 = peakRange (buf2, 48000 - 200, 48000 + 200);
        check (q2 < 0.01 * q1, "5b. Feedback 0%: exactly one repeat",
               "second repeat " + juce::String (q2, 5) + " vs first " + juce::String (q1, 3));
    }

    // 6. Ducking --------------------------------------------------------------
    {
        auto runSine = [] (float duck, double loudUntil, double seconds, float* duckOut,
                           float mix = 100.0f) {
            Proc a;
            setStd (a.p, 0.0f, duck, 0.0f, mix);
            a.prepare();
            auto buf = makeBuf (seconds);
            fillSine (buf, 220.0, 0.5f, loudUntil);
            a.run (buf);
            if (duckOut != nullptr) *duckOut = a.p.getDuckGainDb();
            return buf;
        };
        // Wet-only extraction: a MIX 0 run is bit-exact dry (check 8a),
        // so out(mix 100) - out(mix 0) isolates the wet path exactly.
        auto wetOnly = [] (juce::AudioBuffer<float>& wet, juce::AudioBuffer<float>& dry) {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < wet.getNumSamples(); ++i)
                    wet.setSample (ch, i, wet.getSample (ch, i) - dry.getSample (ch, i));
        };
        float duckA = 0.0f, duckB = 0.0f;
        auto bufA = runSine (60.0f, -1.0, 2.5, &duckA);   // continuous loud vocal
        auto bufC = runSine (0.0f, -1.0, 2.5, nullptr);   // no ducking
        auto bufB = runSine (60.0f, 0.5, 1.6, &duckB);     // vocal stops, repeats bloom
        auto dryA = runSine (60.0f, -1.0, 2.5, nullptr, 0.0f);
        auto dryB = runSine (60.0f, 0.5, 1.6, nullptr, 0.0f);
        wetOnly (bufA, dryA);
        wetOnly (bufC, dryA);
        wetOnly (bufB, dryB);
        const double lvlA = rmsRange (bufA, 0, 2.0, 2.5);
        const double lvlC = rmsRange (bufC, 0, 2.0, 2.5);
        const double dipDb = juce::Decibels::gainToDecibels (lvlA / lvlC);
        const double bloomA = rmsRange (bufA, 0, 0.92, 1.0);
        const double bloomB = rmsRange (bufB, 0, 0.92, 1.0);
        const double bloomDb = juce::Decibels::gainToDecibels (bloomB / bloomA);
        check (dipDb < -5.8 && dipDb > -8.6,
               "6a. Ducking 60%: repeats dip -7.2 dB (spec) under a loud vocal",
               "dip " + juce::String (dipDb, 2) + " dB, live duck gain " + juce::String (duckA, 2) + " dB");
        check (bloomDb > 4.0,
               "6b. Ducking blooms back up in the gaps",
               "bloom +" + juce::String (bloomDb, 2) + " dB, duck after silence " + juce::String (duckB, 2) + " dB");
    }

    // 7. Tone -------------------------------------------------------------------
    {
        auto toneRatio = [] (float tone) {
            Proc a;
            a.p.syncParam->store (0.0f);
            a.p.timeMsParam->store (100.0f);
            setStd (a.p, 85.0f, 0.0f, tone, 100.0f);
            a.prepare();
            auto buf = makeBuf (1.2);
            fillNoise (buf, 0.0f, 777u); // silence first
            // 50 ms noise burst at the start
            unsigned int lcg = 777u;
            for (int i = 0; i < (int) (0.05 * SR); ++i)
            {
                lcg = lcg * 1664525u + 1013904223u;
                const float s = (float) (((double) (lcg >> 8) / 16777216.0) * 2.0 - 1.0) * 0.6f;
                buf.setSample (0, i, s);
                buf.setSample (1, i, s * 0.9f);
            }
            a.run (buf);
            const double g8 = goertzel (buf, 0, 0.41, 0.49, 8000.0);
            const double g05 = goertzel (buf, 0, 0.41, 0.49, 500.0);
            return g8 / juce::jmax (1.0e-9, g05);
        };
        const double rDark = toneRatio (-100.0f);
        const double rNeut = toneRatio (0.0f);
        const double rBright = toneRatio (100.0f);
        check (rDark < 0.45 * rNeut && rBright > 1.6 * rNeut,
               "7. Tone moves the repeats: Dark < Neutral < Bright (8k/500 ratio, 4th repeat)",
               "dark " + juce::String (rDark, 3) + " neutral " + juce::String (rNeut, 3)
               + " bright " + juce::String (rBright, 3));
    }

    // 8. Mix law ------------------------------------------------------------------
    {
        Proc a;
        setStd (a.p, 90.0f, 60.0f, 0.0f, 0.0f); // mix 0, everything else hostile
        a.prepare();
        auto buf = makeBuf (0.5); fillNoise (buf, 0.7f, 31337u);
        auto ref = buf;
        a.run (buf);
        bool exact = true;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < buf.getNumSamples(); ++i)
                if (buf.getSample (ch, i) != ref.getSample (ch, i)) exact = false;
        check (exact, "8a. MIX 0 = bit-exact dry (even at FB 90 / DUCK 60)");

        auto wetRms = [] (float mix) {
            Proc p;
            setStd (p.p, 0.0f, 0.0f, 0.0f, mix);
            p.prepare();
            auto b = makeBuf (2.0);
            fillSine (b, 220.0, 0.5f, 1.0); // loud for 1 s, then silent
            p.run (b);
            // Window where the dry is silent but its repeats (500 ms
            // delay) are still arriving: pure wet, no dry confound.
            return rmsRange (b, 0, 1.25, 1.5);
        };
        const double wet100 = wetRms (100.0f), wet50 = wetRms (50.0f);
        const double ratio = wet50 / juce::jmax (1.0e-9, wet100);
        check (ratio > 0.44 && ratio < 0.56,
               "8b. MIX 50 wet level is half of MIX 100",
               "ratio " + juce::String (ratio, 3));
    }

    // 9. Soak -----------------------------------------------------------------------
    {
        Proc a;
        a.prepare();
        unsigned int lcg = 20261210u;
        auto rnd = [&lcg]() { lcg = lcg * 1664525u + 1013904223u; return (double) (lcg >> 8) / 16777216.0; };
        bool ok = true;
        double maxPeak = 0.0;
        auto buf = makeBuf (0.5);
        for (int step = 0; step < 40; ++step)
        {
            a.p.syncParam->store (rnd() < 0.5 ? 0.0f : 1.0f);
            a.p.timeDivisionParam->store ((float) (int) (rnd() * 12.0));
            a.p.timeMsParam->store ((float) (5.0 + rnd() * 1995.0));
            a.p.manualBpmParam->store ((float) (40.0 + rnd() * 200.0));
            a.p.feedbackParam->store ((float) (rnd() * 95.0));
            a.p.duckingParam->store ((float) (rnd() * 100.0));
            a.p.toneParam->store ((float) (rnd() * 200.0 - 100.0));
            a.p.mixParam->store ((float) (rnd() * 100.0));
            fillNoise (buf, 0.7f, lcg);
            a.run (buf);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < buf.getNumSamples(); ++i)
                {
                    const float s = buf.getSample (ch, i);
                    if (! std::isfinite (s)) ok = false;
                    maxPeak = juce::jmax (maxPeak, (double) std::abs (s));
                }
        }
        check (ok && maxPeak < 24.0,
               "9. Soak: 20 s noise, all controls swept — finite and bounded",
               "max peak " + juce::String (maxPeak, 2));
    }

    // 10. State roundtrip -------------------------------------------------------------
    {
        // Set the way a host sets them (through the parameter objects),
        // because APVTS keeps its state tree in sync via those calls —
        // raw atomic stores (used elsewhere in this bench for speed)
        // bypass the state tree by design.
        Proc a;
        auto setParam = [&a] (const char* id, float value) {
            if (auto* param = a.p.parameters.getParameter (id))
                param->setValueNotifyingHost (param->convertTo0to1 (value));
        };
        setParam ("timeDivision", 7.0f);
        setParam ("feedback", 42.5f);
        setParam ("ducking", 25.0f);
        setParam ("tone", 30.0f);
        setParam ("mix", 65.0f);
        setParam ("sync", 0.0f);
        setParam ("timeMs", 625.0f);
        juce::MemoryBlock block;
        a.p.getStateInformation (block);
        Proc b;
        b.p.setStateInformation (block.getData(), (int) block.getSize());
        const bool ok = (int) *b.p.timeDivisionParam == 7
                     && std::abs (*b.p.feedbackParam - 42.5f) < 0.01f
                     && std::abs (*b.p.duckingParam - 25.0f) < 0.01f
                     && std::abs (*b.p.toneParam - 30.0f) < 0.01f
                     && std::abs (*b.p.mixParam - 65.0f) < 0.01f
                     && *b.p.syncParam < 0.5f
                     && std::abs (*b.p.timeMsParam - 625.0f) < 0.01f;
        check (ok, "10. State save/load roundtrip restores all settings",
               "div " + juce::String ((int) *b.p.timeDivisionParam)
               + " fb " + juce::String (*b.p.feedbackParam, 2)
               + " duck " + juce::String (*b.p.duckingParam, 2)
               + " tone " + juce::String (*b.p.toneParam, 2)
               + " mix " + juce::String (*b.p.mixParam, 2)
               + " sync " + juce::String (*b.p.syncParam, 2)
               + " ms " + juce::String (*b.p.timeMsParam, 2));
    }

    std::printf ("%s (%d failures)\n", failures == 0 ? "ALL PASS" : "FAILURES PRESENT", failures);
    return failures == 0 ? 0 : 1;
}

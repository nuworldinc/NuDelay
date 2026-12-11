//==============================================================================
/** Renders the REAL NuDelay editor (from the built plugin code) to PNGs
    for the face pass:
      (a) live-sync.png        — face defaults (SYNC, 120 BPM, 1/4),
                                 fed one vocal phrase then silence, so
                                 the DELAY TRACE shows the real phrase
                                 bright at the left, its repeats stepping
                                 right on the grid, and the ducking curve
                                 dipping under the phrase and blooming
                                 in the gaps.
      (b) free-time.png        — SYNC off, TIME 375 ms: SYNC pill dark,
                                 chips read ms only.
      (c) tempo-90-dotted.png  — 90 BPM session, dotted 1/8: chips read
                                 "120 -> 90 BPM" / "1/8. = 500 ms".
      (d) bypassed.png         — bypass engaged: face dark grey, glow
                                 dead, trace collapsed, only BYPASS lit.
    Usage: NuDelayShot <outDir> */
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cmath>
#include <cstdio>

static void pumpLoop (int ms)
{
    if (auto* mm = juce::MessageManager::getInstance())
    {
        struct Stopper : juce::Timer
        {
            void timerCallback() override
            {
                stopTimer();
                if (auto* m = juce::MessageManager::getInstance()) m->stopDispatchLoop();
            }
        };
        Stopper stopper;
        stopper.startTimer (ms);
        mm->runDispatchLoop();
    }
}

static bool snap (juce::AudioProcessorEditor& ed, const juce::File& file)
{
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), false, 1.0f);
    file.deleteFile();
    juce::FileOutputStream stream (file);
    if (! stream.openedOk()) return false;
    juce::PNGImageFormat png;
    return png.writeImageToStream (img, stream);
}

// One vocal phrase: pitched syllable bursts for ~0.45 s, then silence —
// total feed ~2.05 s so the 2000 ms trace window holds the phrase at
// the left with its repeats stepping right behind it.
static void feedPhrase (NuDelayProcessor& p, unsigned int seed)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    unsigned int lcg = seed;
    auto nextRand = [&lcg]() {
        lcg = lcg * 1664525u + 1013904223u;
        return (double) (lcg >> 8) / 16777216.0;
    };
    const double phraseEnd = 0.45, totalSec = 2.05;
    const int total = (int) (totalSec * 48000.0);
    double phase = 0.0, amp = 0.0, targetAmp = 0.0, syllableUntil = 0.0;
    double pitch = 220.0, pitchTarget = 220.0, syllableStart = 0.0;
    for (int pos = 0; pos < total; pos += 512)
    {
        const int n = juce::jmin (512, total - pos);
        buf.setSize (2, n, false, false, true);
        for (int i = 0; i < n; ++i)
        {
            const double t = (pos + i) / 48000.0;
            double s = 0.0;
            if (t < phraseEnd)
            {
                if (t >= syllableUntil)
                {
                    syllableUntil = t + 0.05 + nextRand() * 0.1;
                    syllableStart = t;
                    // Real phrases breathe: some syllables loud, some
                    // soft, with genuine near-silent gaps between them.
                    const double r = nextRand();
                    targetAmp = r < 0.25 ? 0.01 + nextRand() * 0.03
                                         : 0.08 + nextRand() * 0.52;
                    pitchTarget = 180.0 + nextRand() * 120.0;
                }
                // Pitch glides toward the syllable target, the voice
                // trembles slightly, and each syllable swells then
                // settles — so the trace silhouette varies bin to bin
                // the way a real sung phrase does.
                pitch += 0.002 * (pitchTarget - pitch);
                const double sylAge = t - syllableStart;
                const double swell = juce::jmin (1.0, sylAge / 0.03)
                                   * (0.75 + 0.25 * std::exp (-sylAge / 0.09));
                const double coeff = targetAmp > amp ? 0.35 : 0.05;
                amp += coeff * (targetAmp - amp);
                const double trem = 1.0 - 0.22 * (0.5 + 0.5 * std::sin (
                    2.0 * juce::MathConstants<double>::pi * 5.6 * t));
                phase += 2.0 * juce::MathConstants<double>::pi * pitch / 48000.0;
                const double a = amp * swell * trem;
                s = std::sin (phase) * a + 0.35 * std::sin (phase * 2.0) * a
                  + 0.15 * std::sin (phase * 3.0) * a;
                s *= 0.9;
            }
            const float sf = (float) juce::jlimit (-0.95, 0.95, s);
            buf.setSample (0, i, sf);
            buf.setSample (1, i, sf * 0.92f);
        }
        p.processBlock (buf, midi);
        if ((pos / 512) % 28 == 27) pumpLoop (30); // keep the UI ticking
    }
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("usage: NuDelayShot <outDir>\n"); return 2; }
    juce::File dir (juce::String (argv[1]).unquoted());
    dir.createDirectory();

    NuDelayProcessor procLive, procFree, procDotted, procBypass;
    for (auto* p : { &procLive, &procFree, &procDotted, &procBypass })
    {
        p->setPlayConfigDetails (2, 2, 48000.0, 512);
        p->prepareToPlay (48000.0, 512);
    }
    procFree.syncParam->store (0.0f);
    procFree.timeMsParam->store (375.0f);
    procDotted.manualBpmParam->store (90.0f);
    procDotted.timeDivisionParam->store (7.0f); // dotted 1/8
    procBypass.bypassParam->store (1.0f);
    // Re-prepare the two whose tempo settings changed before first use,
    // so their taps settle with no crossfade (same as a fresh load).
    procFree.prepareToPlay (48000.0, 512);
    procDotted.prepareToPlay (48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> edLive (procLive.createEditor());
    std::unique_ptr<juce::AudioProcessorEditor> edFree (procFree.createEditor());
    std::unique_ptr<juce::AudioProcessorEditor> edDotted (procDotted.createEditor());
    std::unique_ptr<juce::AudioProcessorEditor> edBypass (procBypass.createEditor());
    if (edLive == nullptr || edFree == nullptr || edDotted == nullptr || edBypass == nullptr)
    {
        std::printf ("editor creation FAILED\n");
        return 1;
    }
    for (auto* e : { edLive.get(), edFree.get(), edDotted.get(), edBypass.get() })
        e->setSize (1024, 640);

    feedPhrase (procLive, 123456789u);
    feedPhrase (procFree, 987654321u);
    feedPhrase (procDotted, 555555555u);
    feedPhrase (procBypass, 246813579u);

    // A short live tickle right before each snap keeps the meters
    // honest in every frame (they decay between the feed and the snap
    // otherwise). 0.12 s of soft syllable at the window's right edge.
    auto tickle = [] (NuDelayProcessor& p) {
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        double phase = 0.0;
        for (int blk = 0; blk < 7; ++blk)
        {
            for (int i = 0; i < 512; ++i)
            {
                phase += 2.0 * juce::MathConstants<double>::pi * 220.0 / 48000.0;
                const float s = (float) (std::sin (phase) * 0.10);
                buf.setSample (0, i, s);
                buf.setSample (1, i, s * 0.92f);
            }
            p.processBlock (buf, midi);
        }
    };
    auto finish = [&] (NuDelayProcessor& p, juce::AudioProcessorEditor* ed, const juce::File& f) {
        tickle (p);
        pumpLoop (60);
        for (int t = 0; t < 3; ++t) ((NuDelayEditor*) ed)->refreshStateForTest();
        return snap (*ed, f);
    };
    const bool okA = finish (procLive, edLive.get(), dir.getChildFile ("live-sync.png"));
    const bool okB = finish (procFree, edFree.get(), dir.getChildFile ("free-time.png"));
    const bool okC = finish (procDotted, edDotted.get(), dir.getChildFile ("tempo-90-dotted.png"));
    const bool okD = finish (procBypass, edBypass.get(), dir.getChildFile ("bypassed.png"));
    std::printf ("shot live-sync.png       %s  (delay %.0f ms @ %.0f BPM, duck %.1f dB)\n",
                 okA ? "OK" : "FAILED", procLive.getDelayMs(), procLive.getSessionBpm(),
                 procLive.getDuckGainDb());
    std::printf ("shot free-time.png       %s  (delay %.0f ms, sync off)\n",
                 okB ? "OK" : "FAILED", procFree.getDelayMs());
    std::printf ("shot tempo-90-dotted.png %s  (delay %.0f ms @ %.0f BPM)\n",
                 okC ? "OK" : "FAILED", procDotted.getDelayMs(), procDotted.getSessionBpm());
    std::printf ("shot bypassed.png        %s  (bypassed %d)\n",
                 okD ? "OK" : "FAILED", procBypass.isBypassed() ? 1 : 0);
    return (okA && okB && okC && okD) ? 0 : 1;
}

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>

//==============================================================================
/**
    NuDelay v1.0.0 — the ducking tempo delay. "NuDelay by Nu Legacy",
    NuWorld Inc. Last plugin in the line.

    It repeats the vocal in time with the song's tempo; while the singer
    is singing the repeats tuck themselves down out of the way, and in
    the gaps between phrases they bloom back up.

    ENGINE DESIGN (choices made where the face spec was silent):
    - DELAY LINE: one stereo circular buffer, 3.5 s max. TIME comes
      from SYNC (note division x session tempo) or free milliseconds
      (SYNC off). Session tempo is read from the host playhead every
      block; when the host reports none (standalone, bench), the
      manualBpm parameter is the fallback (120 BPM default — it is a
      host-automatable parameter, deliberately not a face control: the
      face's SESSION TEMPO chip shows whichever tempo is in force).
      Delay-time changes crossfade between the old and new read taps
      over 256 samples so sync/division/tempo moves never click.
    - DIVISIONS (in beats, quarter = 1): 1/2 = 2, 1/2. = 3, 1/2T = 4/3,
      1/4 = 1, 1/4. = 3/2, 1/4T = 2/3, 1/8 = 1/2, 1/8. = 3/4, 1/8T = 1/3,
      1/16 = 1/4, 1/16. = 3/8, 1/16T = 1/6. Effective delay is clamped
      to [16 samples, 3.5 s] so a 1/2 note at 40 BPM still fits.
    - FEEDBACK: the (tone-filtered) tap output is written back scaled
      by FEEDBACK % (0..95). At 0 there is exactly one repeat.
    - DUCKING: a detector follows the DRY input (attack ~5 ms,
      release ~120 ms). Duck depth grows above a -24 dBFS threshold:
      duck dB = -min(0.12 * DUCKING %, 0.9 * over-threshold dB), so the
      face default 60% ducks up to -7.2 dB and 100% up to -12 dB. The
      duck gain itself is smoothed fast down (~10 ms) and slow up
      (~250 ms) — repeats dip under the phrase and bloom in the gaps.
      The duck gain scales the wet path only; the dry voice is never
      touched. Live duck gain (dB) is exposed for the bench and trace.
    - TONE (repeats only): below centre, a lowpass in the feedback
      loop closes from ~19 kHz (centre) down to ~900 Hz (full Dark),
      so repeats darken as they step away; above centre, a high shelf
      at 6.5 kHz on the wet output lifts up to +6 dB (full Bright) so
      they step forward. The shelf sits OUT of the loop on purpose:
      loop gain can never exceed the FEEDBACK setting, so full Bright
      at FEEDBACK 95 still cannot run away. Face words: Dark / Warm /
      Neutral / Bright / Brilliant.
    - MIX is a plain wet-level law: out = dry + wet * MIX, then the
      OUTPUT trim. MIX 0 is bit-exact dry (at OUTPUT 0 dB).
    - LATENCY: the dry path is direct, so reported latency is an
      honest 0 samples; the first repeat lands at exactly the delay
      time (bench-verified on the tempo grid). DELAY ON off and host
      BYPASS both pass the signal bit-exact.
    - TRACE: the processor keeps a rolling 2000 ms history (512 bins)
      of output peaks and duck gain — the editor's DELAY TRACE window
      draws the real repeats stepping down and the real ducking curve,
      per the spec's build note.
*/
class NuDelayProcessor : public juce::AudioProcessor
{
public:
    NuDelayProcessor();
    ~NuDelayProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "NuDelay"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState parameters;

    std::atomic<float>* delayOnParam     = nullptr; // bool — DELAY ON pill
    std::atomic<float>* bypassParam      = nullptr; // bool — bit-exact bypass
    std::atomic<float>* syncParam        = nullptr; // bool — SYNC pill
    std::atomic<float>* timeDivisionParam = nullptr; // choice index (sync mode)
    std::atomic<float>* timeMsParam      = nullptr; // 5..2000 ms (free mode)
    std::atomic<float>* manualBpmParam   = nullptr; // 40..240 fallback tempo
    std::atomic<float>* feedbackParam    = nullptr; // 0..95 %
    std::atomic<float>* duckingParam     = nullptr; // 0..100 %
    std::atomic<float>* toneParam        = nullptr; // -100..+100
    std::atomic<float>* mixParam         = nullptr; // 0..100 %
    std::atomic<float>* outputParam      = nullptr; // -12..+12 dB

    bool isBypassed() const { return bypassParam != nullptr && *bypassParam > 0.5f; }
    bool isDelayOn() const { return delayOnParam != nullptr && *delayOnParam > 0.5f; }
    bool isSync() const { return syncParam != nullptr && *syncParam > 0.5f; }

    // Division table (choice index -> label / beats).
    static const char* divisionLabel (int index);
    static double divisionBeats (int index);
    static int numDivisions() { return 12; }

    // The tempo in force: host playhead BPM when the host reports one,
    // else the manual fallback parameter.
    double getSessionBpm() const { return sessionBpm.load(); }
    // Effective delay right now, in milliseconds and in samples.
    double getDelayMs() const { return delayMsCurrent.load(); }
    int getDelaySamples() const { return delaySamplesCurrent.load(); }
    // Live ducking gain reduction in dB (<= 0).
    float getDuckGainDb() const { return duckGainDb.load(); }

    float getInPeak (int ch) const { return inPeaks[(size_t) juce::jlimit (0, 1, ch)].load(); }
    float getOutPeak (int ch) const { return outPeaks[(size_t) juce::jlimit (0, 1, ch)].load(); }
    float getOutPeakHoldDb() const { return outPeakHoldDb.load(); }
    void resetOutPeakHold() { outPeakHoldDb.store (-120.0f); }
    double getSampleRate() const { return currentSampleRate; }

    // Face text for the TONE knob at the current value.
    juce::String getToneText() const;

    // Rolling trace history for the DELAY TRACE window: 512 bins over
    // the last 2000 ms, oldest first. peaks = output peak per bin
    // (linear), duckDb = deepest duck gain in the bin (dB, <= 0).
    static constexpr int traceBins = 512;
    void getTraceSnapshot (std::array<float, traceBins>& peaks,
                           std::array<float, traceBins>& duckDb) const;

private:
    double currentSampleRate = 48000.0;

    // Delay line (per channel), circular.
    std::array<juce::AudioBuffer<float>, 2> delayBuffers;
    int delayBufferSize = 0;
    int writePos = 0;
    int delaySamplesNow = 24000, delaySamplesPrev = 24000;
    int tapFadeLeft = 0; // samples of old->new tap crossfade remaining
    static constexpr int tapFadeSamples = 256;

    // Tone filters in the feedback loop (per channel).
    using IIRFilter = juce::dsp::IIR::Filter<float>;
    using IIRCoeffs = juce::dsp::IIR::Coefficients<float>;
    std::array<IIRFilter, 2> toneLpFilters;
    std::array<IIRFilter, 2> toneShelfFilters;
    double smoothTone = -40.0;
    void refreshToneCoefficients();

    // Ducking detector / gain state.
    double duckEnv = 0.0;      // dry-input envelope (linear)
    double duckGainLin = 1.0;  // smoothed duck gain (linear)

    // Smoothed output trim.
    double smoothOutLin = 1.0;

    std::atomic<double> sessionBpm { 120.0 };
    std::atomic<double> delayMsCurrent { 500.0 };
    std::atomic<int> delaySamplesCurrent { 24000 };
    std::atomic<float> duckGainDb { 0.0f };

    // Trace history (written on the audio thread, read by the editor).
    std::array<std::atomic<float>, traceBins> tracePeaks {};
    std::array<std::atomic<float>, traceBins> traceDuck {};
    int traceWrite = 0, traceBinCount = 0, traceBinSamples = 188;
    float traceBinPeak = 0.0f, traceBinDuckDb = 0.0f;

    std::array<std::atomic<float>, 2> inPeaks { 0.0f, 0.0f };
    std::array<std::atomic<float>, 2> outPeaks { 0.0f, 0.0f };
    std::atomic<float> outPeakHoldDb { -120.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NuDelayProcessor)
};

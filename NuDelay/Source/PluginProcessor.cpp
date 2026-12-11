#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

//==============================================================================
const char* NuDelayProcessor::divisionLabel (int index)
{
    static const char* labels[] = { "1/2", "1/2.", "1/2T",
                                    "1/4", "1/4.", "1/4T",
                                    "1/8", "1/8.", "1/8T",
                                    "1/16", "1/16.", "1/16T" };
    return labels[juce::jlimit (0, numDivisions() - 1, index)];
}

double NuDelayProcessor::divisionBeats (int index)
{
    static const double beats[] = { 2.0, 3.0, 4.0 / 3.0,
                                    1.0, 1.5, 2.0 / 3.0,
                                    0.5, 0.75, 1.0 / 3.0,
                                    0.25, 0.375, 1.0 / 6.0 };
    return beats[juce::jlimit (0, numDivisions() - 1, index)];
}

juce::String NuDelayProcessor::getToneText() const
{
    const double t = toneParam != nullptr ? (double) *toneParam : -40.0;
    if (t <= -60.0) return "Dark";
    if (t <= -10.0) return "Warm";
    if (t <   10.0) return "Neutral";
    if (t <   60.0) return "Bright";
    return "Brilliant";
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout NuDelayProcessor::createParameterLayout()
{
    using P = juce::AudioParameterFloat;
    using B = juce::AudioParameterBool;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto pctText = [] (float v, int) { return juce::String ((int) std::round (v)) + " %"; };
    auto msText = [] (float v, int) { return juce::String ((int) std::round (v)) + " ms"; };
    auto bpmText = [] (float v, int) { return juce::String (v, 1) + " BPM"; };
    auto dbText = [] (float v, int) { return juce::String (v, 1) + " dB"; };

    params.push_back (std::make_unique<B> ("delayOn", "Delay On", true));
    params.push_back (std::make_unique<B> ("bypass", "Bypass", false));
    params.push_back (std::make_unique<B> ("sync", "Sync", true));

    juce::StringArray divNames;
    for (int i = 0; i < numDivisions(); ++i) divNames.add (divisionLabel (i));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "timeDivision", "Time Division", divNames, 3)); // default 1/4

    params.push_back (std::make_unique<P> ("timeMs", "Time (free)",
        juce::NormalisableRange<float> (5.0f, 2000.0f, 1.0f), 375.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (msText)));
    params.push_back (std::make_unique<P> ("manualBpm", "Manual BPM",
        juce::NormalisableRange<float> (40.0f, 240.0f, 0.1f), 120.0f,
        juce::AudioParameterFloatAttributes().withLabel ("BPM").withStringFromValueFunction (bpmText)));
    params.push_back (std::make_unique<P> ("feedback", "Feedback",
        juce::NormalisableRange<float> (0.0f, 95.0f, 0.5f), 35.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (pctText)));
    params.push_back (std::make_unique<P> ("ducking", "Ducking",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 60.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (pctText)));
    params.push_back (std::make_unique<P> ("tone", "Tone",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f), -40.0f));
    params.push_back (std::make_unique<P> ("mix", "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 30.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (pctText)));
    params.push_back (std::make_unique<P> ("output", "Output",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));
    return { params.begin(), params.end() };
}

NuDelayProcessor::NuDelayProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "NuDelayParams", createParameterLayout())
{
    delayOnParam      = parameters.getRawParameterValue ("delayOn");
    bypassParam       = parameters.getRawParameterValue ("bypass");
    syncParam         = parameters.getRawParameterValue ("sync");
    timeDivisionParam = parameters.getRawParameterValue ("timeDivision");
    timeMsParam       = parameters.getRawParameterValue ("timeMs");
    manualBpmParam    = parameters.getRawParameterValue ("manualBpm");
    feedbackParam     = parameters.getRawParameterValue ("feedback");
    duckingParam      = parameters.getRawParameterValue ("ducking");
    toneParam         = parameters.getRawParameterValue ("tone");
    mixParam          = parameters.getRawParameterValue ("mix");
    outputParam       = parameters.getRawParameterValue ("output");
}

bool NuDelayProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
        && out == juce::AudioChannelSet::stereo();
}

//==============================================================================
void NuDelayProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    setLatencySamples (0); // dry path is direct — honest 0

    delayBufferSize = (int) (3.5 * sampleRate) + 8192;
    for (auto& b : delayBuffers)
    {
        b.setSize (1, delayBufferSize);
        b.clear();
    }
    writePos = 0;

    juce::dsp::ProcessSpec spec { sampleRate, 512, 1 };
    for (auto& f : toneLpFilters)    { f.prepare (spec); f.reset(); }
    for (auto& f : toneShelfFilters) { f.prepare (spec); f.reset(); }
    smoothTone = (double) *toneParam;
    refreshToneCoefficients();

    duckEnv = 0.0;
    duckGainLin = 1.0;
    duckGainDb.store (0.0f);
    smoothOutLin = juce::Decibels::decibelsToGain ((double) *outputParam);

    sessionBpm.store ((double) *manualBpmParam);
    // Settle the tap on the current settings with no crossfade.
    double ms = 500.0;
    if (isSync())
        ms = divisionBeats ((int) *timeDivisionParam) * 60000.0 / juce::jmax (1.0, sessionBpm.load());
    else
        ms = (double) *timeMsParam;
    const int maxSamp = (int) (3.5 * sampleRate);
    delaySamplesNow = delaySamplesPrev = juce::jlimit (16, maxSamp, (int) std::round (ms * sampleRate / 1000.0));
    tapFadeLeft = 0;
    delaySamplesCurrent.store (delaySamplesNow);
    delayMsCurrent.store (delaySamplesNow * 1000.0 / sampleRate);

    traceBinSamples = juce::jmax (1, (int) std::round (sampleRate * 2.0 / (double) traceBins));
    traceWrite = 0; traceBinCount = 0; traceBinPeak = 0.0f; traceBinDuckDb = 0.0f;
    for (auto& a : tracePeaks) a.store (0.0f);
    for (auto& a : traceDuck) a.store (0.0f);
    outPeakHoldDb.store (-120.0f);
}

void NuDelayProcessor::refreshToneCoefficients()
{
    const double sr = currentSampleRate;
    const double t = juce::jlimit (-100.0, 100.0, smoothTone) / 100.0; // -1..+1
    // Lowpass: wide open (~19 kHz) at centre and above; closes toward
    // ~900 Hz as TONE goes Dark.
    const double lpFreq = t < 0.0 ? 19000.0 * std::pow (900.0 / 19000.0, -t)
                                  : 19000.0;
    // High shelf: only above centre, up to +6 dB at full Bright.
    const double shelfDb = t > 0.0 ? t * 6.0 : 0.0;
    auto lp = IIRCoeffs::makeLowPass (sr, juce::jmin (lpFreq, sr * 0.49), 0.70710678118654752);
    auto sh = IIRCoeffs::makeHighShelf (sr, 6500.0, 0.70710678118654752,
                                        juce::Decibels::decibelsToGain (shelfDb));
    for (auto& f : toneLpFilters)    f.coefficients = lp;
    for (auto& f : toneShelfFilters) f.coefficients = sh;
}

void NuDelayProcessor::getTraceSnapshot (std::array<float, traceBins>& peaks,
                                         std::array<float, traceBins>& duckDb) const
{
    for (int i = 0; i < traceBins; ++i)
    {
        const int src = (traceWrite + i) % traceBins; // oldest first
        peaks[(size_t) i] = tracePeaks[(size_t) src].load();
        duckDb[(size_t) i] = traceDuck[(size_t) src].load();
    }
}

//==============================================================================
void NuDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();
    const double sr = currentSampleRate;

    // Mono input feeds both delay lines identically.
    if (getTotalNumInputChannels() == 1 && numCh > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);

    float inPk[2] = { 0.0f, 0.0f };
    for (int ch = 0; ch < numCh; ++ch)
    {
        auto* d = buffer.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
            inPk[juce::jmin (1, ch)] = juce::jmax (inPk[juce::jmin (1, ch)], std::abs (d[i]));
    }
    inPeaks[0].store (inPk[0]); inPeaks[1].store (inPk[numCh > 1 ? 1 : 0]);

    // Tempo in force: host playhead wins, manual BPM is the fallback.
    double bpm = (double) *manualBpmParam;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto hostBpm = pos->getBpm())
                if (*hostBpm > 1.0) bpm = *hostBpm;
        }
    }
    sessionBpm.store (bpm);

    auto pushTraceBin = [this] (float pk, float duckDb) {
        tracePeaks[(size_t) traceWrite].store (pk);
        traceDuck[(size_t) traceWrite].store (duckDb);
        traceWrite = (traceWrite + 1) % traceBins;
    };

    if (isBypassed() || ! isDelayOn())
    {
        // Bit-exact pass-through; the trace still records the dry signal
        // (editor draws the flat grey line in this state regardless).
        int cnt = traceBinCount;
        float pk = traceBinPeak, dk = traceBinDuckDb;
        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* d = buffer.getReadPointer (ch);
            for (int i = 0; i < numSamples; ++i)
            {
                if (ch == 0)
                {
                    pk = juce::jmax (pk, std::abs (d[i]));
                    if (++cnt >= traceBinSamples) { pushTraceBin (pk, dk); cnt = 0; pk = 0.0f; dk = 0.0f; }
                }
            }
        }
        traceBinCount = cnt; traceBinPeak = pk; traceBinDuckDb = dk;
        duckGainDb.store (0.0f);
        outPeaks[0].store (inPk[0]); outPeaks[1].store (inPk[numCh > 1 ? 1 : 0]);
        const float pkDb = juce::Decibels::gainToDecibels (juce::jmax (inPk[0], inPk[numCh > 1 ? 1 : 0]), -120.0f);
        if (pkDb > outPeakHoldDb.load()) outPeakHoldDb.store (pkDb);
        return;
    }

    // Effective delay for this block.
    double targetMs;
    if (isSync())
        targetMs = divisionBeats ((int) *timeDivisionParam) * 60000.0 / juce::jmax (1.0, bpm);
    else
        targetMs = (double) *timeMsParam;
    const int maxSamp = (int) (3.5 * sr);
    const int targetSamples = juce::jlimit (16, maxSamp, (int) std::round (targetMs * sr / 1000.0));
    if (targetSamples != delaySamplesNow)
    {
        delaySamplesPrev = delaySamplesNow;
        delaySamplesNow = targetSamples;
        tapFadeLeft = tapFadeSamples;
    }
    delaySamplesCurrent.store (delaySamplesNow);
    delayMsCurrent.store (delaySamplesNow * 1000.0 / sr);

    // Per-block smoothing (tone coefficients, output trim).
    const double blockCoeff = 1.0 - std::exp (-(double) numSamples / (0.020 * sr)); // ~20 ms
    smoothTone   += blockCoeff * ((double) *toneParam - smoothTone);
    smoothOutLin += blockCoeff * (juce::Decibels::decibelsToGain ((double) *outputParam) - smoothOutLin);
    refreshToneCoefficients();

    const double fbLin   = (double) *feedbackParam / 100.0;
    const double mixLin  = (double) *mixParam / 100.0;
    const double maxDuckDb = 0.12 * (double) *duckingParam;

    const double envAttack  = 1.0 - std::exp (-1.0 / (0.005 * sr)); // ~5 ms
    const double envRelease = 1.0 - std::exp (-1.0 / (0.120 * sr)); // ~120 ms
    const double duckDown   = 1.0 - std::exp (-1.0 / (0.010 * sr)); // ~10 ms
    const double duckUp     = 1.0 - std::exp (-1.0 / (0.250 * sr)); // ~250 ms

    auto* dryL = buffer.getWritePointer (0);
    auto* dryR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    auto& lineL = delayBuffers[0];
    auto& lineR = delayBuffers[1];
    float* lineDataL = lineL.getWritePointer (0);
    float* lineDataR = lineR.getWritePointer (0);

    float outPk[2] = { 0.0f, 0.0f };

    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = dryL[i];
        const float inR = dryR != nullptr ? dryR[i] : inL;

        // Ducking detector on the dry voice.
        const double det = juce::jmax (std::abs ((double) inL), std::abs ((double) inR));
        duckEnv += (det > duckEnv ? envAttack : envRelease) * (det - duckEnv);
        const double envDb = juce::Decibels::gainToDecibels (duckEnv, -80.0);
        const double over = envDb - (-24.0);
        const double targetDuckDb = over > 0.0 ? -juce::jmin (maxDuckDb, 0.9 * over) : 0.0;
        const double targetLin = juce::Decibels::decibelsToGain (targetDuckDb);
        duckGainLin += (targetLin < duckGainLin ? duckDown : duckUp) * (targetLin - duckGainLin);
        const double duckDbNow = juce::Decibels::gainToDecibels (duckGainLin, -60.0);

        // Read the tap (crossfading old -> new after a time change).
        int readNew = writePos - delaySamplesNow;
        if (readNew < 0) readNew += delayBufferSize;
        float tapL = lineDataL[readNew];
        float tapR = lineDataR[readNew];
        if (tapFadeLeft > 0)
        {
            int readOld = writePos - delaySamplesPrev;
            if (readOld < 0) readOld += delayBufferSize;
            const float a = 1.0f - (float) tapFadeLeft / (float) tapFadeSamples;
            tapL = tapL * a + lineDataL[readOld] * (1.0f - a);
            tapR = tapR * a + lineDataR[readOld] * (1.0f - a);
            --tapFadeLeft;
        }

        // Tone shapes the repeats only. The lowpass sits IN the loop
        // (repeats step darker as they go, and loop gain can never
        // exceed the FEEDBACK setting); the bright shelf rides on the
        // wet output, out of the loop, so full Bright can never make
        // the loop run away.
        const float lpL = toneLpFilters[0].processSample (tapL);
        const float lpR = toneLpFilters[1].processSample (tapR);
        const float wetL = toneShelfFilters[0].processSample (lpL);
        const float wetR = toneShelfFilters[1].processSample (lpR);

        // Write dry + feedback into the line.
        lineDataL[writePos] = inL + lpL * (float) fbLin;
        lineDataR[writePos] = inR + lpR * (float) fbLin;
        writePos = (writePos + 1) % delayBufferSize;

        const float outL = (float) (((double) inL + (double) wetL * duckGainLin * mixLin) * smoothOutLin);
        const float outR = (float) (((double) inR + (double) wetR * duckGainLin * mixLin) * smoothOutLin);
        dryL[i] = outL;
        if (dryR != nullptr) dryR[i] = outR;
        outPk[0] = juce::jmax (outPk[0], std::abs (outL));
        outPk[1] = juce::jmax (outPk[1], std::abs (outR));

        // Trace history.
        traceBinPeak = juce::jmax (traceBinPeak, juce::jmax (std::abs (outL), std::abs (outR)));
        traceBinDuckDb = juce::jmin (traceBinDuckDb, (float) duckDbNow);
        if (++traceBinCount >= traceBinSamples)
        {
            pushTraceBin (traceBinPeak, traceBinDuckDb);
            traceBinCount = 0; traceBinPeak = 0.0f; traceBinDuckDb = 0.0f;
        }
    }

    duckGainDb.store ((float) juce::Decibels::gainToDecibels (duckGainLin, -60.0));
    outPeaks[0].store (outPk[0]); outPeaks[1].store (outPk[numCh > 1 ? 1 : 0]);
    const float pkDb = juce::Decibels::gainToDecibels (juce::jmax (outPk[0], outPk[numCh > 1 ? 1 : 0]), -120.0f);
    if (pkDb > outPeakHoldDb.load()) outPeakHoldDb.store (pkDb);
}

juce::AudioProcessorEditor* NuDelayProcessor::createEditor()
{
    return new NuDelayEditor (*this);
}

void NuDelayProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void NuDelayProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (parameters.state.getType()))
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NuDelayProcessor();
}

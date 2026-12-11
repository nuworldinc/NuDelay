#pragma once

#include "PluginProcessor.h"

//==============================================================================
/** NuDelay editor — built to the approved v1 face (Leo design, Nia PASS,
    Sonny approved Dec 10; feature labels read DELAY TRACE / DELAY ON per
    Sonny's Dec 10 call, "Should be delayed"): black brushed metal +
    polished gold, DELAY TRACE hero window (the REAL output history:
    the vocal phrase bright on the left, its repeats stepping right on
    the tempo grid, smaller and dimmer, with the REAL ducking curve
    glowing underneath — dipping under the phrase, blooming in the
    gaps), DELAY ON pill top-left of the window, SESSION TEMPO and
    division chips top-right, bottom row IN meter / TIME (+ SYNC pill) /
    FEEDBACK / DUCKING / TONE / MIX / OUTPUT / OUT meter with peak
    readout, house BYPASS pill top right.
    Bypassed: whole face dark grey, knobs silver, glow dead, trace and
    ducking curve collapse to one thin flat grey line, chips dim, meter
    lights out, DELAY ON and SYNC pills dark — only BYPASS lit gold.
    Knob/panel/screw artwork is extracted from the approved still
    (Assets/extract_assets.py); live elements are drawn in code.
*/
class NuDelayEditor : public juce::AudioProcessorEditor,
                      private juce::Timer,
                      private juce::Slider::Listener
{
public:
    explicit NuDelayEditor (NuDelayProcessor& p);
    ~NuDelayEditor() override = default;

    void paint (juce::Graphics& g) override;
    int getTimerCallCountForTest() const { return timerCallCount; }
    /** Drives one UI refresh tick directly (shot harness: the headless
        dispatch loop cannot be re-entered reliably, so the harness
        ticks the editors itself after feeding audio). */
    void refreshStateForTest() { timerCallback(); }
    int timerCallCount = 0;
    void resized() override;

private:
    void timerCallback() override;
    void sliderValueChanged (juce::Slider* slider) override;
    void drawTraceWindow (juce::Graphics& g, juce::Rectangle<float> area);
    void drawMeter (juce::Graphics& g, juce::Rectangle<float> area,
                    bool isIn, float pkL, float pkR);
    void drawScrew (juce::Graphics& g, float cx, float cy, bool lit);

    NuDelayProcessor& processor;

    juce::TextButton bypassButton { "BYPASS" };
    juce::TextButton delayOnButton { "DELAY ON" };
    juce::TextButton syncButton { "SYNC" };

    // TIME is a hand-driven knob (no SliderAttachment): in SYNC mode it
    // steps the timeDivision choice parameter; in free mode it sweeps
    // the timeMs parameter. timerCallback keeps it in sync both ways.
    juce::Slider timeSlider;
    juce::Slider feedbackSlider, duckingSlider, toneSlider, mixSlider, outputSlider;
    juce::Label timeChip, feedbackChip, duckingChip, toneChip, mixChip, outputChip;
    juce::Label timeLabel { {}, "TIME" }, feedbackLabel { {}, "FEEDBACK" },
                duckingLabel { {}, "DUCKING" }, toneLabel { {}, "TONE" },
                mixLabel { {}, "MIX" }, outputLabel { {}, "OUTPUT" };
    juce::Label outPeakLabel;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SliderAttachment> feedbackAtt, duckingAtt, toneAtt, mixAtt, outputAtt;
    std::unique_ptr<ButtonAttachment> bypassAtt, delayOnAtt, syncAtt;

    float meterDecayIn[2] = { 0.0f, 0.0f }, meterDecayOut[2] = { 0.0f, 0.0f };
    bool lastBypassSeen = false;
    bool lastSyncSeen = true;
    bool timeSyncing = false; // guard while the timer drives the TIME knob

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NuDelayEditor)
};

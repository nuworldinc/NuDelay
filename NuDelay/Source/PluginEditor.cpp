#include "PluginEditor.h"
#include "BinaryData.h"
#include <cmath>

namespace
{
    juce::Image assetImage (const char* data, int size)
    {
        return juce::ImageCache::getFromMemory (data, size);
    }
    const juce::Image& faceBg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::face_bg_png, BinaryData::face_bg_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::face_bg_grey_png, BinaryData::face_bg_grey_pngSize);
        return grey ? greyImg : live;
    }
    const juce::Image& knobImg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::knob_png, BinaryData::knob_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::knob_grey_png, BinaryData::knob_grey_pngSize);
        return grey ? greyImg : live;
    }
    const juce::Image& panelTexImg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::panel_tex_png, BinaryData::panel_tex_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::panel_tex_grey_png, BinaryData::panel_tex_grey_pngSize);
        return grey ? greyImg : live;
    }
    const juce::Image& screwImg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::screw_png, BinaryData::screw_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::screw_grey_png, BinaryData::screw_grey_pngSize);
        return grey ? greyImg : live;
    }

    const juce::Colour gold      { 0xffc9a227 };
    const juce::Colour goldLight { 0xffe8c96a };
    const juce::Colour panel     { 0xff17181c };
    const juce::Colour panelEdge { 0xff3a3d45 };
    const juce::Colour ink       { 0xfff2ead2 };
    const juce::Colour greyMid   { 0xff83848a };
    const juce::Colour silver    { 0xffb9bcc2 };

    //==========================================================================
    /** House black-and-gold look (same family as NuShine/NuDouble):
        gradient pills (BYPASS stays lit gold in both states), rotary
        knobs use the artwork EXTRACTED FROM THE APPROVED FACE with the
        pointer line drawn clean in code. */
    struct NuDelayLookAndFeel : public juce::LookAndFeel_V4
    {
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
        {
            return juce::Font (juce::jmin (13.0f, buttonHeight * 0.52f), juce::Font::bold);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b,
                                   const juce::Colour&, bool highlighted, bool down) override
        {
            auto bounds = b.getLocalBounds().toFloat().reduced (0.5f, 0.5f);
            const bool on = b.getToggleState();
            const bool enabled = b.isEnabled();
            const bool isBypass = b.getComponentID() == "bypass";
            juce::Colour top, bottom, border;

            if (isBypass)
            {
                top = goldLight; bottom = gold; border = goldLight;
            }
            else if (! enabled)
            {
                top = juce::Colour (0xff35353b); bottom = juce::Colour (0xff222227);
                border = juce::Colour (0xff55565c);
            }
            else if (on)
            {
                top = goldLight; bottom = gold; border = goldLight;
            }
            else
            {
                top = juce::Colour (0xff26272c); bottom = juce::Colour (0xff141518);
                border = panelEdge;
            }
            if (down && enabled) { top = top.darker (0.15f); bottom = bottom.darker (0.15f); }
            if (highlighted && enabled) { top = top.brighter (0.1f); bottom = bottom.brighter (0.06f); }

            if ((isBypass || on) && enabled)
            {
                g.setColour (gold.withAlpha (0.35f));
                g.fillRoundedRectangle (bounds.expanded (3.0f), 9.0f);
            }
            g.setGradientFill (juce::ColourGradient (top, bounds.getCentreX(), bounds.getY(),
                                                     bottom, bounds.getCentreX(), bounds.getBottom(), false));
            g.fillRoundedRectangle (bounds, 7.0f);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.drawLine (bounds.getX() + 7.0f, bounds.getY() + 1.0f,
                        bounds.getRight() - 7.0f, bounds.getY() + 1.0f, 1.0f);
            g.setColour (border);
            g.drawRoundedRectangle (bounds, 7.0f, 1.2f);
        }

        void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                               float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                               juce::Slider& slider) override
        {
            const bool enabled = slider.isEnabled();
            auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
            const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight()) - 8.0f;
            if (diameter <= 8.0f) return;
            auto knob = juce::Rectangle<float> (bounds.getCentreX() - diameter * 0.5f,
                                                bounds.getCentreY() - diameter * 0.5f,
                                                diameter, diameter);
            const float cx = knob.getCentreX(), cy = knob.getCentreY();
            const float r = diameter * 0.5f;
            const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

            g.setColour (enabled ? gold.withAlpha (0.75f) : greyMid.withAlpha (0.5f));
            for (int t = 0; t <= 10; ++t)
            {
                const float a = rotaryStartAngle + (rotaryEndAngle - rotaryStartAngle) * (float) t / 10.0f;
                const float r1 = r + 4.0f, r2 = r + (t % 5 == 0 ? 9.0f : 7.0f);
                g.drawLine (cx + std::sin (a) * r1, cy - std::cos (a) * r1,
                            cx + std::sin (a) * r2, cy - std::cos (a) * r2, 1.2f);
            }

            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillEllipse (knob.translated (0.0f, 3.5f).expanded (1.0f));
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillEllipse (knob.translated (0.0f, 7.0f).expanded (3.0f));
            g.setOpacity (1.0f);
            {
                const auto& img = knobImg (! enabled);
                const float iw = (float) img.getWidth(), ih = (float) img.getHeight();
                auto t = juce::AffineTransform::translation (-iw * 0.5f, -ih * 0.5f)
                             .followedBy (juce::AffineTransform::rotation (angle))
                             .followedBy (juce::AffineTransform::scale (knob.getWidth() / iw,
                                                                        knob.getHeight() / ih))
                             .followedBy (juce::AffineTransform::translation (cx, cy));
                g.drawImageTransformed (img, t);
            }

            // Pointer line — drawn clean in code per the spec's build note.
            const float px = cx + std::sin (angle) * r * 0.78f;
            const float py = cy - std::cos (angle) * r * 0.78f;
            g.setColour (juce::Colour (0xff1c1402));
            g.drawLine (cx + std::sin (angle) * r * 0.24f, cy - std::cos (angle) * r * 0.24f,
                        px, py, 3.2f);
        }
    };

    NuDelayLookAndFeel& nudelayLnf()
    {
        static NuDelayLookAndFeel lnf;
        return lnf;
    }

    void styleKnob (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setLookAndFeel (&nudelayLnf());
    }
    void styleLabel (juce::Label& l, float size = 10.5f)
    {
        l.setColour (juce::Label::textColourId, gold);
        l.setFont (juce::Font (size, juce::Font::bold));
        l.setJustificationType (juce::Justification::centred);
    }
    void styleChip (juce::Label& l)
    {
        l.setColour (juce::Label::textColourId, ink);
        l.setColour (juce::Label::backgroundColourId, juce::Colour (0xff0b0b0d));
        l.setColour (juce::Label::outlineColourId, gold.withAlpha (0.8f));
        l.setFont (juce::Font (12.0f, juce::Font::bold));
        l.setJustificationType (juce::Justification::centred);
    }
    void stylePill (juce::TextButton& b, const char* id)
    {
        b.setComponentID (id);
        b.setClickingTogglesState (true);
        b.setColour (juce::TextButton::buttonColourId, panel);
        b.setColour (juce::TextButton::buttonOnColourId, gold);
        b.setColour (juce::TextButton::textColourOffId, ink);
        b.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        b.setLookAndFeel (&nudelayLnf());
    }
}

//==============================================================================
NuDelayEditor::NuDelayEditor (NuDelayProcessor& p) : AudioProcessorEditor (&p), processor (p)
{
    setSize (1024, 640);

    stylePill (bypassButton, "bypass");
    bypassButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff241a04));
    bypassButton.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff241a04));
    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<ButtonAttachment> (processor.parameters, "bypass", bypassButton);

    stylePill (delayOnButton, "delayOn");
    addAndMakeVisible (delayOnButton);
    delayOnAtt = std::make_unique<ButtonAttachment> (processor.parameters, "delayOn", delayOnButton);

    stylePill (syncButton, "sync");
    addAndMakeVisible (syncButton);
    syncAtt = std::make_unique<ButtonAttachment> (processor.parameters, "sync", syncButton);

    styleKnob (timeSlider);
    timeSlider.addListener (this);
    addAndMakeVisible (timeSlider);
    styleKnob (feedbackSlider); styleKnob (duckingSlider); styleKnob (toneSlider);
    styleKnob (mixSlider); styleKnob (outputSlider);
    feedbackAtt = std::make_unique<SliderAttachment> (processor.parameters, "feedback", feedbackSlider);
    duckingAtt  = std::make_unique<SliderAttachment> (processor.parameters, "ducking", duckingSlider);
    toneAtt     = std::make_unique<SliderAttachment> (processor.parameters, "tone", toneSlider);
    mixAtt      = std::make_unique<SliderAttachment> (processor.parameters, "mix", mixSlider);
    outputAtt   = std::make_unique<SliderAttachment> (processor.parameters, "output", outputSlider);
    for (auto* s : { &feedbackSlider, &duckingSlider, &toneSlider, &mixSlider, &outputSlider })
        addAndMakeVisible (*s);

    for (auto* c : { &timeChip, &feedbackChip, &duckingChip, &toneChip, &mixChip, &outputChip })
    {
        styleChip (*c);
        addAndMakeVisible (*c);
    }
    for (auto* l : { &timeLabel, &feedbackLabel, &duckingLabel, &toneLabel, &mixLabel, &outputLabel })
    {
        styleLabel (*l);
        addAndMakeVisible (*l);
    }

    outPeakLabel.setColour (juce::Label::textColourId, ink);
    outPeakLabel.setFont (juce::Font (10.5f, juce::Font::bold));
    outPeakLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (outPeakLabel);

    lastSyncSeen = processor.isSync();
    startTimerHz (30);
    timerCallback();
}

//==============================================================================
void NuDelayEditor::sliderValueChanged (juce::Slider* slider)
{
    if (slider != &timeSlider || timeSyncing) return;
    // The user turned the TIME knob: write the mode-appropriate parameter.
    if (processor.isSync())
    {
        if (auto* p = processor.parameters.getParameter ("timeDivision"))
        {
            const int idx = juce::jlimit (0, NuDelayProcessor::numDivisions() - 1,
                                           (int) std::round (timeSlider.getValue()));
            p->setValueNotifyingHost (p->convertTo0to1 ((float) idx));
        }
    }
    else
    {
        if (auto* p = processor.parameters.getParameter ("timeMs"))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) timeSlider.getValue()));
    }
}

void NuDelayEditor::timerCallback()
{
    ++timerCallCount;
    const bool bypass = processor.isBypassed();
    const bool sync = processor.isSync();
    if (bypass != lastBypassSeen)
    {
        lastBypassSeen = bypass;
        for (auto* s : { &timeSlider, &feedbackSlider, &duckingSlider, &toneSlider, &mixSlider, &outputSlider })
            s->setEnabled (! bypass);
        delayOnButton.setEnabled (! bypass);
        syncButton.setEnabled (! bypass);
        const auto chipText = bypass ? greyMid : ink;
        const auto chipEdge = bypass ? panelEdge : gold.withAlpha (0.8f);
        for (auto* c : { &timeChip, &feedbackChip, &duckingChip, &toneChip, &mixChip, &outputChip })
        {
            c->setColour (juce::Label::textColourId, chipText);
            c->setColour (juce::Label::outlineColourId, chipEdge);
        }
        const auto labText = bypass ? greyMid : gold;
        for (auto* l : { &timeLabel, &feedbackLabel, &duckingLabel, &toneLabel, &mixLabel, &outputLabel })
            l->setColour (juce::Label::textColourId, labText);
        outPeakLabel.setColour (juce::Label::textColourId, chipText);
    }

    // Pill toggle states mirror the parameters every tick (house
    // approach — guarantees the face reflects state set programmatically,
    // e.g. by the shot harness or a host).
    delayOnButton.setToggleState (processor.isDelayOn(), juce::dontSendNotification);
    syncButton.setToggleState (sync, juce::dontSendNotification);

    // TIME knob: re-range on a SYNC flip, then follow the active
    // parameter unless the user is holding the knob.
    if (sync != lastSyncSeen)
    {
        lastSyncSeen = sync;
        timeSyncing = true;
        if (sync) timeSlider.setRange (0.0, (double) (NuDelayProcessor::numDivisions() - 1), 1.0);
        else      timeSlider.setRange (5.0, 2000.0, 1.0);
        timeSyncing = false;
    }
    if (! timeSlider.isMouseButtonDown())
    {
        timeSyncing = true;
        timeSlider.setValue (sync ? (double) (int) *processor.timeDivisionParam
                                  : (double) *processor.timeMsParam,
                             juce::dontSendNotification);
        timeSyncing = false;
    }
    timeSlider.setEnabled (! bypass && processor.isDelayOn());

    // Chips carry the values, in the face's own formats.
    if (sync)
        timeChip.setText (NuDelayProcessor::divisionLabel ((int) *processor.timeDivisionParam),
                          juce::dontSendNotification);
    else
        timeChip.setText (juce::String ((int) std::round (*processor.timeMsParam)) + " ms",
                          juce::dontSendNotification);
    feedbackChip.setText (juce::String ((int) std::round (*processor.feedbackParam)) + "%",
                          juce::dontSendNotification);
    duckingChip.setText (juce::String ((int) std::round (*processor.duckingParam)) + "%",
                         juce::dontSendNotification);
    toneChip.setText (processor.getToneText(), juce::dontSendNotification);
    mixChip.setText (juce::String ((int) std::round (*processor.mixParam)) + "%",
                     juce::dontSendNotification);
    outputChip.setText (juce::String (*processor.outputParam, 1) + " dB",
                        juce::dontSendNotification);
    outPeakLabel.setText ("peak " + juce::String (processor.getOutPeakHoldDb(), 1) + " dB",
                          juce::dontSendNotification);

    for (int ch = 0; ch < 2; ++ch)
    {
        meterDecayIn[ch] = juce::jmax (processor.getInPeak (ch), meterDecayIn[ch] * 0.88f);
        meterDecayOut[ch] = juce::jmax (processor.getOutPeak (ch), meterDecayOut[ch] * 0.88f);
    }
    repaint();
}

//==============================================================================
void NuDelayEditor::resized()
{
    bypassButton.setBounds (874, 24, 128, 34);
    delayOnButton.setBounds (96, 114, 112, 28);
    syncButton.setBounds (299, 489, 46, 22);

    // Bottom row: IN | TIME / FEEDBACK / DUCKING / TONE / MIX / OUTPUT | OUT
    // Knob centres are the approved still's centres scaled to the editor:
    // still x 504/705/960/1191/1386/1545 @1920 -> 269/376/512/635/739/824 @1024,
    // still y 1091 @1280 -> 546 @640.
    const int centres[6] = { 269, 376, 512, 635, 739, 824 };
    juce::Slider* sliders[6] = { &timeSlider, &feedbackSlider, &duckingSlider,
                                 &toneSlider, &mixSlider, &outputSlider };
    juce::Label* chips[6] = { &timeChip, &feedbackChip, &duckingChip,
                              &toneChip, &mixChip, &outputChip };
    juce::Label* labels[6] = { &timeLabel, &feedbackLabel, &duckingLabel,
                               &toneLabel, &mixLabel, &outputLabel };
    // OUTPUT sits in the meter bay, slightly smaller (spec build note).
    const int knobSizes[6] = { 68, 68, 68, 68, 68, 56 };
    for (int i = 0; i < 6; ++i)
    {
        const int ks = knobSizes[i];
        sliders[i]->setBounds (centres[i] - ks / 2, 548 - ks / 2, ks, ks);
        labels[i]->setBounds (centres[i] - 45, 590, 90, 13);
    }
    // Chips are sized to their text and seated so neighbours never
    // collide: TIME chip + SYNC pill share the TIME column (approved
    // still), the rest centre over their knobs at 72 px wide.
    timeChip.setBounds (235, 490, 60, 20);
    feedbackChip.setBounds (340, 490, 72, 20);
    duckingChip.setBounds (476, 490, 72, 20);
    toneChip.setBounds (599, 490, 72, 20);
    mixChip.setBounds (703, 490, 72, 20);
    outputChip.setBounds (786, 490, 64, 20);
    outPeakLabel.setBounds (850, 500, 92, 14);
}

//==============================================================================
void NuDelayEditor::drawScrew (juce::Graphics& g, float cx, float cy, bool lit)
{
    const float d = 26.0f;
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (cx - d * 0.5f, cy - d * 0.5f + 1.8f, d, d);
    const auto& img = screwImg (! lit);
    g.setOpacity (1.0f);
    g.drawImage (img, cx - d * 0.5f, cy - d * 0.5f, d, d,
                 0, 0, img.getWidth(), img.getHeight());
}

void NuDelayEditor::drawMeter (juce::Graphics& g, juce::Rectangle<float> area,
                               bool isIn, float pkL, float pkR)
{
    const bool bypass = processor.isBypassed();
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (area.translated (0.0f, 2.5f).expanded (0.5f), 6.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff131418), area.getX(), area.getY(),
                                             juce::Colour (0xff08080a), area.getX(), area.getBottom(), false));
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (area, 5.0f, 1.1f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawLine (area.getX() + 5.0f, area.getY() + 0.75f, area.getRight() - 5.0f, area.getY() + 0.75f, 1.0f);

    g.setColour (bypass ? greyMid : gold);
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawText (isIn ? "IN" : "OUT", area.getX(), area.getY() + 4.0f, area.getWidth(), 14.0f,
                juce::Justification::centred);

    const float pks[2] = { pkL, pkR };
    auto inner = area.reduced (10.0f, 0.0f);
    inner.removeFromTop (isIn ? 24.0f : 42.0f);
    inner.removeFromBottom (18.0f);
    const float barW = 20.0f, gap = 12.0f;
    const float totalW = barW * 2.0f + gap;
    const float x0 = area.getCentreX() - totalW * 0.5f - (isIn ? 0.0f : 5.0f);

    // Clean scale numbers on the OUT meter (spec build note).
    if (! isIn)
    {
        g.setColour (greyMid);
        g.setFont (juce::Font (8.0f));
        for (float db : { 0.0f, -10.0f, -20.0f, -30.0f, -40.0f })
        {
            const float frac = (db + 54.0f) / 54.0f;
            const float y = inner.getBottom() - frac * inner.getHeight();
            g.drawText (juce::String ((int) db), area.getRight() - 16.0f, y - 4.0f, 14.0f, 8.0f,
                        juce::Justification::centredRight);
        }
    }

    for (int ch = 0; ch < 2; ++ch)
    {
        auto bar = juce::Rectangle<float> (x0 + ch * (barW + gap), inner.getY(), barW, inner.getHeight());
        g.setColour (juce::Colour (0xff16171a));
        g.fillRoundedRectangle (bar, 3.0f);
        const float db = juce::Decibels::gainToDecibels (juce::jmax (pks[ch], 1.0e-5f), -54.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 54.0f) / 54.0f);
        if (! bypass && frac > 0.01f)
        {
            const int segs = 18;
            const int lit = (int) std::round (frac * (float) segs);
            const float segH = bar.getHeight() / (float) segs;
            for (int sgm = 0; sgm < lit; ++sgm)
            {
                const float f = (float) sgm / (float) segs;
                g.setColour (f > 0.88f ? juce::Colour (0xffe23b2e)
                             : (f > 0.68f ? juce::Colour (0xfff2c230)
                                          : juce::Colour (0xff4fc94f)));
                auto seg = juce::Rectangle<float> (bar.getX() + 2.0f,
                                                   bar.getBottom() - (sgm + 1) * segH + 1.0f,
                                                   bar.getWidth() - 4.0f, segH - 2.0f);
                g.fillRoundedRectangle (seg, 1.5f);
            }
        }
        g.setColour (bypass ? greyMid : gold);
        g.setFont (juce::Font (10.0f, juce::Font::bold));
        g.drawText (ch == 0 ? "L" : "R", bar.getX(), area.getBottom() - 16.0f, bar.getWidth(), 12.0f,
                    juce::Justification::centred);
    }
}

void NuDelayEditor::drawTraceWindow (juce::Graphics& g, juce::Rectangle<float> area)
{
    const bool bypass = processor.isBypassed();
    const bool live = ! bypass && processor.isDelayOn();

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0a0b0d), area.getX(), area.getY(),
                                             juce::Colour (0xff050506), area.getX(), area.getBottom(), false));
    g.fillRoundedRectangle (area, 6.0f);

    // Time geometry: the window is the last 2000 ms, oldest on the left.
    auto xForMs = [&area] (double ms) {
        return area.getX() + area.getWidth() * (float) (ms / 2000.0);
    };
    const float plotTop = area.getY() + 10.0f;
    const float plotBottom = area.getBottom() - 26.0f;
    const float centreY = plotTop + (plotBottom - plotTop) * 0.46f;

    // Tempo-beat grid: faint lines every 125 ms, stronger every 250 ms.
    for (double ms = 0.0; ms <= 2000.0; ms += 125.0)
    {
        const bool strong = std::fmod (ms, 250.0) < 1.0;
        g.setColour (juce::Colours::white.withAlpha (strong ? 0.075f : 0.035f));
        g.drawVerticalLine ((int) xForMs (ms), (int) plotTop, (int) plotBottom);
    }
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawHorizontalLine ((int) centreY, (int) area.getX(), (int) area.getRight());

    // Axis labels (the approved set).
    g.setColour (bypass ? greyMid : gold.withAlpha (0.85f));
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    for (double ms : { 0.0, 250.0, 500.0, 750.0, 1000.0, 1250.0, 1500.0, 1750.0 })
    {
        const float x = xForMs (ms);
        const float w = 56.0f;
        float lx = x - w * 0.5f;
        if (ms == 0.0) lx = area.getX() + 6.0f;
        g.drawText (juce::String ((int) ms) + "ms", (int) lx, (int) area.getBottom() - 20, (int) w, 13,
                    juce::Justification::centred);
    }

    if (! live)
    {
        // Bypassed / DELAY OFF: one thin flat grey line (house style).
        g.setColour (juce::Colour (0xff9a9ba1).withAlpha (0.55f));
        g.drawLine (area.getX() + 2.0f, centreY, area.getRight() - 2.0f, centreY, 1.4f);
    }
    else
    {
        std::array<float, NuDelayProcessor::traceBins> peaks {}, duck {};
        processor.getTraceSnapshot (peaks, duck);
        const float binW = area.getWidth() / (float) NuDelayProcessor::traceBins;
        const float halfH = (plotBottom - plotTop) * 0.46f;

        // The waveform: the real output history. The dry phrase reads
        // big and bright; the repeats step right, smaller and dimmer,
        // exactly as they sound.
        for (int i = 0; i < NuDelayProcessor::traceBins; ++i)
        {
            const float p = peaks[(size_t) i];
            if (p < 0.004f) continue;
            const float x = area.getX() + (float) i * binW + binW * 0.5f;
            const float h = juce::jmin (p, 1.0f) * halfH;
            const float t = juce::jlimit (0.0f, 1.0f, std::sqrt (p) * 0.95f);
            auto col = silver.interpolatedWith (goldLight, t);
            if (p > 0.12f)
            {
                g.setColour (gold.withAlpha (0.10f));
                g.drawLine (x, centreY - h, x, centreY + h, binW + 1.5f);
            }
            g.setColour (col.withAlpha (0.35f + 0.65f * t));
            g.drawLine (x, centreY - h, x, centreY + h, juce::jmax (1.0f, binW));
        }

        // The ducking curve: one smooth glowing line through the real
        // duck-gain history — low while the voice sounds, blooming up
        // in the gaps.
        auto yForDuck = [&] (float duckDb) {
            const float frac = juce::jlimit (0.0f, 1.0f, (duckDb + 14.0f) / 14.0f);
            return plotBottom - (0.06f + frac * 0.56f) * (plotBottom - plotTop);
        };
        juce::Path curve;
        for (int i = 0; i < NuDelayProcessor::traceBins; ++i)
        {
            const float x = area.getX() + (float) i * binW + binW * 0.5f;
            const float y = yForDuck (duck[(size_t) i]);
            if (i == 0) curve.startNewSubPath (x, y);
            else curve.lineTo (x, y);
        }
        g.setColour (gold.withAlpha (0.22f));
        g.strokePath (curve, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved));
        g.setColour (goldLight);
        g.strokePath (curve, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));
    }

    // Chips inside the window, top right: SESSION TEMPO + division.
    {
        const bool dim = bypass;
        auto drawChip = [&] (juce::Rectangle<float> r, const juce::String& line1,
                             const juce::String& line2, float f1, float f2) {
            g.setColour (juce::Colour (0xff0b0b0d).withAlpha (0.92f));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (dim ? panelEdge : gold.withAlpha (0.8f));
            g.drawRoundedRectangle (r, 5.0f, 1.0f);
            g.setColour (dim ? greyMid : ink);
            if (line2.isEmpty())
            {
                g.setFont (juce::Font (f1, juce::Font::bold));
                g.drawText (line1, r.getX(), r.getY(), r.getWidth(), r.getHeight(),
                            juce::Justification::centred);
            }
            else
            {
                g.setFont (juce::Font (f1, juce::Font::bold));
                g.drawText (line1, r.getX(), r.getY() + 2.0f, r.getWidth(), r.getHeight() * 0.48f,
                            juce::Justification::centred);
                g.setFont (juce::Font (f2, juce::Font::bold));
                g.drawText (line2, r.getX(), r.getY() + r.getHeight() * 0.48f, r.getWidth(),
                            r.getHeight() * 0.48f, juce::Justification::centred);
            }
        };
        const double bpm = processor.getSessionBpm();
        const juce::String bpmText = (std::abs (bpm - std::round (bpm)) < 0.05)
            ? juce::String ((int) std::round (bpm)) + " BPM"
            : juce::String (bpm, 1) + " BPM";
        drawChip (juce::Rectangle<float> (area.getRight() - 122.0f, area.getY() + 14.0f, 114.0f, 38.0f),
                  "SESSION TEMPO", bpmText, 9.5f, 13.0f);
        juce::String divText;
        if (processor.isSync())
            divText = juce::String (NuDelayProcessor::divisionLabel ((int) *processor.timeDivisionParam))
                    + " = " + juce::String ((int) std::round (processor.getDelayMs())) + " ms";
        else
            divText = juce::String ((int) std::round (processor.getDelayMs())) + " ms";
        drawChip (juce::Rectangle<float> (area.getRight() - 122.0f, area.getY() + 58.0f, 114.0f, 28.0f),
                  divText, {}, 12.0f, 12.0f);
    }

    // Glass finish.
    juce::Graphics::ScopedSaveState save (g);
    juce::Path clip;
    clip.addRoundedRectangle (area, 6.0f);
    g.reduceClipRegion (clip);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f),
                                             area.getX(), area.getY(),
                                             juce::Colours::black.withAlpha (0.0f),
                                             area.getX(), area.getY() + 26.0f, false));
    g.fillRect (area.getX(), area.getY(), area.getWidth(), 26.0f);
    if (! bypass)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.085f),
                                                 area.getX(), area.getY(),
                                                 juce::Colours::white.withAlpha (0.0f),
                                                 area.getX() + area.getWidth() * 0.38f,
                                                 area.getY() + area.getHeight() * 0.52f, false));
        g.fillRect (area);
    }
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.drawLine (area.getX() + 6.0f, area.getY() + 0.75f,
                area.getRight() - 6.0f, area.getY() + 0.75f, 1.0f);
}

void NuDelayEditor::paint (juce::Graphics& g)
{
    const bool bypass = processor.isBypassed();
    auto bounds = getLocalBounds().toFloat();

    {
        const auto& bg = faceBg (bypass);
        g.setOpacity (1.0f);
        g.drawImage (bg, 0.0f, 0.0f, bounds.getWidth(), bounds.getHeight(),
                     0, 0, bg.getWidth(), bg.getHeight());
    }

    auto frame = bounds.reduced (10.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (frame.translated (0.0f, 1.5f), 12.0f, 2.0f);
    g.setColour (bypass ? greyMid.withAlpha (0.6f) : gold.withAlpha (0.85f));
    g.drawRoundedRectangle (frame, 12.0f, 1.4f);
    g.setColour (juce::Colours::white.withAlpha (bypass ? 0.05f : 0.13f));
    g.drawLine (frame.getX() + 12.0f, frame.getY() + 0.75f,
                frame.getRight() - 12.0f, frame.getY() + 0.75f, 1.0f);

    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.setFont (juce::Font (juce::FontOptions ("DejaVu Serif", 38.0f, juce::Font::plain)));
    g.drawText ("NuDelay", 0, 6, getWidth(), 42, juce::Justification::centred);
    g.setColour (bypass ? juce::Colour (0xff9a9ba1) : gold);
    g.drawText ("NuDelay", 0, 4, getWidth(), 42, juce::Justification::centred);
    g.setFont (juce::Font (13.0f));
    g.setColour (bypass ? greyMid : gold.withAlpha (0.9f));
    g.drawText ("by Nu Legacy", 0, 46, getWidth(), 16, juce::Justification::centred);

    // DELAY TRACE panel: thick bevelled black inset as approved.
    auto tracePanel = juce::Rectangle<float> (69.0f, 71.0f, 886.0f, 388.0f);
    g.setColour (juce::Colours::black.withAlpha (0.65f));
    g.fillRoundedRectangle (tracePanel.translated (0.0f, 4.0f).expanded (2.0f), 12.0f);
    {
        const auto& ptex = panelTexImg (bypass);
        g.setOpacity (1.0f);
        g.drawImage (ptex, tracePanel.getX(), tracePanel.getY(),
                     tracePanel.getWidth(), tracePanel.getHeight(),
                     0, 0, ptex.getWidth(), ptex.getHeight());
    }
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xcc191a1e), 0.0f, tracePanel.getY(),
                                             juce::Colour (0xe608080a), 0.0f, tracePanel.getBottom(), false));
    g.fillRoundedRectangle (tracePanel, 10.0f);
    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.drawRoundedRectangle (tracePanel.reduced (3.0f), 9.0f, 6.0f);
    g.setColour (juce::Colour (0xff232529).withAlpha (0.9f));
    g.drawRoundedRectangle (tracePanel.reduced (6.5f), 8.0f, 2.5f);
    g.setColour (bypass ? panelEdge : gold.withAlpha (0.55f));
    g.drawRoundedRectangle (tracePanel, 10.0f, 1.2f);
    g.setColour (juce::Colours::white.withAlpha (bypass ? 0.05f : 0.20f));
    g.drawLine (tracePanel.getX() + 12.0f, tracePanel.getY() + 4.0f,
                tracePanel.getRight() - 12.0f, tracePanel.getY() + 4.0f, 1.4f);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawLine (tracePanel.getX() + 12.0f, tracePanel.getBottom() - 4.0f,
                tracePanel.getRight() - 12.0f, tracePanel.getBottom() - 4.0f, 2.0f);
    g.setColour (bypass ? greyMid : gold);
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText ("DELAY TRACE", tracePanel.getX() + 30.0f, tracePanel.getY() + 8.0f, 170.0f, 16.0f,
                juce::Justification::centredLeft);

    auto traceArea = juce::Rectangle<float> (88.0f, 102.0f, 848.0f, 337.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (traceArea.expanded (4.0f), 8.0f, 7.0f);
    g.setColour (juce::Colour (0xff2a2c31).withAlpha (0.9f));
    g.drawRoundedRectangle (traceArea.expanded (1.5f), 7.0f, 2.0f);
    drawTraceWindow (g, traceArea);

    // Bottom-row section dividers (approved still: thin gold rules).
    g.setColour (bypass ? panelEdge : gold.withAlpha (0.55f));
    for (float dx : { 205.0f, 800.0f })
        g.drawLine (dx, 478.0f, dx, 608.0f, 1.0f);

    drawMeter (g, juce::Rectangle<float> (90.0f, 472.0f, 84.0f, 130.0f), true,
               meterDecayIn[0], meterDecayIn[1]);
    drawMeter (g, juce::Rectangle<float> (850.0f, 472.0f, 92.0f, 130.0f), false,
               meterDecayOut[0], meterDecayOut[1]);

    const juce::String bullet = " " + juce::String::charToString ((juce::juce_wchar) 0x2022) + " ";
    g.setColour (bypass ? greyMid : gold);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    const int sr = (int) processor.getSampleRate();
    g.drawText ("SAMPLE RATE " + juce::String (sr / 1000) + "kHz" + bullet + "STEREO",
                38, getHeight() - 26, 340, 14, juce::Justification::centredLeft);
    g.drawText ("NuDelay v1.0.0" + bullet + "by Nu Legacy",
                getWidth() - 378, getHeight() - 26, 340, 14, juce::Justification::centredRight);

    drawScrew (g, 39.0f, 89.0f, ! bypass);
    drawScrew (g, (float) getWidth() - 39.0f, 89.0f, ! bypass);
    drawScrew (g, 39.0f, (float) getHeight() - 49.0f, ! bypass);
    drawScrew (g, (float) getWidth() - 39.0f, (float) getHeight() - 49.0f, ! bypass);
}

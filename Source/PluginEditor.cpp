#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    juce::Image loadAsset(const char* data, int size)
    {
        return juce::ImageFileFormat::loadFrom(data, static_cast<size_t>(size));
    }
    juce::Colour gold { 0xffd8a84f };
    juce::Colour cream { 0xffffe2a0 };

    // VU face geometry in image pixels (600x300): scale arc is a circle centred far below the image.
    constexpr float vuCx = 300.0f, vuCy = 870.0f, vuR = 750.0f;
    float vuDbToX(float db)
    {
        static const float d[] = { -20, -10, -7, -5, -3, -1, 0, 1, 3 };
        static const float x[] = { 92, 148, 203, 252, 303, 365, 403, 440, 510 };
        db = juce::jlimit(-20.0f, 3.0f, db);
        for (int i = 0; i < 8; ++i)
            if (db <= d[i + 1]) return juce::jmap(db, d[i], d[i + 1], x[i], x[i + 1]);
        return x[8];
    }
}

void KnobLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                                       float startAngle, float endAngle, juce::Slider&)
{
    const float size = (float) juce::jmin(w, h) - 6.0f;
    const auto c = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    if (silver && knob.isValid())
    {
        // Image face centre ~(255,243); visible knob ~257px wide. The face is rotationally symmetric,
        // so only a circular crop of it is rotated and the 3/4-view body stays fixed.
        const float sc = size / 257.0f;
        g.setColour(juce::Colours::black.withAlpha(0.4f));
        g.fillEllipse(c.x - size * 0.5f + 2, c.y - size * 0.5f + 5, size, size * 0.96f);
        auto base = juce::AffineTransform::translation(-255.0f, -243.0f).scaled(sc).translated(c.x, c.y);
        g.drawImageTransformed(knob, base, false);
        g.saveState();
        juce::Path face; face.addEllipse(c.x - 122 * sc, c.y - 118 * sc, 244 * sc, 236 * sc);
        g.reduceClipRegion(face);
        g.drawImageTransformed(knob, juce::AffineTransform::translation(-255.0f, -243.0f).rotated(angle).scaled(sc).translated(c.x, c.y), false);
        g.restoreState();
        return;
    }

    // soft drop shadow
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillEllipse(c.x - size * 0.5f + 2, c.y - size * 0.5f + 4, size, size);

    if (knob.isValid())
    {
        auto t = juce::AffineTransform::translation(-knob.getWidth() * 0.5f, -knob.getHeight() * 0.5f)
                     .rotated(angle)
                     .scaled(size / (float) knob.getWidth())
                     .translated(c.x, c.y);
        g.drawImageTransformed(knob, t, false);
    }
    // pointer line on the brushed-metal face
    const float r1 = size * 0.14f, r2 = size * 0.25f;
    juce::Path p;
    p.addLineSegment({ c.x + std::sin(angle) * r1, c.y - std::cos(angle) * r1,
                       c.x + std::sin(angle) * r2, c.y - std::cos(angle) * r2 }, 0.0f);
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.strokePath(p, juce::PathStrokeType(3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(juce::Colour(0xfff2f2f2));
    g.strokePath(p, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

BassSaucenerAudioProcessorEditor::~BassSaucenerAudioProcessorEditor()
{
    presetBox.setLookAndFeel(nullptr); saveButton.setLookAndFeel(nullptr); invertBox.setLookAndFeel(nullptr); slopeBox.setLookAndFeel(nullptr); limiterBtn.setLookAndFeel(nullptr); advButton.setLookAndFeel(nullptr);
    for (auto* s : { &drive, &distMix, &dip, &hp, &tape, &phase, &output, &pan, &sep, &dipFreq, &dipQ, &thresh, &vuCal, &split, &tapeTone }) s->setLookAndFeel(nullptr);
}

BassSaucenerAudioProcessorEditor::BassSaucenerAudioProcessorEditor(BassSaucenerAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    background = loadAsset(BinaryData::panel_background_png, BinaryData::panel_background_pngSize);
    logo = loadAsset(BinaryData::logo_png, BinaryData::logo_pngSize);
    vuFace = loadAsset(BinaryData::vu_meter_png, BinaryData::vu_meter_pngSize);
    knobImage = loadAsset(BinaryData::knob_png, BinaryData::knob_pngSize);
    lampOn = loadAsset(BinaryData::lamp_on_png, BinaryData::lamp_on_pngSize);
    lampOff = loadAsset(BinaryData::lamp_off_png, BinaryData::lamp_off_pngSize);
    knobLnf.knob = knobImage;
    silverLnf.knob = loadAsset(BinaryData::silver_knob_png, BinaryData::silver_knob_pngSize);
    silverLnf.silver = true;
    advBack = loadAsset(BinaryData::advanced_panel_back_jpg, BinaryData::advanced_panel_back_jpgSize);
    geist = juce::Typeface::createSystemTypefaceFor(BinaryData::GeistSemiBold_ttf, BinaryData::GeistSemiBold_ttfSize);
    auto F = [this](float h) { return juce::Font(juce::FontOptions(geist).withHeight(h)); };
    presetBox.setLookAndFeel(&knobLnf); saveButton.setLookAndFeel(&knobLnf);
    knobLnf.setDefaultSansSerifTypeface(geist);

    auto setup = [this](juce::Slider& s)
    {
        s.setLookAndFeel(&knobLnf);
        s.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 20);
        s.setColour(juce::Slider::textBoxTextColourId, cream);
        s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::black.withAlpha(0.5f));
        s.setColour(juce::Slider::rotarySliderFillColourId, gold);
        s.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colours::black);
        addAndMakeVisible(s);
    };
    std::array<juce::Slider*, 15> sliders { &drive, &distMix, &dip, &hp, &tape, &phase, &output, &pan, &sep, &dipFreq, &dipQ, &thresh, &vuCal, &split, &tapeTone };
    const char* ids[] = { "drive", "distMix", "dip", "hp", "tape", "phase", "output", "pan", "sep", "dipFreq", "dipQ", "thresh", "vucal", "split", "tapeTone" };
    const char* names[] = { "PREAMP", "DIST MIX", "MUD CUT", "HP CUT", "TAPE SMASH", "PHASE OFFSET", "OUTPUT", "PAN", "STEREO SEP", "MUD FREQ", "MUD Q", "THRESHOLD", "VU CAL", "SUB SPLIT", "TAPE TONE" };
    for (size_t i = 0; i < sliders.size(); ++i)
    {
        setup(*sliders[i]);
        labels[i].setText(names[i], juce::dontSendNotification);
        labels[i].setJustificationType(juce::Justification::centred);
        labels[i].setColour(juce::Label::textColourId, cream);
        labels[i].setFont(F(11.5f));
        addAndMakeVisible(labels[i]);
        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.parameters, ids[i], *sliders[i]);
    }

    for (auto* s : { &pan, &sep, &dipFreq, &dipQ, &thresh, &vuCal, &split, &tapeTone }) s->setLookAndFeel(&silverLnf);
    output.textFromValueFunction = [](double v) {
        return v <= 0.01 ? juce::String("-inf dB") : juce::String(20.0 * std::log10(v / 100.0), 1) + " dB"; };
    output.valueFromTextFunction = [](const juce::String& t) {
        return 100.0 * std::pow(10.0, t.getDoubleValue() / 20.0); };
    output.updateText();
    phase.textFromValueFunction = [](double v) {
        return juce::String(std::abs(v), 1) + " ms " + (v > 0.005 ? "L" : v < -0.005 ? "R" : ""); };
    phase.valueFromTextFunction = [](const juce::String& t) {
        return t.getDoubleValue() * (t.containsIgnoreCase("r") ? -1.0 : 1.0); };
    phase.updateText();
    pan.textFromValueFunction = [](double v) {
        return v > 0.05 ? juce::String(v, 0) + " R" : v < -0.05 ? juce::String(-v, 0) + " L" : juce::String("C"); };
    pan.updateText();
    dipFreq.setTextValueSuffix(" Hz"); thresh.setTextValueSuffix(" %"); vuCal.setTextValueSuffix(" dBFS");
    sep.setTextValueSuffix(" %"); tape.setTextValueSuffix(" %");

    invertBox.addItemList({ "NONE", "LEFT", "RIGHT" }, 1);
    invertBox.setLookAndFeel(&knobLnf);
    invertBox.setColour(juce::ComboBox::backgroundColourId, juce::Colours::black.withAlpha(0.8f));
    invertBox.setColour(juce::ComboBox::textColourId, cream);
    invertBox.setColour(juce::ComboBox::outlineColourId, gold);
    addAndMakeVisible(invertBox);
    invertAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.parameters, "invert", invertBox);
    invertLabel.setText("PHASE INVERT", juce::dontSendNotification);
    invertLabel.setJustificationType(juce::Justification::centred);
    invertLabel.setColour(juce::Label::textColourId, cream);
    invertLabel.setFont(F(11.5f));
    addAndMakeVisible(invertLabel);

    advButton.setLookAndFeel(&knobLnf);
    advButton.setColour(juce::TextButton::buttonColourId, juce::Colours::black);
    advButton.setColour(juce::TextButton::textColourOffId, gold);
    advButton.onClick = [this]
    {
        advOpen = !advOpen;
        advButton.setButtonText(advOpen ? "ADVANCED  -" : "ADVANCED  +");
        setSize(1000, advOpen ? 790 : 486);
    };
    addAndMakeVisible(advButton);

    presetBox.addItem("SAUCE 01", 1);
    presetBox.addItem("USER SLOT 02", 2);
    presetBox.addItem("USER SLOT 03", 3);
    presetBox.addItem("USER SLOT 04", 4);
    presetBox.setSelectedId(processor.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { processor.setCurrentProgram(presetBox.getSelectedId() - 1); };
    presetBox.setColour(juce::ComboBox::backgroundColourId, juce::Colours::black.withAlpha(0.8f));
    presetBox.setColour(juce::ComboBox::textColourId, cream);
    presetBox.setColour(juce::ComboBox::outlineColourId, gold);
    addAndMakeVisible(presetBox);

    saveButton.setColour(juce::TextButton::buttonColourId, juce::Colours::black);
    saveButton.setColour(juce::TextButton::textColourOffId, gold);
    saveButton.onClick = [this] { processor.storeCurrentPreset(); saveButton.setButtonText("SAVED"); };
    addAndMakeVisible(saveButton);

    setSize(1000, 486);
    setBufferedToImage(false);
    startTimerHz(30);
}

void BassSaucenerAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colours::black);
    if (background.isValid()) g.drawImage(background, getLocalBounds().toFloat());
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillRoundedRectangle(18.0f, 16.0f, 964.0f, (float) getHeight() - 32.0f, 12.0f);

    if (logo.isValid()) g.drawImageWithin(logo, 380, 18, 240, 48, juce::RectanglePlacement::centred);
    if (vuFace.isValid())
    {
        const float s = 500.0f / 600.0f;
        const float ox = 250.0f, oy = 80.0f;
        g.drawImage(vuFace, juce::Rectangle<float>(ox, oy, 500.0f, 250.0f));

        const float a = std::asin((vuDbToX(vuDb) - vuCx) / vuR);
        const juce::Point<float> C(ox + vuCx * s, oy + vuCy * s);
        auto at = [&](float r, float off) {   // point at radius r (widget px) along needle, off = sideways offset
            const float ca = std::cos(a), sa = std::sin(a);
            return juce::Point<float>(C.x + sa * r + ca * off, C.y - ca * r + sa * off);
        };
        const float rTip = vuR * s + 34.0f, rBase = vuR * s - 150.0f;
        juce::Path needle;
        needle.startNewSubPath(at(rBase, -2.6f));
        needle.lineTo(at(rTip, 0.0f));
        needle.lineTo(at(rBase, 2.6f));
        needle.closeSubPath();

        g.saveState();
        g.reduceClipRegion(juce::Rectangle<int>(268, 100, 464, 206));
        g.setColour(juce::Colours::black.withAlpha(0.30f));
        g.fillPath(needle, juce::AffineTransform::translation(2.5f, 3.0f));
        g.setColour(juce::Colour(0xff17120f));
        g.fillPath(needle);
        g.setColour(juce::Colour(0xffe8dcc0).withAlpha(0.35f));   // thin highlight along one edge
        g.drawLine({ at(rBase, -1.0f), at(rTip, 0.0f) }, 0.8f);
        g.restoreState();
    }

    const bool clipping = processor.clipLight.load() > 0.5f;
    auto lamp = clipping ? lampOn : lampOff;
    if (lamp.isValid()) g.drawImageWithin(lamp, 790, 120, 120, 120, juce::RectanglePlacement::centred);
    g.setColour(clipping ? juce::Colours::red : juce::Colour(0xff777777));
    g.setFont(juce::Font(juce::FontOptions(geist).withHeight(11.0f)));
    g.drawText("PEAK", 790, 232, 120, 14, juce::Justification::centred);

    g.setColour(gold.withAlpha(0.7f));
    g.drawRoundedRectangle(22.0f, 12.0f, 956.0f, (float) getHeight() - 26.0f, 10.0f, 1.0f);
}

void BassSaucenerAudioProcessorEditor::resized()
{
    presetBox.setBounds(32, 28, 150, 28);
    advButton.setBounds(192, 28, 120, 28);
    saveButton.setBounds(818, 28, 140, 28);
    std::array<juce::Slider*, 15> sliders { &drive, &distMix, &dip, &hp, &tape, &phase, &output, &pan, &sep, &dipFreq, &dipQ, &thresh, &vuCal, &split, &tapeTone };
    const int knobW = 92;
    for (int i = 0; i < 7; ++i)
    {
        const int x = 32 + i * 132;
        sliders[(size_t) i]->setBounds(x, 356, knobW, 100);
        labels[(size_t) i].setBounds(x - 8, 336, knobW + 16, 18);
    }
    // advanced rows: row 1 = 6 knobs + phase invert, row 2 = sub split, tape tone, HP slope, limiter
    for (int i = 7; i < 15; ++i)
    {
        const int idx = i < 13 ? i - 7 : i - 13;
        const int ry = i < 13 ? 0 : 140;
        const int x = 32 + idx * 132;
        sliders[(size_t) i]->setVisible(advOpen); labels[(size_t) i].setVisible(advOpen);
        sliders[(size_t) i]->setBounds(x, 506 + ry, knobW, 100);
        labels[(size_t) i].setBounds(x - 8, 486 + ry, knobW + 16, 18);
    }
    invertBox.setVisible(advOpen); invertLabel.setVisible(advOpen);
    invertLabel.setBounds(32 + 6 * 132 - 8, 486, knobW + 16, 18);
    invertBox.setBounds(32 + 6 * 132, 520, knobW, 28);
    slopeBox.setVisible(advOpen); slopeLabel.setVisible(advOpen); limiterBtn.setVisible(advOpen);
    slopeLabel.setBounds(32 + 2 * 132 - 8, 626, knobW + 16, 18);
    slopeBox.setBounds(32 + 2 * 132, 660, knobW, 28);
    limiterBtn.setBounds(32 + 3 * 132, 660, 150, 28);
}

void BassSaucenerAudioProcessorEditor::timerCallback()
{
    const float peak = juce::jmax(processor.outputPeakL.load(), processor.outputPeakR.load());
    // 0 VU = -10 dBFS RMS sine (avg-rectified 0.2847); integration already done in the processor
    // 0 VU = user-calibrated RMS sine level (VU CAL knob); avg-rectified sine = 0.9003 x RMS
    const float ref = juce::Decibels::decibelsToGain(processor.parameters.getRawParameterValue("vucal")->load()) * 0.9003f;
    const float db = juce::Decibels::gainToDecibels(processor.vuLevel.load() / ref, -60.0f);
    const float target = juce::jlimit(-20.0f, 3.5f, db);
    vuDb += (target - vuDb) * 0.5f;   // light smoothing for the 30 fps redraw only
    repaint(250, 80, 500, 250);
    repaint(790, 120, 120, 130);
    if (saveButton.getButtonText() == "SAVED") saveButton.setButtonText("SAVE SLOT");
}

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

    auto setup = [this](juce::Slider& s)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 20);
        s.setColour(juce::Slider::textBoxTextColourId, cream);
        s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::black.withAlpha(0.5f));
        s.setColour(juce::Slider::rotarySliderFillColourId, gold);
        s.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colours::black);
        addAndMakeVisible(s);
    };
    std::array<juce::Slider*, 7> sliders { &drive, &distMix, &dip, &hp, &width, &phase, &output };
    const char* ids[] = { "drive", "distMix", "dip", "hp", "width", "phase", "output" };
    const char* names[] = { "PREAMP", "DIST MIX", "330 HZ DIP", "HP CUT", "WIDTH", "SIDE DELAY", "OUTPUT" };
    for (size_t i = 0; i < sliders.size(); ++i)
    {
        setup(*sliders[i]);
        labels[i].setText(names[i], juce::dontSendNotification);
        labels[i].setJustificationType(juce::Justification::centred);
        labels[i].setColour(juce::Label::textColourId, cream);
        labels[i].setFont(juce::Font(11.0f, juce::Font::bold));
        addAndMakeVisible(labels[i]);
        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.parameters, ids[i], *sliders[i]);
    }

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
    startTimerHz(30);
}

void BassSaucenerAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colours::black);
    if (background.isValid()) g.drawImage(background, getLocalBounds().toFloat());
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillRoundedRectangle(18.0f, 16.0f, 964.0f, 454.0f, 12.0f);

    if (logo.isValid()) g.drawImageWithin(logo, 380, 18, 240, 48, juce::RectanglePlacement::centred);
    g.setColour(gold);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("808 TONE • SATURATION • STEREO", 0, 65, getWidth(), 18, juce::Justification::centred);

    if (vuFace.isValid())
    {
        auto meterArea = juce::Rectangle<int>(250, 88, 500, 250);
        g.drawImage(vuFace, meterArea.toFloat());
        // Needle pivots at the lower-centre of the scale. Its motion is driven by output peak.
        const float angle = juce::degreesToRadians(-62.0f + juce::jlimit(0.0f, 1.0f, vuLevel) * 124.0f);
        const juce::Point<float> pivot(500.0f, 266.0f);
        const float length = 128.0f;
        const juce::Point<float> tip(pivot.x + std::sin(angle) * length,
                                     pivot.y - std::cos(angle) * length);
        g.setColour(juce::Colours::black.withAlpha(0.28f));
        g.drawLine(pivot.x + 1, pivot.y + 1, tip.x + 1, tip.y + 1, 5.0f);
        g.setColour(juce::Colour(0xff3b1710));
        g.drawLine(pivot.x, pivot.y, tip.x, tip.y, 3.0f);
        g.setColour(juce::Colour(0xffd8b16d));
        g.fillEllipse(pivot.x - 5, pivot.y - 5, 10, 10);
    }

    const bool clipping = processor.clipLight.load() > 0.5f;
    auto lamp = clipping ? lampOn : lampOff;
    if (lamp.isValid()) g.drawImageWithin(lamp, 464, 350, 72, 72, juce::RectanglePlacement::centred);
    g.setColour(clipping ? juce::Colours::red : juce::Colour(0xff777777));
    g.setFont(juce::Font(9.0f, juce::Font::bold));
    g.drawText("PEAK", 464, 420, 72, 12, juce::Justification::centred);

    g.setColour(gold.withAlpha(0.7f));
    g.drawRoundedRectangle(22.0f, 12.0f, 956.0f, 460.0f, 10.0f, 1.0f);
}

void BassSaucenerAudioProcessorEditor::resized()
{
    presetBox.setBounds(32, 28, 150, 28);
    saveButton.setBounds(818, 28, 140, 28);
    const int y = 348, labelY = 326;
    const int startX = 32, spacing = 132, knobW = 92;
    std::array<juce::Slider*, 7> sliders { &drive, &distMix, &dip, &hp, &width, &phase, &output };
    for (int i = 0; i < 7; ++i)
    {
        const int x = startX + i * spacing;
        sliders[static_cast<size_t>(i)]->setBounds(x, y, knobW, 104);
        labels[static_cast<size_t>(i)].setBounds(x - 8, labelY, knobW + 16, 18);
    }
}

void BassSaucenerAudioProcessorEditor::timerCallback()
{
    const float peak = juce::jmax(processor.outputPeakL.load(), processor.outputPeakR.load());
    const float target = juce::jlimit(0.0f, 1.0f, peak);
    vuLevel += (target - vuLevel) * 0.24f;
    repaint(250, 85, 500, 260);
    if (saveButton.getButtonText() == "SAVED") saveButton.setButtonText("SAVE SLOT");
}

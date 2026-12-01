#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class KnobLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    juce::Image knob;
    bool silver = false;
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos,
                          float startAngle, float endAngle, juce::Slider&) override;
};

class BassSaucenerAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                               private juce::Timer
{
public:
    explicit BassSaucenerAudioProcessorEditor(BassSaucenerAudioProcessor&);
    ~BassSaucenerAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    BassSaucenerAudioProcessor& processor;
    KnobLookAndFeel knobLnf, silverLnf;
    juce::Image advBack;
    juce::Typeface::Ptr geist;
    juce::Image background, logo, vuFace, knobImage, lampOn, lampOff;
    juce::Slider drive, distMix, dip, hp, tape, phase, output, pan, sep, dipFreq, dipQ, thresh, vuCal, split, tapeTone;
    juce::ComboBox slopeBox;
    juce::Label slopeLabel;
    juce::ToggleButton limiterBtn { "OUTPUT LIMITER" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> slopeAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> limiterAttach;
    juce::ComboBox invertBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> invertAttach;
    juce::TextButton advButton { "ADVANCED  +" };
    juce::Label invertLabel;
    bool advOpen = false;
    juce::Label titleLabel;
    juce::ComboBox presetBox;
    juce::TextButton saveButton { "SAVE SLOT" };
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 15> attachments;
    std::array<juce::Label, 15> labels;
    float vuDb = -20.0f;
    void timerCallback() override;
    void drawKnob(juce::Graphics&, juce::Slider&, const juce::String&);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BassSaucenerAudioProcessorEditor)
};

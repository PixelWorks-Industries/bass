#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class BassSaucenerAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                               private juce::Timer
{
public:
    explicit BassSaucenerAudioProcessorEditor(BassSaucenerAudioProcessor&);
    ~BassSaucenerAudioProcessorEditor() override = default;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    BassSaucenerAudioProcessor& processor;
    juce::Image background, logo, vuFace, knobImage, lampOn, lampOff;
    juce::Slider drive, distMix, dip, hp, width, phase, output;
    juce::Label titleLabel;
    juce::ComboBox presetBox;
    juce::TextButton saveButton { "SAVE SLOT" };
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 7> attachments;
    std::array<juce::Label, 7> labels;
    float vuLevel = 0.0f;
    void timerCallback() override;
    void drawKnob(juce::Graphics&, juce::Slider&, const juce::String&);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BassSaucenerAudioProcessorEditor)
};

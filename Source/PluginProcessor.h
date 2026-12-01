#pragma once
#include <JuceHeader.h>
#include <array>
#include <memory>

class BassSaucenerAudioProcessor final : public juce::AudioProcessor
{
public:
    BassSaucenerAudioProcessor();
    ~BassSaucenerAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Bass Saucener"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 4; }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState parameters;
    std::atomic<float> inputPeakL { 0.0f }, inputPeakR { 0.0f };
    std::atomic<float> vuLevel { 0.0f };
    std::atomic<float> outputPeakL { 0.0f }, outputPeakR { 0.0f };
    std::atomic<float> clipLight { 0.0f };

    void storeCurrentPreset();
    void loadPreset(int index);

private:
    struct Preset
    {
        float drive = 75.0f, distortionMix = 65.0f, dip = -5.5f;
        float highPass = 25.0f, tape = 25.0f, phaseMs = 3.7f, output = 100.0f;
    };
    std::array<Preset, 4> presets {};
    int currentProgram = 0;

    juce::dsp::Oversampling<float> oversampling;
    juce::dsp::IIR::Filter<float> lowCutL, lowCutR, dipL, dipR, lowCutL2, lowCutR2;
    juce::dsp::LinkwitzRileyFilter<float> splitter;
    juce::dsp::Limiter<float> limiter;
    juce::AudioBuffer<float> lowBuf;
    std::array<std::vector<float>, 2> lowDelay;
    int lowDelayPos = 0, latencyInt = 0;
    float lastSplit = -1.0f, smashEnv = 0.0f, smashGain = 1.0f, toneState[2] {};
    juce::dsp::IIR::Coefficients<float>::Ptr lowCutCoeffs, dipCoeffs;
    juce::AudioBuffer<float> oversampledBuffer;
    juce::AudioBuffer<float> delayBuffer;
    int delayWrite = 0;
    double currentSampleRate = 44100.0;
    float vu1 = 0.0f, vu2 = 0.0f;
    float dcx[2] {}, dcy[2] {}, adaaPrev[2] {};
    float sdL = 0, sdR = 0, sSide = 1, sGl = 1, sGr = 1; bool stSnap = true;   // rectified-average, ~300 ms VU integration
    float lastFilterHp = -1.0f;
    float lastFilterDip = 999.0f, lastDipFreq = -1.0f, lastDipQ = -1.0f;
    juce::SmoothedValue<float> outputSmoother;

    void updateFilters();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BassSaucenerAudioProcessor)
};

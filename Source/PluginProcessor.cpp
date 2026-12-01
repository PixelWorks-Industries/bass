#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr float pi = juce::MathConstants<float>::pi;
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        using APF = juce::AudioParameterFloat;
        juce::AudioProcessorValueTreeState::ParameterLayout p;
        p.add(std::make_unique<APF>("drive", "Preamp Drive", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 75.0f));
        p.add(std::make_unique<APF>("distMix", "Distortion Mix", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 65.0f));
        p.add(std::make_unique<APF>("dip", "330 Hz Dip", juce::NormalisableRange<float>(-12.0f, 0.0f, 0.1f), -5.5f));
        p.add(std::make_unique<APF>("hp", "High Pass", juce::NormalisableRange<float>(15.0f, 80.0f, 0.1f), 25.0f));
        p.add(std::make_unique<APF>("tape", "Tape Smash", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 25.0f));
        p.add(std::make_unique<APF>("phase", "Phase Offset", juce::NormalisableRange<float>(-20.0f, 20.0f, 0.01f), 3.7f));
        p.add(std::make_unique<APF>("pan", "Pan", juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f));
        p.add(std::make_unique<APF>("sep", "Stereo Separation", juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f));
        p.add(std::make_unique<juce::AudioParameterChoice>("invert", "Phase Invert", juce::StringArray { "None", "Left", "Right" }, 0));
        p.add(std::make_unique<APF>("dipFreq", "Mud Cut Freq", juce::NormalisableRange<float>(80.0f, 800.0f, 1.0f, 0.5f), 330.0f));
        p.add(std::make_unique<APF>("dipQ", "Mud Cut Q", juce::NormalisableRange<float>(0.3f, 4.0f, 0.01f, 0.5f), 1.0f));
        p.add(std::make_unique<APF>("thresh", "Threshold", juce::NormalisableRange<float>(10.0f, 100.0f, 0.1f), 100.0f));
        p.add(std::make_unique<APF>("split", "Sub Split", juce::NormalisableRange<float>(0.0f, 200.0f, 1.0f), 0.0f));
        p.add(std::make_unique<APF>("tapeTone", "Tape Tone", juce::NormalisableRange<float>(2000.0f, 20000.0f, 1.0f, 0.4f), 14000.0f));
        p.add(std::make_unique<juce::AudioParameterChoice>("hpSlope", "HP Slope", juce::StringArray { "12 dB/oct", "24 dB/oct" }, 0));
        p.add(std::make_unique<juce::AudioParameterBool>("limiter", "Output Limiter", true));
        p.add(std::make_unique<APF>("vucal", "VU Calibration", juce::NormalisableRange<float>(-24.0f, -4.0f, 0.1f), -10.0f));
        p.add(std::make_unique<APF>("output", "Output", juce::NormalisableRange<float>(0.0f, 150.0f, 0.1f), 100.0f));
        return p;
    }
    float dbToGain(float db) { return juce::Decibels::decibelsToGain(db); }
}

BassSaucenerAudioProcessor::BassSaucenerAudioProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "PARAMETERS", createParameterLayout()),
      oversampling(2, 2, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true)
{
    // Four editable slots are seeded from the supplied chain. Save a slot from the UI after tweaking.
    for (auto& p : presets) p = Preset {};
    outputSmoother.reset(44100.0, 0.03);
}

void BassSaucenerAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    oversampling.reset();
    adaaPrev[0] = adaaPrev[1] = 0.0f; stSnap = true;
    oversampling.initProcessing(static_cast<size_t>(samplesPerBlock));
    oversampledBuffer.setSize(2, static_cast<int>(samplesPerBlock * oversampling.getOversamplingFactor()));
    delayBuffer.setSize(2, juce::jmax(32, static_cast<int>(sampleRate * 0.02) + samplesPerBlock + 8));
    delayBuffer.clear();
    delayWrite = 0;
    outputSmoother.reset(sampleRate, 0.03);
    outputSmoother.setCurrentAndTargetValue(1.0f);
    latencyInt = static_cast<int>(oversampling.getLatencyInSamples());
    for (auto& d : lowDelay) d.assign((size_t) latencyInt + 1, 0.0f);
    lowDelayPos = 0; lastSplit = -1.0f; smashEnv = 0.0f; smashGain = 1.0f; toneState[0] = toneState[1] = 0.0f;
    lowBuf.setSize(2, samplesPerBlock, false, false, true);
    {
        const juce::dsp::ProcessSpec ps { sampleRate, (juce::uint32) samplesPerBlock, 2 };
        splitter.prepare(ps); splitter.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
        limiter.prepare(ps); limiter.setThreshold(-0.3f); limiter.setRelease(60.0f);
    }
    setLatencySamples(static_cast<int>(oversampling.getLatencyInSamples()));
    lowCutL.reset(); lowCutR.reset(); lowCutL2.reset(); lowCutR2.reset(); dipL.reset(); dipR.reset();
    updateFilters();
    lastFilterHp = parameters.getRawParameterValue("hp")->load();
    lastFilterDip = parameters.getRawParameterValue("dip")->load();

    // JUCE's dsp::IIR::Filter needs preparation before sample processing.
    const juce::dsp::ProcessSpec filterSpec {
        sampleRate,
        static_cast<juce::uint32>(samplesPerBlock),
        1
    };
    lowCutL.prepare(filterSpec);
    lowCutR.prepare(filterSpec); lowCutL2.prepare(filterSpec); lowCutR2.prepare(filterSpec);
    dipL.prepare(filterSpec);
    dipR.prepare(filterSpec);
}

void BassSaucenerAudioProcessor::releaseResources()
{
    delayBuffer.setSize(0, 0);
    oversampledBuffer.setSize(0, 0);
}

bool BassSaucenerAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void BassSaucenerAudioProcessor::updateFilters()
{
    const float hp = parameters.getRawParameterValue("hp")->load();
    const float dip = parameters.getRawParameterValue("dip")->load();
    lowCutCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, hp, 0.7071f);
    dipCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, parameters.getRawParameterValue("dipFreq")->load(), parameters.getRawParameterValue("dipQ")->load(), dbToGain(dip));
    lowCutL.coefficients = lowCutCoeffs;
    lowCutR.coefficients = lowCutCoeffs; lowCutL2.coefficients = lowCutCoeffs; lowCutR2.coefficients = lowCutCoeffs;
    dipL.coefficients = dipCoeffs;
    dipR.coefficients = dipCoeffs;
}

void BassSaucenerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) return;

    auto* left = buffer.getWritePointer(0);
    auto* right = buffer.getWritePointer(1);
    float inL = 0.0f, inR = 0.0f;
    for (int i = 0; i < n; ++i) { inL = juce::jmax(inL, std::abs(left[i])); inR = juce::jmax(inR, std::abs(right[i])); }
    inputPeakL.store(inL); inputPeakR.store(inR);

    // 8x oversampled preamp-style saturation. Threshold at 100% means full-scale clip ceiling.
    const int nCh = juce::jmin(2, buffer.getNumChannels());
    if (lowBuf.getNumSamples() < n) lowBuf.setSize(2, n, false, false, true);
    // (1) SUB SPLIT: below the crossover the signal bypasses distortion (kept clean), above it gets processed.
    const float splitHz = parameters.getRawParameterValue("split")->load();
    const bool useSplit = splitHz >= 20.0f;
    if (useSplit)
    {
        if (std::abs(splitHz - lastSplit) > 0.5f) { splitter.setCutoffFrequency(splitHz); lastSplit = splitHz; }
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < nCh; ++ch)
            {
                float lo, hi;
                splitter.processSample(ch, buffer.getReadPointer(ch)[i], lo, hi);
                lowBuf.getWritePointer(ch)[i] = lo;
                buffer.getWritePointer(ch)[i] = hi;
            }
    }
    // (2) SMASH: linked-stereo soft compressor ahead of the tape saturation (threshold/ratio follow the TAPE knob)
    {
        const float tp = parameters.getRawParameterValue("tape")->load() * 0.01f;
        if (tp > 0.001f)
        {
            const float thrDb = -4.0f - 20.0f * tp, ratio = 1.0f + 5.0f * tp;
            const float atk = std::exp(-1.0f / (float) (currentSampleRate * 0.002));
            const float rel = std::exp(-1.0f / (float) (currentSampleRate * 0.09));
            const float makeupDb = -thrDb * (1.0f - 1.0f / ratio) * 0.45f;
            for (int i = 0; i < n; ++i)
            {
                const float pk = juce::jmax(std::abs(left[i]), std::abs(right[i]));
                smashEnv = pk > smashEnv ? atk * smashEnv + (1.0f - atk) * pk : rel * smashEnv + (1.0f - rel) * pk;
                const float eDb = juce::Decibels::gainToDecibels(smashEnv, -80.0f);
                const float over = eDb - thrDb;
                float grDb = 0.0f;
                if (over > 3.0f) grDb = over * (1.0f - 1.0f / ratio);                     // above knee
                else if (over > -3.0f) { const float q = over + 3.0f; grDb = (1.0f - 1.0f / ratio) * q * q / 12.0f; } // soft knee
                const float g = juce::Decibels::decibelsToGain(makeupDb - grDb);
                left[i] *= g; right[i] *= g;
            }
        }
    }
    juce::dsp::AudioBlock<float> block(buffer);
    auto osBlock = oversampling.processSamplesUp(block);
    const float drive = parameters.getRawParameterValue("drive")->load();
    const float wet = parameters.getRawParameterValue("distMix")->load() * 0.01f;
    const float driveGain = 1.0f + (drive / 100.0f) * 11.0f;
    // Preamp saturation with 1st-order antiderivative anti-aliasing (ADAA) on tanh, on top of 4x oversampling:
    // y[n] = (F(u[n]) - F(u[n-1])) / (u[n] - u[n-1]), F = ln cosh. Cleaner highs than oversampling alone.
    auto lncosh = [](float v) { const float a = std::abs(v); return a + std::log1p(std::exp(-2.0f * a)) - 0.693147f; };
    const float norm = std::tanh(driveGain);
    const float tape = parameters.getRawParameterValue("tape")->load() * 0.01f;
    const float tg = 1.0f + 3.5f * tape, tb = 0.12f * tape, tbias = std::tanh(tb);
    const float thr = parameters.getRawParameterValue("thresh")->load() * 0.01f;
    const float tmix = juce::jmin(1.0f, tape * 3.0f);
    for (size_t ch = 0; ch < osBlock.getNumChannels(); ++ch)
    {
        auto* data = osBlock.getChannelPointer(ch);
        for (size_t i = 0; i < osBlock.getNumSamples(); ++i)
        {
            const float dry = data[i];
            const float u = dry * driveGain, up = adaaPrev[ch & 1];
            adaaPrev[ch & 1] = u;
            const float du = u - up;
            const float sat = std::abs(du) > 1.0e-4f ? (lncosh(u) - lncosh(up)) / du : std::tanh(0.5f * (u + up));
            const float shaped = sat / norm;
            float y = dry + (shaped - dry) * wet;
            if (tape > 0.001f)   // tape smash: asymmetric soft saturation that squashes peaks, level-neutral at low signal
            {
                const float ts = (std::tanh(y * tg + tb) - tbias) / tg;
                y += (ts - y) * tmix;
            }
            if (thr < 0.999f) y = juce::jlimit(-thr, thr, y);
            data[i] = y;
        }
    }
    oversampling.processSamplesDown(block);
    // tape tone: gentle one-pole roll-off that only engages with the tape stage
    if (tape > 0.001f)
    {
        const float fc = parameters.getRawParameterValue("tapeTone")->load();
        const float a = 1.0f - std::exp(-6.2831853f * fc / (float) currentSampleRate);
        for (int i = 0; i < n; ++i)
        {
            toneState[0] += a * (left[i] - toneState[0]);  left[i] = toneState[0];
            toneState[1] += a * (right[i] - toneState[1]); right[i] = toneState[1];
        }
    }
    // recombine the clean sub, delayed by the oversampler latency so both paths stay phase-aligned
    if (useSplit)
        for (int i = 0; i < n; ++i)
        {
            for (int ch = 0; ch < nCh; ++ch)
            {
                float lo = lowBuf.getReadPointer(ch)[i];
                auto& d = lowDelay[(size_t) ch];
                const float delayed = latencyInt > 0 ? d[(size_t) lowDelayPos] : lo;
                if (latencyInt > 0) d[(size_t) lowDelayPos] = lo;
                buffer.getWritePointer(ch)[i] += delayed;
            }
            if (latencyInt > 0) lowDelayPos = (lowDelayPos + 1) % (latencyInt + 1);
        }

    const float hp = parameters.getRawParameterValue("hp")->load();
    const float dip = parameters.getRawParameterValue("dip")->load();
    const float dF = parameters.getRawParameterValue("dipFreq")->load(), dQ = parameters.getRawParameterValue("dipQ")->load();
    if (std::abs(hp - lastFilterHp) > 0.01f || std::abs(dip - lastFilterDip) > 0.01f
        || std::abs(dF - lastDipFreq) > 0.01f || std::abs(dQ - lastDipQ) > 0.001f)
    {
        updateFilters();
        lastFilterHp = hp;
        lastFilterDip = dip; lastDipFreq = dF; lastDipQ = dQ;
    }

    // dsp::IIR::Filter exposes processSample()/process(), not processSamples().
    // Sample-wise processing keeps independent filter state for L and R channels.
    const bool hp24 = (int) parameters.getRawParameterValue("hpSlope")->load() == 1;
    // DC blocker (~5 Hz): asymmetric tape stage and bias can leave DC that would eat headroom
    {
        const float R = 1.0f - 6.2831853f * 5.0f / (float) currentSampleRate;
        for (int i = 0; i < n; ++i)
        {
            const float xl = left[i], xr = right[i];
            const float yl = xl - dcx[0] + R * dcy[0], yr = xr - dcx[1] + R * dcy[1];
            dcx[0] = xl; dcx[1] = xr; dcy[0] = yl; dcy[1] = yr;
            left[i] = yl; right[i] = yr;
        }
    }
    for (int i = 0; i < n; ++i)
    {
        float l0 = lowCutL.processSample(left[i]), r0 = lowCutR.processSample(right[i]);
        if (hp24) { l0 = lowCutL2.processSample(l0); r0 = lowCutR2.processSample(r0); }
        left[i] = dipL.processSample(l0);
        right[i] = dipR.processSample(r0);
    }
    lowCutL.snapToZero(); lowCutR.snapToZero(); lowCutL2.snapToZero(); lowCutR2.snapToZero();
    dipL.snapToZero(); dipR.snapToZero();

    // Fruity-Stereo-Enhancer-style stage: signed phase offset (+ = delay left, - = delay right),
    // stereo separation (side gain), phase invert and pan/balance.
    const float phaseMs = parameters.getRawParameterValue("phase")->load();
    const int bufSize = delayBuffer.getNumSamples();
    const float maxD = (float) (bufSize - 3);
    const float dL = juce::jlimit(0.0f, maxD, juce::jmax(0.0f, phaseMs) * 0.001f * (float) currentSampleRate);
    const float dR = juce::jlimit(0.0f, maxD, juce::jmax(0.0f, -phaseMs) * 0.001f * (float) currentSampleRate);
    const float sideGain = 1.0f + parameters.getRawParameterValue("sep")->load() * 0.01f;
    const float pan = parameters.getRawParameterValue("pan")->load() * 0.01f;
    const float gl = 1.0f - juce::jmax(0.0f, pan), gr = 1.0f - juce::jmax(0.0f, -pan);
    const int inv = (int) parameters.getRawParameterValue("invert")->load();
    const float il = inv == 1 ? -1.0f : 1.0f, ir = inv == 2 ? -1.0f : 1.0f;
    outputSmoother.setTargetValue(parameters.getRawParameterValue("output")->load() * 0.01f);
    // 4-point Catmull-Rom (cubic Hermite) fractional delay: far flatter highs than linear interpolation
    auto tap = [&](int ch, float d)
    {
        float rp = (float) delayWrite - d;
        if (rp < 0.0f) rp += (float) bufSize;
        const int i1 = (int) rp, i0 = (i1 + bufSize - 1) % bufSize, i2 = (i1 + 1) % bufSize, i3 = (i1 + 2) % bufSize;
        const float t = rp - (float) i1;
        const float y0 = delayBuffer.getSample(ch, i0), y1 = delayBuffer.getSample(ch, i1);
        const float y2 = delayBuffer.getSample(ch, i2), y3 = delayBuffer.getSample(ch, i3);
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    };
    // click-free parameter smoothing (~15 ms) so delay/separation/pan can be automated or turned live
    if (stSnap) { sdL = dL; sdR = dR; sSide = sideGain; sGl = gl; sGr = gr; stSnap = false; }
    const float sa = 1.0f - std::exp(-1.0f / (float) (currentSampleRate * 0.015));
    for (int i = 0; i < n; ++i)
    {
        sdL += (dL - sdL) * sa; sdR += (dR - sdR) * sa; sSide += (sideGain - sSide) * sa;
        sGl += (gl - sGl) * sa; sGr += (gr - sGr) * sa;
        delayBuffer.setSample(0, delayWrite, left[i]);
        delayBuffer.setSample(1, delayWrite, right[i]);
        const float l = tap(0, sdL) * il, r = tap(1, sdR) * ir;
        const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * sSide;
        const float out = outputSmoother.getNextValue();
        left[i] = (mid + side) * sGl * out;
        right[i] = (mid - side) * sGr * out;
        delayWrite = (delayWrite + 1) % bufSize;
    }

    if (parameters.getRawParameterValue("limiter")->load() > 0.5f)
    {
        juce::dsp::AudioBlock<float> ob(buffer);
        juce::dsp::ProcessContextReplacing<float> ctx(ob);
        limiter.process(ctx);
    }

    float outL = 0.0f, outR = 0.0f;
    for (int i = 0; i < n; ++i) { outL = juce::jmax(outL, std::abs(left[i])); outR = juce::jmax(outR, std::abs(right[i])); }
    outputPeakL.store(outL); outputPeakR.store(outR);
    // True VU ballistics: rectified average through a critically damped 2nd-order response
    // (two identical one-poles, ~300 ms to 99%, no meaningful overshoot).
    {
        const float k = std::exp(-1.0f / (float) (currentSampleRate * 0.045));
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (std::abs(left[i]) + std::abs(right[i]));
            vu1 = x + (vu1 - x) * k;
            vu2 = vu1 + (vu2 - vu1) * k;
        }
        vuLevel.store(vu2);
    }
    clipLight.store((outL >= 0.999f || outR >= 0.999f) ? 1.0f : 0.0f);
}

void BassSaucenerAudioProcessor::setCurrentProgram(int index) { loadPreset(juce::jlimit(0, 3, index)); }
const juce::String BassSaucenerAudioProcessor::getProgramName(int index)
{
    static const char* names[] = { "SAUCE 01", "USER SLOT 02", "USER SLOT 03", "USER SLOT 04" };
    return names[juce::jlimit(0, 3, index)];
}
void BassSaucenerAudioProcessor::storeCurrentPreset()
{
    auto& p = presets[static_cast<size_t>(currentProgram)];
    p.drive = parameters.getRawParameterValue("drive")->load();
    p.distortionMix = parameters.getRawParameterValue("distMix")->load();
    p.dip = parameters.getRawParameterValue("dip")->load();
    p.highPass = parameters.getRawParameterValue("hp")->load();
    p.tape = parameters.getRawParameterValue("tape")->load();
    p.phaseMs = parameters.getRawParameterValue("phase")->load();
    p.output = parameters.getRawParameterValue("output")->load();
}
void BassSaucenerAudioProcessor::loadPreset(int index)
{
    currentProgram = index;
    const auto& p = presets[static_cast<size_t>(index)];
    auto set = [this](const char* id, float v)
    {
        if (auto* param = parameters.getParameter(id))
            param->setValueNotifyingHost(param->convertTo0to1(v));
    };
    set("drive", p.drive); set("distMix", p.distortionMix); set("dip", p.dip);
    set("hp", p.highPass); set("tape", p.tape); set("phase", p.phaseMs); set("output", p.output);
}
void BassSaucenerAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    storeCurrentPreset();
    auto state = parameters.copyState();
    juce::ValueTree slots("PRESETS");
    for (const auto& p : presets)
    {
        juce::ValueTree slot("SLOT");
        slot.setProperty("drive", p.drive, nullptr); slot.setProperty("distMix", p.distortionMix, nullptr);
        slot.setProperty("dip", p.dip, nullptr); slot.setProperty("hp", p.highPass, nullptr);
        slot.setProperty("tape", p.tape, nullptr); slot.setProperty("phase", p.phaseMs, nullptr);
        slot.setProperty("output", p.output, nullptr);
        slots.appendChild(slot, nullptr);
    }
    state.appendChild(slots, nullptr);
    state.setProperty("program", currentProgram, nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}
void BassSaucenerAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml == nullptr || !xml->hasTagName(parameters.state.getType())) return;
    auto state = juce::ValueTree::fromXml(*xml);
    auto slots = state.getChildWithName("PRESETS");
    if (slots.isValid())
        for (int i = 0; i < juce::jmin(4, slots.getNumChildren()); ++i)
        {
            auto s = slots.getChild(i); auto& p = presets[static_cast<size_t>(i)];
            p.drive = s.getProperty("drive", 75.0f); p.distortionMix = s.getProperty("distMix", 65.0f);
            p.dip = s.getProperty("dip", -5.5f); p.highPass = s.getProperty("hp", 25.0f);
            p.tape = s.getProperty("tape", 25.0f); p.phaseMs = s.getProperty("phase", 3.7f);
            p.output = s.getProperty("output", 100.0f);
        }
    currentProgram = static_cast<int>(state.getProperty("program", 0));
    state.removeChild(state.getChildWithName("PRESETS"), nullptr);
    state.removeProperty("program", nullptr);
    parameters.replaceState(state);
}

juce::AudioProcessorEditor* BassSaucenerAudioProcessor::createEditor()
{
    return new BassSaucenerAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BassSaucenerAudioProcessor(); }

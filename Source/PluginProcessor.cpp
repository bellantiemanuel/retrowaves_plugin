#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
// PARAMETER LAYOUT
juce::AudioProcessorValueTreeState::ParameterLayout
SquareWaveAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "squareOn", "Square On", false
    ));

    // Threshold parameter (dB) - patch agregado
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "threshold",
        "Input Threshold (dB)",
        juce::NormalisableRange<float>(-60.0f, 0.0f, 0.1f),
        -30.0f   // valor inicial recomendado
    ));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "dryWet",
        "Dry/Wet",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
        1.0f
    ));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "oscGain",
        "NES Gain",
        juce::NormalisableRange<float>(0.0f, 0.7f, 0.001f),
        0.20f
    ));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "tone",
        "Tone",
        juce::NormalisableRange<float>(0.02f, 0.40f, 0.001f),
        0.12f
    ));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "transpose",
        "Transpose (st)",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 1.0f),
        0.0f
    ));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "duty",
        "Duty Cycle (%)",
        juce::NormalisableRange<float>(5.0f, 95.0f, 1.0f),
        50.0f
    ));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "gateAttackMs",
        "Gate Attack (ms)",
        juce::NormalisableRange<float>(1.0f, 200.0f, 0.5f),
        20.0f
    ));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "gateReleaseMs",
        "Gate Release (ms)",
        juce::NormalisableRange<float>(5.0f, 600.0f, 1.0f),
        120.0f
    ));

    return { params.begin(), params.end() };
}

//==============================================================================
// CONSTRUCTOR
SquareWaveAudioProcessor::SquareWaveAudioProcessor()
    : AudioProcessor(BusesProperties()
#if !JucePlugin_IsSynth
        .withInput("Input", juce::AudioChannelSet::mono(), true)
#endif
        .withOutput("Output", juce::AudioChannelSet::mono(), true)
    ),
    apvts(*this, nullptr, "PARAMS", createParameterLayout())
{
    ringBuffer.resize(ringSize, 0.0f);
}

SquareWaveAudioProcessor::~SquareWaveAudioProcessor() {}

//==============================================================================

void SquareWaveAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused(samplesPerBlock);
    sr = sampleRate;

    phase = 0.0f;
    phaseIncrement = 0.0f;
    gateState = 0.0f;
    lpState = 0.0f;
    envState = 0.0f;
    ringPos = 0;

    std::fill(ringBuffer.begin(), ringBuffer.end(), 0.0f);
}

void SquareWaveAudioProcessor::releaseResources() {}

//==============================================================================

bool SquareWaveAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

//==============================================================================
// YIN ALGORITHM

float SquareWaveAudioProcessor::yinProcess(const float* buf, int size, float threshold)
{
    std::vector<float> diff(size);
    std::vector<float> cmnd(size);

    // Difference function
    for (int tau = 1; tau < size; ++tau)
    {
        float sum = 0.0f;
        for (int i = 0; i < size - tau; ++i)
        {
            float d = buf[i] - buf[i + tau];
            sum += d * d;
        }
        diff[tau] = sum;
    }

    // CMND
    cmnd[0] = 1.0f;
    float running = 0.0f;

    for (int tau = 1; tau < size; ++tau)
    {
        running += diff[tau];
        cmnd[tau] = diff[tau] * tau / (running + 1e-9f);
    }

    // Threshold
    for (int tau = 2; tau < size; ++tau)
    {
        if (cmnd[tau] < threshold)
            return (float)tau;
    }

    return -1.0f;
}

float SquareWaveAudioProcessor::detectPitchYIN()
{
    const int N = 2048;
    if ((int)ringSize < N) return detectedFreq;

    // Copy latest N samples
    std::vector<float> tmp(N);
    for (int i = 0; i < N; ++i)
        tmp[i] = ringBuffer[(ringPos + ringSize - N + i) % ringSize];

    float tau = yinProcess(tmp.data(), N, 0.10f);
    if (tau <= 0.0f)
        return detectedFreq;

    float freq = sr / tau;

    if (freq < 40.0f || freq > 2000.0f)
        return detectedFreq;

    // Smoothing
    detectedFreq = detectedFreq + (freq - detectedFreq) * 0.25f;
    return detectedFreq;
}

//==============================================================================
// PROCESS BLOCK (THRESHOLD GATE + DRY/WET + LOWPASS + ENV)
//==============================================================================

void SquareWaveAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
    juce::MidiBuffer& midi)
{
    juce::ignoreUnused(midi);

    const int numSamples = buffer.getNumSamples();
    float* data = buffer.getWritePointer(0);

    // Ring buffer fill (para YIN)
    for (int i = 0; i < numSamples; ++i)
    {
        ringBuffer[ringPos] = data[i];
        ringPos = (ringPos + 1) % ringSize;
    }

    auto* on = apvts.getRawParameterValue("squareOn");
    bool enabled = (on && on->load() > 0.5f);

    // ---------- THRESHOLD / RMS GATE ----------
    auto* thresholdParam = apvts.getRawParameterValue("threshold");
    float thresholdDb = thresholdParam ? thresholdParam->load() : -30.0f;
    float thresholdLinear = std::pow(10.0f, thresholdDb / 20.0f);

    // Compute RMS of the input block
    float sum = 0.0f;
    for (int i = 0; i < numSamples; ++i)
        sum += data[i] * data[i];

    float rms = 0.0f;
    if (numSamples > 0)
        rms = std::sqrt(sum / static_cast<float>(numSamples));
    uiInputRmsDb.store(juce::Decibels::gainToDecibels(rms + 1.0e-9f));

    if (!enabled)
    {
        uiGateAmount.store(0.0f);
        return;
    }

    auto* gateAttackMsParam = apvts.getRawParameterValue("gateAttackMs");
    auto* gateReleaseMsParam = apvts.getRawParameterValue("gateReleaseMs");
    const float gateAttackMs = gateAttackMsParam ? gateAttackMsParam->load() : 20.0f;
    const float gateReleaseMs = gateReleaseMsParam ? gateReleaseMsParam->load() : 120.0f;

    const float gateAttackAlpha = 1.0f - std::exp(-static_cast<float>(numSamples) / (0.001f * gateAttackMs * static_cast<float>(sr)));
    const float gateReleaseAlpha = 1.0f - std::exp(-static_cast<float>(numSamples) / (0.001f * gateReleaseMs * static_cast<float>(sr)));

    if (rms > thresholdLinear)
        gateState += (1.0f - gateState) * gateAttackAlpha;
    else
        gateState += (0.0f - gateState) * gateReleaseAlpha;
    uiGateAmount.store(gateState);

    // Si gate está prácticamente cerrado, no hacemos síntesis (passthrough)
    if (gateState < 0.01f)
    {
        uiDetectedFreq.store(detectedFreq);
        return;
    }

    // ---------- Pitch detect (solo si gate abierto) ----------
    float freq = detectPitchYIN();
    auto* transposeParam = apvts.getRawParameterValue("transpose");
    const float transposeSt = transposeParam ? transposeParam->load() : 0.0f;
    freq *= std::pow(2.0f, transposeSt / 12.0f);
    uiDetectedFreq.store(freq);
    phaseIncrement = (freq / sr) * juce::MathConstants<float>::twoPi;

    auto* dryWetParam = apvts.getRawParameterValue("dryWet");
    auto* gainParam = apvts.getRawParameterValue("oscGain");
    auto* toneParam = apvts.getRawParameterValue("tone");
    auto* dutyParam = apvts.getRawParameterValue("duty");

    const float dryWet = dryWetParam ? dryWetParam->load() : 1.0f;
    const float gain = gainParam ? gainParam->load() : 0.20f;
    const float lowPassCoef = toneParam ? toneParam->load() : 0.12f;
    const float duty = juce::jlimit(0.05f, 0.95f, (dutyParam ? dutyParam->load() : 50.0f) * 0.01f);
    const float envAttackCoef = 0.003f;

    // --- Process samples ---
    for (int i = 0; i < numSamples; ++i)
    {
        // NES Square Oscillator (por fase)
        phase += phaseIncrement;
        if (phase >= juce::MathConstants<float>::twoPi)
            phase -= juce::MathConstants<float>::twoPi;

        float sq = (phase < juce::MathConstants<float>::twoPi * duty ? 1.0f : -1.0f);

        // Attack envelope to prevent digital clicks
        envState += (1.0f - envState) * envAttackCoef;

        float nesRaw = sq * gain * envState;

        // Low-pass soften harshness
        lpState = lpState + lowPassCoef * (nesRaw - lpState);
        float nes = lpState;

        // Dry/Wet mix with gate applied to wet path
        float dry = data[i];
        float wet = nes;
        float gatedWet = wet * gateState;

        data[i] = dry * (1.0f - dryWet) + gatedWet * dryWet;
    }
}

//==============================================================================

juce::AudioProcessorEditor* SquareWaveAudioProcessor::createEditor()
{
    return new SquareWaveAudioProcessorEditor(*this);
}

//==============================================================================

void SquareWaveAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}


void SquareWaveAudioProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

//==============================================================================
// REQUIRED FACTORY FUNCTION
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SquareWaveAudioProcessor();
}

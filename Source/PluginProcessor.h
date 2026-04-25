#pragma once

#include <JuceHeader.h>
#include <atomic>

class SquareWaveAudioProcessor : public juce::AudioProcessor
{
public:
    SquareWaveAudioProcessor();
    ~SquareWaveAudioProcessor() override;

    // Core
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    // GUI
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    // Info
    const juce::String getName() const override { return "NES_Square"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // Programs
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    // State
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState& getValueTreeState() { return apvts; }
    float getUiInputRmsDb() const noexcept { return uiInputRmsDb.load(); }
    float getUiGateAmount() const noexcept { return uiGateAmount.load(); }
    float getUiDetectedFreq() const noexcept { return uiDetectedFreq.load(); }

private:
    // PARAMETERS
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    // SAMPLE RATE
    double sr = 44100.0;

    // PITCH
    float detectedFreq = 110.0f;
    std::vector<float> ringBuffer;
    size_t ringPos = 0;
    size_t ringSize = 8192;

    float detectPitchYIN();
    float yinProcess(const float* buf, int size, float threshold);

    // OSCILLATOR
    float phase = 0.0f;
    float phaseIncrement = 0.0f;
    float gateState = 0.0f;
    float lpState = 0.0f;
    float envState = 0.0f;

    // UI monitoring values (written on audio thread, read on message thread).
    std::atomic<float> uiInputRmsDb{ -100.0f };
    std::atomic<float> uiGateAmount{ 0.0f };
    std::atomic<float> uiDetectedFreq{ 110.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SquareWaveAudioProcessor)
};

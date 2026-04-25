#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class SquareWaveAudioProcessorEditor : public juce::AudioProcessorEditor
    , private juce::Timer
{
public:
    SquareWaveAudioProcessorEditor(SquareWaveAudioProcessor&);
    ~SquareWaveAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateStatusText();
    void setupKnob(juce::Slider& slider, juce::Label& label, const juce::String& text, const juce::String& suffix = {});

    SquareWaveAudioProcessor& processorRef;

    juce::ToggleButton squareToggle{ "Activar Sonido NES" };
    juce::Slider thresholdSlider;
    juce::Slider mixSlider;
    juce::Slider gainSlider;
    juce::Slider toneSlider;
    juce::Slider transposeSlider;
    juce::Slider dutySlider;
    juce::Slider gateAttackSlider;
    juce::Slider gateReleaseSlider;

    juce::Label thresholdLabel;
    juce::Label mixLabel;
    juce::Label gainLabel;
    juce::Label toneLabel;
    juce::Label transposeLabel;
    juce::Label dutyLabel;
    juce::Label gateAttackLabel;
    juce::Label gateReleaseLabel;
    juce::Label titleLabel;
    juce::Label statusLabel;
    juce::Label meterLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> thresholdAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gainAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> toneAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> transposeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> dutyAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gateAttackAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gateReleaseAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SquareWaveAudioProcessorEditor)
};

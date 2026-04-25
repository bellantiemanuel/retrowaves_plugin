#include "PluginEditor.h"

SquareWaveAudioProcessorEditor::SquareWaveAudioProcessorEditor(SquareWaveAudioProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p)
{
    toggleAttachment = std::make_unique<
        juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processorRef.getValueTreeState(),
            "squareOn",
            squareToggle
        );

    setupKnob(thresholdSlider, thresholdLabel, "Input Threshold", " dB");
    setupKnob(mixSlider, mixLabel, "Dry/Wet", " %");
    setupKnob(gainSlider, gainLabel, "NES Gain");
    setupKnob(toneSlider, toneLabel, "Tone");
    setupKnob(transposeSlider, transposeLabel, "Transpose", " st");
    setupKnob(dutySlider, dutyLabel, "Duty", " %");
    setupKnob(gateAttackSlider, gateAttackLabel, "Gate Attack", " ms");
    setupKnob(gateReleaseSlider, gateReleaseLabel, "Gate Release", " ms");

    mixSlider.setTextValueSuffix(" %");
    mixSlider.textFromValueFunction = [](double v) { return juce::String(v * 100.0, 0); };
    mixSlider.valueFromTextFunction = [](const juce::String& t) { return t.getDoubleValue() / 100.0; };

    thresholdAttachment = std::make_unique<
        juce::AudioProcessorValueTreeState::SliderAttachment>(
            processorRef.getValueTreeState(), "threshold", thresholdSlider);
    mixAttachment = std::make_unique<
        juce::AudioProcessorValueTreeState::SliderAttachment>(
            processorRef.getValueTreeState(), "dryWet", mixSlider);
    gainAttachment = std::make_unique<
        juce::AudioProcessorValueTreeState::SliderAttachment>(
            processorRef.getValueTreeState(), "oscGain", gainSlider);
    toneAttachment = std::make_unique<
        juce::AudioProcessorValueTreeState::SliderAttachment>(
            processorRef.getValueTreeState(), "tone", toneSlider);
    transposeAttachment = std::make_unique<
        juce::AudioProcessorValueTreeState::SliderAttachment>(
            processorRef.getValueTreeState(), "transpose", transposeSlider);
    dutyAttachment = std::make_unique<
        juce::AudioProcessorValueTreeState::SliderAttachment>(
            processorRef.getValueTreeState(), "duty", dutySlider);
    gateAttackAttachment = std::make_unique<
        juce::AudioProcessorValueTreeState::SliderAttachment>(
            processorRef.getValueTreeState(), "gateAttackMs", gateAttackSlider);
    gateReleaseAttachment = std::make_unique<
        juce::AudioProcessorValueTreeState::SliderAttachment>(
            processorRef.getValueTreeState(), "gateReleaseMs", gateReleaseSlider);

    titleLabel.setText("RetroWaves NES Synth FX", juce::dontSendNotification);
    titleLabel.setJustificationType(juce::Justification::centredLeft);
    titleLabel.setColour(juce::Label::textColourId, juce::Colour(0xff8ef6d6));
    titleLabel.setFont(juce::Font(18.0f, juce::Font::bold));

    statusLabel.setJustificationType(juce::Justification::centredRight);
    statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xffffc857));
    statusLabel.setFont(juce::Font(14.0f, juce::Font::bold));

    meterLabel.setJustificationType(juce::Justification::centredLeft);
    meterLabel.setColour(juce::Label::textColourId, juce::Colour(0xffd8f3ff));

    addAndMakeVisible(squareToggle);
    addAndMakeVisible(thresholdSlider);
    addAndMakeVisible(mixSlider);
    addAndMakeVisible(gainSlider);
    addAndMakeVisible(toneSlider);
    addAndMakeVisible(transposeSlider);
    addAndMakeVisible(dutySlider);
    addAndMakeVisible(gateAttackSlider);
    addAndMakeVisible(gateReleaseSlider);

    addAndMakeVisible(thresholdLabel);
    addAndMakeVisible(mixLabel);
    addAndMakeVisible(gainLabel);
    addAndMakeVisible(toneLabel);
    addAndMakeVisible(transposeLabel);
    addAndMakeVisible(dutyLabel);
    addAndMakeVisible(gateAttackLabel);
    addAndMakeVisible(gateReleaseLabel);
    addAndMakeVisible(titleLabel);
    addAndMakeVisible(statusLabel);
    addAndMakeVisible(meterLabel);

    setSize(780, 330);
    startTimerHz(24);
    updateStatusText();
}

SquareWaveAudioProcessorEditor::~SquareWaveAudioProcessorEditor() {}

void SquareWaveAudioProcessorEditor::setupKnob(
    juce::Slider& slider, juce::Label& label, const juce::String& text, const juce::String& suffix)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 90, 20);
    slider.setNumDecimalPlacesToDisplay(1);
    slider.setTextValueSuffix(suffix);

    label.setText(text, juce::dontSendNotification);
    label.setJustificationType(juce::Justification::centred);
    label.setColour(juce::Label::textColourId, juce::Colour(0xfff5f1a4));
}

void SquareWaveAudioProcessorEditor::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg(
        juce::Colour(0xff1d2b24), bounds.getX(), bounds.getY(),
        juce::Colour(0xff0f1512), bounds.getRight(), bounds.getBottom(), false
    );
    g.setGradientFill(bg);
    g.fillAll();

    g.setColour(juce::Colour(0x24ffffff));
    for (int y = 0; y < getHeight(); y += 4)
        g.drawHorizontalLine(y, 0.0f, static_cast<float>(getWidth()));

    auto frame = getLocalBounds().reduced(10);
    g.setColour(juce::Colour(0xff2e4a3f));
    g.drawRoundedRectangle(frame.toFloat(), 8.0f, 2.0f);

    auto meterArea = frame.removeFromBottom(34).reduced(12, 6);
    float gate = juce::jlimit(0.0f, 1.0f, processorRef.getUiGateAmount());
    auto meterBack = meterArea.removeFromRight(220);
    g.setColour(juce::Colour(0xff243c35));
    g.fillRoundedRectangle(meterBack.toFloat(), 4.0f);
    g.setColour(juce::Colour(0xff8ef6d6));
    g.fillRoundedRectangle(meterBack.toFloat().withWidth(meterBack.getWidth() * gate), 4.0f);
}

void SquareWaveAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(16);
    auto header = area.removeFromTop(36);
    auto footer = area.removeFromBottom(42);
    auto controls = area.reduced(2);

    titleLabel.setBounds(header.removeFromLeft(getWidth() * 2 / 3));
    statusLabel.setBounds(header);

    squareToggle.setBounds(controls.removeFromTop(30).removeFromLeft(220));
    controls.removeFromTop(6);

    auto row1 = controls.removeFromTop(120);
    auto row2 = controls.removeFromTop(120);

    auto placeKnob = [](juce::Rectangle<int>& row, juce::Slider& s, juce::Label& l)
        {
            auto cell = row.removeFromLeft(row.getWidth() / 4).reduced(6, 0);
            l.setBounds(cell.removeFromTop(22));
            s.setBounds(cell);
        };

    placeKnob(row1, thresholdSlider, thresholdLabel);
    placeKnob(row1, mixSlider, mixLabel);
    placeKnob(row1, gainSlider, gainLabel);
    placeKnob(row1, toneSlider, toneLabel);

    placeKnob(row2, transposeSlider, transposeLabel);
    placeKnob(row2, dutySlider, dutyLabel);
    placeKnob(row2, gateAttackSlider, gateAttackLabel);
    placeKnob(row2, gateReleaseSlider, gateReleaseLabel);

    meterLabel.setBounds(footer.reduced(6, 6));
}

void SquareWaveAudioProcessorEditor::timerCallback()
{
    updateStatusText();
}

void SquareWaveAudioProcessorEditor::updateStatusText()
{
    const bool enabled = squareToggle.getToggleState();
    const float gate = processorRef.getUiGateAmount();
    const float rmsDb = processorRef.getUiInputRmsDb();
    const float freq = processorRef.getUiDetectedFreq();

    juce::String mode = "BYPASS";
    if (enabled)
        mode = (gate > 0.05f ? "ACTIVE" : "WAITING INPUT");
    statusLabel.setText(mode, juce::dontSendNotification);

    meterLabel.setText(
        "Input: " + juce::String(rmsDb, 1) + " dBFS   Pitch: " + juce::String(freq, 1) + " Hz   Gate: " + juce::String(gate * 100.0f, 0) + "%",
        juce::dontSendNotification
    );

    thresholdSlider.setEnabled(enabled);
    mixSlider.setEnabled(enabled);
    gainSlider.setEnabled(enabled);
    toneSlider.setEnabled(enabled);
    transposeSlider.setEnabled(enabled);
    dutySlider.setEnabled(enabled);
    gateAttackSlider.setEnabled(enabled);
    gateReleaseSlider.setEnabled(enabled);

    thresholdLabel.setEnabled(enabled);
    mixLabel.setEnabled(enabled);
    gainLabel.setEnabled(enabled);
    toneLabel.setEnabled(enabled);
    transposeLabel.setEnabled(enabled);
    dutyLabel.setEnabled(enabled);
    gateAttackLabel.setEnabled(enabled);
    gateReleaseLabel.setEnabled(enabled);

    repaint();
}

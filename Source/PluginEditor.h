#pragma once
#include "PluginProcessor.h"
#include <array>
#include <vector>

class TerminatorFilterAudioProcessorEditor : public juce::AudioProcessorEditor,
                                              private juce::Timer,
                                              private juce::Slider::Listener
{
public:
    explicit TerminatorFilterAudioProcessorEditor (TerminatorFilterAudioProcessor&);
    ~TerminatorFilterAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void sliderValueChanged (juce::Slider*) override;

    void fireVolley();
    void spawnBullet (float yOffset, juce::Colour c, float size, float vxScale);
    void spawnSparks (float x, float y, juce::Colour c);

    float param (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    int hitX() const { return sceneArea.getRight() - 70; }

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label  label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    struct Bullet { float x, y, y0, age, vx, size; juce::Colour col; };
    struct Spark  { float x, y, vx, vy, life; juce::Colour col; };

    TerminatorFilterAudioProcessor& proc;
    std::array<Knob, 8> knobs;
    juce::ComboBox presetBox, typeBox;
    std::unique_ptr<ComboAttachment> typeAttachment;

    juce::Rectangle<int> sceneArea;
    std::vector<Bullet> bullets;
    std::vector<Spark>  sparks;

    float lastRaw = -1.0f, lastPhase = 0.0f, localPhase = 0.0f, phaseNow = 0.0f;
    int   idleFrames = 0, frame = 0;
    int   volleyCount = 0, quipIndex = -1, quipFrames = 0;
    float shake = 0.0f, flash = 0.0f, hitFlash = 0.0f;
    juce::uint32 lastKnobShot = 0;
    juce::Random rng;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TerminatorFilterAudioProcessorEditor)
};

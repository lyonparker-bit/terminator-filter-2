#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>

class TerminatorFilterAudioProcessor : public juce::AudioProcessor
{
public:
    TerminatorFilterAudioProcessor();
    ~TerminatorFilterAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Terminator Filter"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // read by the editor to animate the graphics
    std::atomic<float> uiPhase { 0.0f };
    std::atomic<float> uiLevel { 0.0f };

private:
    void setParam (const juce::String& id, float plainValue);

    // ---- DSP state ----
    double sr = 44100.0;
    juce::dsp::StateVariableTPTFilter<float> filt;
    juce::SmoothedValue<float> cutoffSm;

    float lfoPhase = 0.0f;

    // phaser: 4 first-order allpass stages per channel
    float apZ[2][4] {};
    float phFb[2] {};

    // flanger: circular delay line per channel
    std::array<std::vector<float>, 2> dl;
    int wp = 0;

    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TerminatorFilterAudioProcessor)
};

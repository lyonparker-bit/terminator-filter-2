#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    struct Preset
    {
        const char* name;
        float cutoff, res, drive;
        int   type;                 // 0 = LP, 1 = BP, 2 = HP
        float fx, morph, rate, depth, width;
    };

    // Starting points inspired by dark, gritty, resonant-filtered rap beats.
    // Tweak these to taste (or tell me a track to aim at).
    const Preset presets[] =
    {
        //  name                 cutoff  res   drive type  fx    morph rate  depth width
        { "Terminator Init",      8000.f, 0.20f, 0.20f, 0, 0.00f, 0.50f, 0.30f, 0.30f, 0.50f },
        { "HR Dungeon Sweep",      380.f, 0.55f, 0.50f, 0, 0.35f, 0.20f, 0.15f, 0.35f, 0.60f },
        { "HR Dark Trunk",         220.f, 0.35f, 0.70f, 0, 0.20f, 0.00f, 0.08f, 0.20f, 0.50f },
        { "HR Screech Gate",      1800.f, 0.80f, 0.60f, 1, 0.50f, 0.70f, 0.60f, 0.60f, 0.90f },
        { "HR Radio Smoke",        900.f, 0.30f, 0.40f, 2, 0.45f, 0.50f, 0.30f, 0.40f, 1.00f },
        { "HR Wide Metal",        2500.f, 0.65f, 0.80f, 0, 0.70f, 1.00f, 0.25f, 0.50f, 1.00f },
        { "HR Underwater 808",     160.f, 0.50f, 0.55f, 0, 0.55f, 0.15f, 0.12f, 0.70f, 0.80f },
    };
    constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout TerminatorFilterAudioProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "cutoff", 1 }, "Cutoff",
        NormalisableRange<float> (20.f, 20000.f, 0.f, 0.3f), 1000.f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "res", 1 }, "Resonance",
        NormalisableRange<float> (0.f, 1.f), 0.3f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "drive", 1 }, "Drive",
        NormalisableRange<float> (0.f, 1.f), 0.2f));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "type", 1 }, "Type",
        StringArray { "Low-pass", "Band-pass", "High-pass" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "fx", 1 }, "FX Mix",
        NormalisableRange<float> (0.f, 1.f), 0.4f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "morph", 1 }, "Phaser-Flanger",
        NormalisableRange<float> (0.f, 1.f), 0.5f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "rate", 1 }, "Rate",
        NormalisableRange<float> (0.05f, 8.f, 0.f, 0.4f), 0.3f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "depth", 1 }, "Depth",
        NormalisableRange<float> (0.f, 1.f), 0.4f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "width", 1 }, "Width",
        NormalisableRange<float> (0.f, 1.f), 0.7f));

    return { p.begin(), p.end() };
}

TerminatorFilterAudioProcessor::TerminatorFilterAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
}

//==============================================================================
void TerminatorFilterAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    filt.prepare (spec);
    filt.reset();

    cutoffSm.reset (sampleRate, 0.02);
    cutoffSm.setCurrentAndTargetValue (*apvts.getRawParameterValue ("cutoff"));

    const int size = (int) (sampleRate * 0.02) + 8;   // 20 ms max delay
    for (auto& d : dl) d.assign ((size_t) size, 0.0f);
    wp = 0;

    for (auto& ch : apZ) for (auto& z : ch) z = 0.0f;
    phFb[0] = phFb[1] = 0.0f;
    lfoPhase = 0.0f;
}

bool TerminatorFilterAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
}

//==============================================================================
void TerminatorFilterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    const int n     = buffer.getNumSamples();

    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    const float cutoff = P ("cutoff"), res = P ("res"), drive = P ("drive");
    const int   type   = (int) P ("type");
    const float fxMix  = P ("fx"), morph = P ("morph"), rate = P ("rate");
    const float depth  = P ("depth"), width = P ("width");

    cutoffSm.setTargetValue (cutoff);

    using FT = juce::dsp::StateVariableTPTFilterType;
    filt.setType (type == 0 ? FT::lowpass : type == 1 ? FT::bandpass : FT::highpass);
    filt.setResonance (juce::jmap (res, 0.f, 1.f, 0.6f, 14.f));

    const float driveGain = 1.0f + drive * 8.0f;
    const float twoPi     = juce::MathConstants<float>::twoPi;
    const float fs        = (float) sr;
    const int   dlSize    = (int) dl[0].size();
    const float flFb      = 0.55f;
    const float phFbAmt   = 0.45f;

    float* data[2] = { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };

    for (int s = 0; s < n; ++s)
    {
        const float baseCutoff = cutoffSm.getNextValue();

        for (int ch = 0; ch < numCh; ++ch)
        {
            // Left/right LFOs are offset by up to half a cycle => wide, moving stereo image.
            const float offset = (ch == 0) ? 0.0f : width * 0.5f;
            const float lfo    = std::sin (twoPi * (lfoPhase + offset));

            // 1) The LFO sweeps the filter cutoff itself (+/- 1.5 octaves at full depth).
            const float cm = juce::jlimit (20.f, 0.45f * fs, baseCutoff * std::exp2 (lfo * depth * 1.5f));
            filt.setCutoffFrequency (cm);

            // 2) Drive into the filter, resonance gets crunchy.
            float x = std::tanh (data[ch][s] * driveGain) / std::tanh (driveGain * 0.5f + 0.5f);
            const float f = filt.processSample (ch, x);

            // 3) Phaser: allpass notches TRACK the filter cutoff.
            const float phFreq = juce::jlimit (80.f, 9000.f, cm * 0.6f + 200.f);
            const float t = std::tan (juce::MathConstants<float>::pi * phFreq / fs);
            const float a = (t - 1.f) / (t + 1.f);
            float ap = f + phFb[ch] * phFbAmt;
            for (int k = 0; k < 4; ++k)
            {
                const float y = a * ap + apZ[ch][k];
                apZ[ch][k] = ap - a * y;
                ap = y;
            }
            phFb[ch] = ap;
            const float phOut = 0.5f * (f + ap);

            // 4) Flanger: delay time moves OPPOSITE the cutoff, and the filtered signal
            //    (not the dry one) feeds the comb's feedback, so resonance and comb stack.
            const float tie = 1.0f - juce::jlimit (0.f, 1.f, std::log2 (cm / 20.f) / 10.f);
            const float delayMs = juce::jmax (0.3f, (0.8f + 5.0f * tie) * (1.0f + 0.4f * lfo * depth));
            const float rp0 = (float) wp - delayMs * 0.001f * fs;
            const float rp  = rp0 < 0.f ? rp0 + (float) dlSize : rp0;
            const int   i0  = (int) rp % dlSize;
            const int   i1  = (i0 + 1) % dlSize;
            const float fr  = rp - std::floor (rp);
            const float del = dl[(size_t) ch][(size_t) i0] * (1.f - fr) + dl[(size_t) ch][(size_t) i1] * fr;
            dl[(size_t) ch][(size_t) wp] = std::tanh (f - del * flFb);
            const float flOut = 0.6f * (f + del);

            // 5) Knob morphs phaser <-> flanger, FX Mix blends against the clean filter.
            const float fx  = phOut + (flOut - phOut) * morph;
            const float wet = f + (fx - f) * fxMix;

            data[ch][s] = std::tanh (wet) * 0.9f;
        }

        wp = (wp + 1) % dlSize;
        lfoPhase += rate / fs;
        if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
    }

    uiPhase.store (lfoPhase);
    uiLevel.store (buffer.getMagnitude (0, n));
}

//==============================================================================
int TerminatorFilterAudioProcessor::getNumPrograms() { return numPresets; }

const juce::String TerminatorFilterAudioProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, numPresets) ? presets[i].name : "";
}

void TerminatorFilterAudioProcessor::setParam (const juce::String& id, float v)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void TerminatorFilterAudioProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, numPresets)) return;
    currentProgram = i;
    const auto& p = presets[i];
    setParam ("cutoff", p.cutoff);  setParam ("res", p.res);     setParam ("drive", p.drive);
    setParam ("type",   (float) p.type);
    setParam ("fx",     p.fx);      setParam ("morph", p.morph); setParam ("rate", p.rate);
    setParam ("depth",  p.depth);   setParam ("width", p.width);
}

void TerminatorFilterAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void TerminatorFilterAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* TerminatorFilterAudioProcessor::createEditor()
{
    return new TerminatorFilterAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TerminatorFilterAudioProcessor();
}

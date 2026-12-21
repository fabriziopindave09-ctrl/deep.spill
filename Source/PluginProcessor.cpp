#include "PluginProcessor.h"
#include "PluginEditor.h"

DeepSpillProcessor::DeepSpillProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    spillParam = apvts.getRawParameterValue ("spill");
}

juce::AudioProcessorValueTreeState::ParameterLayout DeepSpillProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "spill", 1 }, "Spill",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f));
    return layout;
}

bool DeepSpillProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == l.getMainInputChannelSet();
}

void DeepSpillProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const int maxDelay = (int) (sr * 0.05) + 8;
    for (auto& b : delayBuf)
        b.assign ((size_t) maxDelay, 0.0f);
    writePos = 0;
    lfoPhase1 = lfoPhase2 = 0.0;

    juce::dsp::ProcessSpec spec { sr, (juce::uint32) samplesPerBlock, 2 };
    for (auto* f : { &lp1, &lp2 })
    {
        f->prepare (spec);
        f->setType (juce::dsp::StateVariableTPTFilterType::lowpass);
        f->setResonance (0.8f);
        f->setCutoffFrequency (20000.0f);
        f->reset();
    }

    spillSm.reset (sr, 0.06);
    spillSm.setCurrentAndTargetValue (spillParam->load());
}

void DeepSpillProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    const int size = (int) delayBuf[0].size();

    for (int i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, numSamples);

    spillSm.setTargetValue (spillParam->load());
    const float nyquistCap = (float) (sr * 0.45);

    for (int n = 0; n < numSamples; ++n)
    {
        const float s = spillSm.getNextValue() * 0.01f; // 0..1

        if ((n & 31) == 0)
        {
            // 20 kHz -> ~380 Hz, curved so the first half of the knob is subtle
            const float cutoff = juce::jmin (nyquistCap,
                                             20000.0f * std::pow (380.0f / 20000.0f, std::pow (s, 0.65f)));
            lp1.setCutoffFrequency (cutoff);
            lp2.setCutoffFrequency (cutoff);
        }

        lfoPhase1 += 0.35 / sr;  if (lfoPhase1 >= 1.0) lfoPhase1 -= 1.0;
        lfoPhase2 += 0.83 / sr;  if (lfoPhase2 >= 1.0) lfoPhase2 -= 1.0;

        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);
            auto& db = delayBuf[ch];

            db[(size_t) writePos] = data[n];

            // slightly different phase per channel for a wide, watery feel
            const double off = ch == 0 ? 0.0 : 0.23;
            const float mod = 0.6f * (float) std::sin (juce::MathConstants<double>::twoPi * (lfoPhase1 + off))
                            + 0.4f * (float) std::sin (juce::MathConstants<double>::twoPi * (lfoPhase2 + off * 1.7));

            float d = s * (float) (sr * 0.004) + s * (float) (sr * 0.003) * mod;
            d = juce::jlimit (0.0f, (float) (size - 4), d);

            float rp = (float) writePos - d;
            if (rp < 0.0f) rp += (float) size;
            const int i0 = (int) rp;
            const int i1 = (i0 + 1) % size;
            const float fr = rp - (float) i0;
            const float wobbled = db[(size_t) i0] * (1.0f - fr) + db[(size_t) i1] * fr;

            float y = lp1.processSample (ch, wobbled);
            y = lp2.processSample (ch, y);
            data[n] = y * (1.0f + 0.35f * s); // small make-up for lost level
        }

        if (++writePos >= size) writePos = 0;
    }
}

juce::AudioProcessorEditor* DeepSpillProcessor::createEditor()
{
    return new DeepSpillEditor (*this);
}

void DeepSpillProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void DeepSpillProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DeepSpillProcessor();
}

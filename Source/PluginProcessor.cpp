#include "PluginProcessor.h"
#include "PluginEditor.h"

DeepSpillProcessor::DeepSpillProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pSpill      = apvts.getRawParameterValue ("spill");
    pMix        = apvts.getRawParameterValue ("mix");
    pChorus     = apvts.getRawParameterValue ("chorus");
    pChorusRate = apvts.getRawParameterValue ("chorusRate");
    pDelayTime  = apvts.getRawParameterValue ("delayTime");
    pFeedback   = apvts.getRawParameterValue ("feedback");
    pDelayMix   = apvts.getRawParameterValue ("delayMix");
    pOutput     = apvts.getRawParameterValue ("output");
    pFilter     = apvts.getRawParameterValue ("filterAmt");
    pWobble     = apvts.getRawParameterValue ("wobbleAmt");
    pReverb     = apvts.getRawParameterValue ("reverb");
    pRevSize    = apvts.getRawParameterValue ("reverbSize");
    pTrigger    = apvts.getRawParameterValue ("trigger");
}

juce::AudioProcessorValueTreeState::ParameterLayout DeepSpillProcessor::createLayout()
{
    using F = juce::AudioParameterFloat;
    using R = juce::NormalisableRange<float>;
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<F> (juce::ParameterID { "spill", 1 },      "Spill",        R (0.0f, 100.0f, 0.1f), 0.0f));
    l.add (std::make_unique<F> (juce::ParameterID { "mix", 1 },        "Dry/Wet",      R (0.0f, 100.0f, 1.0f), 100.0f));
    l.add (std::make_unique<F> (juce::ParameterID { "chorus", 1 },     "Chorus",       R (0.0f, 100.0f, 1.0f), 0.0f));
    l.add (std::make_unique<F> (juce::ParameterID { "chorusRate", 1 }, "Chorus Rate",  R (0.1f, 5.0f, 0.01f, 0.5f), 0.8f));
    l.add (std::make_unique<F> (juce::ParameterID { "delayTime", 1 },  "Delay Time",   R (20.0f, 1000.0f, 1.0f, 0.5f), 350.0f));
    l.add (std::make_unique<F> (juce::ParameterID { "feedback", 1 },   "Feedback",     R (0.0f, 90.0f, 1.0f), 35.0f));
    l.add (std::make_unique<F> (juce::ParameterID { "delayMix", 1 },   "Delay Mix",    R (0.0f, 100.0f, 1.0f), 0.0f));
    l.add (std::make_unique<F> (juce::ParameterID { "output", 2 },     "Output",       R (-24.0f, 12.0f, 0.1f), 0.0f));
    l.add (std::make_unique<F> (juce::ParameterID { "filterAmt", 2 },  "Filter Depth", R (0.0f, 100.0f, 1.0f), 100.0f));
    l.add (std::make_unique<F> (juce::ParameterID { "wobbleAmt", 2 },  "Wobble Depth", R (0.0f, 100.0f, 1.0f), 100.0f));
    l.add (std::make_unique<F> (juce::ParameterID { "reverb", 2 },     "Reverb",       R (0.0f, 100.0f, 1.0f), 0.0f));
    l.add (std::make_unique<F> (juce::ParameterID { "reverbSize", 2 }, "Reverb Size",  R (0.0f, 100.0f, 1.0f), 60.0f));
    l.add (std::make_unique<F> (juce::ParameterID { "trigger", 3 },    "Trigger",      R (0.0f, 100.0f, 1.0f), 0.0f));
    return l;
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
    const int shortSize = (int) (sr * 0.05) + 8;
    const int echoSize  = (int) (sr * 1.2) + 8;
    for (int ch = 0; ch < 2; ++ch)
    {
        wobble[ch].prepare (shortSize);
        chorus[ch].prepare (shortSize);
        echo[ch].prepare (echoSize);
        fbLp[ch] = 0.0f;
    }
    lfo1 = lfo2 = chorusPhase = 0.0;

    juce::dsp::ProcessSpec spec { sr, (juce::uint32) samplesPerBlock, 2 };
    for (auto* f : { &lp1, &lp2 })
    {
        f->prepare (spec);
        f->setType (juce::dsp::StateVariableTPTFilterType::lowpass);
        f->setResonance (0.8f);
        f->setCutoffFrequency (20000.0f);
        f->reset();
    }

    auto init = [this] (juce::SmoothedValue<float>& sm, std::atomic<float>* p, double secs)
    {
        sm.reset (sr, secs);
        sm.setCurrentAndTargetValue (p->load());
    };
    init (spillSm, pSpill, 0.06);
    init (mixSm, pMix, 0.05);
    init (chorusSm, pChorus, 0.05);
    init (crateSm, pChorusRate, 0.1);
    init (dtimeSm, pDelayTime, 0.15);
    init (fbSm, pFeedback, 0.05);
    init (dmixSm, pDelayMix, 0.05);
    init (filterSm, pFilter, 0.05);
    init (wobbleSm, pWobble, 0.05);
    outSm.reset (sr, 0.05);
    outSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));

    // fijar los valores antes del sample rate evita un fundido desde los de fabrica
    juce::Reverb::Parameters rp0;
    const float rv0 = pReverb->load() * 0.01f;
    rp0.roomSize = 0.3f + 0.68f * pRevSize->load() * 0.01f;
    rp0.damping  = 0.55f;
    rp0.width    = 1.0f;
    rp0.dryLevel = 0.5f * (1.0f - 0.4f * rv0);
    rp0.wetLevel = 0.35f * rv0;
    reverb.setParameters (rp0);
    reverb.setSampleRate (sr);
    trigSm.reset (sr, 0.05);
    trigSm.setCurrentAndTargetValue (hardOn.load() ? pTrigger->load() : 0.0f);
    compEnv = 0.0f;
    reverb.reset();
}

void DeepSpillProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();

    for (int i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, numSamples);

    spillSm.setTargetValue (pSpill->load());
    mixSm.setTargetValue (pMix->load());
    chorusSm.setTargetValue (pChorus->load());
    crateSm.setTargetValue (pChorusRate->load());
    dtimeSm.setTargetValue (pDelayTime->load());
    fbSm.setTargetValue (pFeedback->load());
    dmixSm.setTargetValue (pDelayMix->load());

    outSm.setTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));
    filterSm.setTargetValue (pFilter->load());
    wobbleSm.setTargetValue (pWobble->load());

    // el reverb escala dry x2 y wet x3 por dentro: en 0 % queda transparente
    const float rv = pReverb->load() * 0.01f;
    juce::Reverb::Parameters rp;
    rp.roomSize = 0.3f + 0.68f * pRevSize->load() * 0.01f;
    rp.damping  = 0.55f;
    rp.width    = 1.0f;
    rp.dryLevel = 0.5f * (1.0f - 0.4f * rv);
    rp.wetLevel = 0.35f * rv;
    reverb.setParameters (rp);

    trigSm.setTargetValue (hardOn.load() ? pTrigger->load() : 0.0f);
    const float attack  = 1.0f - std::exp (-1.0f / (0.004f * (float) sr));
    const float release = 1.0f - std::exp (-1.0f / (0.090f * (float) sr));

    const float nyquistCap = (float) (sr * 0.45);
    const double twoPi = juce::MathConstants<double>::twoPi;
    float peak = 0.0f;

    for (int n = 0; n < numSamples; ++n)
    {
        const float s    = spillSm.getNextValue() * 0.01f;
        const float mixV = mixSm.getNextValue() * 0.01f;
        const float cM   = chorusSm.getNextValue() * 0.01f;
        const float cR   = crateSm.getNextValue();
        const float dT   = dtimeSm.getNextValue() * 0.001f * (float) sr;
        const float fb   = fbSm.getNextValue() * 0.01f;
        const float dM   = dmixSm.getNextValue() * 0.01f;

        const float fD = filterSm.getNextValue() * 0.01f;
        const float wD = wobbleSm.getNextValue() * 0.01f;
        const float gain = outSm.getNextValue();
        float dry[2] { 0.0f, 0.0f }, wet[2] { 0.0f, 0.0f };

        if ((n & 31) == 0)
        {
            const float cutoff = juce::jmin (nyquistCap,
                                             20000.0f * std::pow (380.0f / 20000.0f, std::pow (s, 0.65f) * fD));
            lp1.setCutoffFrequency (cutoff);
            lp2.setCutoffFrequency (cutoff);
        }

        lfo1 += 0.35 / sr;  if (lfo1 >= 1.0) lfo1 -= 1.0;
        lfo2 += 0.83 / sr;  if (lfo2 >= 1.0) lfo2 -= 1.0;
        chorusPhase += (double) cR / sr;  if (chorusPhase >= 1.0) chorusPhase -= 1.0;

        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);
            const float in = data[n];

            // ---- underwater: wobble + low-pass ----
            wobble[ch].write (in);
            const double off = ch == 0 ? 0.0 : 0.23;
            const float mod = 0.6f * (float) std::sin (twoPi * (lfo1 + off))
                            + 0.4f * (float) std::sin (twoPi * (lfo2 + off * 1.7));
            const float d = wD * (s * (float) (sr * 0.004) + s * (float) (sr * 0.003) * mod);
            float y = lp1.processSample (ch, wobble[ch].read (d));
            y = lp2.processSample (ch, y);
            y *= 1.0f + 0.35f * s;

            // ---- chorus (two voices) ----
            chorus[ch].write (y);
            const double co = ch == 0 ? 0.0 : 0.25;
            const float d1 = (float) sr * (0.012f + 0.004f * (float) std::sin (twoPi * (chorusPhase + co)));
            const float d2 = (float) sr * (0.018f + 0.005f * (float) std::sin (twoPi * (chorusPhase * 0.73 + co + 0.5)));
            const float cw = 0.5f * (chorus[ch].read (d1) + chorus[ch].read (d2));
            y = y * (1.0f - 0.4f * cM) + cw * cM * 0.9f;

            // ---- delay (darkening feedback) ----
            const float echoSig = echo[ch].read (dT);
            fbLp[ch] += 0.4f * (echoSig - fbLp[ch]);
            echo[ch].write (y + fbLp[ch] * fb);
            y += echoSig * dM;

            dry[ch] = in;
            wet[ch] = y;
        }

        if (numCh == 2) reverb.processStereo (&wet[0], &wet[1], 1);
        else            reverb.processMono (&wet[0], 1);

        float mixed[2] { 0.0f, 0.0f };
        float detector = 0.0f;
        for (int ch = 0; ch < numCh; ++ch)
        {
            mixed[ch] = dry[ch] * (1.0f - mixV) + wet[ch] * mixV;
            detector = juce::jmax (detector, std::abs (mixed[ch]));
        }

        // TRIGGER: compresor (estereo enlazado) + saturacion suave, con ganancia compensada
        const float tr = trigSm.getNextValue() * 0.01f;
        compEnv += (detector > compEnv ? attack : release) * (detector - compEnv);
        if (tr > 0.0f)
        {
            constexpr float thresh = 0.125f; // -18 dB
            const float ratio = 1.0f + 3.0f * tr;
            const float comp = compEnv > thresh ? std::pow (compEnv / thresh, 1.0f / ratio - 1.0f) : 1.0f;
            const float makeup = juce::Decibels::decibelsToGain (7.0f * tr);
            const float drive = 1.0f + 2.0f * tr;

            for (int ch = 0; ch < numCh; ++ch)
            {
                const float squashed = std::tanh (mixed[ch] * comp * makeup * drive) / drive;
                mixed[ch] += tr * (squashed - mixed[ch]);
            }
        }

        for (int ch = 0; ch < numCh; ++ch)
        {
            const float out = mixed[ch] * gain;
            buffer.getWritePointer (ch)[n] = out;
            peak = juce::jmax (peak, std::abs (out));
        }

        for (int ch = 0; ch < 2; ++ch)
        {
            wobble[ch].advance();
            chorus[ch].advance();
            echo[ch].advance();
        }
    }

    level.store (juce::jmax (juce::jmin (peak, 1.0f), level.load() * 0.85f));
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
            {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            hardOn = (int) apvts.state.getProperty ("theme", 0) == 3;
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DeepSpillProcessor();
}

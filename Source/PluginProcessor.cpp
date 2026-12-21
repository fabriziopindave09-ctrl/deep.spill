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

namespace
{
    struct Preset { const char* name; float v[13]; int theme; }; // theme -1 = no cambiar
    //                        spill mix chor rate  dly  fb  dmix filt wob  rev size  out  trig
    const Preset presets[10] = {
        { "Init",            {  0, 100,  0, 0.8f, 300,  0,  0, 100, 100,  0, 60,    0,  0 }, -1 },
        { "Voz sumergida",   { 55, 100, 10, 0.6f, 250, 20, 10, 100,  45, 20, 60,    0,  0 }, -1 },
        { "Fondo del mar",   { 85, 100, 20, 0.3f, 480, 45, 25, 100,  70, 55, 90,   -2,  0 }, -1 },
        { "Lo-fi casete",    { 30, 100, 25, 1.2f, 120, 15,  8,  60, 100,  8, 35,    0,  0 }, -1 },
        { "Intro de drop",   { 70, 100,  0, 0.8f, 375, 35, 20, 100,  15, 30, 70,    0,  0 }, -1 },
        { "Chorus ancho",    {  0, 100, 70, 0.9f, 300,  0,  0, 100, 100, 15, 50,   -1,  0 }, -1 },
        { "Eco de cueva",    { 25, 100,  0, 0.5f, 520, 55, 40,  70,  30, 45, 85,   -3,  0 }, -1 },
        { "Sueno violeta",   { 45,  85, 55, 0.4f, 420, 40, 28,  80,  60, 50, 80,   -2,  0 }, -1 },
        { "Radio ahogada",   { 92, 100,  0, 2.0f,  90, 10, 10, 100,  25,  0, 30,    1,  0 }, -1 },
        { "Toxico (HARD)",   { 40, 100, 15, 1.5f, 200, 25, 15,  60,  50, 10, 45,   -4, 70 },  3 },
    };
    const char* presetIds[13] = { "spill", "mix", "chorus", "chorusRate", "delayTime", "feedback", "delayMix",
                                  "filterAmt", "wobbleAmt", "reverb", "reverbSize", "output", "trigger" };
}

juce::StringArray DeepSpillProcessor::presetNames()
{
    juce::StringArray names;
    for (auto& p : presets) names.add (p.name);
    return names;
}

void DeepSpillProcessor::applyPreset (int index)
{
    if (index < 0 || index >= 10) return;
    const auto& pr = presets[index];
    for (int i = 0; i < 13; ++i)
        if (auto* p = apvts.getParameter (presetIds[i]))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (pr.v[i]));
            p->endChangeGesture();
        }
    if (pr.theme >= 0)
    {
        apvts.state.setProperty ("theme", pr.theme, nullptr);
        hardOn = pr.theme == 3;
        antiOn = pr.theme == 4;
    }
    apvts.state.setProperty ("preset", index, nullptr);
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
    trigSm.setCurrentAndTargetValue ((hardOn.load() || antiOn.load()) ? pTrigger->load() : 0.0f);
    compEnv = 0.0f;
    boostSm.reset (sr, 0.05);
    boostSm.setCurrentAndTargetValue (antiOn.load() ? 1.0f : 0.0f);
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

    trigSm.setTargetValue ((hardOn.load() || antiOn.load()) ? pTrigger->load() : 0.0f);
    boostSm.setTargetValue (antiOn.load() ? 1.0f : 0.0f); // sin salto al cambiar de tema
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
            const float in = std::isfinite (data[n]) ? data[n] : 0.0f; // un NaN no traba los filtros

            // ---- underwater: wobble + low-pass ----
            wobble[ch].write (in);
            const double off = ch == 0 ? 0.0 : 0.23;
            const float mod = 0.6f * (float) std::sin (twoPi * (lfo1 + off))
                            + 0.4f * (float) std::sin (twoPi * (lfo2 + off * 1.7));
            const float d = wD * (s * (float) (sr * 0.004) + s * (float) (sr * 0.003) * mod);
            const float src = wobble[ch].read (d);
            float y = lp2.processSample (ch, lp1.processSample (ch, src));
            y = src + juce::jmin (1.0f, s * fD * 25.0f) * (y - src); // en 0 % queda limpio de verdad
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
        const float anti = boostSm.getNextValue();
        compEnv += (detector > compEnv ? attack : release) * (detector - compEnv);
        if (tr > 0.0f)
        {
            constexpr float thresh = 0.125f; // -18 dB
            const float ratio = 1.0f + 3.0f * tr;
            const float comp = compEnv > thresh ? std::pow (compEnv / thresh, 1.0f / ratio - 1.0f) : 1.0f;
            const float boost = 1.0f + tr * anti; // hasta 2x mas que HARD
            const float makeup = juce::Decibels::decibelsToGain (7.0f * tr) * boost;
            const float drive = 1.0f + 2.0f * tr;

            for (int ch = 0; ch < numCh; ++ch)
            {
                const float squashed = std::tanh (mixed[ch] * comp * makeup * drive) / drive;
                mixed[ch] += tr * (squashed - mixed[ch]);
            }
        }

        for (int ch = 0; ch < numCh; ++ch)
        {
            const float out = juce::jlimit (-4.0f, 4.0f, mixed[ch] * gain); // tope de seguridad: +12 dBFS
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
            const int theme = (int) apvts.state.getProperty ("theme", 0);
            hardOn = theme == 3;
            antiOn = theme == 4; // sin esto TRIGGER no sonaba hasta abrir la ventana
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DeepSpillProcessor();
}

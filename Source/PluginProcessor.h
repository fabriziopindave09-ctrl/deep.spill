#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

// Simple circular delay line with linear interpolation.
struct DelayLine
{
    std::vector<float> buf;
    int pos = 0;

    void prepare (int size) { buf.assign ((size_t) size, 0.0f); pos = 0; }
    int size() const { return (int) buf.size(); }
    void write (float x) { buf[(size_t) pos] = x; }
    void advance() { if (++pos >= (int) buf.size()) pos = 0; }

    float read (float d) const
    {
        const int n = (int) buf.size();
        d = juce::jlimit (0.0f, (float) (n - 4), d);
        float rp = (float) pos - d;
        if (rp < 0.0f) rp += (float) n;
        const int i0 = (int) rp % n; // rp puede redondear a n
        const int i1 = (i0 + 1) % n;
        const float fr = rp - (float) i0;
        return buf[(size_t) i0] * (1.0f - fr) + buf[(size_t) i1] * fr;
    }
};

class DeepSpillProcessor : public juce::AudioProcessor
{
public:
    DeepSpillProcessor();
    ~DeepSpillProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Deep Spill"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    static juce::StringArray presetNames();
    void applyPreset (int index);

    // smoothed output level (0..1) read by the editor so the liquid reacts to the audio
    std::atomic<float> level { 0.0f };
    std::atomic<bool> antiOn { false };
    std::atomic<bool> hardOn { false }; // TRIGGER solo actua con el tema HARD

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    double sr = 44100.0;
    std::atomic<float>* pSpill = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pChorus = nullptr;
    std::atomic<float>* pChorusRate = nullptr;
    std::atomic<float>* pDelayTime = nullptr;
    std::atomic<float>* pFeedback = nullptr;
    std::atomic<float>* pDelayMix = nullptr;

    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pFilter = nullptr;
    std::atomic<float>* pWobble = nullptr;
    std::atomic<float>* pReverb = nullptr;
    std::atomic<float>* pRevSize = nullptr;
    juce::SmoothedValue<float> outSm, filterSm, wobbleSm;
    juce::Reverb reverb;
    std::atomic<float>* pTrigger = nullptr;
    juce::SmoothedValue<float> trigSm, boostSm, revSm, roomSm;
    float compEnv = 0.0f;

    juce::SmoothedValue<float> spillSm, mixSm, chorusSm, crateSm, dtimeSm, fbSm, dmixSm;

    DelayLine wobble[2], chorus[2], echo[2];
    float fbLp[2] { 0.0f, 0.0f };
    double lfo1 = 0.0, lfo2 = 0.0, chorusPhase = 0.0;

    juce::dsp::StateVariableTPTFilter<float> lp1, lp2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeepSpillProcessor)
};

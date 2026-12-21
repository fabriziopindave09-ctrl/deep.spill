#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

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
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    double sr = 44100.0;
    std::atomic<float>* spillParam = nullptr;
    juce::SmoothedValue<float> spillSm;

    // wobble (modulated delay)
    std::vector<float> delayBuf[2];
    int writePos = 0;
    double lfoPhase1 = 0.0, lfoPhase2 = 0.0;

    // two cascaded low-pass filters (24 dB/oct)
    juce::dsp::StateVariableTPTFilter<float> lp1, lp2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeepSpillProcessor)
};

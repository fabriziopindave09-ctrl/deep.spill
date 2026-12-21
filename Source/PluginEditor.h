#pragma once
#include "PluginProcessor.h"

class KnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h,
                           float pos, float startAngle, float endAngle, juce::Slider&) override;
};

class DeepSpillEditor : public juce::AudioProcessorEditor,
                        private juce::Timer
{
public:
    explicit DeepSpillEditor (DeepSpillProcessor&);
    ~DeepSpillEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawScene (juce::Graphics&);

    DeepSpillProcessor& proc;
    KnobLookAndFeel lnf;
    juce::Slider knob;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;

    // animation state
    float shownSpill = 0.0f;   // 0..100, smoothed
    float slosh = 0.0f, sloshVel = 0.0f;
    float time = 0.0f;

    static constexpr int W = 560, H = 440;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeepSpillEditor)
};

#pragma once
#include "PluginProcessor.h"
#include <array>

class KnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    // colores del tema activo
    juce::Colour accent { 0xff8b3dff }, accentL { 0xffc197ff }, accentD { 0xff4a14a8 }, track { 0xff24103f };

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
    void mouseDown (const juce::MouseEvent&) override;

    enum Theme { ogTheme = 0, doubleCup = 1, darkMode = 2, hardMode = 3, antiMatter = 4 };
    void setTheme (int newTheme);

private:
    struct Knob
    {
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
        juce::String label;
        bool big = false;
        float cx = 0.0f, cy = 0.0f;
    };

    struct Brick
    {
        juce::Rectangle<float> home;
        int shade = 0;
        float thr = 0.0f;                 // nivel de spill (0..1) al que se suelta
        juce::Point<float> offset, vel;   // double cup: caida
        float rot = 0.0f, spin = 0.0f;
        float q = 0.0f;                   // dark mode: cuanto lo trago el agujero
        bool falling = false;
    };

    void buildWall();
    void drawHardWall (juce::Graphics&, juce::Point<float> origin);
    void drawNuke (juce::Graphics&, juce::Point<float> origin);
    void updateBricks (float spill01, float dt);
    void drawLegoWall (juce::Graphics&);
    float brickWave (juce::Point<float>) const;
    void brickFx (juce::Graphics&, juce::Rectangle<float>);
    void drawVoidWall (juce::Graphics&, juce::Point<float> hole);

    struct Particle { juce::Point<float> p, v; float life = 0, size = 3; };
    struct Ripple   { juce::Point<float> p; float age = 0; };

    void timerCallback() override;
    void drawScene (juce::Graphics&);

    DeepSpillProcessor& proc;
    KnobLookAndFeel lnf;
    std::array<Knob, 13> knobs; // 12 = TRIGGER (solo HARD); // 0 = spill, 1..6 primera fila, 7..11 segunda

    // animation state
    float shownSpill = 0.0f;       // smoothed spill (volume, puddle)
    float tiltS = 0.0f, tiltV = 0.0f; // spring-driven cup tilt (slight overshoot)
    float slosh = 0.0f, sloshVel = 0.0f;
    float shownLevel = 0.0f;       // audio level
    float puddleAmt = 0.0f, wallAmt = 0.0f; // persist and dry slowly
    float time = 0.0f;

    std::vector<Particle> parts;
    std::vector<Ripple> ripples;
    juce::Point<float> landing;
    float flow = 0.0f, spawnAcc = 0.0f, rippleAcc = 0.0f;
    juce::Random rng;
    std::vector<Brick> bricks;
    int theme = ogTheme;
    struct Dust { juce::Point<float> p; float age = 0.0f; };
    std::vector<Dust> dust;
    float shake = 0.0f, lastTarget = 0.0f;
    float pillX = 176.0f, pillW = 40.0f; // selector de tema que se desliza
    float themeFade = 0.0f;
    juce::Point<float> jolt; // sacudida de toda la interfaz en la explosion
    float blast = -1.0f; // segundos desde la explosion (HARD); -1 = no exploto // fundido al cambiar de tema

    static constexpr int W = 960, H = 540; // lienzo logico 16:9
    float uiScale() const { return (float) getWidth() / (float) W; }
    float intro = 0.0f;
    float banner = 0.0f, clip = 0.0f;
    int shownPreset = -1;
    juce::ComboBox presetBox;
    bool sizeReady = false;
    float peakHold = 0.0f;
    std::array<float, 5> hover {};
    float touch = 0.0f; // cuanto lleva la antimateria tocando el piso
    std::array<float, 96> hist {};           // ultimos niveles, para la onda
    float slowLevel = 0.0f, beat = 0.0f, beatWait = 0.0f;
    struct Wave { float age = 0.0f; };
    std::vector<Wave> waves;                 // ondas expansivas en cada golpe

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeepSpillEditor)
};

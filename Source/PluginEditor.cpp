#include "PluginEditor.h"
#include <cmath>
#include <algorithm>

using juce::Colour;
using juce::Point;
namespace Colours = juce::Colours;

namespace
{
    const Colour ink      (0xff14202b);
    const Colour wallA    (0xffb04a32);
    const Colour wallB    (0xff93402c);
    const Colour wallC    (0xffc25c3e);
    const Colour mortar   (0xff6b5a52);
    const Colour floorC   (0xffcfd9d8);
    const Colour floorD   (0xffa9b8b8);

    struct Palette { Colour liquid, light, dark, panel, line, knobDark, track; };

    Palette paletteFor (int theme)
    {
        if (theme == 4)   // antimatter
            return { Colour (0xffff2bd6), Colour (0xffbdf8ff), Colour (0xff2a0060),
                     Colour (0xff08040f), Colour (0xff35145a), Colour (0xff5a0c8c), Colour (0xff1c0b30) };
        if (theme == 3)   // hard: verde fluorescente
            return { Colour (0xff39ff14), Colour (0xffc6ffb0), Colour (0xff0d8f00),
                     Colour (0xff071207), Colour (0xff1c4418), Colour (0xff147a08), Colour (0xff102b0c) };
        if (theme == 1)   // double cup: violeta vibrante
            return { Colour (0xffb414ff), Colour (0xffee9bff), Colour (0xff6a00c9),
                     Colour (0xff21083a), Colour (0xff561a86), Colour (0xff5b00b0), Colour (0xff2c0a4a) };
        if (theme == 2)   // dark mode: espacio
            return { Colour (0xff232a63), Colour (0xffb9c6ff), Colour (0xff05060f),
                     Colour (0xff07080f), Colour (0xff1d2140), Colour (0xff0b0e24), Colour (0xff171a33) };
        return { Colour (0xff8b3dff), Colour (0xffc197ff), Colour (0xff5418b5),
                 Colour (0xff1a0d2e), Colour (0xff3a2060), Colour (0xff4a14a8), Colour (0xff24103f) };
    }

    const char* themeNames[5] = { "OG", "DOUBLE CUP", "DARK MODE", "HARD", "ANTIMATTER" };

    juce::Rectangle<float> themeButton (int i)
    {
        const float x[5] = { 176.0f, 222.0f, 320.0f, 416.0f, 472.0f };
        const float w[5] = { 40.0f, 92.0f, 90.0f, 50.0f, 92.0f };
        return { x[i], 11.0f, w[i], 22.0f };
    }

    // ojo de pez + remolino alrededor del agujero negro
    Point<float> lens (Point<float> p, Point<float> hole, float power, float time)
    {
        const auto d = p - hole;
        const float r = d.getDistanceFromOrigin();
        if (r < 1.0f || power <= 0.0f) return p;
        const float bulge = std::exp (-std::pow ((r - 85.0f) / 75.0f, 2.0f));
        const float nr = r + power * (55.0f * bulge + 3.0f * std::sin (r * 0.09f - time * 7.0f));
        const float a = std::atan2 (d.y, d.x) + power * 1.1f * std::exp (-r / 120.0f);
        return { hole.x + std::cos (a) * nr, hole.y + std::sin (a) * nr };
    }

    // textura de jarabe: vetas que se arremolinan, brillos y burbujas
    void drawSyrup (juce::Graphics& g, juce::Rectangle<float> a, float time)
    {
        const auto c = a.getCentre();
        juce::ColourGradient grad (Colour (0xffe05cff), c.x - a.getWidth() * 0.2f, c.y - a.getHeight() * 0.3f,
                                   Colour (0xff4b0096), c.x + a.getWidth() * 0.5f, c.y + a.getHeight() * 0.5f, true);
        grad.addColour (0.5, Colour (0xffa60cf0));
        g.setGradientFill (grad);
        g.fillRect (a);

        const Colour veins[3] = { Colour (0xffff8af0), Colour (0xff5a00b8), Colour (0xffd23bff) };
        for (int i = 0; i < 9; ++i)
        {
            const float y = a.getY() + a.getHeight() * ((float) i + 0.5f) / 9.0f;
            juce::Path vein;
            vein.startNewSubPath (a.getX(), y);
            for (int k = 1; k <= 24; ++k)
            {
                const float u = (float) k / 24.0f;
                vein.lineTo (a.getX() + a.getWidth() * u,
                             y + std::sin (u * 9.0f + time * 1.7f + (float) i * 2.1f) * a.getHeight() * 0.09f
                               + std::sin (u * 23.0f - time * 2.6f + (float) i) * a.getHeight() * 0.035f);
            }
            g.setColour (veins[i % 3].withAlpha (0.55f));
            g.strokePath (vein, juce::PathStrokeType (juce::jmax (1.0f, a.getHeight() * (i % 3 == 0 ? 0.035f : 0.07f)),
                                                      juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        for (int i = 0; i < 16; ++i)
        {
            const float x = a.getX() + std::fmod ((float) i * 0.618f + time * 0.03f, 1.0f) * a.getWidth();
            const float y = a.getY() + std::fmod ((float) i * 0.755f, 1.0f) * a.getHeight();
            const float r = 1.0f + (float) (i % 3) + std::sin (time * 3.0f + (float) i) * 0.6f;
            g.setColour (Colours::white.withAlpha (0.40f));
            g.drawEllipse (x - r, y - r, r * 2, r * 2, 1.0f);
            g.setColour (Colours::white.withAlpha (0.85f));
            g.fillEllipse (x - r * 0.5f, y - r * 0.6f, r * 0.6f, r * 0.6f);
        }
    }

    void drawStars (juce::Graphics& g, juce::Rectangle<float> a, int count, float time)
    {
        for (int i = 0; i < count; ++i)
        {
            const float x = a.getX() + std::fmod ((float) i * 0.6180339f, 1.0f) * a.getWidth();
            const float y = a.getY() + std::fmod ((float) i * 0.7548777f + 0.31f, 1.0f) * a.getHeight();
            const float tw = 0.55f + 0.45f * std::sin (time * (1.5f + (float) (i % 5) * 0.6f) + (float) i);
            const float r = (i % 9 == 0) ? 1.9f : 1.0f;
            g.setColour (Colours::white.withAlpha (juce::jlimit (0.0f, 1.0f, tw)));
            g.fillEllipse (x - r, y - r, r * 2, r * 2);
        }
    }

    void drawBlackHole (juce::Graphics& g, Point<float> c, float r, float time)
    {
        const float pi = juce::MathConstants<float>::pi;
        for (int i = 6; i >= 1; --i) // resplandor
        {
            g.setColour (Colour (0xff7d6bff).withAlpha (0.05f));
            const float rr = r * (1.0f + (float) i * 0.45f);
            g.fillEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2);
        }
        for (int side = -1; side <= 1; side += 2) // chorros polares
        {
            juce::Path jet;
            const float len = r * (4.2f + 0.5f * std::sin (time * 6.0f + (float) side));
            jet.addTriangle (c.x - r * 0.22f, c.y, c.x + r * 0.22f, c.y, c.x + (float) side * r * 0.9f, c.y + (float) side * len);
            g.setGradientFill (juce::ColourGradient (Colour (0xffbfd0ff).withAlpha (0.7f), c.x, c.y,
                                                     Colour (0x00bfd0ff), c.x, c.y + (float) side * len, false));
            g.fillPath (jet);
        }
        // disco de acrecion: la mitad de atras antes del horizonte, la de adelante despues
        auto disk = [&] (bool front)
        {
            for (int i = 0; i < 16; ++i)
            {
                const float u = (float) i / 15.0f;
                const float rx = r * (1.35f + u * 2.1f);
                const float a = std::fmod (time * (3.2f - u * 2.2f) + (float) i * 2.4f, pi);
                const float from = (front ? pi * 0.5f : -pi * 0.5f) + a * 0.35f;
                juce::Path arc;
                arc.addCentredArc (c.x, c.y, rx, rx * 0.24f, -0.18f, from, from + pi * 0.65f, true);
                g.setColour (Colour (0xfffff1d0).interpolatedWith (Colour (0xffff7a3c), juce::jmin (1.0f, u * 1.8f))
                                 .interpolatedWith (Colour (0xff6d4bff), juce::jmax (0.0f, u - 0.5f) * 2.0f)
                                 .withAlpha (0.95f - u * 0.55f));
                g.strokePath (arc, juce::PathStrokeType (3.2f - u * 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        };
        disk (false);
        juce::Path halo; // luz curvada por encima del horizonte
        halo.addCentredArc (c.x, c.y, r * 1.4f, r * 1.4f, 0.0f, -pi * 0.55f, pi * 0.55f, true);
        g.setColour (Colour (0xffffc98a).withAlpha (0.75f));
        g.strokePath (halo, juce::PathStrokeType (r * 0.22f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (Colours::black);
        g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        g.setColour (Colour (0xfffff4dc).withAlpha (0.8f + 0.2f * std::sin (time * 8.0f))); // anillo de fotones
        g.drawEllipse (c.x - r * 1.06f, c.y - r * 1.06f, r * 2.12f, r * 2.12f, 1.6f);
        disk (true);
    }

    constexpr float floorY = 292.0f;
    constexpr float panelY = 322.0f;

    using Poly = std::vector<Point<float>>;

    // keep the part of the polygon where (y - k*(x-cx)) >= h  (below the waterline)
    Poly clipBelow (const Poly& in, float h, float k, float cx)
    {
        auto sd = [&] (Point<float> p) { return (p.y - k * (p.x - cx)) - h; };
        Poly out;
        for (size_t i = 0; i < in.size(); ++i)
        {
            auto a = in[i];
            auto b = in[(i + 1) % in.size()];
            const float da = sd (a), db = sd (b);
            if (da >= 0) out.push_back (a);
            if ((da >= 0) != (db >= 0))
            {
                const float t = da / (da - db);
                out.push_back (a + (b - a) * t);
            }
        }
        return out;
    }

    float area (const Poly& p)
    {
        float a = 0;
        for (size_t i = 0; i < p.size(); ++i)
        {
            auto q = p[i], r = p[(i + 1) % p.size()];
            a += q.x * r.y - r.x * q.y;
        }
        return std::abs (a) * 0.5f;
    }

    juce::Path toPath (const Poly& p)
    {
        juce::Path path;
        if (p.size() < 3) return path;
        path.startNewSubPath (p[0]);
        for (size_t i = 1; i < p.size(); ++i) path.lineTo (p[i]);
        path.closeSubPath();
        return path;
    }

    void drawIce (juce::Graphics& g, Point<float> c, float size, float rot)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::rotation (rot, c.x, c.y));
        auto r = juce::Rectangle<float> (size, size).withCentre (c);
        const float d = size * 0.18f, rad = size * 0.2f;
        g.setColour (Colours::black.withAlpha (0.25f));
        g.fillRoundedRectangle (r.translated (d * 2.0f, d * 2.0f), rad);
        g.setColour (Colour (0xff8fc9e8).withAlpha (0.75f)); // cara lateral
        g.fillRoundedRectangle (r.translated (d, d * 0.7f), rad);
        g.setColour (ink);
        g.drawRoundedRectangle (r.translated (d, d * 0.7f), rad, 1.5f);
        g.setGradientFill (juce::ColourGradient (Colours::white.withAlpha (0.95f), r.getX(), r.getY(),
                                                 Colour (0xff9fd8f5).withAlpha (0.65f), r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (ink);
        g.drawRoundedRectangle (r, rad, 2.0f);
        g.setColour (Colours::white);
        g.drawLine (r.getX() + size * 0.18f, r.getY() + size * 0.2f, r.getX() + size * 0.18f, r.getCentreY(), 2.0f);
        g.drawLine (r.getX() + size * 0.3f, r.getY() + size * 0.16f, r.getCentreX(), r.getY() + size * 0.16f, 2.0f);
        g.drawEllipse (c.x + size * 0.08f, c.y + size * 0.1f, size * 0.12f, size * 0.12f, 1.0f);
        g.drawEllipse (c.x - size * 0.08f, c.y + size * 0.24f, size * 0.07f, size * 0.07f, 1.0f);
    }

}

void KnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                        float pos, float startAngle, float endAngle, juce::Slider& sl)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float vis = (float) sl.getProperties().getWithDefault ("vis", pos);
    const float glow = (float) sl.getProperties().getWithDefault ("glow", 0.0f);
    const float ang = startAngle + vis * (endAngle - startAngle);
    const float sw = juce::jmax (4.0f, r * 0.14f);
    const bool active = sl.isMouseOverOrDragging();

    for (int i = 3; i >= 1; --i) // halo en capas
    {
        const float rr = r + (float) i * 1.3f * glow;
        g.setColour (accent.withAlpha (0.09f * glow));
        g.fillEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2);
    }

    g.setColour (accentL.withAlpha (0.25f + 0.4f * glow));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        const juce::Point<float> d (std::sin (a), -std::cos (a));
        g.drawLine ({ c + d * (r + 0.5f), c + d * (r + 3.5f) }, 1.2f);
    }

    for (int i = 3; i >= 1; --i) // sombra suave
    {
        const float sr = r + (float) i * 1.6f;
        g.setColour (juce::Colours::black.withAlpha (0.12f));
        g.fillEllipse (c.x - sr + 2.0f, c.y - sr + 5.0f + glow * 2.0f, sr * 2, sr * 2);
    }

    juce::Path arcTrack;
    arcTrack.addCentredArc (c.x, c.y, r - sw * 0.5f, r - sw * 0.5f, 0, startAngle, endAngle, true);
    g.setColour (this->track);
    g.strokePath (arcTrack, juce::PathStrokeType (sw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path val;
    val.addCentredArc (c.x, c.y, r - sw * 0.5f, r - sw * 0.5f, 0, startAngle, ang, true);
    g.setColour (active ? accentL : accent);
    g.strokePath (val, juce::PathStrokeType (sw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float kr = r - sw * 1.7f;
    g.setGradientFill (juce::ColourGradient (accentL, c.x - kr * 0.4f, c.y - kr * 0.5f,
                                             accentD, c.x + kr * 0.6f, c.y + kr * 0.7f, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (juce::Colours::white.withAlpha (0.22f + 0.2f * glow)); // reflejo de vidrio
    g.fillEllipse (c.x - kr * 0.62f, c.y - kr * 0.78f, kr * 0.85f, kr * 0.42f);
    g.setColour (ink);
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 3.0f);

    juce::Path ptr;
    ptr.startNewSubPath (0, -kr + 4);
    ptr.lineTo (0, -kr * 0.35f);
    g.setColour (ink);
    g.strokePath (ptr, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                  juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

DeepSpillEditor::DeepSpillEditor (DeepSpillProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    struct Def { const char* id; const char* label; const char* suffix; int dec; bool big; float cx; };
    const Def defs[13] = {
        { "spill",      "SPILL",    "",     0, true,  480.0f },
        { "mix",        "DRY/WET",  " %",   0, false,  100.0f },
        { "chorus",     "CHORUS",   " %",   0, false, 215.0f },
        { "chorusRate", "RATE",     " Hz",  2, false, 330.0f },
        { "delayTime",  "DELAY",    " ms",  0, false, 630.0f },
        { "feedback",   "FEEDBACK", " %",   0, false, 745.0f },
        { "delayMix",   "DLY MIX",  " %",   0, false, 860.0f },
        { "filterAmt",  "FILTER",   " %",   0, false,  100.0f },
        { "wobbleAmt",  "WOBBLE",   " %",   0, false, 215.0f },
        { "reverb",     "REVERB",   " %",   0, false, 630.0f },
        { "reverbSize", "SIZE",     " %",   0, false, 745.0f },
        { "output",     "OUTPUT",   " dB",  1, false, 860.0f },
        { "trigger",    "TRIGGER",  " %",   0, false, 480.0f },
    };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.label = defs[i].label;
        k.big = defs[i].big;
        k.cx = defs[i].cx;
        k.cy = k.big ? 376.0f : (i < 7 ? 360.0f : (i == 12 ? 484.0f : 468.0f));

        k.slider.setLookAndFeel (&lnf);
        k.slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        k.slider.setMouseDragSensitivity (220);
        k.slider.setTextValueSuffix (defs[i].suffix);
        k.slider.setNumDecimalPlacesToDisplay (defs[i].dec);
        addAndMakeVisible (k.slider);
        k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, defs[i].id, k.slider);
    }

    presetBox.addItemList (DeepSpillProcessor::presetNames(), 1);
    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.setSelectedId ((int) proc.apvts.state.getProperty ("preset", -1) + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.applyPreset (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    const int savedW = juce::jlimit (W * 3 / 4, W * 2, (int) proc.apvts.state.getProperty ("uiW", W));
    setResizable (true, true);
    setResizeLimits (W * 3 / 4, H * 3 / 4, W * 2, H * 2);
    getConstrainer()->setFixedAspectRatio (16.0 / 9.0);
    setSize (savedW, savedW * H / W);
    sizeReady = true; // recuerda el tamano de la ventana

    shownSpill = tiltS = (float) knobs[0].slider.getValue();
    puddleAmt = wallAmt = shownSpill * 0.01f;
    buildWall();
    setTheme ((int) proc.apvts.state.getProperty ("theme", (int) ogTheme));
    startTimerHz (60);
}

DeepSpillEditor::~DeepSpillEditor()
{
    for (auto& k : knobs)
        k.slider.setLookAndFeel (nullptr);
}

void DeepSpillEditor::resized()
{
    presetBox.setBounds (W - 214, 9, 200, 26);
    if (sizeReady) proc.apvts.state.setProperty ("uiW", getWidth(), nullptr);

    for (auto& k : knobs)
    {
        const int size = k.big ? 104 : (&k == &knobs[12] ? 48 : 64);
        k.slider.setBounds ((int) k.cx - size / 2, (int) k.cy - size / 2, size, size);
    }
}

void DeepSpillEditor::setTheme (int newTheme)
{
    theme = juce::jlimit ((int) ogTheme, (int) antiMatter, newTheme);
    proc.hardOn = theme == hardMode;
    proc.antiOn = theme == antiMatter;
    touch = 0.0f;
    knobs[12].slider.setVisible (theme == hardMode || theme == antiMatter);
    blast = -1.0f;
    proc.apvts.state.setProperty ("theme", theme, nullptr); // se guarda con el proyecto

    const auto pal = paletteFor (theme);
    presetBox.setColour (juce::ComboBox::backgroundColourId, pal.panel);
    presetBox.setColour (juce::ComboBox::outlineColourId, pal.light);
    presetBox.setColour (juce::ComboBox::textColourId, pal.light);
    presetBox.setColour (juce::ComboBox::arrowColourId, pal.light);
    lnf.accent  = theme == darkMode ? Colour (0xff8f9dff) : pal.liquid;
    lnf.accentL = pal.light;
    lnf.accentD = pal.knobDark;
    lnf.track   = pal.track;

    for (auto& b : bricks) { b.offset = {}; b.vel = {}; b.rot = b.spin = b.q = 0.0f; b.falling = false; }
    themeFade = 1.0f;
    repaint();
}

void DeepSpillEditor::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < 5; ++i)
        if (themeButton (i).contains (e.position / uiScale()))
            setTheme (i);
}

void DeepSpillEditor::buildWall()
{
    const float bh = 28.0f, bw = 70.0f;
    int row = 0;
    for (float y = 44.0f; y < floorY; y += bh, ++row)
    {
        const float off = (row % 2) ? -bw * 0.5f : 0.0f;
        for (float x = off; x < W; x += bw)
        {
            Brick b;
            b.home = { x + 2, y + 2, bw - 4, juce::jmin (bh - 4, floorY - y - 2) };
            b.shade = (((int) std::floor (x / bw) * 7 + row * 13) % 3 + 3) % 3;
            bricks.push_back (b);
        }
    }
    const int n = (int) bricks.size();
    for (int i = 0; i < n; ++i)
        bricks[(size_t) i].thr = 0.04f + 0.90f * std::fmod ((float) i * 0.6180339f, 1.0f);
}

void DeepSpillEditor::updateBricks (float s, float dt)
{
    const Point<float> hole ((float) W * 0.5f, 190.0f);

    for (auto& b : bricks)
    {
        if (theme == doubleCup)
        {
            if (! b.falling && s > b.thr)
            {
                b.falling = true;
                b.vel = { (rng.nextFloat() - 0.5f) * 90.0f, -rng.nextFloat() * 70.0f };
                b.spin = (rng.nextFloat() - 0.5f) * 7.0f;
            }
            else if (b.falling && s < b.thr - 0.02f) // al bajar, vuelve a encastrar
            {
                b.falling = false;
                b.vel = {};
                b.spin = 0.0f;
            }

            if (b.falling)
            {
                if (b.home.getY() + b.offset.y < (float) H + 40.0f)
                {
                    b.vel.y += 900.0f * dt;
                    b.offset += b.vel * dt;
                    b.rot += b.spin * dt;

                    // un rebote contra el piso antes de salir de escena
                    if (b.vel.y > 260.0f && b.home.getBottom() + b.offset.y > floorY + 14.0f
                        && b.home.getBottom() + b.offset.y < floorY + 40.0f)
                    {
                        b.vel.y *= -0.38f;
                        if (dust.size() < 60)
                            dust.push_back ({ { b.home.getCentreX() + b.offset.x, floorY + 12.0f }, 0.0f });
                        b.spin *= -1.4f;
                    }
                }
            }
            else
            {
                // si cayo muy abajo, reaparece arriba de su hueco
                if (b.offset.y > 30.0f) b.offset = { 0.0f, -30.0f };
                b.offset *= 0.80f;
                b.rot *= 0.80f;
            }
        }
        else if (theme == darkMode)
        {
            // primero los mas cercanos al agujero; a 100 % no queda ninguno
            const float dist = juce::jmin (1.0f, b.home.getCentre().getDistanceFrom (hole) / 410.0f);
            const float start = 0.03f + 0.67f * dist + 0.06f * b.thr;
            const float goal = juce::jlimit (0.0f, 1.0f, (s - start) / 0.20f);
            b.q += (goal - b.q) * 0.07f;
        }
    }
}

// onda que recorre la pared desde el vaso en cada golpe (0..1)
float DeepSpillEditor::brickWave (Point<float> p) const
{
    const float dist = p.getDistanceFrom ({ (float) W * 0.5f - 40.0f, floorY });
    float v = 0.0f;
    for (auto& w : waves)
    {
        const float x = (dist - w.age * 800.0f) / 40.0f;
        v = juce::jmax (v, std::exp (-x * x) * (1.0f - w.age / 0.7f));
    }
    return juce::jlimit (0.0f, 1.0f, v);
}

// relieve, luz de ecualizador y detalle propio de cada tema
void DeepSpillEditor::brickFx (juce::Graphics& g, juce::Rectangle<float> r)
{
    if (r.getHeight() < 8.0f) return;
    const auto pal = paletteFor (theme);
    const float wave = brickWave (r.getCentre());
    const int column = juce::jlimit (0, 11, (int) (std::abs (r.getCentreX() - (float) W * 0.5f) / 40.0f));
    const float band = hist[hist.size() - 1 - (size_t) column * 4];
    const bool lit = (floorY - r.getCentreY()) < band * 260.0f; // ecualizador sobre la pared
    const float light = juce::jmin (0.75f, wave * 0.7f + (lit ? 0.22f : 0.0f));
    if (light > 0.02f)
    {
        g.setColour (pal.light.withAlpha (light * 0.55f));
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (pal.light.withAlpha (light));
        g.drawRoundedRectangle (r.expanded (wave * 2.0f), 3.0f, 1.0f + wave * 1.5f);
    }
    g.setColour (Colours::white.withAlpha (0.14f));
    g.fillRect (r.getX() + 2.0f, r.getY() + 1.0f, r.getWidth() - 4.0f, 2.0f);
    g.setColour (Colours::black.withAlpha (0.28f));
    g.fillRect (r.getX() + 2.0f, r.getBottom() - 3.0f, r.getWidth() - 4.0f, 3.0f);

    const int k = std::abs ((int) r.getX() * 31 + (int) r.getY() * 17);
    const float x = r.getX() + 14.0f + (float) (k % 34), y = r.getY() + 3.0f;
    if (theme == hardMode && k % 3 == 0) // grietas radiactivas que se encienden con SPILL
    {
        juce::Path crack;
        crack.startNewSubPath (x, y);
        crack.lineTo (x - 5.0f, y + 7.0f);
        crack.lineTo (x + 3.0f, y + 11.0f);
        crack.lineTo (x - 2.0f, r.getBottom() - 2.0f);
        g.setColour (pal.liquid.withAlpha (juce::jmin (1.0f, shownSpill * 0.01f + wave)));
        g.strokePath (crack, juce::PathStrokeType (1.2f + shownLevel * 2.0f));
    }
    else if (theme == antiMatter && k % 4 == 0) // chispa que recorre el borde
    {
        const float u = std::fmod (time * 0.7f + (float) (k % 10) * 0.1f, 1.0f);
        g.setColour (pal.light);
        g.fillEllipse (r.getX() + u * r.getWidth() - 2.0f, r.getY() - 2.0f, 4.0f, 4.0f);
    }
    else if (theme == ogTheme && k % 5 == 0 && wallAmt > 0.15f) // ladrillo mojado
    {
        g.setColour (pal.liquid.withAlpha (juce::jmin (0.8f, wallAmt)));
        g.fillRoundedRectangle (x, r.getY(), 16.0f, 4.0f, 2.0f);
        g.fillRoundedRectangle (x + 5.0f, r.getY(), 4.0f, 6.0f + wallAmt * 12.0f + shownLevel * 6.0f, 2.0f);
    }
}

void DeepSpillEditor::drawLegoWall (juce::Graphics& g)
{
    g.setColour (Colour (0xff160b22));
    g.fillRect (0.0f, 44.0f, (float) W, floorY - 44.0f);

    // primero los que siguen puestos, despues los que caen (por delante)
    for (int pass = 0; pass < 2; ++pass)
        for (auto& b : bricks)
        {
            if (b.falling != (pass == 1)) continue;
            const auto r = b.home + b.offset;
            if (r.getY() > (float) H) continue;

            juce::Graphics::ScopedSaveState save (g);
            g.addTransform (juce::AffineTransform::rotation (b.rot, r.getCentreX(), r.getCentreY()));
            g.setColour (Colours::black.withAlpha (b.falling ? 0.3f : 0.45f));
            g.fillRoundedRectangle (r.translated (b.falling ? 10.0f : 3.0f, b.falling ? 14.0f : 4.0f), 3.0f);
            const auto col = b.shade == 0 ? wallB : (b.shade == 1 ? wallA : wallC);
            for (int i = 0; i < 3; ++i) // los "pernos" tipo lego
            {
                const juce::Rectangle<float> stud (r.getX() + 7.0f + (float) i * 20.0f, r.getY() - 3.0f, 13.0f, 6.0f);
                g.setColour (col.brighter (0.25f));
                g.fillRoundedRectangle (stud, 2.0f);
            }
            g.setColour (col);
            g.fillRoundedRectangle (r, 2.0f);
            g.setColour (Colours::white.withAlpha (0.18f));
            g.fillRect (r.getX() + 2, r.getY() + 2, r.getWidth() - 4, 2.0f);
            g.setColour (ink);
            g.drawRoundedRectangle (r, 2.0f, 1.5f);
            brickFx (g, r);
        }
}

void DeepSpillEditor::drawVoidWall (juce::Graphics& g, Point<float> hole)
{
    g.setColour (Colour (0xff02030a));
    g.fillRect (0.0f, 44.0f, (float) W, floorY - 44.0f);

    for (auto& b : bricks)
    {
        const float q = b.q;
        if (q > 0.985f) continue;

        // trayectoria en espiral hacia el agujero
        const auto d = b.home.getCentre() - hole;
        const float ease = q * q;
        const float ang = ease * 2.6f;
        const float keep = 1.0f - ease;
        const Point<float> c (hole.x + (d.x * std::cos (ang) - d.y * std::sin (ang)) * keep,
                              hole.y + (d.x * std::sin (ang) + d.y * std::cos (ang)) * keep);

        const float wBrick = b.home.getWidth() * (1.0f - q * 0.55f) * (1.0f + std::sin (q * 3.14159f) * 0.5f);
        const float hBrick = b.home.getHeight() * (1.0f - q * 0.85f);
        const float rot = std::atan2 (d.y, d.x) * q;
        const float cr = std::cos (rot), sr = std::sin (rot);
        const float power = juce::jmin (1.0f, shownSpill * 0.02f);

        // contorno subdividido para que el ladrillo se pueda curvar
        juce::Path shape;
        auto add = [&] (float lx, float ly, bool first)
        {
            const Point<float> p (c.x + lx * cr - ly * sr, c.y + lx * sr + ly * cr);
            const auto w = lens (p, hole, power, time);
            if (first) shape.startNewSubPath (w); else shape.lineTo (w);
        };
        constexpr int n = 8;
        for (int i = 0; i <= n; ++i) add (-wBrick * 0.5f + wBrick * (float) i / n, -hBrick * 0.5f, i == 0);
        for (int i = 0; i <= n; ++i) add ( wBrick * 0.5f - wBrick * (float) i / n,  hBrick * 0.5f, false);
        shape.closeSubPath();

        const auto col = b.shade == 0 ? wallB : (b.shade == 1 ? wallA : wallC);
        const auto tint = col.interpolatedWith (Colour (0xff1b1440), juce::jmin (1.0f, q * 1.2f));
        if (q > 0.05f) // estela curva hacia afuera
        {
            juce::Path trail;
            trail.startNewSubPath (lens (c, hole, power, time));
            trail.quadraticTo (lens (c + (c - hole) * (q * 0.3f), hole, power, time),
                               lens (c + (c - hole) * (q * 0.6f), hole, power, time));
            g.setColour (tint.withAlpha (0.30f));
            g.strokePath (trail, juce::PathStrokeType (juce::jmax (1.0f, hBrick * 0.6f)));
        }
        g.setColour (tint);
        g.fillPath (shape);
        const float wave = brickWave (c);
        g.setColour (Colour (0xffb9c6ff).withAlpha (juce::jmin (0.9f, 0.12f + q * 0.6f + wave)));
        g.strokePath (shape, juce::PathStrokeType (0.8f + wave * 2.0f));
    }
}

void DeepSpillEditor::drawHardWall (juce::Graphics& g, Point<float> origin)
{
    g.setColour (Colour (0xff050a05));
    g.fillRect (0.0f, 44.0f, (float) W, floorY - 44.0f);
    const float shockR = blast < 0.0f ? -1.0f : blast * 520.0f;

    for (auto& b : bricks)
    {
        auto r = b.home;
        float alpha = 1.0f;
        const auto d = r.getCentre() - origin;
        const float dist = d.getDistanceFromOrigin();

        if (shockR > dist) // la onda expansiva lo arranca y lo desintegra
        {
            const float u = (shockR - dist) / 220.0f;
            if (u >= 1.0f) continue;
            r += d * (u * 0.55f);
            alpha = 1.0f - u;
        }
        const auto col = b.shade == 0 ? wallB : (b.shade == 1 ? wallA : wallC);
        g.setColour (col.interpolatedWith (Colour (0xffeaffd0), shockR > dist ? alpha : 0.0f).withAlpha (alpha));
        g.fillRoundedRectangle (r, 2.0f);
        if (alpha >= 1.0f) brickFx (g, r);
    }
}

void DeepSpillEditor::drawNuke (juce::Graphics& g, Point<float> o)
{
    const float t = blast;
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (0, 44, W, (int) panelY - 44);

    auto ramp = [t] (float from, float to) { return juce::jlimit (0.0f, 1.0f, (t - from) / (to - from)); };

    // desaparece todo: vaso, charco, piso y lo que quede
    g.setColour (Colour (0xff020502).withAlpha (ramp (0.9f, 2.4f)));
    g.fillRect (0, 44, W, (int) panelY - 44);

    // onda expansiva
    if (t < 1.3f)
    {
        const float r = t * 520.0f;
        g.setColour (Colour (0xffd9ffc4).withAlpha (1.0f - t / 1.3f));
        g.drawEllipse (o.x - r, o.y - r * 0.35f, r * 2, r * 0.7f, 7.0f);
    }

    // cupula de presion
    if (t < 1.6f)
    {
        const float r = 40.0f + t * 330.0f, al = 1.0f - t / 1.6f;
        g.setColour (Colour (0xfffff3d0).withAlpha (al * 0.14f));
        g.fillEllipse (o.x - r, o.y - r, r * 2, r * 2);
        g.setColour (Colours::white.withAlpha (al * 0.55f));
        g.drawEllipse (o.x - r, o.y - r, r * 2, r * 2, 2.0f + al * 6.0f);
    }

    // el hongo: nubes blandas que pasan de blanco a fuego y despues a humo
    const float fade = 1.0f - ramp (3.8f, 5.6f);
    if (fade > 0.0f)
    {
        const float rise = 1.0f - std::pow (1.0f - ramp (0.05f, 2.8f), 3.0f);
        const float capY = o.y - 25.0f - rise * 175.0f - ramp (2.8f, 5.6f) * 22.0f;
        const float grow = 0.25f + rise * 0.75f + ramp (2.8f, 5.6f) * 0.15f;

        auto heat = [] (float x) // 0 = blanco, 1 = humo
        {
            const Colour keys[5] = { Colour (0xfffffbe8), Colour (0xffffd84a), Colour (0xffff7a14),
                                     Colour (0xffa82408), Colour (0xff2e2522) };
            x = juce::jlimit (0.0f, 0.999f, x) * 4.0f;
            const int k = (int) x;
            return keys[k].interpolatedWith (keys[k + 1], x - (float) k);
        };
        const float age = ramp (0.3f, 4.2f);

        auto puff = [&] (float x, float y, float r, float temp, float al)
        {
            const auto col = heat (temp).withAlpha (juce::jlimit (0.0f, 1.0f, al * fade));
            juce::ColourGradient grad (col, x, y - r * 0.15f, col.withAlpha (0.0f), x + r, y, true);
            grad.addColour (0.62, col.withMultipliedAlpha (0.92f));
            g.setGradientFill (grad);
            g.fillEllipse (x - r, y - r, r * 2, r * 2);
        };

        // resplandor
        puff (o.x, capY, 190.0f * grow, 0.45f, 0.35f * (1.0f - age));

        // oleada de polvo a ras del piso
        for (int i = 0; i < 26; ++i)
        {
            const float side = (i % 2) ? 1.0f : -1.0f;
            const float u = std::fmod ((float) i * 0.618f, 1.0f);
            puff (o.x + side * u * (60.0f + ramp (0.0f, 3.0f) * 300.0f), o.y - 4.0f - u * 6.0f,
                  14.0f + (1.0f - u) * 22.0f, 0.45f + u * 0.3f + age * 0.4f, 0.85f);
        }
        // tallo: material que sube girando
        for (int i = 0; i < 34; ++i)
        {
            const float u = std::fmod ((float) i / 34.0f + time * 0.35f, 1.0f);
            const float wdt = (34.0f - std::sin (u * 3.14159f) * 18.0f) * grow;
            puff (o.x + std::sin ((float) i * 2.4f + time * 2.0f) * wdt * 0.45f, o.y + (capY - o.y) * u,
                  wdt, 0.20f + age * 0.65f + (float) (i % 3) * 0.07f, 0.95f);
        }
        // anillo de condensacion
        g.setColour (Colours::white.withAlpha (0.45f * fade * ramp (0.5f, 1.0f) * (1.0f - ramp (2.0f, 3.2f))));
        g.drawEllipse (o.x - 75.0f * grow, o.y + (capY - o.y) * 0.55f - 12.0f, 150.0f * grow, 24.0f, 4.0f);

        // sombrero: toroide que se enrolla hacia afuera y abajo
        for (int i = 0; i < 64; ++i)
        {
            const float around = (float) i * 2.39996f;
            const float roll = (float) i * 0.71f + time * 1.8f * (std::cos (around) >= 0 ? 1.0f : -1.0f);
            const float ring = (58.0f + std::cos (roll) * 30.0f) * grow;
            const float x = o.x + std::cos (around) * ring;
            const float y = capY + std::sin (around) * ring * 0.28f + std::sin (roll) * 26.0f * grow;
            const float temp = 0.12f + age * 0.7f + (std::sin (roll) * 0.5f + 0.5f) * 0.22f;
            puff (x, y, (22.0f + (float) (i % 5) * 3.0f) * grow, temp, 0.92f);
        }
        for (int i = 0; i < 14; ++i) // copa
        {
            const float a = (float) i * 2.39996f;
            puff (o.x + std::cos (a) * (float) i * 4.5f * grow, capY - (28.0f - (float) i) * grow + std::sin (a) * 7.0f,
                  30.0f * grow, age * 0.75f + (float) i * 0.012f, 0.9f);
        }
        // nucleo incandescente
        puff (o.x, capY, 55.0f * grow, 0.02f, 0.9f * (1.0f - ramp (0.4f, 2.4f)));
    }

    // escombros despedidos
    if (t < 2.4f)
        for (int i = 0; i < 46; ++i)
        {
            const float a = -3.14159f * std::fmod ((float) i * 0.6180339f, 1.0f);
            const float v = 140.0f + 340.0f * std::fmod ((float) i * 0.7548777f, 1.0f);
            const float x = o.x + std::cos (a) * v * t;
            const float y = o.y + std::sin (a) * v * t + 210.0f * t * t;
            g.setColour (Colour (0xffffa040).withAlpha (1.0f - t / 2.4f));
            g.drawLine (x, y, x - std::cos (a) * 12.0f, y - std::sin (a) * 12.0f + 6.0f, 2.5f);
        }

    // brasas que quedan flotando
    const float embers = ramp (2.0f, 3.5f);
    for (int i = 0; i < 40; ++i)
    {
        const float x = std::fmod ((float) i * 0.6180339f, 1.0f) * (float) W;
        const float y = panelY - std::fmod ((float) i * 0.7548777f + time * (0.04f + 0.01f * (float) (i % 4)), 1.0f) * 270.0f;
        g.setColour (Colour (0xff8cff6a).withAlpha (embers * (0.3f + 0.3f * std::sin (time * 3.0f + (float) i))));
        g.fillEllipse (x, y, 2.5f, 2.5f);
    }

    // destello inicial
    if (t < 0.6f)
    {
        g.setColour (Colour (0xfff4ffe8).withAlpha (0.92f * (1.0f - t / 0.6f)));
        g.fillRect (0, 44, W, (int) panelY - 44);
    }

    // bola de fuego, humo en hongo y esquirlas
    for (int n = 0; n < 34 && t < 3.0f; ++n) // humo que sube y se abre
    {
        const float seed = std::fmod ((float) n * 0.6180339f, 1.0f);
        const bool cap = n > 11;
        const float rise = juce::jmin (1.0f, t * 0.9f);
        const float x = o.x + (seed - 0.5f) * (cap ? 60.0f + t * 130.0f : 34.0f);
        const float y = o.y - rise * (cap ? 170.0f + std::sin ((float) n) * 24.0f : seed * 150.0f);
        const float rad = 10.0f + seed * 16.0f + t * 12.0f;
        const float al = 0.55f * juce::jlimit (0.0f, 1.0f, 1.5f - t * 0.5f);
        g.setColour (Colour (0xffd8ff9a).interpolatedWith (Colour (0xff1c4418), juce::jmin (1.0f, t * 0.8f + seed * 0.3f)).withAlpha (al));
        g.fillEllipse (x - rad, y - rad, rad * 2, rad * 2);
    }
    for (int n = 0; n < 60 && t < 2.2f; ++n) // esquirlas con gravedad
    {
        const float a = -0.15f - std::fmod ((float) n * 0.6180339f, 1.0f) * 2.85f;
        const float v = 180.0f + (float) ((n * 53) % 100) * 3.6f;
        auto at = [&] (float tt) { return Point<float> (o.x + std::cos (a) * v * tt, o.y + std::sin (a) * v * tt + 260.0f * tt * tt); };
        g.setColour ((n % 3 ? Colour (0xffb6ff8a) : Colours::white).withAlpha (1.0f - t / 2.2f));
        g.drawLine ({ at (juce::jmax (0.0f, t - 0.05f)), at (t) }, 1.5f + (float) (n % 3));
    }
}

void DeepSpillEditor::timerCallback()
{
    constexpr float dt = 1.0f / 60.0f;
    const float target = (float) knobs[0].slider.getValue();

    shownSpill += (target - shownSpill) * 0.22f;

    // spring: the cup tilts with a little overshoot and settles
    const float prevTilt = tiltS;
    tiltV = (tiltV + (target - tiltS) * 0.05f) * 0.78f;
    tiltS = juce::jlimit (0.0f, 100.0f, tiltS + tiltV);
    const float vel = tiltS - prevTilt;

    // liquid slosh, kicked by cup motion
    sloshVel += (-60.0f * slosh - 6.0f * sloshVel) * dt - vel * 0.045f;
    slosh += sloshVel * dt;
    slosh = juce::jlimit (-0.45f, 0.45f, slosh);

    time += dt;

    // temblor de la pared solo al SUBIR spill
    shake = juce::jmin (1.0f, shake * 0.90f + juce::jmax (0.0f, target - lastTarget) * 0.04f);
    lastTarget = target;

    // HARD: explota cuando ya se derramo casi todo; se rearma al bajar SPILL
    if (theme == hardMode)
    {
        if (blast < 0.0f && shownSpill > 92.0f && tiltS > 88.0f) blast = 0.0f;
        else if (blast >= 0.0f) blast += dt;
        if (target < 60.0f) blast = -1.0f;
    }

    if (theme == antiMatter)
    {
        touch = flow > 0.05f ? touch + dt : 0.0f;
        if (blast < 0.0f && touch > 0.25f) blast = 0.0f;
        else if (blast >= 0.0f) blast += dt;
        if (target < 5.0f) blast = -1.0f;
    }

    const auto pill = themeButton (theme);
    pillX += (pill.getX() - pillX) * 0.25f;
    pillW += (pill.getWidth() - pillW) * 0.25f;

    // la explosion sacude todo el plugin, perillas incluidas
    const float quake = (theme == hardMode && blast >= 0.0f) ? std::max (0.0f, 1.0f - blast / 2.8f) : 0.0f;
    jolt = { (rng.nextFloat() - 0.5f) * 22.0f * quake * quake, (rng.nextFloat() - 0.5f) * 18.0f * quake * quake };
    if (theme == antiMatter)
    {
        const float e = (float) knobs[12].slider.getValue() * 0.01f;
        const float boom = blast >= 0.0f ? juce::jmax (0.0f, 1.0f - blast / 2.0f) * 24.0f : 0.0f;
        const float a = e * e * (2.0f + shownLevel * 8.0f) + boom;
        jolt = { (rng.nextFloat() - 0.5f) * a, (rng.nextFloat() - 0.5f) * a };
    }

    // entrada escalonada, brillo suave al pasar el mouse y aguja con inercia
    intro = juce::jmin (2.0f, intro + dt);
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        auto& pr = k.slider.getProperties();
        const float u = juce::jlimit (0.0f, 1.0f, (intro - 0.04f * (float) i) / 0.45f) - 1.0f;
        const float pop = 1.0f + 2.70158f * u * u * u + 1.70158f * u * u; // ease-out con rebote
        const float goal = (float) k.slider.valueToProportionOfLength (k.slider.getValue());
        const float vis = (float) pr.getWithDefault ("vis", 0.0f);
        const float glow = (float) pr.getWithDefault ("glow", 0.0f);
        pr.set ("vis", vis + (goal - vis) * 0.3f);
        // destello al mover la perilla
        pr.set ("kick", juce::jmin (1.0f, (float) pr.getWithDefault ("kick", 0.0f) * 0.9f
                                              + (intro > 1.0f ? std::abs (goal - vis) * 1.5f : 0.0f)));
        pr.set ("glow", glow + ((k.slider.isMouseOverOrDragging() ? 1.0f : 0.0f) - glow) * 0.18f);
        k.slider.setTransform (juce::AffineTransform::scale (pop, pop, k.cx, k.cy)
                                   .translated (jolt.x, jolt.y).scaled (uiScale()));
        k.slider.repaint();
    }

    presetBox.setTransform (juce::AffineTransform::translation (jolt.x, jolt.y).scaled (uiScale()));
    presetBox.setSelectedId ((int) proc.apvts.state.getProperty ("preset", -1) + 1, juce::dontSendNotification);

    for (auto& d : dust) d.age += dt;
    dust.erase (std::remove_if (dust.begin(), dust.end(), [] (const Dust& d) { return d.age > 0.6f; }), dust.end());
    // si el DAW carga un preset con la ventana abierta, seguir su tema
    const int saved = (int) proc.apvts.state.getProperty ("theme", theme);
    if (saved != theme) setTheme (saved);
    themeFade = juce::jmax (0.0f, themeFade - dt * 1.8f);
    updateBricks (target * 0.01f, dt);
    shownLevel += (proc.level.load() - shownLevel) * 0.25f;

    // detector de golpes: el nivel salta por encima de su promedio
    const float raw = proc.level.load();
    beatWait = juce::jmax (0.0f, beatWait - dt);
    beat *= 0.88f;
    if (raw > slowLevel * 1.35f + 0.04f && beatWait <= 0.0f)
    {
        beat = 1.0f;
        beatWait = 0.16f;
        waves.push_back ({});
        sloshVel += (rng.nextBool() ? 0.5f : -0.5f); // el golpe mueve el liquido
    }
    slowLevel += (raw - slowLevel) * 0.06f;
    clip = raw >= 0.99f ? 1.0f : juce::jmax (0.0f, clip - dt * 0.8f);
    const int preset = (int) proc.apvts.state.getProperty ("preset", -1);
    if (preset != shownPreset)
    {
        shownPreset = preset;
        if (preset >= 0 && intro > 1.0f) { banner = 1.6f; waves.push_back ({}); sloshVel += 1.2f; }
    }
    banner = juce::jmax (0.0f, banner - dt);
    peakHold = juce::jmax (shownLevel, peakHold - dt * 0.35f);
    for (int i = 0; i < 5; ++i)
        hover[(size_t) i] += ((themeButton (i).contains (getMouseXYRelative().toFloat() / uiScale()) ? 1.0f : 0.0f)
                              - hover[(size_t) i]) * 0.2f;
    if (beat == 1.0f && wallAmt > 0.1f)
        for (int i = 0; i < 6; ++i)
        {
            Particle p;
            p.p = { rng.nextFloat() * (float) W, 58.0f + rng.nextFloat() * 60.0f * wallAmt };
            p.v = { 0.0f, 40.0f + rng.nextFloat() * 80.0f };
            p.life = 0.9f;
            p.size = 3.0f + rng.nextFloat() * 4.0f;
            parts.push_back (p);
        }
    std::rotate (hist.begin(), hist.begin() + 1, hist.end());
    hist.back() = juce::jlimit (0.0f, 1.0f, raw);
    for (auto& w : waves) w.age += dt;
    waves.erase (std::remove_if (waves.begin(), waves.end(), [] (const Wave& w) { return w.age > 0.7f; }), waves.end());

    // puddle and wall drips grow quickly and dry slowly
    const float st = target * 0.01f;
    if (st > puddleAmt) puddleAmt += (st - puddleAmt) * 0.10f; else puddleAmt = std::max (st, puddleAmt - 0.0008f);
    if (st > wallAmt)   wallAmt   += (st - wallAmt) * 0.05f;   else wallAmt   = std::max (st, wallAmt - 0.0005f);

    // splash particles
    spawnAcc += flow * 0.9f;
    while (spawnAcc >= 1.0f)
    {
        spawnAcc -= 1.0f;
        Particle p;
        p.p = landing + Point<float> ((rng.nextFloat() - 0.5f) * 8.0f, 0.0f);
        p.v = { (rng.nextFloat() * 2.0f - 1.0f) * 110.0f, -(70.0f + rng.nextFloat() * 170.0f) };
        p.life = 0.8f;
        p.size = 2.5f + rng.nextFloat() * 3.0f;
        parts.push_back (p);
    }
    for (auto& p : parts)
    {
        p.v.y += 700.0f * dt;
        p.p += p.v * dt;
        p.life -= dt;
    }
    parts.erase (std::remove_if (parts.begin(), parts.end(),
                                 [] (const Particle& p) { return p.life <= 0.0f || p.p.y > floorY + 26.0f; }),
                 parts.end());

    // ripples on the puddle
    rippleAcc += dt;
    if (flow > 0.05f && rippleAcc > 0.18f)
    {
        ripples.push_back ({ landing, 0.0f });
        rippleAcc = 0.0f;
    }
    for (auto& r : ripples) r.age += dt;
    ripples.erase (std::remove_if (ripples.begin(), ripples.end(),
                                   [] (const Ripple& r) { return r.age > 1.0f; }),
                   ripples.end());

    repaint();
}

void DeepSpillEditor::paint (juce::Graphics& g)
{
    g.fillAll (ink);
    g.addTransform (juce::AffineTransform::translation (jolt.x, jolt.y).scaled (uiScale()));
    drawScene (g);
}

void DeepSpillEditor::drawScene (juce::Graphics& g)
{
    const float spill = shownSpill;
    const float s = spill / 100.0f;
    flow = 0.0f;

    const auto pal = paletteFor (theme);
    const Colour liquid = pal.liquid, liquidL = pal.light, liquidD = pal.dark;
    const bool dark = theme == darkMode, dbl = theme == doubleCup;

    // la geometria del vaso se calcula antes: el agujero negro depende de ella
    const Point<float> pivot ((float) W * 0.5f - 40.0f, floorY + 16.0f);
    const float groundY = floorY + 16.0f;
    const float theta = juce::degreesToRadians (84.0f) * (tiltS * 0.01f)
                      + std::sin (time * 9.0f) * shownLevel * 0.06f + std::sin (beat * 9.0f) * beat * 0.045f
                      + (theme == antiMatter ? std::sin (time * 70.0f) * 0.06f * (float) knobs[12].slider.getValue() * 0.01f : 0.0f); // el vaso baila con el audio
    const float ct = std::cos (theta), st = std::sin (theta);

    auto xf = [&] (float lx, float ly) -> Point<float>
    {
        return { pivot.x + lx * ct - ly * st, pivot.y + lx * st + ly * ct };
    };
    const auto hole = xf (-45.0f, -66.0f);

    // ---------- background ----------
    g.fillAll (ink);

    {
        juce::Graphics::ScopedSaveState wallState (g);
        g.addTransform (juce::AffineTransform::translation (std::sin (time * 61.0f) * shake * 4.0f,
                                                            std::cos (time * 47.0f) * shake * 3.0f));
    if (theme == hardMode) drawHardWall (g, { (float) W * 0.5f + 60.0f, floorY + 16.0f });
        else if (dark) drawVoidWall (g, hole);
    else if (dbl) drawLegoWall (g);
    else
    {
        // brick wall
        g.setColour (mortar);
        g.fillRect (0.0f, 44.0f, (float) W, floorY - 44.0f);
        const float bh = 28.0f, bw = 70.0f;
        int row = 0;
        for (float y = 44.0f; y < floorY; y += bh, ++row)
        {
            const float off = (row % 2) ? -bw * 0.5f : 0.0f;
            for (float x = off; x < W; x += bw)
            {
                const int hsh = (((int) std::floor (x / bw) * 7 + row * 13) % 3 + 3) % 3;
                g.setColour (hsh == 0 ? wallB : (hsh == 1 ? wallA : wallC));
                auto r = juce::Rectangle<float> (x + 2, y + 2, bw - 4, juce::jmin (bh - 4, floorY - y - 2));
                g.setColour (Colours::black.withAlpha (0.35f));
                g.fillRoundedRectangle (r.translated (3.0f, 4.0f), 2.0f);
                r.translate (0.0f, -brickWave (r.getCentre()) * 4.0f);
                g.fillRoundedRectangle (r, 2.0f);
                if (r.getHeight() < 8.0f) continue;
                g.setColour (Colours::white.withAlpha (0.16f));
                g.fillRect (r.getX() + 2.0f, r.getY() + 1.0f, r.getWidth() - 4.0f, 2.0f);
                g.setColour (Colours::black.withAlpha (0.22f));
                g.fillRect (r.getX() + 2.0f, r.getBottom() - 3.0f, r.getWidth() - 4.0f, 3.0f);
                const int k = std::abs ((int) x * 31 + row * 17);
                for (int n = 0; n < 4; ++n) // poros
                    g.fillEllipse (r.getX() + (float) ((k + n * 23) % 58) + 3.0f, r.getY() + (float) ((k + n * 11) % 16) + 4.0f, 2.0f, 2.0f);
                brickFx (g, r);
                if (k % 7 == 0)
                {
                    g.drawLine (r.getX() + 40.0f, r.getY(), r.getX() + 34.0f, r.getY() + 9.0f, 1.3f);
                    g.drawLine (r.getX() + 34.0f, r.getY() + 9.0f, r.getX() + 39.0f, r.getY() + 16.0f, 1.0f);
                }
            }
        }
    }
    }

    // la pared se ilumina con los golpes (todos los temas)
    g.setGradientFill (juce::ColourGradient (liquid.withAlpha (juce::jmin (0.45f, beat * 0.22f + shownLevel * 0.25f)),
                                             (float) W * 0.5f, floorY,
                                             liquid.withAlpha (0.0f), (float) W * 0.5f, 80.0f, false));
    g.fillRect (0.0f, 44.0f, (float) W, floorY - 44.0f);

    if (theme == antiMatter) // pared: vacio con rejilla de contencion
    {
        g.setColour (Colour (0xff05020c).withAlpha (0.93f));
        g.fillRect (0.0f, 44.0f, (float) W, floorY - 44.0f);
        g.setColour (liquid.withAlpha (0.16f + beat * 0.4f));
        for (int i = 0; i <= 24; ++i)
            g.drawLine ((float) W * 0.5f + (float) (i - 12) * 22.0f, 44.0f, (float) W * 0.5f + (float) (i - 12) * 80.0f, floorY, 1.0f);
        for (int i = 0; i < 7; ++i)
        {
            const float u = std::fmod ((float) i / 7.0f + time * 0.12f, 1.0f);
            g.fillRect (0.0f, 44.0f + u * u * (floorY - 44.0f), (float) W, 1.0f + u);
        }
    }

    if (theme == antiMatter)
        for (auto& b : bricks)
        {
            const auto r = b.home.translated (0.0f, -brickWave (b.home.getCentre()) * 5.0f);
            g.setColour (Colour (0xff160a2a).withAlpha (0.75f));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (liquid.withAlpha (0.28f));
            g.drawRoundedRectangle (r, 3.0f, 1.0f);
            brickFx (g, r);
        }

    // violet liquid running down the wall
    const float wa = wallAmt;
    if (theme == ogTheme && wa > 0.05f)
    {
        const float wallTop = 44.0f;
        const float wallH = floorY - wallTop;
        g.setColour (ink);
        g.fillRect (0.0f, wallTop, (float) W, 3.0f + wa * 13.0f);
        g.setColour (liquid);
        g.fillRect (0.0f, wallTop, (float) W, 1.0f + wa * 11.0f);

        for (int i = 0; i < 22; ++i)
        {
            const float hx = std::fmod ((float) i * 0.6180339f, 1.0f);
            const float x = 14.0f + hx * (W - 28.0f);
            const float w = 6.0f + std::fmod (i * 0.37f, 1.0f) * 9.0f;
            const float t0 = 0.05f + 0.04f * (float) ((i * 5) % 22);
            const float speed = 0.9f + std::fmod (i * 0.53f, 1.0f) * 1.6f;
            const float p = juce::jlimit (0.0f, 1.0f, (wa - t0) * speed * 2.2f);
            if (p <= 0.0f) continue;
            const float band = hist[hist.size() - 1 - (size_t) (i % 12) * 3]; // cada gota sigue un momento distinto
            const float len = juce::jmin (wallH, 12.0f + p * (wallH - 14.0f) + band * 26.0f);
            const float xw = x + std::sin (time * 1.2f + i) * 0.6f;

            juce::Path d;
            d.addRoundedRectangle (xw - w * 0.5f, wallTop, w, len, w * 0.5f);
            // the drop at the tip swells and pulses
            const float bulb = w + 3.0f + std::sin (time * 3.0f + i * 1.7f) * 1.2f;
            d.addEllipse (xw - bulb * 0.5f, wallTop + len - bulb * 0.5f - w * 0.25f, bulb, bulb);
            g.setColour (ink);
            g.strokePath (d, juce::PathStrokeType (3.0f));
            g.setColour (liquid);
            g.fillPath (d);
            g.setColour (liquidL.withAlpha (0.6f));
            g.fillRect (xw - w * 0.25f, wallTop + 4.0f, 2.0f, juce::jmax (0.0f, len - w - 4.0f));

            // gota que se desprende de la punta y cae
            const float tip = wallTop + len + bulb * 0.3f;
            if (i % 2 == 0 && p > 0.3f && tip < floorY - 8.0f)
            {
                const float u = std::fmod (time * (0.5f + 0.06f * (float) (i % 5)) + (float) i * 0.29f, 1.0f);
                const float dy = tip + (floorY - tip) * u * u;
                const float stretch = 1.0f + u * 0.9f;
                g.setColour (liquid);
                g.fillEllipse (xw - 3.5f, dy - 4.0f * stretch, 7.0f, 8.0f * stretch);
            }
        }
    }

    // floor tiles
    // en dark mode el piso tambien se oscurece a medida que se derrama
    const float fade = dark ? juce::jlimit (0.0f, 1.0f, s * 1.15f) : 0.0f;
    const Colour voidC (0xff02030a);
    g.setColour (floorC.interpolatedWith (voidC, fade));
    g.fillRect (0.0f, floorY, (float) W, panelY - floorY);
    g.setColour (floorD.interpolatedWith (voidC, fade));
    for (float x = -20; x < W; x += 90)
    {
        if (! dark) { g.drawLine (x, floorY, x - 24, panelY, 2.0f); continue; }
        juce::Path line;
        line.startNewSubPath (lens ({ x, floorY }, hole, s, time));
        for (int i = 1; i <= 6; ++i)
            line.lineTo (lens ({ x - 4.0f * (float) i, floorY + (panelY - floorY) * (float) i / 6.0f }, hole, s, time));
        g.strokePath (line, juce::PathStrokeType (2.0f));
    }
    g.setColour (ink.interpolatedWith (voidC, fade));
    g.drawLine (0, floorY, (float) W, floorY, 3.0f);

    // bottom control panel
    g.setGradientFill (juce::ColourGradient (pal.panel.brighter (0.12f), 0.0f, panelY,
                                             pal.panel.darker (0.45f), 0.0f, (float) H, false));
    g.fillRect (0, (int) panelY, W, H - (int) panelY);
    g.setColour (ink);
    g.drawLine (0, panelY, (float) W, panelY, 3.0f);
    g.setColour (pal.line);
    g.drawLine (410.0f, panelY + 14.0f, 410.0f, (float) H - 14.0f, 1.5f);
    g.drawLine (550.0f, panelY + 14.0f, 550.0f, (float) H - 14.0f, 1.5f);

    // top bar
    g.setColour (ink);
    g.fillRect (0, 0, W, 44);
    g.setColour (liquidL);
    g.setFont (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)));
    {
        const juce::String title ("DEEP SPILL");
        float x = 14.0f;
        for (int i = 0; i < title.length(); ++i)
        {
            const float dy = std::sin (time * 5.0f - (float) i * 0.6f) * shownLevel * 6.0f;
            const float lit = juce::jmax (0.0f, std::sin (time * 2.0f - (float) i * 0.45f));
            g.setColour (liquidL.interpolatedWith (Colours::white, lit * lit * lit));
            const auto ch = title.substring (i, i + 1);
            g.drawText (ch, juce::Rectangle<float> (x, 6.0f + dy, 22.0f, 32.0f), juce::Justification::centredLeft);
            x += ch == " " ? 7.0f : (ch == "I" ? 8.0f : (ch == "L" ? 13.5f : 16.0f));
        }
    }

    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    for (int i = 0; i < 5; ++i)
    {
        g.setColour (liquidL.withAlpha (0.15f));
        g.fillRoundedRectangle (themeButton (i), 11.0f);
    }
    g.setColour (liquidL);
    g.fillRoundedRectangle (pillX, 11.0f, pillW, 22.0f, 11.0f);
    for (int i = 0; i < 5; ++i)
    {
        const auto r = themeButton (i);
        g.setColour (i == theme ? ink : Colours::white.withAlpha (0.75f));
        g.drawText (themeNames[i], r.toNearestInt(), juce::Justification::centred);
    }

    // en dark mode el vaso conserva parte de su liquido
    const float drain = dark ? 0.65f : 1.0f;
    const float ml = 473.0f * (1.0f - s * drain);
    g.setColour (Colours::white.withAlpha (0.85f));
    g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    g.drawText ("IN THE CUP  " + juce::String (juce::roundToInt (ml)) + " ml", W - 330, 52, 170, 24, juce::Justification::centredRight);
    g.drawText ("SPILLED  " + juce::String ((int) std::round (spill)) + " %", W - 150, 52, 140, 24, juce::Justification::centredRight);

    // polvo cuando un ladrillo lego pega en el piso
    if (dbl)
        for (auto& d : dust)
        {
            const float u = d.age / 0.6f;
            g.setColour (Colour (0xffe9c7b8).withAlpha (0.55f * (1.0f - u)));
            for (int i = -1; i <= 1; ++i)
            {
                const float r = 3.0f + u * 9.0f;
                g.fillEllipse (d.p.x + (float) i * (8.0f + u * 22.0f) - r, d.p.y - u * 14.0f - r, r * 2, r * 2);
            }
        }

    // ondas gravitacionales del agujero negro
    if (dark && s > 0.01f)
    {
        juce::Graphics::ScopedSaveState ringState (g);
        g.reduceClipRegion (0, 44, W, (int) panelY - 44);
        for (int i = 0; i < 3; ++i)
        {
            const float u = std::fmod (time * 0.55f + (float) i / 3.0f, 1.0f);
            const float r = 30.0f + (1.0f - u) * (190.0f + shownLevel * 60.0f);
            g.setColour (Colour (0xff8f9dff).withAlpha (juce::jmin (1.0f, s * 1.5f) * 0.30f * u));
            g.drawEllipse (hole.x - r, hole.y - r * 0.75f, r * 2, r * 1.5f, 1.0f + u * 1.5f);
        }
    }

    // ---------- cup ----------
    const Poly cup { xf (-90, 0), xf (0, 0), xf (15, -150), xf (-105, -150) };
    const auto lipPt = cup[2].y > cup[3].y ? cup[2] : cup[3];

    // ---------- soft shadow under the cup ----------
    {
        const float scx = (cup[0].x + cup[1].x + cup[2].x + cup[3].x) * 0.25f;
        g.setColour (Colours::black.withAlpha (0.22f));
        g.fillEllipse (scx - 55.0f - theta * 25.0f, groundY - 2.0f, 110.0f + theta * 60.0f, 16.0f);
    }

    // ---------- puddle ----------
    if (puddleAmt > 0.01f && ! (theme == hardMode && blast > 1.6f))
    {
        const float sp = std::pow (puddleAmt, 0.7f);
        const float pw = 14.0f + sp * 400.0f;
        const float ph = 4.0f + sp * 36.0f;
        const Point<float> pc (pivot.x + 40.0f + pw * 0.25f, groundY + 6.0f);

        juce::Path blob;
        const int N = 44;
        for (int i = 0; i < N; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / (float) N;
            const float wob = 1.0f + beat * 0.05f * std::sin (9.0f * a)
                                   + shownLevel * 0.08f * std::sin (7.0f * a + time * 9.0f)
                                   + 0.05f * std::sin (3.0f * a + time * 1.6f)
                                   + 0.04f * std::sin (5.0f * a - time * 2.1f);
            const Point<float> pt (pc.x + std::cos (a) * pw * 0.5f * wob, pc.y + std::sin (a) * ph * 0.5f * wob);
            if (i == 0) blob.startNewSubPath (pt); else blob.lineTo (pt);
        }
        blob.closeSubPath();

        g.setColour (ink);
        g.strokePath (blob, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved));
        g.setColour (liquid);
        g.fillPath (blob);
        g.setColour (liquidD.withAlpha (0.6f));
        g.fillEllipse (pc.x - pw * 0.30f, pc.y - ph * 0.05f, pw * 0.6f, ph * 0.4f);
        g.setColour (liquidL.withAlpha (0.55f));
        g.fillEllipse (pc.x - pw * 0.22f, pc.y - ph * 0.32f, pw * 0.2f, ph * 0.12f);

        g.saveState();
        g.reduceClipRegion (blob);
        if (dbl) drawSyrup (g, blob.getBounds(), time);
        if (dark) drawStars (g, blob.getBounds(), 14 + (int) (sp * 60.0f), time);
        g.setColour (liquidL.withAlpha (0.5f + beat * 0.4f));
        g.strokePath (blob, juce::PathStrokeType (3.0f), juce::AffineTransform::translation (0.0f, 2.0f));
        for (int i = 0; i < 9; ++i)
        {
            const float seed = std::fmod ((float) i * 0.6180339f, 1.0f);
            const float u = std::fmod (time * (0.5f + seed * 0.6f) + seed, 1.0f);
            const float bx = pc.x + (seed - 0.5f) * pw * 0.75f, by = pc.y + std::sin ((float) i * 2.4f) * ph * 0.22f;
            const float br = 1.5f + u * (4.0f + shownLevel * 6.0f);
            g.setColour (liquidL.withAlpha (0.85f * (1.0f - u * u)));
            g.drawEllipse (bx - br, by - br * 0.55f, br * 2.0f, br * 1.1f, u > 0.85f ? 0.7f : 1.6f);
        }
        for (auto& r : ripples)
        {
            const float rw = 12.0f + r.age * 110.0f;
            g.setColour (liquidL.withAlpha (juce::jmax (0.0f, 0.8f * (1.0f - r.age))));
            g.drawEllipse (r.p.x - rw * 0.5f, r.p.y - rw * 0.09f, rw, rw * 0.18f, 2.0f);
        }
        g.restoreState();
    }

    // ---------- liquid inside the cup ----------
    const float cx = (cup[0].x + cup[1].x) * 0.5f;
    const float k = std::tan (slosh);
    const float cupArea = area (cup);
    const float target = 0.78f * cupArea * (1.0f - s * drain);

    float lo = -400.0f, hi = 800.0f;
    for (int i = 0; i < 28; ++i)
    {
        const float mid = (lo + hi) * 0.5f;
        if (area (clipBelow (cup, mid, k, cx)) > target) lo = mid; else hi = mid;
    }
    float level = (lo + hi) * 0.5f;
    level = juce::jmax (level, lipPt.y - k * (lipPt.x - cx)); // never above the lowest rim corner

    Poly liq = clipBelow (cup, level, k, cx);
    const bool hasLiquid = area (liq) > 20.0f && target > 20.0f;

    // waves: bigger when the audio is loud or the cup is moving
    const float amp = 1.2f + shownLevel * 11.0f + beat * 6.0f + juce::jmin (8.0f, std::abs (slosh) * 40.0f);
    auto surfY = [&] (float x)
    {
        return level + k * (x - cx)
             + amp * (0.6f * std::sin (x * 0.07f + time * 3.2f) + 0.4f * std::sin (x * 0.13f - time * 4.7f))
             + (dbl ? 1.6f * std::sin (x * 0.45f + time * 34.0f) : 0.0f); // vibracion
    };

    // pour stream from the lip
    const bool atLip = hasLiquid && std::abs ((lipPt.y - k * (lipPt.x - cx)) - level) < 4.0f;
    if (atLip && theta > 0.12f)
    {
        const float sw = juce::jlimit (6.0f, 26.0f, 4.0f + theta * 12.0f + beat * 6.0f + std::sin (time * 18.0f) * shownLevel * 4.0f);
        const float endY = groundY + 8.0f;
        const float sx = lipPt.x + 14.0f + theta * 14.0f;
        landing = { sx, endY };
        flow = juce::jlimit (0.0f, 1.0f, (sw - 4.0f) / 16.0f);

        juce::Path stream;
        stream.startNewSubPath (lipPt.x - 2, lipPt.y);
        stream.quadraticTo (lipPt.x + 12.0f + theta * 8.0f + std::sin (time * 14.0f) * shownLevel * 12.0f,
                            lipPt.y + 6.0f + beat * 5.0f, sx, endY);
        g.setColour (liquidL.withAlpha (0.8f));
        for (int i = -3; i <= 3; ++i) // corona en el impacto
        {
            const float hgt = (4.0f + beat * 16.0f + shownLevel * 10.0f) * (1.0f - 0.2f * (float) std::abs (i))
                              * (0.7f + 0.3f * std::sin (time * 20.0f + (float) i * 2.0f));
            g.drawLine (sx + (float) i * 5.0f, endY, sx + (float) i * 9.0f, endY - hgt, 2.5f);
        }
        g.setColour (Colours::black.withAlpha (0.28f));
        g.strokePath (stream, juce::PathStrokeType (sw + 4.0f), juce::AffineTransform::translation (7.0f, 6.0f));
        g.setColour (ink);
        g.strokePath (stream, juce::PathStrokeType (sw + 4.0f));
        g.setColour (liquid);
        g.strokePath (stream, juce::PathStrokeType (sw));
        g.setColour (liquidL.withAlpha (0.55f));
        g.strokePath (stream, juce::PathStrokeType (sw * 0.25f));
        for (int i = 0; i < 7; ++i)
        {
            const float len = stream.getLength();
            const float u = std::fmod (time * 1.7f + (float) i / 7.0f, 1.0f);
            const auto a = stream.getPointAlongPath (len * u), b = stream.getPointAlongPath (juce::jmin (len, len * u + 12.0f));
            const float off = std::sin ((float) i * 2.6f) * sw * 0.3f;
            g.setColour (Colours::white.withAlpha (0.6f));
            g.drawLine (a.x + off, a.y, b.x + off, b.y, 1.6f);
        }
        if (dbl) // hilo espeso: centro oscuro y gotas brillantes que bajan
        {
            const float len = stream.getLength();
            g.setColour (liquidD.withAlpha (0.7f));
            g.strokePath (stream, juce::PathStrokeType (sw * 0.55f));
            for (int i = 0; i < 6; ++i)
            {
                const auto p = stream.getPointAlongPath (len * std::fmod (time * 0.9f + (float) i / 6.0f, 1.0f));
                g.setColour (liquid.brighter (0.3f));
                g.fillEllipse (p.x - sw * 0.34f, p.y - sw * 0.5f, sw * 0.68f, sw);
                g.setColour (Colours::white.withAlpha (0.75f));
                g.fillEllipse (p.x - sw * 0.22f, p.y - sw * 0.28f, sw * 0.18f, sw * 0.35f);
            }
        }
        if (dark)
        {
            const float len = stream.getLength();
            g.setColour (Colours::white);
            for (int i = 0; i < 9; ++i)
            {
                const auto p = stream.getPointAlongPath (len * std::fmod (time * 1.3f + (float) i * 0.111f, 1.0f));
                g.fillEllipse (p.x - 1.2f + (float) (i % 3 - 1) * sw * 0.25f, p.y - 1.2f, 2.4f, 2.4f);
            }
        }
    }

    // splash particles
    for (auto& p : parts)
    {
        const float rad = p.size * juce::jlimit (0.3f, 1.0f, p.life + 0.2f);
        g.setColour (ink);
        g.fillEllipse (p.p.x - rad - 1.5f, p.p.y - rad - 1.5f, rad * 2 + 3, rad * 2 + 3);
        g.setColour (liquid);
        g.fillEllipse (p.p.x - rad, p.p.y - rad, rad * 2, rad * 2);
        const auto speed = p.v.getDistanceFromOrigin();
        g.setColour (Colours::black.withAlpha (0.18f));
        g.fillEllipse (p.p.x - rad + 5.0f, p.p.y - rad + 7.0f, rad * 2, rad * 2);
        g.setColour (liquid);
        g.fillEllipse (p.p.x - rad, p.p.y - rad, rad * 2, rad * 2);
        if (speed > 60.0f) // estela
        {
            g.setColour (liquid.withAlpha (0.6f));
            g.drawLine ({ p.p - p.v * 0.035f, p.p }, rad * 1.1f);
        }
        g.setColour (Colours::white.withAlpha (0.75f));
        g.fillEllipse (p.p.x - rad * 0.5f, p.p.y - rad * 0.55f, rad * 0.55f, rad * 0.55f);
    }

    // HARD: TRIGGER carga el vaso de energia
    const float charge = (theme == hardMode || theme == antiMatter) ? (float) knobs[12].slider.getValue() * 0.01f : 0.0f;
    const auto cupMid = (cup[0] + cup[1] + cup[2] + cup[3]) * 0.25f;
    if (charge > 0.0f)
    {
        const float pulse = 1.0f + 0.07f * std::sin (time * 7.0f) * charge + shownLevel * 0.25f;
        const float r = (85.0f + charge * 90.0f) * pulse;
        juce::ColourGradient halo (Colour (0xffb6ff8a).withAlpha (0.75f * charge), cupMid.x, cupMid.y,
                                   Colour (0xff39ff14).withAlpha (0.0f), cupMid.x + r, cupMid.y, true);
        halo.addColour (0.45, Colour (0xff39ff14).withAlpha (0.42f * charge));
        g.setGradientFill (halo);
        g.fillEllipse (cupMid.x - r, cupMid.y - r, r * 2, r * 2);

        // rayos de luz que giran
        const float ray = juce::jmax (0.0f, charge - 0.35f) / 0.65f;
        for (int i = 0; i < 12 && ray > 0.0f; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 12.0f + time * 0.5f;
            const float len = r * (1.05f + 0.25f * std::sin (time * 5.0f + (float) i * 1.9f));
            juce::Path beam;
            beam.addTriangle (cupMid.x, cupMid.y,
                              cupMid.x + std::cos (a - 0.06f) * len, cupMid.y + std::sin (a - 0.06f) * len,
                              cupMid.x + std::cos (a + 0.06f) * len, cupMid.y + std::sin (a + 0.06f) * len);
            g.setColour (Colour (0xffd4ffb8).withAlpha (0.22f * ray));
            g.fillPath (beam);
        }
    }

    // glass body
    const auto cupPath = toPath (cup);
    {
        const auto cb = cupPath.getBounds();
        for (int i = 3; i >= 1; --i)
        {
            const float e = (float) i * 5.0f;
            g.setColour (Colours::black.withAlpha (0.11f));
            g.fillEllipse (cb.getX() - e, floorY + 10.0f - e * 0.35f, cb.getWidth() + e * 2.0f, 14.0f + e * 0.7f);
            g.fillPath (cupPath, juce::AffineTransform::translation (4.0f + e * 0.7f, 3.0f + e * 0.4f));
        }
    }
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (liquidL.withAlpha (juce::jmin (0.3f, beat * 0.14f + shownLevel * 0.12f)));
        g.strokePath (cupPath, juce::PathStrokeType ((float) i * (6.0f + shownLevel * 10.0f), juce::PathStrokeType::curved));
    }
    g.setColour (Colours::white.withAlpha (0.20f));
    g.fillPath (cupPath);

    if (hasLiquid)
    {
        const auto lbounds = toPath (liq).getBounds();
        const auto cb = cupPath.getBounds();
        const float x0 = cb.getX() - 6.0f, x1 = cb.getRight() + 6.0f;

        juce::Path surface;
        surface.startNewSubPath (x0, surfY (x0));
        for (float x = x0 + 4.0f; x <= x1; x += 4.0f) surface.lineTo (x, surfY (x));

        juce::Path body (surface);
        body.lineTo (x1, cb.getBottom() + 200.0f);
        body.lineTo (x0, cb.getBottom() + 200.0f);
        body.closeSubPath();

        g.saveState();
        g.reduceClipRegion (cupPath);
        g.setGradientFill (juce::ColourGradient (liquid, cx, level, liquidD, cx, pivot.y + 40.0f, false));
        g.fillPath (body);

        if (dark) drawStars (g, cb, 46, time);

        // bubbles: more of them when the audio is louder
        const int nb = 4 + (int) (shownLevel * 10.0f);
        g.setColour (Colours::white.withAlpha (0.45f));
        for (int i = 0; i < nb; ++i)
        {
            const float ph = std::fmod (time * (0.25f + 0.07f * (float) (i % 7)) + (float) i * 0.37f, 1.0f);
            const float bx = lbounds.getCentreX() + std::sin ((float) i * 2.3f + time * 1.4f) * lbounds.getWidth() * 0.28f;
            const float by = lbounds.getBottom() - ph * lbounds.getHeight();
            const float br = 2.5f + (float) (i % 3);
            g.drawEllipse (bx - br, by - br, br * 2, br * 2, 1.5f);
        }

        // ice cubes floating at the surface; they slide to the lip and fall out as it spills
        {
            const float restX[3] = { -0.28f, 0.05f, 0.30f };
            const float thr[3]   = { 0.45f, 0.60f, 0.75f };
            for (int i = 0; i < 3; ++i)
            {
                if (s >= thr[i]) continue;
                const float t = juce::jlimit (0.0f, 1.0f, (s - (thr[i] - 0.15f)) / 0.15f);
                float x = lbounds.getCentreX() + restX[i] * lbounds.getWidth();
                x += (lipPt.x - 16.0f - x) * t * t;
                const float y = surfY (x) + 3.0f;
                const float tilt = std::cos (x * 0.07f + time * 3.2f) * amp * 0.05f;
                drawIce (g, { x, y }, 24.0f, slosh * 1.5f + theta * 0.4f + (float) i * 0.6f + tilt);
            }
        }

        // foamy surface line
        g.setColour (liquidL.withAlpha (0.9f));
        g.strokePath (surface, juce::PathStrokeType (3.0f));
        g.strokePath (surface, juce::PathStrokeType (1.5f), juce::AffineTransform::translation (0.0f, 7.0f));
        for (int i = 0; i < 34; ++i) // espuma sobre la ola
        {
            const float x = x0 + std::fmod ((float) i * 0.6180339f + time * 0.03f, 1.0f) * (x1 - x0);
            const float rr = 1.0f + (float) (i % 3) + beat * 1.5f;
            g.setColour (Colours::white.withAlpha (0.25f + 0.35f * std::abs (std::sin (time * 4.0f + (float) i))));
            g.fillEllipse (x - rr, surfY (x) - rr + (float) (i % 4), rr * 2.0f, rr * 2.0f);
        }
        g.restoreState();
    }

    if (dark)
    {
        const int n = (int) (s * 70.0f);
        const float maxY = panelY - 4.0f; // que el polvo no pise el panel
        for (int i = 0; i < n; ++i)
        {
            const float u = std::fmod (time * (0.22f + 0.02f * (float) (i % 7)) + (float) i * 0.6180339f, 1.0f);
            const float a = (float) i * 2.39996f + u * u * 5.0f;
            const float d = (1.0f - u * u) * (120.0f + (float) (i % 9) * 22.0f);
            const float r = 2.2f * (1.0f - u) + 0.6f;
            g.setColour (Colour (0xffcfd6ff).withAlpha (0.8f * u * (2.0f - u) * (1.0f - u * u * u)));
            const float py = hole.y + std::sin (a) * d * 0.7f;
            if (py < maxY)
                g.fillEllipse (hole.x + std::cos (a) * d - r, py - r, r * 2, r * 2);
        }
        drawBlackHole (g, hole, 17.0f + s * 9.0f + shownLevel * 4.0f, time);
    }

    // outline + highlights
    g.setColour (ink);
    g.strokePath (cupPath, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    {
        auto h1 = xf (-78, -14), h2 = xf (-90, -120);
        g.setColour (Colours::white.withAlpha (0.55f));
        g.drawLine (h1.x, h1.y, h2.x, h2.y, 4.0f);
        auto h3 = xf (-84, -128), h4 = xf (-84, -138);
        g.drawLine (h3.x, h3.y, h4.x, h4.y, 4.0f);

        g.setColour (Colours::white.withAlpha (0.45f));
        for (int i = 1; i <= 6; ++i) // medidas del vaso
        {
            auto a = xf (52.0f, -18.0f * (float) i), b = xf (i % 2 ? 64.0f : 72.0f, -18.0f * (float) i);
            g.drawLine (a.x, a.y, b.x, b.y, 2.0f);
        }
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (cupPath);
        {
            const auto b = cupPath.getBounds();
            for (int i = 0; i < 26; ++i) // gotas de frio que resbalan
            {
                const float u = std::fmod ((float) i * 0.6180339f, 1.0f);
                const float slide = i % 4 == 0 ? std::fmod (time * (0.06f + u * 0.1f) + u, 1.0f) : std::fmod ((float) i * 0.381f, 1.0f);
                const float x = b.getX() + u * b.getWidth(), y = b.getY() + slide * b.getHeight();
                const float r = 1.2f + (float) (i % 3) * 0.8f;
                if (i % 4 == 0)
                {
                    g.setColour (Colours::white.withAlpha (0.18f));
                    g.drawLine (x, y - 14.0f, x, y, r);
                }
                g.setColour (Colours::white.withAlpha (0.45f));
                g.fillEllipse (x - r, y - r, r * 2, r * 2.4f);
            }
            for (int i = 0; i < 5 && hasLiquid; ++i) // hilos de luz dentro del liquido
            {
                juce::Path ray;
                const float y0 = juce::jmax (level, b.getY()) + 18.0f + (float) i * 17.0f;
                ray.startNewSubPath (b.getX(), y0);
                for (float x = b.getX(); x <= b.getRight(); x += 8.0f)
                    ray.lineTo (x, y0 + std::sin (x * 0.06f + time * (2.0f + (float) i * 0.4f) + (float) i) * (3.0f + shownLevel * 8.0f));
                g.setColour (liquidL.withAlpha (0.14f));
                g.strokePath (ray, juce::PathStrokeType (1.5f));
            }
        }
        const auto cb = cupPath.getBounds();
        const float sweep = cb.getX() - 60.0f + std::fmod (time * 0.28f, 1.0f) * (cb.getWidth() + 420.0f);
        g.setColour (Colours::white.withAlpha (0.16f));
        g.drawLine (sweep, cb.getBottom(), sweep + 50.0f, cb.getY(), 16.0f);
        g.drawLine (sweep + 24.0f, cb.getBottom(), sweep + 74.0f, cb.getY(), 4.0f);
    }

    if (charge > 0.0f)
    {
        // contorno incandescente
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (Colour (0xff8cff5a).withAlpha (charge * 0.22f));
            g.strokePath (cupPath, juce::PathStrokeType (4.0f + (float) i * 5.0f * charge, juce::PathStrokeType::curved));
        }
        g.setColour (Colour (0xffeaffdc).withAlpha (charge));
        g.strokePath (cupPath, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved));

        if (hasLiquid)
        {
            juce::Graphics::ScopedSaveState boil (g);
            g.reduceClipRegion (cupPath);
            g.setColour (Colour (0xfff0ffe0).withAlpha (0.30f * charge));
            g.fillPath (toPath (liq));
        }
    }

    // burbujeo: suben del vaso y revientan; al maximo hierve
    if (charge > 0.15f && hasLiquid)
    {
        const auto box = toPath (liq).getBounds();
        const int n = (int) (charge * charge * 46.0f);
        for (int i = 0; i < n; ++i)
        {
            const float u = std::fmod (time * (0.55f + 0.12f * (float) (i % 6)) + (float) i * 0.6180339f, 1.0f);
            const float x = box.getX() + box.getWidth() * (0.08f + 0.84f * std::fmod ((float) i * 0.7548777f, 1.0f))
                          + std::sin (time * 6.0f + (float) i) * 3.0f;
            const float y = box.getBottom() - u * (box.getHeight() + 38.0f * charge);
            const float rad = 2.0f + (float) (i % 4) * 1.3f * charge + (u > 0.88f ? (u - 0.88f) * 30.0f : 0.0f);
            const float al = u > 0.88f ? (1.0f - u) / 0.12f : 1.0f;
            g.setColour (Colour (0xffb9ff94).withAlpha (0.35f * al));
            g.fillEllipse (x - rad, y - rad, rad * 2, rad * 2);
            g.setColour (Colours::white.withAlpha (0.9f * al));
            g.drawEllipse (x - rad, y - rad, rad * 2, rad * 2, 1.4f);
            g.fillEllipse (x - rad * 0.45f, y - rad * 0.55f, rad * 0.4f, rad * 0.4f);
        }
    }

    // double cup: dos vasos de telgopor, uno dentro del otro
    if (dbl)
    {
        const Colour foam (0xfff6f3fb), foamShade (0xffcfc6e0);
        auto left  = [] (float y) { return -90.0f + y * 0.10f; }; // y es negativo hacia arriba
        auto right = [] (float y) { return   0.0f - y * 0.10f; };

        auto piece = [&] (float yTop, float yBot, float grow, float curve)
        {
            juce::Path path;
            path.startNewSubPath (xf (left (yTop) - grow, yTop));
            path.lineTo (xf (right (yTop) + grow, yTop));
            path.lineTo (xf (right (yBot) + grow, yBot));
            path.quadraticTo (xf (-45.0f, yBot + curve), xf (left (yBot) - grow, yBot));
            path.closeSubPath();

            const auto a = xf (-100.0f, -70.0f), b = xf (15.0f, -70.0f);
            juce::ColourGradient grad (foamShade, a.x, a.y, foamShade, b.x, b.y, false);
            grad.addColour (0.38, juce::Colours::white);
            grad.addColour (0.70, foam);
            g.setGradientFill (grad);
            g.fillPath (path);
            g.setColour (ink);
            g.strokePath (path, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };

        piece (-158.0f, -112.0f, 0.0f, 6.0f);  // vaso de arriba (lo que asoma)
        piece (-112.0f,    0.0f, 1.0f, 11.0f); // cuerpo del vaso de abajo
        piece (-120.0f, -101.0f, 6.0f, 7.0f);  // borde grueso del vaso de abajo

        // boca del vaso con el liquido visto desde arriba
        const auto mouth = xf (-45.0f, -158.0f);
        const float mw = right (-158.0f) - left (-158.0f);
        const auto turn = juce::AffineTransform::rotation (theta, mouth.x, mouth.y);

        juce::Path rim;
        rim.addEllipse (mouth.x - mw * 0.5f, mouth.y - 14.0f, mw, 28.0f);
        rim.applyTransform (turn);
        g.setColour (juce::Colours::white);
        g.fillPath (rim);

        juce::Path inside;
        inside.addEllipse (mouth.x - mw * 0.5f + 5.0f, mouth.y - 10.0f, mw - 10.0f, 20.0f);
        inside.applyTransform (turn);
        g.setColour (foamShade);
        g.fillPath (inside);

        const float left01 = 1.0f - s;
        if (left01 > 0.03f)
        {
            juce::Graphics::ScopedSaveState mouthState (g);
            g.reduceClipRegion (inside);
            g.addTransform (turn);

            juce::Path surf;
            const float rx = (mw - 8.0f) * 0.5f * (0.55f + 0.45f * left01);
            const float ry = 10.5f * (0.45f + 0.55f * left01);
            const Point<float> sc (mouth.x + (mw * 0.5f - 5.0f - rx) * s, mouth.y + 1.0f);
            for (int i = 0; i < 40; ++i)
            {
                const float a = juce::MathConstants<float>::twoPi * (float) i / 40.0f;
                const float wob = 1.0f + (0.04f + shownLevel * 0.10f) * std::sin (5.0f * a + time * 9.0f);
                const Point<float> pt (sc.x + std::cos (a) * rx * wob, sc.y + std::sin (a) * ry * wob);
                if (i == 0) surf.startNewSubPath (pt); else surf.lineTo (pt);
            }
            surf.closeSubPath();
            g.setColour (liquid);
            g.fillPath (surf);
            {
                juce::Graphics::ScopedSaveState syrup (g);
                g.reduceClipRegion (surf);
                drawSyrup (g, surf.getBounds(), time);
            }
            g.setColour (liquidL.withAlpha (0.85f));
            g.fillEllipse (sc.x - rx * 0.6f + std::sin (time * 2.0f) * 4.0f, sc.y - ry * 0.45f, rx * 0.55f, ry * 0.35f);
            if (s < 0.6f)
            {
                drawIce (g, { sc.x - rx * 0.30f, sc.y + std::sin (time * 3.0f) }, 13.0f, 0.4f);
                drawIce (g, { sc.x + rx * 0.28f, sc.y + 1.0f + std::sin (time * 3.4f + 2.0f) }, 11.0f, -0.5f);
            }
        }
        g.setColour (ink);
        g.strokePath (rim, juce::PathStrokeType (3.0f));
    }

    // ice cubes that fell out of the cup
    {
        const float thr[3] = { 0.45f, 0.60f, 0.75f };
        for (int i = 0; i < 3; ++i)
        {
            if (s < thr[i] || (theme == hardMode && blast > 1.6f)) continue;
            const float u = juce::jlimit (0.0f, 1.0f, (s - thr[i]) / 0.10f);
            const Point<float> land (pivot.x + 120.0f + (float) i * 55.0f, groundY + 2.0f + (float) (i % 2) * 7.0f);
            const Point<float> from (lipPt.x - 6.0f, lipPt.y);
            Point<float> pos (from.x + (land.x - from.x) * u,
                              from.y + (land.y - from.y) * (u * u) - std::sin (u * juce::MathConstants<float>::pi) * 26.0f);
            if (dark) // los hielos tambien se deforman hacia el agujero
            {
                const float pull = juce::jlimit (0.0f, 0.85f, (s - thr[i]) * 3.0f)
                                 * (0.5f + 0.5f * std::sin (time * 1.3f + (float) i * 2.0f));
                const auto to = hole - pos;
                const float a = std::atan2 (to.y, to.x);
                const auto at = pos + to * pull;
                juce::Graphics::ScopedSaveState stretch (g);
                g.addTransform (juce::AffineTransform::rotation (-a, at.x, at.y)
                                    .scaled (1.0f + pull * 1.2f, 1.0f - pull * 0.65f, at.x, at.y)
                                    .rotated (a, at.x, at.y));
                drawIce (g, at, 24.0f * (1.0f - pull * 0.5f), u * 3.5f + (float) i);
            }
            else
                drawIce (g, pos, 24.0f, u * 3.5f + (float) i);
        }
    }

    if (themeFade > 0.0f)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (0, 44, W, H - 44);
        const float t = 1.0f - themeFade;
        const float rad = (1.0f - (1.0f - t) * (1.0f - t)) * (float) W;
        const auto o = themeButton (theme).getCentre();
        g.setColour (liquidL.withAlpha (themeFade * 0.35f));
        g.fillEllipse (o.x - rad, o.y - rad, rad * 2, rad * 2);
        g.setColour (liquidL.withAlpha (themeFade));
        g.drawEllipse (o.x - rad, o.y - rad, rad * 2, rad * 2, 2.0f + 14.0f * themeFade);
    }

    if (theme == hardMode && blast >= 0.0f)
        drawNuke (g, { (float) W * 0.5f + 60.0f, floorY + 16.0f });

    // halo del SPILL que late con el audio
    {
        const auto& k0 = knobs[0];
        const float r = 54.0f + shownLevel * 16.0f + std::sin (time * 2.5f) * 1.5f;
        g.setColour (liquid.withAlpha (juce::jmin (0.6f, 0.10f + s * 0.15f + shownLevel * 0.4f)));
        g.drawEllipse (k0.cx - r, k0.cy - r, r * 2, r * 2, 2.0f + shownLevel * 4.0f);
    }

    if (theme == antiMatter && blast < 0.0f) // particulas orbitando el vaso
    {
        const float e = (float) knobs[12].slider.getValue() * 0.01f;
        const Point<float> o ((float) W * 0.5f - 40.0f, floorY - 55.0f);
        for (int i = 0; i < 36; ++i)
        {
            const float a = time * (1.0f + e * 6.0f) * (i % 2 ? 1.0f : -1.3f) + (float) i * 0.7f;
            const float rx = 60.0f + (float) (i % 5) * 13.0f + shownLevel * 40.0f;
            const Point<float> p (o.x + std::cos (a) * rx, o.y + std::sin (a) * rx * 0.35f + (float) (i % 3 - 1) * 24.0f);
            const float r = 1.5f + e * 2.0f + beat * 2.0f;
            g.setColour ((i % 2 ? liquid : liquidL).withAlpha (0.85f));
            g.fillEllipse (p.x - r, p.y - r, r * 2, r * 2);
        }
        juce::Path arc; // rayos: mas TRIGGER, mas energia
        for (int b = 0; b < (int) (e * 7.0f); ++b)
        {
            Point<float> p = o;
            arc.startNewSubPath (p);
            const float a = rng.nextFloat() * juce::MathConstants<float>::twoPi;
            for (int k = 0; k < 5; ++k)
            {
                p += { std::cos (a) * 22.0f + (rng.nextFloat() - 0.5f) * 26.0f, std::sin (a) * 14.0f + (rng.nextFloat() - 0.5f) * 26.0f };
                arc.lineTo (p);
            }
        }
        g.setColour (liquidL);
        g.strokePath (arc, juce::PathStrokeType (1.6f));
    }

    if (theme == antiMatter && blast >= 0.0f) // aniquilacion
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (0, 44, W, H - 44 );
        g.excludeClipRegion ({ 0, (int) panelY, W, H - (int) panelY });
        g.setColour (Colours::black.withAlpha (juce::jmin (1.0f, blast * 2.0f)));
        g.fillRect (0, 44, W, H - 44);
        const Point<float> o ((float) W * 0.5f + 30.0f, floorY);
        for (int i = 0; i < 4 && blast < 2.0f; ++i)
        {
            const float r = juce::jmax (0.0f, blast - (float) i * 0.12f) * 700.0f;
            g.setColour ((i % 2 ? liquid : liquidL).withAlpha (juce::jmax (0.0f, 1.0f - blast / 2.0f)));
            g.drawEllipse (o.x - r, o.y - r, r * 2, r * 2, 10.0f);
        }
        for (int i = 0; i < 70 && blast < 2.6f; ++i) // restos que salen disparados
        {
            const float a = (float) i * 2.39996f, v = 120.0f + (float) ((i * 37) % 100) * 4.0f;
            const Point<float> d (std::cos (a), std::sin (a) * 0.6f);
            g.setColour ((i % 3 ? liquidL : liquid).withAlpha (juce::jmax (0.0f, 1.0f - blast / 2.6f)));
            g.drawLine ({ o + d * (v * blast), o + d * (v * blast + 18.0f) }, 2.0f);
        }
        for (int i = 0; i < 18 && blast < 1.8f; ++i) // rayos de energia
        {
            const float ang = (float) i * 0.349f + blast * 0.6f;
            juce::Path ray;
            ray.addTriangle (o.x, o.y, o.x + std::cos (ang - 0.035f) * 900.0f, o.y + std::sin (ang - 0.035f) * 900.0f,
                             o.x + std::cos (ang + 0.035f) * 900.0f, o.y + std::sin (ang + 0.035f) * 900.0f);
            g.setColour ((i % 2 ? liquid : Colour (0xff6fe9ff)).withAlpha (0.45f * (1.0f - blast / 1.8f)));
            g.fillPath (ray);
        }
        if (blast < 3.0f) // nucleo residual que late y se apaga
        {
            const float al = 1.0f - blast / 3.0f;
            for (int i = 5; i >= 1; --i)
            {
                const float rr = (float) i * 16.0f * (1.0f + 0.15f * std::sin (blast * 22.0f));
                g.setColour (liquidL.interpolatedWith (liquid, (float) i / 5.0f).withAlpha (al * 0.28f));
                g.fillEllipse (o.x - rr, o.y - rr, rr * 2, rr * 2);
            }
        }
        g.setColour (Colours::white.withAlpha (juce::jlimit (0.0f, 1.0f, 1.6f - blast)));
        g.fillRect (0, 44, W, H - 44);
    }

    // reflejo mojado en el piso
    if (blast < 0.0f)
        for (int i = 0; i < 9; ++i)
        {
            const float len = (30.0f + s * 130.0f) * (1.0f - (float) i * 0.07f);
            const float x = (float) W * 0.5f - 30.0f + std::sin (time * 2.0f + (float) i * 1.7f) * (6.0f + shownLevel * 26.0f);
            g.setColour (liquidL.withAlpha (0.20f * (1.0f - (float) i / 9.0f)));
            g.fillRoundedRectangle (x - len * 0.5f, floorY + 18.0f + (float) i * 1.4f, len, 1.2f, 0.6f);
        }

    // detalle reactivo propio de cada tema
    if (blast < 0.0f)
    {
        const Point<float> cupO ((float) W * 0.5f - 40.0f, floorY - 60.0f);
        if (theme == ogTheme) // parlantes en la pared que bombean
            for (int side = 0; side < 2; ++side)
            {
                const Point<float> o (side == 0 ? 90.0f : (float) W - 90.0f, 165.0f);
                const float pump = 1.0f + shownLevel * 0.18f + beat * 0.08f;
                g.setColour (ink);
                g.fillRoundedRectangle (o.x - 55.0f, o.y - 75.0f, 110.0f, 160.0f, 10.0f);
                for (int k = 0; k < 2; ++k)
                {
                    const float r = (k == 0 ? 18.0f : 40.0f) * pump;
                    const float cy = o.y + (k == 0 ? -46.0f : 30.0f);
                    g.setColour (liquid.withAlpha (0.45f + beat * 0.5f));
                    g.drawEllipse (o.x - r, cy - r, r * 2, r * 2, 3.0f);
                    g.setColour (liquidL.withAlpha (0.25f + shownLevel * 0.6f));
                    g.fillEllipse (o.x - r * 0.4f, cy - r * 0.4f, r * 0.8f, r * 0.8f);
                }
            }
        else if (theme == doubleCup) // notas musicales que suben
            for (int i = 0; i < 9; ++i)
            {
                const float seed = std::fmod ((float) i * 0.6180339f, 1.0f);
                const float u = std::fmod (time * (0.12f + seed * 0.08f) + seed, 1.0f);
                const float x = cupO.x + (seed - 0.5f) * 440.0f + std::sin (u * 9.0f) * 16.0f;
                const float y = floorY - 20.0f - u * 210.0f;
                const float r = 5.0f + shownLevel * 6.0f + beat * 2.0f;
                g.setColour (liquidL.withAlpha ((1.0f - u) * juce::jmin (1.0f, 0.15f + shownLevel * 2.0f)));
                g.fillEllipse (x - r, y, r * 1.6f, r * 1.1f);
                g.drawLine (x + r * 0.5f, y + r * 0.5f, x + r * 0.5f, y - r * 2.4f, 2.0f);
                g.drawLine (x + r * 0.5f, y - r * 2.4f, x + r * 1.5f, y - r * 1.6f, 2.5f);
            }
        else if (theme == darkMode) // anillos de gravedad
            for (int i = 0; i < 4; ++i)
            {
                const float u = 1.0f - std::fmod (time * 0.25f + (float) i * 0.25f, 1.0f);
                const float rx = 30.0f + u * 260.0f * (1.0f + shownLevel * 0.3f);
                juce::Path ring;
                ring.addCentredArc ((float) W * 0.5f, 190.0f, rx, rx * 0.28f, -0.15f, 0.0f, juce::MathConstants<float>::twoPi, true);
                g.setColour (liquidL.withAlpha ((1.0f - u) * (0.15f + beat * 0.5f)));
                g.strokePath (ring, juce::PathStrokeType (1.0f + beat * 2.0f));
            }
        else if (theme == hardMode) // franjas de peligro y vapor toxico
        {
            const float alarm = juce::jlimit (0.0f, 1.0f, (s - 0.4f) * 1.7f);
            juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (0, 44, W, 12);
            for (float x = -40.0f + std::fmod (time * 40.0f, 32.0f); x < (float) W; x += 32.0f)
            {
                g.setColour (Colour (0xffffd400).withAlpha (alarm * (0.6f + 0.4f * std::sin (time * 8.0f))));
                g.drawLine (x, 58.0f, x + 16.0f, 42.0f, 9.0f);
            }
        }
        if (theme == hardMode)
            for (int i = 0; i < 14; ++i)
            {
                const float seed = std::fmod ((float) i * 0.6180339f, 1.0f);
                const float u = std::fmod (time * (0.18f + seed * 0.1f) + seed, 1.0f);
                const float r = 6.0f + u * 24.0f + shownLevel * 14.0f;
                g.setColour (liquid.withAlpha (0.14f * s * (1.0f - u)));
                g.fillEllipse (cupO.x + (seed - 0.5f) * 150.0f + std::sin (u * 7.0f + (float) i) * 20.0f - r,
                               cupO.y - u * 170.0f - r, r * 2, r * 2);
            }
    }

    // destellos que titilan (no en HARD ni despues de explotar)
    if (theme != hardMode && blast < 0.0f)
        for (int i = 0; i < 18; ++i)
        {
            const float sx = std::fmod ((float) i * 0.6180339f + 0.13f, 1.0f) * (float) W;
            const float sy = 56.0f + std::fmod ((float) i * 0.381f, 1.0f) * (floorY - 90.0f);
            const float tw = juce::jmax (0.0f, std::sin (time * (1.3f + (float) (i % 4) * 0.4f) + (float) i * 1.9f));
            const float len = tw * tw * (3.0f + shownLevel * 9.0f + beat * 3.0f);
            g.setColour (Colours::white.withAlpha (tw * 0.7f));
            g.drawLine (sx - len, sy, sx + len, sy, 1.2f);
            g.drawLine (sx, sy - len, sx, sy + len, 1.2f);
        }

    // vinieta: centra la mirada en el vaso
    {
        juce::ColourGradient v (Colours::transparentBlack, (float) W * 0.5f, 170.0f,
                                Colours::black.withAlpha (0.32f), 0.0f, 170.0f, true);
        v.addColour (0.55, Colours::transparentBlack);
        g.setGradientFill (v);
        g.fillRect (0.0f, 44.0f, (float) W, panelY - 44.0f);
    }

    // botones de tema: brillo al pasar el mouse
    for (int i = 0; i < 5; ++i)
        if (hover[(size_t) i] > 0.02f)
        {
            const float a = hover[(size_t) i];
            g.setColour (liquidL.withAlpha (a));
            g.drawRoundedRectangle (themeButton (i).expanded (3.0f * a), 14.0f, 1.5f);
        }

    // pico retenido en los medidores
    if (peakHold > 0.03f)
        for (float x : { 399.0f, 553.0f })
        {
            g.setColour (Colours::white);
            g.fillRect (x - 2.0f, (float) H - 10.0f - juce::jmin (1.0f, peakHold * 1.4f) * 176.0f, 12.0f, 2.5f);
        }

    // cartel animado al cargar un preset
    if (banner > 0.0f && shownPreset >= 0)
    {
        const float in = juce::jlimit (0.0f, 1.0f, (1.6f - banner) * 6.0f);
        const float a = juce::jlimit (0.0f, 1.0f, banner * 3.0f);
        const float ease = 1.0f - (1.0f - in) * (1.0f - in) * (1.0f - in);
        auto box = juce::Rectangle<float> (250.0f, 40.0f).withCentre ({ (float) W * 0.5f, 40.0f + ease * 46.0f });
        g.setColour (Colours::black.withAlpha (0.4f * a));
        g.fillRoundedRectangle (box.translated (3.0f, 6.0f), 20.0f);
        g.setColour (ink.withAlpha (0.88f * a));
        g.fillRoundedRectangle (box, 20.0f);
        g.setColour (liquidL.withAlpha (a));
        g.drawRoundedRectangle (box, 20.0f, 2.0f);
        g.setFont (juce::Font (juce::FontOptions (18.0f, juce::Font::bold)));
        g.drawText (DeepSpillProcessor::presetNames()[shownPreset], box.toNearestInt(), juce::Justification::centred);
    }

    // aviso de saturacion: la salida llego a 0 dB
    if (clip > 0.0f)
    {
        g.setColour (Colour (0xffff3b30).withAlpha (clip));
        g.drawRect (juce::Rectangle<float> (0.0f, 44.0f, (float) W, (float) H - 44.0f), 3.0f);
        g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
        g.drawText ("CLIP - baja OUTPUT", W - 200, 78, 186, 20, juce::Justification::centredRight);
    }

    if (blast > 0.4f) // brasas flotando y grietas en el piso
    {
        const Point<float> o ((float) W * 0.5f + (theme == antiMatter ? 30.0f : 60.0f), floorY + 16.0f);
        const float grow = juce::jmin (1.0f, (blast - 0.4f) * 2.0f);
        for (int i = 0; i < 9; ++i)
        {
            const float dir = i % 2 ? 1.0f : -1.0f;
            juce::Path crack;
            Point<float> p = o;
            crack.startNewSubPath (p);
            for (int k = 1; k <= 6; ++k)
            {
                p += { dir * (14.0f + (float) ((i * 13 + k * 7) % 30)) * grow,
                       (float) ((i * 5 + k * 11) % 13 - 6) + (float) (i - 4) * 0.8f };
                p.y = juce::jlimit (floorY, panelY - 3.0f, p.y);
                crack.lineTo (p);
            }
            g.setColour (liquid.withAlpha (0.35f + 0.25f * std::sin (time * 5.0f + (float) i)));
            g.strokePath (crack, juce::PathStrokeType (4.0f));
            g.setColour (liquidL.withAlpha (0.9f * grow));
            g.strokePath (crack, juce::PathStrokeType (1.2f));
        }
        for (int i = 0; i < 46; ++i)
        {
            const float seed = std::fmod ((float) i * 0.6180339f, 1.0f);
            const float u = std::fmod (time * (0.1f + seed * 0.18f) + seed * 5.0f, 1.0f);
            const float x = seed * (float) W + std::sin (time * 1.6f + (float) i) * 18.0f;
            const float y = panelY - 8.0f - u * (panelY - 70.0f);
            const float rr = (1.0f + seed * 2.4f) * (1.0f - u * 0.6f);
            g.setColour (liquid.withAlpha (0.3f * (1.0f - u) * grow));
            g.fillEllipse (x - rr * 2.5f, y - rr * 2.5f, rr * 5.0f, rr * 5.0f);
            g.setColour (liquidL.withAlpha ((1.0f - u) * grow));
            g.fillEllipse (x - rr, y - rr, rr * 2.0f, rr * 2.0f);
        }
    }

    // medidores LED a los costados del TRIGGER
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < 16; ++i)
        {
            const bool on = (float) i / 16.0f < shownLevel * 1.4f;
            g.setColour ((i > 12 ? Colour (0xffff5a4f) : (i > 8 ? Colours::white : liquidL)).withAlpha (on ? 0.95f : 0.12f));
            g.fillRoundedRectangle (side == 0 ? 399.0f : 553.0f, (float) H - 18.0f - (float) i * 11.0f, 8.0f, 8.0f, 2.0f);
        }

    // sombras bajo la barra superior y sobre el panel
    for (float y : { 44.0f, panelY })
    {
        g.setGradientFill (juce::ColourGradient (Colours::black.withAlpha (0.45f), 0.0f, y,
                                                 Colours::transparentBlack, 0.0f, y + 14.0f, false));
        g.fillRect (0.0f, y, (float) W, 14.0f);
    }

    // onda de audio sobre el panel
    for (int pass = 0; pass < 2; ++pass)
    {
        juce::Path wave;
        for (int i = 0; i < (int) hist.size(); ++i)
        {
            const float x = (float) W * (float) i / (float) (hist.size() - 1);
            const float amp = hist[(size_t) i] * (pass == 0 ? 20.0f : 11.0f);
            const float y = panelY + std::sin ((float) i * 0.55f - time * (pass == 0 ? 7.0f : -5.0f)) * amp;
            if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
        }
        g.setColour ((pass == 0 ? liquid : liquidL).withAlpha (pass == 0 ? 0.85f : 0.5f));
        g.strokePath (wave, juce::PathStrokeType (pass == 0 ? 3.0f : 1.5f, juce::PathStrokeType::curved));
    }

    // ondas expansivas desde SPILL en cada golpe
    for (auto& w : waves)
    {
        const float u = w.age / 0.7f;
        const float r = 56.0f + u * 90.0f;
        g.setColour (liquidL.withAlpha (0.5f * (1.0f - u)));
        g.drawEllipse (knobs[0].cx - r, knobs[0].cy - r, r * 2, r * 2, 0.5f + 3.5f * (1.0f - u));
    }

    // burbujas: mas SPILL, mas burbujas; con el audio se inflan
    for (int i = 0; i < (int) (s * 36.0f); ++i)
    {
        const float seed = std::fmod ((float) i * 0.6180339f, 1.0f);
        const float up = std::fmod (time * (0.08f + seed * 0.12f) + seed * 7.0f, 1.0f);
        const float x = seed * (float) W + std::sin (time * 2.0f + (float) i) * 9.0f;
        const float y = floorY - up * (floorY - 60.0f);
        const float r = (2.0f + seed * 3.0f) * (1.0f + shownLevel * 1.6f);
        g.setColour (liquidL.withAlpha (0.45f * (1.0f - up)));
        g.drawEllipse (x - r, y - r, r * 2, r * 2, 1.5f);
    }

    // destello de las perillas y luz de la barra superior
    for (auto& kb : knobs)
    {
        const float kick = (float) kb.slider.getProperties().getWithDefault ("kick", 0.0f);
        if (kick < 0.02f || ! kb.slider.isVisible()) continue;
        const float r = (float) kb.slider.getWidth() * 0.5f + (1.0f - kick) * 12.0f;
        g.setColour (liquidL.withAlpha (kick * 0.8f));
        g.drawEllipse (kb.cx - r, kb.cy - r, r * 2, r * 2, 2.0f);
    }
    g.setColour (liquidL.withAlpha (0.25f + 0.75f * beat));
    g.fillRect ((float) W * 0.5f * (1.0f - shownLevel), 42.0f, (float) W * shownLevel, 2.0f + beat * 2.0f);

    // marcas alrededor de SPILL: se encienden con el nivel y bailan con el audio
    for (int i = 0; i <= 24 && intro > 0.5f; ++i)
    {
        const float f = (float) i / 24.0f;
        const float a = juce::degreesToRadians (225.0f + 270.0f * f);
        const bool lit = f <= s && s > 0.0f;
        const float len = 4.0f + (lit ? shownLevel * 9.0f * (0.6f + 0.4f * std::sin (time * 11.0f + (float) i)) : 0.0f);
        const Point<float> dir (std::sin (a), -std::cos (a)), c (knobs[0].cx, knobs[0].cy);
        g.setColour (liquidL.withAlpha (lit ? 0.95f : 0.22f));
        g.drawLine ({ c + dir * 57.0f, c + dir * (57.0f + len) }, 2.5f);
    }

    // ---------- knob labels ----------
    for (auto& kb : knobs)
    {
        if (! kb.slider.isVisible()) continue;
        const float bottom = kb.cy + (float) kb.slider.getHeight() * 0.5f;
        g.setFont (juce::Font (juce::FontOptions (kb.big ? 13.0f : 11.0f, juce::Font::bold)));
        g.setColour (Colours::black.withAlpha (0.8f));
        g.drawText (kb.label, (int) kb.cx - 49, (int) bottom + 3, 100, 16, juce::Justification::centred);
        g.setColour (liquidL);
        g.setFont (juce::Font (juce::FontOptions (kb.big ? 13.0f : 11.0f, juce::Font::bold)));
        g.drawText (kb.label, (int) kb.cx - 50, (int) bottom + 1, 100, 16, juce::Justification::centred);
        g.setColour (Colours::white.withAlpha (0.85f));
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        g.drawText (kb.slider.getTextFromValue (kb.slider.getValue()),
                    (int) kb.cx - 50, (int) bottom + 15, 100, 16, juce::Justification::centred);

        if (kb.slider.isMouseButtonDown())
        {
            const auto text = kb.slider.getTextFromValue (kb.slider.getValue());
            auto box = juce::Rectangle<float> (84.0f, 26.0f).withCentre ({ kb.cx, kb.cy - (float) kb.slider.getHeight() * 0.5f - 20.0f });
            juce::Path tail;
            tail.addTriangle (kb.cx - 6.0f, box.getBottom(), kb.cx + 6.0f, box.getBottom(), kb.cx, box.getBottom() + 7.0f);
            g.setColour (liquidL);
            g.fillRoundedRectangle (box, 9.0f);
            g.fillPath (tail);
            g.setColour (ink);
            g.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));
            g.drawText (text, box.toNearestInt(), juce::Justification::centred);
        }
    }
}

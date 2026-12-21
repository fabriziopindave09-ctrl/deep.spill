#include "PluginEditor.h"
#include <cmath>

using juce::Colour;
namespace Colours = juce::Colours;
using juce::Point;

namespace
{
    const Colour ink      (0xff14202b);
    const Colour wallA    (0xffb04a32);
    const Colour wallB    (0xff93402c);
    const Colour wallC    (0xffc25c3e);
    const Colour mortar   (0xff6b5a52);
    const Colour floorC   (0xffcfd9d8);
    const Colour floorD   (0xffa9b8b8);
    const Colour liquid   (0xff8b3dff);
    const Colour liquidL  (0xffc197ff);
    const Colour liquidD  (0xff5418b5);
    const Colour accent   (0xffffc233);

    using Poly = std::vector<Point<float>>;

    // keep the part of the polygon where (y - k*(x-cx)) >= h  (the "below the waterline" side)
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

    void drawIce (juce::Graphics& g, Point<float> c, float size, float rot)
    {
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (rot, c.x, c.y));
        auto r = juce::Rectangle<float> (size, size).withCentre (c);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (juce::Colour (0xffd8f4ff).withAlpha (0.8f));
        g.fillRoundedRectangle (r.reduced (size * 0.18f).translated (-size * 0.08f, -size * 0.08f), 3.0f);
        g.setColour (ink);
        g.drawRoundedRectangle (r, 4.0f, 2.5f);
        g.setColour (juce::Colours::white);
        g.drawLine (r.getX() + 5, r.getY() + 5, r.getX() + 5, r.getY() + size * 0.5f, 2.0f);
        g.restoreState();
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
}

void KnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                        float pos, float startAngle, float endAngle, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = startAngle + pos * (endAngle - startAngle);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r, r, 0, startAngle, endAngle, true);
    g.setColour (Colour (0xff24103f));
    g.strokePath (track, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path val;
    val.addCentredArc (c.x, c.y, r, r, 0, startAngle, ang, true);
    g.setColour (liquid);
    g.strokePath (val, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float kr = r - 11.0f;
    g.setGradientFill (juce::ColourGradient (Colour (0xffb98cff), c.x - kr * 0.4f, c.y - kr * 0.5f,
                                             Colour (0xff4a14a8), c.x + kr * 0.6f, c.y + kr * 0.7f, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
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
    : AudioProcessorEditor (&p), proc (p),
      attachment (p.apvts, "spill", knob)
{
    setSize (W, H);
    setResizable (false, false);

    knob.setLookAndFeel (&lnf);
    knob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    knob.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    knob.setDoubleClickReturnValue (true, 0.0);
    knob.setMouseDragSensitivity (220);
    addAndMakeVisible (knob);

    shownSpill = (float) knob.getValue();
    startTimerHz (60);
}

DeepSpillEditor::~DeepSpillEditor()
{
    knob.setLookAndFeel (nullptr);
}

void DeepSpillEditor::resized()
{
    knob.setBounds ((W - 96) / 2, 322, 96, 96);
}

void DeepSpillEditor::timerCallback()
{
    const float target = (float) knob.getValue();
    const float prev = shownSpill;
    shownSpill += (target - shownSpill) * 0.22f;
    const float vel = shownSpill - prev;

    // spring-damper for liquid surface slosh, kicked by cup motion
    sloshVel += (-60.0f * slosh - 6.0f * sloshVel) / 60.0f - vel * 0.045f;
    slosh += sloshVel / 60.0f;
    slosh = juce::jlimit (-0.45f, 0.45f, slosh);

    time += 1.0f / 60.0f;
    repaint();
}

void DeepSpillEditor::paint (juce::Graphics& g)
{
    drawScene (g);
}

void DeepSpillEditor::drawScene (juce::Graphics& g)
{
    const float spill = shownSpill;
    const float s = spill / 100.0f;
    const float floorY = 292.0f;

    // ---------- background ----------
    g.fillAll (ink);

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
            { const int hsh = (((int) std::floor (x / bw) * 7 + row * 13) % 3 + 3) % 3;
              g.setColour (hsh == 0 ? wallB : (hsh == 1 ? wallA : wallC)); }
            auto r = juce::Rectangle<float> (x + 2, y + 2, bw - 4, juce::jmin (bh - 4, floorY - y - 2));
            g.fillRoundedRectangle (r, 2.0f);
        }
    }

    // violet liquid running down the wall as the knob goes up
    if (s > 0.05f)
    {
        const float wallTop = 44.0f;
        const float wallH = floorY - wallTop;
        g.setColour (ink);
        g.fillRect (0.0f, wallTop, (float) W, 3.0f + s * 13.0f);
        g.setColour (liquid);
        g.fillRect (0.0f, wallTop, (float) W, 1.0f + s * 11.0f);

        for (int i = 0; i < 16; ++i)
        {
            const float hx = std::fmod ((float) i * 0.6180339f, 1.0f);
            const float x = 14.0f + hx * (W - 28.0f);
            const float w = 6.0f + std::fmod (i * 0.37f, 1.0f) * 9.0f;
            const float t0 = 0.05f + 0.055f * (float) ((i * 5) % 16);
            const float speed = 0.9f + std::fmod (i * 0.53f, 1.0f) * 1.6f;
            const float p = juce::jlimit (0.0f, 1.0f, (s - t0) * speed * 2.2f);
            if (p <= 0.0f) continue;
            const float len = 12.0f + p * (wallH - 14.0f);
            const float xw = x + std::sin (time * 1.2f + i) * 0.6f;

            juce::Path d;
            d.addRoundedRectangle (xw - w * 0.5f, wallTop, w, len, w * 0.5f);
            d.addEllipse (xw - w * 0.5f - 1.5f, wallTop + len - w * 0.5f - 1.0f, w + 3.0f, w + 3.0f);
            g.setColour (ink);
            g.strokePath (d, juce::PathStrokeType (3.0f));
            g.setColour (liquid);
            g.fillPath (d);
            g.setColour (liquidL.withAlpha (0.6f));
            g.fillRect (xw - w * 0.25f, wallTop + 4.0f, 2.0f, juce::jmax (0.0f, len - w - 4.0f));
        }
    }

    // floor tiles
    g.setColour (floorC);
    g.fillRect (0.0f, floorY, (float) W, 322.0f - floorY);
    g.setColour (floorD);
    for (float x = -20; x < W; x += 90) g.drawLine (x, floorY, x - 24, 322.0f, 2.0f);
    g.setColour (ink);
    g.drawLine (0, floorY, (float) W, floorY, 3.0f);

    // bottom control panel
    g.setColour (Colour (0xff1a0d2e));
    g.fillRect (0, 322, W, H - 322);
    g.setColour (ink);
    g.drawLine (0, 322.0f, (float) W, 322.0f, 3.0f);

    // top bar
    g.setColour (ink);
    g.fillRect (0, 0, W, 44);
    g.setColour (liquidL);
    g.setFont (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)));
    g.drawText ("DEEP SPILL", 14, 6, 200, 32, juce::Justification::centredLeft);

    const float oz = 16.0f * (1.0f - s);
    g.setColour (juce::Colours::white.withAlpha (0.85f));
    g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    g.drawText ("IN THE CUP  " + juce::String (oz, 1) + " oz", W - 330, 6, 170, 32, juce::Justification::centredRight);
    g.drawText ("SPILLED  " + juce::String ((int) std::round (spill)) + " %", W - 150, 6, 140, 32, juce::Justification::centredRight);

    // ---------- puddle ----------
    const Point<float> pivot (250.0f, floorY + 16.0f);
    {
        const float sp = std::pow (s, 0.7f);
        const float pw = 14.0f + sp * 400.0f;
        const float ph = 4.0f + sp * 36.0f;
        juce::Rectangle<float> pr (pivot.x + 40.0f - pw * 0.25f, pivot.y - ph * 0.5f + 8.0f, pw, ph);
        g.setColour (ink);
        g.fillEllipse (pr.expanded (3.0f));
        g.setColour (liquid);
        g.fillEllipse (pr);
        g.setColour (liquidD.withAlpha (0.7f));
        g.fillEllipse (pr.reduced (pr.getWidth() * 0.18f, pr.getHeight() * 0.28f).translated (0, pr.getHeight() * 0.12f));
    }

    // ---------- cup ----------
    const float theta = juce::degreesToRadians (84.0f) * std::pow (s, 0.9f);
    const float ct = std::cos (theta), st = std::sin (theta);

    auto xf = [&] (float lx, float ly) -> Point<float>
    {
        return { pivot.x + lx * ct - ly * st, pivot.y + lx * st + ly * ct };
    };

    const Poly cup { xf (-90, 0), xf (0, 0), xf (15, -150), xf (-105, -150) };
    const float cupArea = area (cup);

    const float cx = (cup[0].x + cup[1].x) * 0.5f;
    const float k = std::tan (slosh);

    const float target = 0.78f * cupArea * (1.0f - s);

    // binary search the water level for the required area
    float lo = -400.0f, hi = 800.0f;
    for (int i = 0; i < 28; ++i)
    {
        const float mid = (lo + hi) * 0.5f;
        if (area (clipBelow (cup, mid, k, cx)) > target) lo = mid; else hi = mid;
    }
    float level = (lo + hi) * 0.5f;
    // never above the lowest rim corner
    const auto lipPt = cup[2].y > cup[3].y ? cup[2] : cup[3];
    level = juce::jmax (level, (lipPt.y - k * (lipPt.x - cx)));

    Poly liq = clipBelow (cup, level, k, cx);
    const bool hasLiquid = area (liq) > 20.0f && target > 20.0f;

    // pour stream from the lip
    const bool atLip = hasLiquid && std::abs ((lipPt.y - k * (lipPt.x - cx)) - level) < 4.0f;
    if (atLip && theta > 0.12f)
    {
        const float sw = juce::jlimit (6.0f, 20.0f, 4.0f + theta * 12.0f);
        const float endY = pivot.y + 8.0f;
        juce::Path stream;
        stream.startNewSubPath (lipPt.x - 2, lipPt.y);
        stream.quadraticTo (lipPt.x + 12.0f + theta * 8.0f, lipPt.y + 6.0f,
                            lipPt.x + 14.0f + theta * 14.0f, endY);
        g.setColour (ink);
        g.strokePath (stream, juce::PathStrokeType (sw + 4.0f));
        g.setColour (liquid);
        g.strokePath (stream, juce::PathStrokeType (sw));

        // splash droplets where the stream hits the floor
        const float sx = lipPt.x + 14.0f + theta * 14.0f;
        for (int i = 0; i < 7; ++i)
        {
            const float u = std::fmod (time * 1.7f + i * 0.143f, 1.0f);
            const float dir = (i % 2 ? 1.0f : -1.0f) * (8.0f + 9.0f * i);
            const float dx = dir * u;
            const float dy = -(30.0f + 6.0f * i) * 4.0f * u * (1.0f - u);
            const float rad = 3.5f * (1.0f - u * 0.5f);
            g.setColour (ink);
            g.fillEllipse (sx + dx - rad - 1, endY + dy - rad - 1, rad * 2 + 2, rad * 2 + 2);
            g.setColour (liquid);
            g.fillEllipse (sx + dx - rad, endY + dy - rad, rad * 2, rad * 2);
        }
    }

    // glass body
    const auto cupPath = toPath (cup);
    g.setColour (Colours::white.withAlpha (0.20f));
    g.fillPath (cupPath);

    if (hasLiquid)
    {
        const auto lp = toPath (liq);
        g.saveState();
        g.reduceClipRegion (cupPath);
        g.setGradientFill (juce::ColourGradient (liquid, cup[3].x, level, liquidD, cup[0].x, pivot.y, false));
        g.fillPath (lp);

        // bubbles rising
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        for (int i = 0; i < 6; ++i)
        {
            const float ph = std::fmod (time * (0.25f + 0.07f * i) + i * 0.37f, 1.0f);
            const auto bb = liq.empty() ? Point<float>() : lp.getBounds().getCentre();
            const float bx = bb.x + std::sin (i * 2.3f + time * 1.4f) * lp.getBounds().getWidth() * 0.28f;
            const float by = lp.getBounds().getBottom() - ph * lp.getBounds().getHeight();
            g.drawEllipse (bx - 3, by - 3, 6, 6, 1.5f);
        }

        // ice cubes floating at the surface (they slide to the lip and fall out as it spills)
        {
            const float restX[3] = { -0.28f, 0.05f, 0.30f };
            const float thr[3]   = { 0.45f, 0.60f, 0.75f };
            const auto lb = lp.getBounds();
            for (int i = 0; i < 3; ++i)
            {
                if (s >= thr[i]) continue;
                const float t = juce::jlimit (0.0f, 1.0f, (s - (thr[i] - 0.15f)) / 0.15f);
                float x = lb.getCentreX() + restX[i] * lb.getWidth();
                x += (lipPt.x - 16.0f - x) * t * t;
                const float bob = std::sin (time * 1.6f + i * 2.1f) * 2.0f;
                const float y = level + k * (x - cx) + bob + 2.0f;
                drawIce (g, { x, y }, 24.0f, slosh * 1.5f + theta * 0.4f + i * 0.6f + bob * 0.05f);
            }
        }

        // surface line
        g.setColour (Colours::white.withAlpha (0.7f));
        g.drawLine (cup[0].x - 200, level + k * (cup[0].x - 200 - cx),
                    cup[1].x + 200, level + k * (cup[1].x + 200 - cx), 2.0f);
        g.restoreState();
    }

    // outline + highlight + rim
    g.setColour (ink);
    g.strokePath (cupPath, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    {
        auto h1 = xf (-78, -14), h2 = xf (-90, -120);
        g.setColour (Colours::white.withAlpha (0.55f));
        g.drawLine (h1.x, h1.y, h2.x, h2.y, 4.0f);
    }

    // ice cubes that fell out of the cup
    {
        const float thr[3] = { 0.45f, 0.60f, 0.75f };
        for (int i = 0; i < 3; ++i)
        {
            if (s < thr[i]) continue;
            const float u = juce::jlimit (0.0f, 1.0f, (s - thr[i]) / 0.10f);
            const Point<float> land (pivot.x + 120.0f + i * 55.0f, pivot.y + 2.0f + (i % 2) * 7.0f);
            const Point<float> from (lipPt.x - 6.0f, lipPt.y);
            const float e = u * u;
            Point<float> pos (from.x + (land.x - from.x) * u,
                              from.y + (land.y - from.y) * e - std::sin (u * juce::MathConstants<float>::pi) * 26.0f);
            drawIce (g, pos, 24.0f, u * 3.5f + i);
        }
    }

    // ---------- knob label ----------
    g.setColour (liquidL);
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText ("SPILL", (W - 96) / 2, 416, 96, 18, juce::Justification::centred);
    g.setColour (juce::Colours::white);
    g.drawText (juce::String ((int) std::round ((float) knob.getValue())), (W - 96) / 2 - 70, 360, 60, 20,
                juce::Justification::centredRight);
}

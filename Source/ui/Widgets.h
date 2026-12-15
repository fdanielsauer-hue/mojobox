#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "MojoLookAndFeel.h"
#include <cmath>
#include <functional>

// Drehknopf: rotary, ohne Textfeld, Wert erscheint als Blase beim Ziehen/Ueberfahren.
class MojoKnob final : public juce::Slider
{
public:
    MojoKnob (int numTicks, float knobRatio = 0.74f)
        : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox)
    {
        getProperties().set ("ticks", numTicks);
        getProperties().set ("knobRatio", knobRatio);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        setMouseDragSensitivity (220);
        setVelocityModeParameters (0.6, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
        setScrollWheelEnabled (true);
    }
};

// Schiebeschalter (senkrecht). Oben = "an" (bzw. bei invertedLook = aus).
class SlideSwitch final : public juce::Button
{
public:
    explicit SlideSwitch (bool invertedLookToUse = false) : juce::Button ({}), invertedLook (invertedLookToUse)
    {
        setClickingTogglesState (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paintButton (juce::Graphics& g, bool, bool down) override
    {
        using namespace juce;
        const auto b = getLocalBounds().toFloat();
        const bool up = getToggleState() != invertedLook;

        // Schlitz in der Frontplatte
        const float sw = b.getWidth() * 0.36f;
        auto slot = Rectangle<float> (sw, b.getHeight() * 0.86f).withCentre (b.getCentre());
        g.setColour (Colour (0x80ffffff));
        g.fillRoundedRectangle (slot.translated (0, 1.0f), 2.0f);
        g.setColour (Colour (0xff0b0b0b));
        g.fillRoundedRectangle (slot, 2.0f);
        g.setColour (Colour (0xff2a2a2a));
        g.drawRoundedRectangle (slot.reduced (1.0f), 1.5f, 0.8f);

        // Schiebeknopf: geriffeltes Metall
        const float kw = b.getWidth() * 0.82f, kh = b.getHeight() * 0.40f;
        const float ky = up ? slot.getY() + 1.5f : slot.getBottom() - kh - 1.5f;
        auto knob = Rectangle<float> (kw, kh).withCentre ({ b.getCentreX(), ky + kh * 0.5f });
        if (down) knob = knob.translated (0, up ? 0.8f : -0.8f);

        g.setColour (Colour (0x55000000));
        g.fillRoundedRectangle (knob.translated (0.8f, 2.0f), 2.5f);

        ColourGradient body (Colour (0xffe9e9e7), knob.getX(), knob.getY(),
                             Colour (0xff8c8c8a), knob.getX(), knob.getBottom(), false);
        body.addColour (0.5, Colour (0xffc4c4c2));
        g.setGradientFill (body);
        g.fillRoundedRectangle (knob, 2.5f);

        const int ribs = 6;
        for (int i = 0; i < ribs; ++i)
        {
            const float yy = knob.getY() + kh * (0.18f + 0.64f * (float) i / (float) (ribs - 1));
            g.setColour (Colour (0x77000000));
            g.drawLine (knob.getX() + 2.5f, yy, knob.getRight() - 2.5f, yy, 1.0f);
            g.setColour (Colour (0x99ffffff));
            g.drawLine (knob.getX() + 2.5f, yy + 1.0f, knob.getRight() - 2.5f, yy + 1.0f, 0.8f);
        }
        g.setColour (Colour (0xff3d3d3d));
        g.drawRoundedRectangle (knob, 2.5f, 1.0f);
    }

private:
    bool invertedLook;
};

// Kippschalter mit Hebel, optional mit Kontroll-LED rechts daneben.
class ToggleSwitch final : public juce::Button
{
public:
    explicit ToggleSwitch (bool withLedToUse) : juce::Button ({}), withLed (withLedToUse)
    {
        setClickingTogglesState (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paintButton (juce::Graphics& g, bool, bool) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        auto sw = withLed ? b.removeFromLeft (b.getHeight() * 0.62f) : b;
        const bool on = getToggleState();
        const auto c = sw.getCentre();
        const float rr = jmin (sw.getWidth(), sw.getHeight()) * 0.30f;

        // Ueberwurfmutter
        g.setColour (Colour (0x55000000));
        g.fillEllipse (Rectangle<float> (rr * 2.3f, rr * 2.3f).withCentre (c.translated (0.8f, 2.0f)));
        ColourGradient nut (Colour (0xfff2f2f0), c.x - rr, c.y - rr, Colour (0xff6e6e6c), c.x + rr, c.y + rr, false);
        g.setGradientFill (nut);
        g.fillEllipse (Rectangle<float> (rr * 2.2f, rr * 2.2f).withCentre (c));
        g.setColour (Colour (0xff404040));
        g.drawEllipse (Rectangle<float> (rr * 2.2f, rr * 2.2f).withCentre (c), 0.9f);
        g.setColour (Colour (0xff202020));
        g.fillEllipse (Rectangle<float> (rr * 1.05f, rr * 1.05f).withCentre (c));

        // Hebel (verjuengt, Spitze verdickt)
        const float dir = on ? -1.0f : 1.0f;
        const float len = sw.getHeight() * 0.40f;
        const Point<float> tip (c.x, c.y + dir * len);
        Path lever;
        const float wBase = rr * 0.50f, wTip = rr * 0.38f;
        lever.startNewSubPath (c.x - wBase, c.y);
        lever.lineTo (tip.x - wTip, tip.y);
        lever.lineTo (tip.x + wTip, tip.y);
        lever.lineTo (c.x + wBase, c.y);
        lever.closeSubPath();
        g.setColour (Colour (0x55000000));
        g.fillPath (lever, AffineTransform::translation (1.5f, 2.5f));
        ColourGradient metal (Colour (0xff7a7a78), c.x - wBase, c.y, Colour (0xff7a7a78), c.x + wBase, c.y, false);
        metal.addColour (0.35, Colour (0xfffafafa));
        metal.addColour (0.7, Colour (0xffb0b0ae));
        g.setGradientFill (metal);
        g.fillPath (lever);
        const float tr = rr * 0.55f;
        auto tipBall = Rectangle<float> (tr * 2.0f, tr * 2.0f).withCentre (tip);
        g.setColour (Colour (0x55000000));
        g.fillEllipse (tipBall.translated (1.5f, 2.5f));
        ColourGradient ball (Colour (0xffffffff), tipBall.getX() + tr * 0.6f, tipBall.getY() + tr * 0.5f,
                             Colour (0xff6a6a68), tipBall.getRight(), tipBall.getBottom(), true);
        g.setGradientFill (ball);
        g.fillEllipse (tipBall);
        g.setColour (Colour (0xff4a4a4a));
        g.drawEllipse (tipBall, 0.7f);

        if (withLed)
        {
            const float lr = jmin (b.getWidth(), b.getHeight()) * 0.16f;
            const auto lc = Point<float> (b.getX() + b.getWidth() * 0.5f, b.getCentreY());
            auto led = Rectangle<float> (lr * 2.0f, lr * 2.0f).withCentre (lc);
            // Fassung
            g.setColour (Colour (0xff1a1a1a));
            g.fillEllipse (led.expanded (lr * 0.45f));
            g.setColour (Colour (0x90ffffff));
            g.drawEllipse (led.expanded (lr * 0.45f).translated (0, 0.6f), 0.7f);
            if (on)
            {
                ColourGradient glow (Colour (0x90ff3a20), lc.x, lc.y, Colour (0x00ff3a20), lc.x + lr * 3.2f, lc.y, true);
                g.setGradientFill (glow);
                g.fillEllipse (led.expanded (lr * 2.2f));
                ColourGradient lamp (Colour (0xffffd2b0), lc.x - lr * 0.3f, lc.y - lr * 0.35f, Colour (0xffe0281a), lc.x + lr, lc.y + lr, true);
                g.setGradientFill (lamp);
            }
            else
            {
                ColourGradient lamp (Colour (0xff8a3a30), lc.x - lr * 0.3f, lc.y - lr * 0.35f, Colour (0xff3a0e0a), lc.x + lr, lc.y + lr, true);
                g.setGradientFill (lamp);
            }
            g.fillEllipse (led);
        }
    }

private:
    bool withLed;
};

// Analoges VU-Meter mit Zeiger. Liefert levelSource() den Effektivwert (linear) und einen
// Zaehler, der sich bei jedem Audio-Block aendert. Zeigertraegheit nach VU-Norm (~300 ms).
class VuMeter final : public juce::Component, private juce::Timer
{
public:
    std::function<float()> levelSource;
    std::function<juce::uint32()> counterSource;
    juce::String sourceLabel { "OUTPUT" };

    explicit VuMeter (MojoLookAndFeel& lnfToUse) : lnf (lnfToUse)
    {
        setOpaque (false);
        lastTime = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (30);
    }

    void setSourceLabel (const juce::String& s) { sourceLabel = s; face = {}; repaint(); }

    // Skalenposition 0..1 fuer einen VU-Wert (dB): linear in der Spannung wie beim echten Messwerk
    static float scalePos (float vu)
    {
        const float lo = std::pow (10.0f, -20.0f / 20.0f), hi = std::pow (10.0f, 3.0f / 20.0f);
        return (std::pow (10.0f, vu / 20.0f) - lo) / (hi - lo);
    }

    void paint (juce::Graphics& g) override
    {
        const float ps = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (face.isNull() || std::abs (ps - faceScale) > 0.01f)
            renderFace (ps);
        g.drawImageTransformed (face, juce::AffineTransform::scale (1.0f / faceScale));

        // Zeiger
        using namespace juce;
        const auto geo = geometry();
        const float a = angleFor (needle);
        const Point<float> dir (std::sin (a), -std::cos (a));
        const auto p0 = geo.pivot + dir * (geo.radius * 0.30f);
        const auto p1 = geo.pivot + dir * (geo.radius * 1.10f);
        g.saveState();
        g.reduceClipRegion (geo.window.toNearestInt());
        g.setColour (Colour (0x30000000));
        g.drawLine (Line<float> (p0.translated (2.5f, 3.0f), p1.translated (2.5f, 3.0f)), 1.6f);
        g.setColour (Colour (0xff141414));
        g.drawLine (Line<float> (p0, p1), 1.3f);
        g.restoreState();

        // Abdeckung unten (Messwerk) und Glasreflex
        drawCover (g, geo);
    }

    void resized() override { face = {}; }

private:
    struct Geo { juce::Rectangle<float> outer, window; juce::Point<float> pivot; float radius; };

    Geo geometry() const
    {
        Geo geo;
        geo.outer = getLocalBounds().toFloat();
        geo.window = geo.outer.reduced (geo.outer.getHeight() * 0.075f);
        geo.radius = geo.window.getHeight() * 0.98f;
        geo.pivot = { geo.window.getCentreX(), geo.window.getBottom() + geo.window.getHeight() * 0.16f };
        return geo;
    }

    static float angleFor (float pos)
    {
        const float span = juce::degreesToRadians (47.0f);
        return -span + 2.0f * span * pos;
    }

    void timerCallback() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        double dt = (now - lastTime) * 0.001;
        lastTime = now;
        dt = juce::jlimit (0.0, 0.2, dt);

        float level = levelSource ? levelSource() : 0.0f;
        const juce::uint32 cnt = counterSource ? counterSource() : 0;
        if (cnt != lastCounter) { lastCounter = cnt; staleTime = 0.0; }
        else staleTime += dt;
        if (staleTime > 0.3) level = 0.0f;    // keine Audio-Bloecke mehr: Zeiger faellt zurueck

        // 0 VU = Sinus mit Spitzenpegel -18 dBFS
        const float vu = level > 1.0e-7f ? 20.0f * std::log10 (level * juce::MathConstants<float>::sqrt2) + 18.0f : -60.0f;
        const float target = juce::jlimit (-0.04f, 1.06f, scalePos (vu));

        // Zeiger als gedaempftes Feder-Masse-System (leichtes Ueberschwingen wie beim Original)
        const float wn = juce::MathConstants<float>::twoPi * 2.1f, zeta = 0.78f;
        const int steps = juce::jmax (1, (int) (dt * 1000.0));
        const float h = (float) dt / (float) steps;
        for (int i = 0; i < steps; ++i)
        {
            const float acc = wn * wn * (target - needle) - 2.0f * zeta * wn * velocity;
            velocity += acc * h;
            needle += velocity * h;
            if (needle < -0.04f) { needle = -0.04f; velocity = 0.0f; }    // Anschlag
            if (needle > 1.06f)  { needle = 1.06f;  velocity = 0.0f; }
        }
        if (std::abs (needle - drawnNeedle) > 0.0008f)
        {
            drawnNeedle = needle;
            repaint();
        }
    }

    void renderFace (float ps)
    {
        using namespace juce;
        faceScale = ps;
        face = Image (Image::ARGB, jmax (1, roundToInt ((float) getWidth() * ps)), jmax (1, roundToInt ((float) getHeight() * ps)), true);
        Graphics g (face);
        g.addTransform (AffineTransform::scale (ps));
        const auto geo = geometry();

        // Rahmen (schwarzer Kunststoff, leicht abgesetzt)
        g.setColour (Colour (0x70ffffff));
        g.drawRoundedRectangle (geo.outer.reduced (0.5f).translated (0, 0.8f), 5.0f, 1.0f);
        ColourGradient bezel (Colour (0xff2c2c2c), 0, geo.outer.getY(), Colour (0xff080808), 0, geo.outer.getBottom(), false);
        g.setGradientFill (bezel);
        g.fillRoundedRectangle (geo.outer.reduced (0.5f), 5.0f);

        // Skala: beleuchtetes Elfenbein, an den Raendern waermer
        ColourGradient lit (Colour (0xfff6ecc8), geo.window.getCentreX(), geo.window.getY() + geo.window.getHeight() * 0.55f,
                            Colour (0xffd9b974), geo.window.getX(), geo.window.getY(), true);
        g.setGradientFill (lit);
        g.fillRect (geo.window);

        const auto& pv = geo.pivot;
        auto pt = [&] (float pos, float r) { const float a = angleFor (pos); return Point<float> (pv.x + r * std::sin (a), pv.y - r * std::cos (a)); };
        const float rScale = geo.radius * 0.80f;

        // Bogen: schwarz bis 0 VU, rot (dick) darueber
        {
            Path arc;
            arc.addCentredArc (pv.x, pv.y, rScale, rScale, 0.0f, angleFor (0.0f), angleFor (scalePos (0.0f)), true);
            g.setColour (MojoColours::ink);
            g.strokePath (arc, PathStrokeType (1.2f));
            Path red;
            red.addCentredArc (pv.x, pv.y, rScale + 2.0f, rScale + 2.0f, 0.0f, angleFor (scalePos (0.0f)), angleFor (1.0f), true);
            g.setColour (MojoColours::redScale);
            g.strokePath (red, PathStrokeType (4.5f));
        }

        const int marks[] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
        g.setFont (lnf.labelFont (geo.window.getHeight() * 0.105f, true, 0.0f));
        for (int m : marks)
        {
            const float p = scalePos ((float) m);
            g.setColour (m > 0 ? MojoColours::redScale : MojoColours::ink);
            g.drawLine (Line<float> (pt (p, rScale), pt (p, rScale + geo.radius * 0.07f)), m == 0 ? 1.6f : 1.2f);
            const String txt = m > 0 ? "+" + String (m) : String (-m);
            const auto tp = pt (p, rScale + geo.radius * 0.145f);
            g.drawText (txt, Rectangle<float> (30.0f, 14.0f).withCentre (tp), Justification::centred);
        }
        // Zwischenstriche
        for (float m : { -15.0f, -8.5f, -6.0f, -4.0f, -2.5f, -1.5f, -0.5f, 0.5f, 1.5f, 2.5f })
        {
            const float p = scalePos (m);
            g.setColour (m > 0.0f ? MojoColours::redScale : MojoColours::ink);
            g.drawLine (Line<float> (pt (p, rScale), pt (p, rScale + geo.radius * 0.04f)), 0.9f);
        }
        // Prozentskala unter dem Bogen
        g.setFont (lnf.labelFont (geo.window.getHeight() * 0.07f, false, 0.0f));
        g.setColour (MojoColours::inkSoft);
        for (int pc : { 0, 20, 40, 60, 80, 100 })
        {
            const float lo = 0.1f, hi = std::pow (10.0f, 3.0f / 20.0f);
            const float p = ((float) pc / 100.0f - lo) / (hi - lo);
            if (p < 0.0f) continue;
            g.drawLine (Line<float> (pt (p, rScale - geo.radius * 0.035f), pt (p, rScale)), 0.8f);
            g.drawText (String (pc), Rectangle<float> (24.0f, 10.0f).withCentre (pt (p, rScale - geo.radius * 0.09f)), Justification::centred);
        }

        g.setColour (MojoColours::ink);
        g.setFont (lnf.labelFont (geo.window.getHeight() * 0.2f, true, 0.06f));
        g.drawText ("VU", Rectangle<float> (80.0f, 30.0f).withCentre ({ pv.x, geo.window.getY() + geo.window.getHeight() * 0.62f }), Justification::centred);
        g.setFont (lnf.labelFont (geo.window.getHeight() * 0.085f, false, 0.2f));
        g.setColour (MojoColours::inkSoft);
        g.drawText (sourceLabel, Rectangle<float> (120.0f, 12.0f).withCentre ({ pv.x, geo.window.getY() + geo.window.getHeight() * 0.76f }), Justification::centred);

        // seitliche Lichtabschattung
        ColourGradient vign (Colour (0x00000000), geo.window.getCentreX(), geo.window.getCentreY(),
                             Colour (0x30000000), geo.window.getX() - 10.0f, geo.window.getCentreY(), true);
        g.setGradientFill (vign);
        g.fillRect (geo.window);
    }

    void drawCover (juce::Graphics& g, const Geo& geo)
    {
        using namespace juce;
        // dunkle Abdeckung ueber dem Drehpunkt
        g.saveState();
        g.reduceClipRegion (geo.window.toNearestInt());
        const float cr = geo.radius * 0.30f;
        ColourGradient cov (Colour (0xff2e2e2e), geo.pivot.x, geo.pivot.y - cr, Colour (0xff0c0c0c), geo.pivot.x, geo.pivot.y, false);
        g.setGradientFill (cov);
        g.fillEllipse (Rectangle<float> (cr * 2.6f, cr * 2.0f).withCentre (geo.pivot));
        // Glasreflex
        ColourGradient glare (Colour (0x30ffffff), geo.window.getX(), geo.window.getY(),
                              Colour (0x00ffffff), geo.window.getX() + geo.window.getWidth() * 0.45f, geo.window.getY() + geo.window.getHeight() * 0.6f, false);
        g.setGradientFill (glare);
        g.fillRect (geo.window);
        g.restoreState();
        // Innenschatten des Fensters
        g.setColour (Colour (0x80000000));
        g.drawRect (geo.window, 1.5f);
    }

    MojoLookAndFeel& lnf;
    juce::Image face;
    float faceScale = 1.0f;
    float needle = -0.04f, velocity = 0.0f, drawnNeedle = -1.0f;
    double lastTime = 0.0, staleTime = 1.0;
    juce::uint32 lastCounter = 0;
};

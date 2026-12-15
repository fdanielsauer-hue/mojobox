#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "MojoLookAndFeel.h"
#include "Render.h"
#include <cmath>
#include <functional>

// Drehknopf: fotorealistisch pixelweise beleuchtet (geraendelter Stahlrand, polierte Fase,
// gedrehter Aluminiumdeckel), Skalenstriche als Gravur. Wert erscheint als Blase.
class MojoKnob final : public juce::Slider
{
public:
    MojoKnob (int numTicks, float knobRatioToUse = 0.74f)
        : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox),
          ticks (numTicks), knobRatio (knobRatioToUse)
    {
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        setMouseDragSensitivity (220);
        setVelocityModeParameters (0.6, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
        setScrollWheelEnabled (true);
        setOpaque (false);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto rp = getRotaryParameters();
        const float pos = (float) valueToProportionOfLength (getValue());
        const float a0 = rp.startAngleRadians, a1 = rp.endAngleRadians;
        const float angle = a0 + pos * (a1 - a0);
        const auto area = getLocalBounds().toFloat();
        const float R = jmin (area.getWidth(), area.getHeight()) * 0.5f;
        const auto c = area.getCentre();
        const float rk = R * knobRatio;
        auto pt = [c] (float a, float r) { return Point<float> (c.x + r * std::sin (a), c.y - r * std::cos (a)); };

        // Skalenstriche (graviert: dunkel mit Lichtkante darunter)
        for (int i = 0; i < ticks; ++i)
        {
            const float t = ticks > 1 ? (float) i / (float) (ticks - 1) : 0.0f;
            const float a = a0 + t * (a1 - a0);
            const bool major = (i == 0 || i == ticks - 1 || ((ticks % 2) == 1 && i == ticks / 2));
            const auto ln = Line<float> (pt (a, rk + R * 0.09f), pt (a, major ? R * 0.99f : R * 0.93f));
            const float wd = major ? 1.4f : 1.0f;
            g.setColour (MojoColours::engraveHi);
            g.drawLine (ln.getStartX(), ln.getStartY() + 0.8f, ln.getEndX(), ln.getEndY() + 0.8f, wd);
            g.setColour (MojoColours::ink);
            g.drawLine (ln, wd);
        }

        // Knopf als Pixelbild (Schatten, Rand, Fase, Deckel)
        const float ps = jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const float span = rk * 1.30f;            // Bildhalbbreite inkl. Schatten
        const int sizePx = jmax (4, (int) std::ceil (span * 2.0f * ps));
        if (img.isNull() || sizePx != img.getWidth() || std::abs (ps - imgScale) > 0.001f || std::abs (rk - imgRk) > 0.001f)
        {
            img = Image (Image::ARGB, sizePx, sizePx, true, SoftwareImageType());
            imgScale = ps; imgRk = rk;
            renderKnob (angle, false);
        }
        else if (std::abs (angle - imgAngle) > 1.0e-5f)
        {
            renderKnob (angle, true);
        }
        g.drawImageTransformed (img, AffineTransform::scale (1.0f / ps).translated (c.x - (float) sizePx / ps * 0.5f, c.y - (float) sizePx / ps * 0.5f));

        // Zeiger: gravierte Linie im Deckel
        const float capR = rk * 0.73f;
        const float pw = jmax (1.5f, rk * 0.06f);
        const auto p0 = pt (angle, capR * 0.22f), p1 = pt (angle, capR * 0.94f);
        g.setColour (Colour (0x70ffffff));
        g.drawLine (Line<float> (p0.translated (0.5f, 0.9f), p1.translated (0.5f, 0.9f)), pw);
        g.setColour (Colour (0xe0151515));
        g.drawLine (Line<float> (p0, p1), pw);

        if (! isEnabled())
        {
            g.setColour (Colour (0x55000000));
            g.fillEllipse (Rectangle<float> (rk * 2.0f, rk * 2.0f).withCentre (c));
        }
    }

private:
    void renderKnob (float angle, bool ringOnly)
    {
        using namespace render;
        imgAngle = angle;
        const int n = img.getWidth();
        const float rkPx = imgRk * imgScale;
        const float half = (float) n * 0.5f;
        const float px = 1.0f / rkPx;              // ein Pixel in Knopf-Einheiten
        const Light light;
        const float thetaL = std::atan2 (light.L.x, -light.L.y);
        const int teeth = juce::jlimit (36, 96, juce::roundToInt (juce::MathConstants<float>::twoPi * imgRk * 0.85f / 3.4f));
        const float toothPx = juce::MathConstants<float>::twoPi * rkPx * 0.9f / (float) teeth;
        const float toothAmp = 0.62f * smooth (2.0f, 5.0f, toothPx);   // zu feine Zaehne nicht flimmern lassen

        if (! ringOnly)
        {
            ringNoise.assign ((size_t) (rkPx * 2.0f) + 4, 0.0f);
            Rng rng (0x51ab2u + (juce::uint32) n);
            for (auto& v : ringNoise) v = rng.gauss();
            std::vector<float> tmp;
            boxBlur (ringNoise, tmp, 2);
        }

        const float capEdge = 0.73f, chamEdge = 0.81f;
        const float sideH = 0.075f;                // sichtbare Seitenwand (Blick leicht von oben)
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::readWrite);

        for (int y = 0; y < n; ++y)
        {
            const float dy = ((float) y + 0.5f - half) / rkPx;
            for (int x = 0; x < n; ++x)
            {
                const float dx = ((float) x + 0.5f - half) / rkPx;
                const float r = std::sqrt (dx * dx + dy * dy);
                if (ringOnly && (r < chamEdge - 3.0f * px || r > 1.0f + sideH + 2.0f * px))
                    continue;

                // Schatten auf der Frontplatte (weich, nach rechts unten versetzt) + Kontaktschatten
                const float sdx = dx - 0.05f, sdy = dy - 0.13f;
                const float sd = std::sqrt (sdx * sdx + sdy * sdy);
                float shadow = 0.62f * (1.0f - smooth (0.82f, 1.15f, sd));
                shadow = juce::jmax (shadow, 0.6f * (1.0f - smooth (1.0f + sideH, 1.0f + sideH + 0.07f, std::sqrt (dx * dx + (dy - sideH) * (dy - sideH)))));

                const float cov = clamp01 ((1.0f - r) * rkPx + 0.5f);
                float cr = 0, cg = 0, cb = 0;
                if (cov > 0.0f)
                {
                    const float inv = r > 1.0e-6f ? 1.0f / r : 0.0f;
                    const float ox = dx * inv, oy = dy * inv;           // radial nach aussen
                    const float theta = std::atan2 (dx, -dy);

                    // Deckel: gedrehtes Aluminium (anisotroper Reflex als "Fliege" Richtung Licht)
                    auto capShade = [&] (float& R, float& G, float& B)
                    {
                        const float d = theta - thetaL;
                        const float c2 = std::cos (d) * std::cos (d);
                        const size_t ri = (size_t) juce::jlimit (0, (int) ringNoise.size() - 1, (int) (r * rkPx * 2.0f));
                        const float rn = ringNoise[ri];
                        const float aniso = 0.26f * std::pow (c2, 3.0f) + 0.22f * std::pow (c2, 36.0f);
                        float v = 0.60f + aniso * (1.0f + 0.5f * rn) + 0.035f * rn;
                        v += 0.07f * (-(dx * 0.45f + dy * 0.7f));              // leichter Lichtverlauf
                        v -= 0.05f * smooth (0.55f, capEdge, r);                // zum Rand hin dunkler (Woelbung)
                        R = v * 0.965f; G = v * 0.968f; B = v * 0.975f;
                    };
                    // Fase: poliert, 55 Grad geneigt
                    auto chamShade = [&] (float& R, float& G, float& B)
                    {
                        const float sp = std::sin (0.96f), cp = std::cos (0.96f);
                        const V3 nn = norm ({ ox * sp, oy * sp, cp });
                        const float v = 0.06f + 0.85f * light.env (nn) + 1.1f * light.spec (nn, 70.0f);
                        R = v * 0.97f; G = v * 0.975f; B = v * 0.985f;
                    };
                    // Geraendelter Rand: Zaehne drehen mit, Licht bleibt stehen
                    auto skirtShade = [&] (float& R, float& G, float& B)
                    {
                        const float t = clamp01 ((r - chamEdge) / (1.0f - chamEdge));
                        const float phi = juce::degreesToRadians (28.0f + 52.0f * t * t);
                        const float ph = (theta - angle) * (float) teeth;
                        const float tilt = toothAmp * std::sin (ph);
                        const V3 nn = norm ({ ox * std::sin (phi) - oy * tilt, oy * std::sin (phi) + ox * tilt, std::cos (phi) });
                        const float occl = 0.78f - 0.22f * std::cos (ph) * (toothAmp / 0.62f);
                        const float v = (0.05f + 0.78f * light.env (nn) + 0.95f * light.spec (nn, 55.0f)) * occl;
                        R = v * 0.92f; G = v * 0.93f; B = v * 0.95f;
                    };

                    const float w1 = smooth (capEdge - 0.6f * px, capEdge + 0.6f * px, r);
                    const float w2 = smooth (chamEdge - 0.6f * px, chamEdge + 0.6f * px, r);
                    float r1 = 0, g1 = 0, b1 = 0, r2 = 0, g2 = 0, b2 = 0;
                    if (w1 < 1.0f) capShade (r1, g1, b1);
                    if (w1 > 0.0f && w2 < 1.0f) chamShade (r2, g2, b2);
                    if (w1 > 0.0f)
                    {
                        float r3 = 0, g3 = 0, b3 = 0;
                        if (w2 > 0.0f) skirtShade (r3, g3, b3);
                        r2 = r2 + (r3 - r2) * w2; g2 = g2 + (g3 - g2) * w2; b2 = b2 + (b3 - b2) * w2;
                    }
                    cr = r1 + (r2 - r1) * w1; cg = g1 + (g2 - g1) * w1; cb = b1 + (b2 - b1) * w1;
                    // dunkle Kante ganz aussen
                    const float edge = 1.0f - 0.35f * smooth (1.0f - 2.0f * px, 1.0f, r);
                    cr *= edge; cg *= edge; cb *= edge;
                }

                // Seitenwand unterhalb des Randes (geraendelt, nach unten dunkler)
                const float sdy2 = dy - sideH;
                const float rs = std::sqrt (dx * dx + sdy2 * sdy2);
                const float covSide = (dy > 0.0f) ? clamp01 ((1.0f - rs) * rkPx + 0.5f) : 0.0f;
                float sr = 0, sg = 0, sb = 0;
                if (covSide > 0.0f && cov < 1.0f)
                {
                    const float ths = std::atan2 (dx, -sdy2);
                    const float ph = (ths - angle) * (float) teeth;
                    const V3 nn = norm ({ dx * 0.9f, 0.55f, 0.35f });
                    const float stripe = 0.78f + 0.22f * std::sin (ph) * (toothAmp / 0.62f);
                    const float v = (0.05f + 0.45f * light.env (nn) + 0.4f * light.spec (nn, 30.0f)) * stripe
                                    * (1.0f - 0.45f * smooth (1.0f, 1.0f + sideH, r));
                    sr = v * 0.92f; sg = v * 0.93f; sb = v * 0.95f;
                }

                // Knopf ueber Seitenwand ueber Schatten (vormultipliziertes Alpha)
                const float alphaSide = covSide + shadow * (1.0f - covSide);
                const float alpha = cov + alphaSide * (1.0f - cov);
                const float outR = clamp01 (cr) * cov + clamp01 (sr) * covSide * (1.0f - cov);
                const float outG = clamp01 (cg) * cov + clamp01 (sg) * covSide * (1.0f - cov);
                const float outB = clamp01 (cb) * cov + clamp01 (sb) * covSide * (1.0f - cov);
                auto* p = (juce::PixelARGB*) bd.getPixelPointer (x, y);
                p->setARGB (toByte (alpha), toByte (outR), toByte (outG), toByte (outB));
            }
        }
    }

    int ticks;
    float knobRatio;
    juce::Image img;
    float imgScale = 0.0f, imgRk = 0.0f, imgAngle = 0.0f;
    std::vector<float> ringNoise;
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
// Skala: hinterleuchtetes Papier (orange Lampen, leichtes Schimmern), Glas mit Reflex, Chromrand.
class VuMeter final : public juce::Component, private juce::Timer
{
public:
    std::function<float()> levelSource;
    std::function<juce::uint32()> counterSource;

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
        using namespace juce;
        const float ps = jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (face.isNull() || std::abs (ps - faceScale) > 0.01f)
            renderFace (ps);
        g.drawImageTransformed (face, AffineTransform::scale (1.0f / faceScale));

        const auto geo = geometry();
        g.saveState();
        g.reduceClipRegion (geo.window.toNearestInt());

        // Schimmern der Lampen: warmes Licht, das ganz leicht lebt
        {
            const float a = 0.12f + 0.14f * shimmer;
            ColourGradient glow (Colour::fromFloatRGBA (1.0f, 0.55f, 0.12f, a), geo.window.getCentreX(), geo.window.getBottom() + geo.window.getHeight() * 0.1f,
                                 Colour::fromFloatRGBA (1.0f, 0.55f, 0.12f, 0.0f), geo.window.getCentreX(), geo.window.getY() - geo.window.getHeight() * 0.1f, true);
            g.setGradientFill (glow);
            g.fillRect (geo.window);
        }

        // Zeiger mit Schatten auf der Skala (Zeiger liegt etwas vor dem Papier)
        const float a = angleFor (needle);
        const Point<float> dir (std::sin (a), -std::cos (a));
        const auto p0 = geo.pivot + dir * (geo.radius * 0.30f);
        const auto p1 = geo.pivot + dir * (geo.radius * 1.06f);
        g.setColour (Colour (0x1e000000));
        g.drawLine (Line<float> (p0.translated (4.0f, 5.0f), p1.translated (4.0f, 5.0f)), 3.2f);
        g.setColour (Colour (0x2a000000));
        g.drawLine (Line<float> (p0.translated (3.0f, 4.0f), p1.translated (3.0f, 4.0f)), 1.6f);
        g.setColour (Colour (0xff101010));
        g.drawLine (Line<float> (p0, p1), 1.25f);
        // duenne Zeigerspitze
        g.drawLine (Line<float> (p1, geo.pivot + dir * (geo.radius * 1.10f)), 0.7f);
        g.restoreState();

        drawCoverAndGlass (g, geo);
    }

    void resized() override { face = {}; }

private:
    struct Geo { juce::Rectangle<float> outer, trim, window; juce::Point<float> pivot; float radius; };

    Geo geometry() const
    {
        Geo geo;
        geo.outer = getLocalBounds().toFloat();
        const float bez = geo.outer.getHeight() * 0.075f;
        geo.trim = geo.outer.reduced (bez * 0.72f);
        geo.window = geo.outer.reduced (bez);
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
        clock += dt;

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

        // Lampen-Schimmern: langsame, unregelmaessige Schwankung
        const float t = (float) clock;
        const float sh = 0.5f + 0.5f * (0.55f * std::sin (t * 1.37f) + 0.30f * std::sin (t * 3.11f + 1.3f) + 0.15f * std::sin (t * 7.3f + 0.4f));
        const bool shimmerChanged = std::abs (sh - shimmer) > 0.01f;
        if (shimmerChanged) shimmer = sh;

        if (std::abs (needle - drawnNeedle) > 0.0008f || shimmerChanged)
        {
            drawnNeedle = needle;
            repaint();
        }
    }

    void renderFace (float ps)
    {
        using namespace juce;
        using namespace render;
        faceScale = ps;
        const int W = jmax (1, roundToInt ((float) getWidth() * ps)), H = jmax (1, roundToInt ((float) getHeight() * ps));
        Image img (Image::ARGB, W, H, true, SoftwareImageType());
        const auto geo = geometry();

        {
            Graphics g (img);
            g.addTransform (AffineTransform::scale (ps));
            // Gehaeuse: schwarzer, satinierter Kunststoff mit Kante
            g.setColour (Colour (0x80ffffff));
            g.drawRoundedRectangle (geo.outer.reduced (0.5f).translated (0, 1.0f), 6.0f, 1.0f);
            ColourGradient bezel (Colour (0xff3a3a3a), 0, geo.outer.getY(), Colour (0xff050505), 0, geo.outer.getBottom(), false);
            bezel.addColour (0.12, Colour (0xff1c1c1c));
            g.setGradientFill (bezel);
            g.fillRoundedRectangle (geo.outer.reduced (0.5f), 6.0f);
            g.setColour (Colour (0x30ffffff));
            g.drawRoundedRectangle (geo.outer.reduced (1.5f), 5.0f, 0.8f);
            // Chromrahmen um das Fenster
            ColourGradient chrome (Colour (0xfff8f8f8), geo.trim.getX(), geo.trim.getY(), Colour (0xff505050), geo.trim.getRight(), geo.trim.getBottom(), false);
            chrome.addColour (0.35, Colour (0xff9a9a9a));
            chrome.addColour (0.55, Colour (0xffe6e6e6));
            chrome.addColour (0.8, Colour (0xff6a6a6a));
            g.setGradientFill (chrome);
            g.fillRoundedRectangle (geo.trim, 3.0f);
        }

        // Skalenpapier mit orangem Hinterlicht (pixelweise)
        {
            const auto wr = (geo.window * ps).toNearestInt().getIntersection (img.getBounds());
            Image::BitmapData bd (img, wr.getX(), wr.getY(), wr.getWidth(), wr.getHeight(), Image::BitmapData::writeOnly);
            Rng rng (0xC0FFEEu);
            ValueNoise2D fibre (wr.getWidth(), wr.getHeight(), 6.0f * ps, 77u), cloud (wr.getWidth(), wr.getHeight(), 40.0f * ps, 91u);
            for (int y = 0; y < wr.getHeight(); ++y)
            {
                const float v = ((float) y + 0.5f) / (float) wr.getHeight();
                for (int x = 0; x < wr.getWidth(); ++x)
                {
                    const float u = ((float) x + 0.5f) / (float) wr.getWidth();
                    // drei Lampen hinter der Skala (Mitte unten, links unten, rechts unten)
                    float il = 0.30f
                             + 0.95f * std::exp (-(square (u - 0.5f) / 0.16f + square (v - 1.08f) / 0.30f))
                             + 0.40f * std::exp (-(square (u - 0.14f) / 0.025f + square (v - 0.92f) / 0.09f))
                             + 0.40f * std::exp (-(square (u - 0.86f) / 0.025f + square (v - 0.92f) / 0.09f));
                    il *= 1.0f + 0.05f * cloud.at ((float) x, (float) y);
                    const float grain = 1.0f + 0.018f * rng.gauss() + 0.02f * fibre.at ((float) x, (float) y);
                    // Papier (elfenbein) x (Umgebungslicht + oranges Lampenlicht)
                    float R = 0.97f * grain * (0.36f + 1.05f * il);
                    float G = 0.90f * grain * (0.30f + 0.56f * il);
                    float B = 0.75f * grain * (0.22f + 0.16f * il);
                    // weiche Saettigung (wie Filmbelichtung)
                    R = 1.0f - std::exp (-1.55f * R); G = 1.0f - std::exp (-1.55f * G); B = 1.0f - std::exp (-1.55f * B);
                    auto* p = (PixelARGB*) bd.getPixelPointer (x, y);
                    p->setARGB (255, toByte (R * 1.08f), toByte (G * 1.08f), toByte (B * 1.08f));
                }
            }
        }

        {
            Graphics g (img);
            g.addTransform (AffineTransform::scale (ps));
            g.reduceClipRegion (geo.window.toNearestInt());
            const auto& pv = geo.pivot;
            auto pt = [&] (float pos, float r) { const float a = angleFor (pos); return Point<float> (pv.x + r * std::sin (a), pv.y - r * std::cos (a)); };
            const float rScale = geo.radius * 0.80f;
            const Colour ink (0xf0161210), red (0xf0b42116);

            Path arc;
            arc.addCentredArc (pv.x, pv.y, rScale, rScale, 0.0f, angleFor (0.0f), angleFor (scalePos (0.0f)), true);
            g.setColour (ink);
            g.strokePath (arc, PathStrokeType (1.2f));
            Path redArc;
            redArc.addCentredArc (pv.x, pv.y, rScale + 2.2f, rScale + 2.2f, 0.0f, angleFor (scalePos (0.0f)), angleFor (1.0f), true);
            g.setColour (red);
            g.strokePath (redArc, PathStrokeType (4.6f));

            const int marks[] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
            g.setFont (lnf.labelFont (geo.window.getHeight() * 0.105f, true, 0.0f));
            for (int m : marks)
            {
                const float p = scalePos ((float) m);
                g.setColour (m > 0 ? red : ink);
                g.drawLine (Line<float> (pt (p, rScale), pt (p, rScale + geo.radius * 0.07f)), m == 0 ? 1.6f : 1.2f);
                const String txt = m > 0 ? "+" + String (m) : String (-m);
                g.drawText (txt, Rectangle<float> (30.0f, 14.0f).withCentre (pt (p, rScale + geo.radius * 0.145f)), Justification::centred);
            }
            for (float m : { -15.0f, -8.5f, -6.0f, -4.0f, -2.5f, -1.5f, -0.5f, 0.5f, 1.5f, 2.5f })
            {
                const float p = scalePos (m);
                g.setColour (m > 0.0f ? red : ink);
                g.drawLine (Line<float> (pt (p, rScale), pt (p, rScale + geo.radius * 0.04f)), 0.9f);
            }
            g.setFont (lnf.labelFont (geo.window.getHeight() * 0.07f, false, 0.0f));
            g.setColour (Colour (0xc0161210));
            for (int pc : { 0, 20, 40, 60, 80, 100 })
            {
                const float lo = 0.1f, hi = std::pow (10.0f, 3.0f / 20.0f);
                const float p = ((float) pc / 100.0f - lo) / (hi - lo);
                if (p < 0.0f) continue;
                g.drawLine (Line<float> (pt (p, rScale - geo.radius * 0.035f), pt (p, rScale)), 0.8f);
                g.drawText (String (pc), Rectangle<float> (24.0f, 10.0f).withCentre (pt (p, rScale - geo.radius * 0.09f)), Justification::centred);
            }
            g.setColour (ink);
            g.setFont (lnf.labelFont (geo.window.getHeight() * 0.2f, true, 0.06f));
            g.drawText ("VU", Rectangle<float> (80.0f, 30.0f).withCentre ({ pv.x, geo.window.getY() + geo.window.getHeight() * 0.62f }), Justification::centred);
            g.setFont (lnf.labelFont (geo.window.getHeight() * 0.085f, false, 0.2f));
            g.setColour (Colour (0xc0161210));
            g.drawText (sourceLabel, Rectangle<float> (120.0f, 12.0f).withCentre ({ pv.x, geo.window.getY() + geo.window.getHeight() * 0.76f }), Justification::centred);

            // Tiefe: der Rahmen wirft Schatten auf die Skala (oben staerker)
            const auto w = geo.window;
            ColourGradient topSh (Colour (0x90000000), 0, w.getY(), Colour (0x00000000), 0, w.getY() + w.getHeight() * 0.22f, false);
            g.setGradientFill (topSh); g.fillRect (w);
            ColourGradient leftSh (Colour (0x60000000), w.getX(), 0, Colour (0x00000000), w.getX() + w.getWidth() * 0.07f, 0, false);
            g.setGradientFill (leftSh); g.fillRect (w);
            ColourGradient rightSh (Colour (0x50000000), w.getRight(), 0, Colour (0x00000000), w.getRight() - w.getWidth() * 0.06f, 0, false);
            g.setGradientFill (rightSh); g.fillRect (w);
        }

        face = NativeImageType().convert (img);
    }

    void drawCoverAndGlass (juce::Graphics& g, const Geo& geo)
    {
        using namespace juce;
        g.saveState();
        g.reduceClipRegion (geo.window.toNearestInt());

        // Abdeckung des Messwerks: schwarzer, glaenzender Kunststoff
        const float cr = geo.radius * 0.30f;
        auto cover = Rectangle<float> (cr * 2.6f, cr * 2.0f).withCentre (geo.pivot);
        g.setColour (Colour (0x50000000));
        g.fillEllipse (cover.expanded (3.0f).translated (0, -1.0f));
        ColourGradient cov (Colour (0xff3c3c3c), geo.pivot.x - cr * 0.4f, geo.pivot.y - cr, Colour (0xff070707), geo.pivot.x, geo.pivot.y - cr * 0.2f, true);
        g.setGradientFill (cov);
        g.fillEllipse (cover);
        g.setColour (Colour (0x40ffb070));                         // Lampenlicht auf der Kante
        g.drawEllipse (cover.reduced (0.6f), 1.0f);

        // Glas: breiter weicher Reflex links oben, schmaler heller Streifen, leichter Gesamtglanz
        const auto w = geo.window;
        Path glare;
        glare.startNewSubPath (w.getX(), w.getY());
        glare.lineTo (w.getX() + w.getWidth() * 0.62f, w.getY());
        glare.quadraticTo (w.getX() + w.getWidth() * 0.35f, w.getY() + w.getHeight() * 0.35f, w.getX(), w.getY() + w.getHeight() * 0.78f);
        glare.closeSubPath();
        ColourGradient gl (Colour (0x34ffffff), w.getX(), w.getY(), Colour (0x02ffffff), w.getX() + w.getWidth() * 0.35f, w.getY() + w.getHeight() * 0.45f, false);
        g.setGradientFill (gl);
        g.fillPath (glare);
        ColourGradient streak (Colour (0x00ffffff), w.getX(), w.getY() + 3.0f, Colour (0x00ffffff), w.getRight(), w.getY() + 3.0f, false);
        streak.addColour (0.2, Colour (0x55ffffff));
        streak.addColour (0.55, Colour (0x18ffffff));
        g.setGradientFill (streak);
        g.fillRect (Rectangle<float> (w.getX(), w.getY() + 2.0f, w.getWidth(), 1.6f));
        g.restoreState();

        // Innenkante des Fensters
        g.setColour (Colour (0xa0000000));
        g.drawRect (geo.window.expanded (0.5f), 1.2f);
    }

    MojoLookAndFeel& lnf;
    juce::String sourceLabel { "OUTPUT" };
    juce::Image face;
    float faceScale = 1.0f;
    float needle = -0.04f, velocity = 0.0f, drawnNeedle = -1.0f, shimmer = 0.5f;
    double lastTime = 0.0, staleTime = 1.0, clock = 0.0;
    juce::uint32 lastCounter = 0;
};

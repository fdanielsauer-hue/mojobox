#include "PluginEditor.h"

using namespace juce;

namespace
{
    constexpr float topH = 48.0f;          // schwarzes Gehaeuse-Oberteil mit Lueftungsschlitzen
    constexpr float bottomLip = 10.0f;

    // Gravierter Text: Lichtkante darunter, dann Tinte
    void engrave (Graphics& g, const String& text, Rectangle<float> r, Justification j, const Colour& ink = MojoColours::ink)
    {
        g.setColour (MojoColours::engraveHi);
        g.drawText (text, r.translated (0.0f, 0.8f), j, false);
        g.setColour (ink);
        g.drawText (text, r, j, false);
    }

    void drawScrew (Graphics& g, Point<float> c, float r, float rot)
    {
        g.setColour (Colour (0x60000000));
        g.fillEllipse (Rectangle<float> (r * 2.2f, r * 2.2f).withCentre (c.translated (0.4f, 0.9f)));
        ColourGradient head (Colour (0xfff4f4f2), c.x - r, c.y - r, Colour (0xff7d7d7b), c.x + r, c.y + r, false);
        g.setGradientFill (head);
        g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
        g.setColour (Colour (0xff5a5a5a));
        g.drawEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c), 0.7f);
        for (float a : { rot, rot + MathConstants<float>::halfPi })
        {
            const Point<float> d (std::cos (a) * r * 0.7f, std::sin (a) * r * 0.7f);
            g.setColour (Colour (0x99ffffff));
            g.drawLine (Line<float> ((c - d).translated (0, 0.6f), (c + d).translated (0, 0.6f)), r * 0.2f);
            g.setColour (Colour (0xff2a2a2a));
            g.drawLine (Line<float> (c - d, c + d), r * 0.28f);
        }
    }
}

//==============================================================================
class MojoBoxAudioProcessorEditor::Panel final : public juce::Component
{
public:
    Panel (MojoBoxAudioProcessor& p, MojoLookAndFeel& l)
        : proc (p), lnf (l), vu (l),
          inputKnob (9), outputKnob (9, 0.76f), mixKnob (11), osKnob (3, 0.70f),
          driveKnob (11), bassKnob (11), highKnob (11), selectKnob (17), depthKnob (11),
          weaveKnob (11), tubeInKnob (11), tubeKnob (11),
          autoSwitch (true), meterSwitch (false),
          woodTypeSwitch (true)
    {
        setOpaque (true);

        auto& vts = proc.apvts;
        auto addKnob = [&] (MojoKnob& k, const char* id, const String& title)
        {
            k.setTitle (title);
            k.setPopupDisplayEnabled (true, true, this, 1500);
            addAndMakeVisible (k);
            sliderAtt.push_back (std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (vts, id, k));
            if (auto* prm = vts.getParameter (id))
                k.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
        };
        addKnob (inputKnob, ParamID::inputGain, "Input");
        addKnob (outputKnob, ParamID::outputGain, "Output");
        addKnob (mixKnob, ParamID::mix, "Mix");
        addKnob (osKnob, ParamID::oversampling, "Oversampling");
        addKnob (driveKnob, ParamID::trDrive, "Transistor Drive");
        addKnob (bassKnob, ParamID::eqBass, "PearLiteEQ Bass");
        addKnob (highKnob, ParamID::eqHigh, "PearLiteEQ High");
        addKnob (selectKnob, ParamID::woodSelect, "Wooden Select");
        addKnob (depthKnob, ParamID::woodDepth, "Wooden Depth");
        addKnob (weaveKnob, ParamID::weaveInput, "Weave Input");
        addKnob (tubeInKnob, ParamID::tubeInput, "Tube2 Input");
        addKnob (tubeKnob, ParamID::tubeTube, "Tube2 Tube");
        osKnob.setMouseDragSensitivity (90);

        auto addButton = [&] (Button& b, const char* id, const String& title)
        {
            b.setTitle (title);
            addAndMakeVisible (b);
            buttonAtt.push_back (std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (vts, id, b));
        };
        const char* onIds[] = { ParamID::transistorOn, ParamID::pearOn, ParamID::woodenOn, ParamID::weaveOn, ParamID::tubeOn };
        const char* onTitles[] = { "Transistor", "PearLiteEQ", "Wooden", "Weave", "Tube2" };
        for (int i = 0; i < 5; ++i)
            addButton (bypassSwitches[(size_t) i], onIds[i], onTitles[i]);
        addButton (woodTypeSwitch, ParamID::woodType, "Wooden Box/Chest");
        addButton (autoSwitch, ParamID::autoGain, "Auto-Pegel");

        // Anzeigequelle des VU-Meters: keine Automation, wird aber im Projekt gespeichert
        meterSwitch.setTitle ("Meter Input/Output");
        meterSwitch.setToggleState ((bool) vts.state.getProperty ("meterOutput", true), dontSendNotification);
        meterSwitch.onClick = [this]
        {
            proc.apvts.state.setProperty ("meterOutput", meterSwitch.getToggleState(), nullptr);
            updateMeterSource();
        };
        addAndMakeVisible (meterSwitch);

        vu.counterSource = [this] { return proc.getMeterCounter(); };
        updateMeterSource();
        addAndMakeVisible (vu);

        setSize (baseW, baseH);
    }

    void updateMeterSource()
    {
        const bool out = meterSwitch.getToggleState();
        vu.levelSource = [this, out] { return proc.getMeterLevel (out); };
        vu.setSourceLabel (out ? "OUTPUT" : "INPUT");
    }

    // ---- Layout (Grundgroesse) ----------------------------------------------------
    struct Group { const char* name; float x0, x1; };
    static constexpr float cx0 = 318.0f, cx1 = 862.0f;     // Mittelteil fuer die Module
    static constexpr float knobY = 186.0f, smallR = 29.0f;   // Mittelpunkt/Radius kleine Knoepfe
    static constexpr float switchY = 304.0f, switchW = 22.0f, switchH = 54.0f;

    std::array<Group, 5> groups() const
    {
        // Breite nach Anzahl Knoepfe: 1.3 / 2 / 2 / 1.3 / 2
        const float units[] = { 1.3f, 2.0f, 2.0f, 1.3f, 2.0f };
        float total = 0; for (float u : units) total += u;
        const float unit = (cx1 - cx0) / total;
        std::array<Group, 5> gs { Group { "TRANSISTOR", 0, 0 }, { "PEARLITE EQ", 0, 0 }, { "WOODEN", 0, 0 }, { "WEAVE", 0, 0 }, { "TUBE 2", 0, 0 } };
        float x = cx0;
        for (size_t i = 0; i < 5; ++i) { gs[i].x0 = x; x += units[i] * unit; gs[i].x1 = x; }
        return gs;
    }

    static Rectangle<int> knobBox (Point<float> c, float ringR)
    {
        return Rectangle<float> (ringR * 2.0f, ringR * 2.0f).withCentre (c).toNearestInt();
    }

    // Knopf-Positionen innerhalb einer Gruppe (1 oder 2 Knoepfe)
    static float slotX (const Group& gr, int idx, int count)
    {
        const float w = gr.x1 - gr.x0;
        return count == 1 ? gr.x0 + w * 0.5f : gr.x0 + w * (idx == 0 ? 0.27f : 0.73f);
    }

    Point<float> inputC() const  { return { 92.0f, 344.0f }; }
    Point<float> osC() const     { return { 214.0f, 344.0f }; }
    Point<float> outputC() const { return { 986.0f, 186.0f }; }
    Point<float> mixC() const    { return { 930.0f, 352.0f }; }
    Rectangle<float> vuRect() const { return { 30.0f, 66.0f, 262.0f, 156.0f }; }
    Rectangle<float> autoRect() const { return { 1008.0f, 330.0f, 54.0f, 46.0f }; }
    Rectangle<float> meterRect() const { return { 268.0f, 324.0f, 22.0f, 40.0f }; }

    void resized() override
    {
        const auto gs = groups();
        constexpr float midR = 40.0f, bigR = 74.0f;
        inputKnob.setBounds (knobBox (inputC(), midR));
        osKnob.setBounds (knobBox (osC(), 28.0f));
        outputKnob.setBounds (knobBox (outputC(), bigR));
        mixKnob.setBounds (knobBox (mixC(), midR));

        driveKnob.setBounds (knobBox ({ slotX (gs[0], 0, 1), knobY }, smallR));
        bassKnob.setBounds  (knobBox ({ slotX (gs[1], 0, 2), knobY }, smallR));
        highKnob.setBounds  (knobBox ({ slotX (gs[1], 1, 2), knobY }, smallR));
        selectKnob.setBounds (knobBox ({ slotX (gs[2], 0, 2), knobY }, smallR));
        depthKnob.setBounds (knobBox ({ slotX (gs[2], 1, 2), knobY }, smallR));
        weaveKnob.setBounds (knobBox ({ slotX (gs[3], 0, 1), knobY }, smallR));
        tubeInKnob.setBounds (knobBox ({ slotX (gs[4], 0, 2), knobY }, smallR));
        tubeKnob.setBounds  (knobBox ({ slotX (gs[4], 1, 2), knobY }, smallR));

        for (size_t i = 0; i < 5; ++i)
        {
            const float x = i == 2 ? slotX (gs[i], 0, 2) : (gs[i].x0 + gs[i].x1) * 0.5f;
            bypassSwitches[i].setBounds (Rectangle<float> (switchW, switchH).withCentre ({ x, switchY }).toNearestInt());
        }
        woodTypeSwitch.setBounds (Rectangle<float> (switchW, switchH).withCentre ({ slotX (gs[2], 1, 2), switchY }).toNearestInt());

        vu.setBounds (vuRect().toNearestInt());
        autoSwitch.setBounds (autoRect().toNearestInt());
        meterSwitch.setBounds (meterRect().toNearestInt());
        background = {};
    }

    void paint (Graphics& g) override
    {
        const float ps = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (background.isNull() || std::abs (ps - bgScale) > 0.01f)
        {
            bgScale = ps;
            background = Image (Image::RGB, jmax (1, roundToInt (baseW * ps)), jmax (1, roundToInt (baseH * ps)), false);
            Graphics bg (background);
            bg.addTransform (AffineTransform::scale (ps));
            drawBackground (bg);
        }
        g.drawImageTransformed (background, AffineTransform::scale (1.0f / bgScale));
    }

private:
    void drawBackground (Graphics& g)
    {
        const float W = (float) baseW, H = (float) baseH;

        // --- Gehaeuse: schwarzes Oberteil mit Lueftungsschlitzen
        g.fillAll (MojoColours::caseBlack);
        {
            ColourGradient lid (Colour (0xff2b2b2b), 0, 0, Colour (0xff0e0e0e), 0, topH, false);
            g.setGradientFill (lid);
            g.fillRect (0.0f, 0.0f, W, topH);
            // Lueftungsschlitze in zwei Reihen
            for (int row = 0; row < 2; ++row)
            {
                const float y = 11.0f + (float) row * 15.0f;
                const float slotW = 46.0f, gap = 12.0f;
                for (float x = 40.0f + (row ? 29.0f : 0.0f); x + slotW < W - 40.0f; x += slotW + gap)
                {
                    auto r = Rectangle<float> (x, y, slotW, 6.0f);
                    g.setColour (Colour (0x26ffffff));
                    g.fillRoundedRectangle (r.translated (0, 1.0f), 3.0f);
                    g.setColour (Colour (0xff030303));
                    g.fillRoundedRectangle (r, 3.0f);
                }
            }
            g.setColour (Colour (0x33ffffff));
            g.drawHorizontalLine (1, 0.0f, W);
        }

        // --- Gebuerstete Aluminium-Front
        const auto front = Rectangle<float> (8.0f, topH, W - 16.0f, H - topH - bottomLip);
        {
            ColourGradient base (Colour (0xffdcdcda), 0, front.getY(), Colour (0xffb5b5b2), 0, front.getBottom(), false);
            base.addColour (0.45, Colour (0xffcfcfcc));
            g.setGradientFill (base);
            g.fillRect (front);

            Random rnd (19731);   // feste Saat: immer dasselbe Muster
            const int rows = (int) (front.getHeight() * jmax (1.0f, bgScale) * 1.0f);
            for (int i = 0; i < rows * 5; ++i)
            {
                const float y = front.getY() + rnd.nextFloat() * front.getHeight();
                const float len = 40.0f + rnd.nextFloat() * 380.0f;
                const float x = front.getX() - 100.0f + rnd.nextFloat() * (front.getWidth() + 100.0f);
                const bool light = rnd.nextBool();
                g.setColour (light ? Colour::fromFloatRGBA (1, 1, 1, 0.05f + 0.10f * rnd.nextFloat())
                                   : Colour::fromFloatRGBA (0, 0, 0, 0.03f + 0.06f * rnd.nextFloat()));
                g.fillRect (Rectangle<float> (x, y, len, 0.6f).getIntersection (front));
            }
            // Lichtverlauf (leichter Glanzstreifen)
            ColourGradient sheen (Colour (0x00ffffff), front.getX(), 0, Colour (0x00ffffff), front.getRight(), 0, false);
            sheen.addColour (0.33, Colour (0x22ffffff));
            sheen.addColour (0.5, Colour (0x00ffffff));
            sheen.addColour (0.8, Colour (0x14ffffff));
            g.setGradientFill (sheen);
            g.fillRect (front);

            // Kanten
            g.setColour (Colour (0xccffffff));
            g.drawHorizontalLine ((int) front.getY(), front.getX(), front.getRight());
            g.setColour (Colour (0x66000000));
            g.drawHorizontalLine ((int) front.getBottom() - 1, front.getX(), front.getRight());
            g.setColour (Colour (0x55ffffff));
            g.drawVerticalLine ((int) front.getX(), front.getY(), front.getBottom());
            g.setColour (Colour (0x55000000));
            g.drawVerticalLine ((int) front.getRight() - 1, front.getY(), front.getBottom());
        }

        // Schrauben in den Ecken
        drawScrew (g, { front.getX() + 13.0f, front.getY() + 13.0f }, 5.0f, 0.4f);
        drawScrew (g, { front.getRight() - 13.0f, front.getY() + 13.0f }, 5.0f, 1.1f);
        drawScrew (g, { front.getX() + 13.0f, front.getBottom() - 13.0f }, 5.0f, 0.9f);
        drawScrew (g, { front.getRight() - 13.0f, front.getBottom() - 13.0f }, 5.0f, 0.2f);

        drawLogo (g);

        // --- Modulgruppen: Ueberschrift mit Linie, Trennlinien
        const auto gs = groups();
        g.setFont (lnf.labelFont (12.5f, true, 0.18f));
        for (size_t i = 0; i < gs.size(); ++i)
        {
            const auto& gr = gs[i];
            const float y = 128.0f;
            const float tw = (float) GlyphArrangement::getStringWidthInt (g.getCurrentFont(), gr.name) + 12.0f;
            const float mid = (gr.x0 + gr.x1) * 0.5f;
            engrave (g, gr.name, Rectangle<float> (mid - tw * 0.5f, y - 8.0f, tw, 16.0f), Justification::centred);
            for (auto seg : { Range<float> (gr.x0 + 6.0f, mid - tw * 0.5f), Range<float> (mid + tw * 0.5f, gr.x1 - 6.0f) })
            {
                if (seg.getLength() < 2.0f) continue;
                g.setColour (MojoColours::engraveHi);
                g.fillRect (seg.getStart(), y + 0.8f, seg.getLength(), 0.8f);
                g.setColour (MojoColours::inkSoft);
                g.fillRect (seg.getStart(), y, seg.getLength(), 0.8f);
            }
            if (i > 0)
                vline (g, gr.x0, 122.0f, 356.0f);
        }
        vline (g, cx0 - 12.0f, 70.0f, 420.0f);
        vline (g, cx1 + 12.0f, 70.0f, 420.0f);

        // --- Knopf-Beschriftungen
        g.setFont (lnf.labelFont (11.5f, true, 0.14f));
        auto knobLabel = [&] (Point<float> c, float ringR, const String& name)
        {
            engrave (g, name, Rectangle<float> (110.0f, 14.0f).withCentre ({ c.x, c.y + ringR + 9.0f }), Justification::centred);
        };
        g.setFont (lnf.labelFont (9.5f, false, 0.05f));
        auto endLabels = [&] (Point<float> c, float ringR, const String& lo, const String& hi)
        {
            const float a = MathConstants<float>::pi * 1.25f, r = ringR + 6.0f;
            const Point<float> pl (c.x + r * std::sin (a), c.y - r * std::cos (a));
            const Point<float> ph (c.x - r * std::sin (a), c.y - r * std::cos (a));
            engrave (g, lo, Rectangle<float> (30.0f, 11.0f).withCentre (pl.translated (-6.0f, 5.0f)), Justification::centred);
            engrave (g, hi, Rectangle<float> (30.0f, 11.0f).withCentre (ph.translated (6.0f, 5.0f)), Justification::centred);
        };
        auto topLabel = [&] (Point<float> c, float ringR, const String& t)
        {
            engrave (g, t, Rectangle<float> (30.0f, 11.0f).withCentre ({ c.x, c.y - ringR - 6.0f }), Justification::centred);
        };

        auto smallKnob = [&] (const Group& gr, int idx, int count, const String& name, const String& lo, const String& hi)
        {
            const Point<float> c (slotX (gr, idx, count), knobY);
            juce::ignoreUnused (lo, hi);
            g.setFont (lnf.labelFont (11.5f, true, 0.14f));
            knobLabel (c, smallR, name);
        };
        smallKnob (gs[0], 0, 1, "DRIVE", "0", "10");
        smallKnob (gs[1], 0, 2, "BASS", "0", "10");
        smallKnob (gs[1], 1, 2, "HIGH", "0", "10");
        smallKnob (gs[2], 0, 2, "SELECT", "0", "16");
        smallKnob (gs[2], 1, 2, "DEPTH", "0", "10");
        smallKnob (gs[3], 0, 1, "INPUT", "MIN", "MAX");
        smallKnob (gs[4], 0, 2, "INPUT", "0", "10");
        smallKnob (gs[4], 1, 2, "TUBE", "0", "10");

        g.setFont (lnf.labelFont (9.5f, false, 0.05f));
        endLabels (inputC(), 40.0f, "-24", "+24");
        topLabel (inputC(), 40.0f, "0");
        endLabels (mixC(), 40.0f, "DRY", "WET");
        endLabels (outputC(), 74.0f, "-24", "+24");
        topLabel (outputC(), 74.0f, "0");
        {
            // Oversampling: Beschriftung an den drei Rastpositionen
            const Point<float> c = osC();
            const float r = 28.0f + 8.0f;
            const char* names[] = { "1x", "2x", "4x" };
            for (int i = 0; i < 3; ++i)
            {
                const float a = MathConstants<float>::pi * (1.25f + 1.5f * (float) i / 2.0f);
                const Point<float> p (c.x + r * std::sin (a), c.y - r * std::cos (a));
                engrave (g, names[i], Rectangle<float> (24.0f, 11.0f).withCentre (p.translated (i == 0 ? -5.0f : (i == 2 ? 5.0f : 0.0f), i == 1 ? -1.0f : 3.0f)), Justification::centred);
            }
        }
        g.setFont (lnf.labelFont (12.5f, true, 0.16f));
        knobLabel (inputC(), 40.0f, "INPUT");
        knobLabel (osC().translated (0.0f, 8.0f), 28.0f, "OVERSAMPLING");
        knobLabel (mixC(), 40.0f, "MIX");
        g.setFont (lnf.labelFont (15.0f, true, 0.2f));
        knobLabel (outputC(), 74.0f, "OUTPUT");

        // --- Schiebeschalter-Beschriftung
        g.setFont (lnf.labelFont (9.5f, true, 0.1f));
        auto switchLabels = [&] (float x, const String& top, const String& bottom)
        {
            engrave (g, top, Rectangle<float> (50.0f, 11.0f).withCentre ({ x, switchY - switchH * 0.5f - 8.0f }), Justification::centred);
            engrave (g, bottom, Rectangle<float> (50.0f, 11.0f).withCentre ({ x, switchY + switchH * 0.5f + 8.0f }), Justification::centred);
        };
        for (size_t i = 0; i < 5; ++i)
        {
            const float x = i == 2 ? slotX (gs[i], 0, 2) : (gs[i].x0 + gs[i].x1) * 0.5f;
            switchLabels (x, "ON", "OFF");
        }
        switchLabels (slotX (gs[2], 1, 2), "BOX", "CHEST");

        // Zeile unter den Schaltern: Signalweg
        g.setFont (lnf.labelFont (9.0f, false, 0.22f));
        engrave (g, "SIGNAL FLOW  :  LEFT  TO  RIGHT", Rectangle<float> (cx0, 372.0f, cx1 - cx0, 12.0f), Justification::centred, MojoColours::inkSoft);

        // --- Auto-Pegel und Meter-Umschalter
        g.setFont (lnf.labelFont (11.5f, true, 0.14f));
        {
            const auto r = autoRect();
            engrave (g, "AUTO LEVEL", Rectangle<float> (90.0f, 14.0f).withCentre ({ r.getCentreX() - 4.0f, r.getY() - 24.0f }), Justification::centred);
            g.setFont (lnf.labelFont (9.5f, true, 0.1f));
            engrave (g, "ON", Rectangle<float> (30.0f, 11.0f).withCentre ({ r.getX() + r.getHeight() * 0.31f, r.getY() - 8.0f }), Justification::centred);
            engrave (g, "OFF", Rectangle<float> (30.0f, 11.0f).withCentre ({ r.getX() + r.getHeight() * 0.31f, r.getBottom() + 7.0f }), Justification::centred);
        }
        {
            const auto r = meterRect();
            g.setFont (lnf.labelFont (9.5f, true, 0.1f));
            engrave (g, "METER", Rectangle<float> (60.0f, 11.0f).withCentre ({ r.getCentreX(), r.getY() - 22.0f }), Justification::centred);
            engrave (g, "OUT", Rectangle<float> (40.0f, 11.0f).withCentre ({ r.getCentreX(), r.getY() - 8.0f }), Justification::centred);
            engrave (g, "IN", Rectangle<float> (40.0f, 11.0f).withCentre ({ r.getCentreX(), r.getBottom() + 7.0f }), Justification::centred);
        }

        // Bodenleiste
        ColourGradient lip (Colour (0xff1c1c1c), 0, H - bottomLip, Colour (0xff050505), 0, H, false);
        g.setGradientFill (lip);
        g.fillRect (0.0f, H - bottomLip, W, bottomLip);
    }

    static void vline (Graphics& g, float x, float y0, float y1)
    {
        g.setColour (MojoColours::engraveHi);
        g.fillRect (x + 0.8f, y0, 0.8f, y1 - y0);
        g.setColour (Colour (0x70000000));
        g.fillRect (x, y0, 0.8f, y1 - y0);
    }

    void drawLogo (Graphics& g)
    {
        // Schriftzug "Mojo Box" leicht gebogen, oben in der Mitte
        const auto font = lnf.scriptFont (54.0f);
        GlyphArrangement ga;
        ga.addLineOfText (font, "Mojo Box", 0.0f, 0.0f);
        const auto bb = ga.getBoundingBox (0, -1, true);
        const float halfW = bb.getWidth() * 0.5f;
        const float centreX = (cx0 + cx1) * 0.5f;
        const float baseY = 92.0f, bow = 5.0f;

        for (int pass = 0; pass < 2; ++pass)
        {
            g.setColour (pass == 0 ? Colour (0x99ffffff) : MojoColours::ink);
            for (int i = 0; i < ga.getNumGlyphs(); ++i)
            {
                auto& gl = ga.getGlyph (i);
                const float gx = gl.getLeft() + gl.getRight() * 0.0f + (gl.getRight() - gl.getLeft()) * 0.5f - bb.getX() - halfW;
                const float t = gx / halfW;
                const float dy = bow * t * t;
                const float rot = std::atan (2.0f * bow * t / halfW);
                const auto tr = AffineTransform::rotation (rot, gl.getLeft() + (gl.getRight() - gl.getLeft()) * 0.5f, 0.0f)
                                    .translated (centreX - bb.getX() - halfW, baseY + dy + (pass == 0 ? 1.0f : 0.0f));
                gl.draw (g, tr);
            }
        }

        g.setFont (lnf.labelFont (10.0f, true, 0.42f));
        engrave (g, "STEREO  COLOUR  CHANNEL", Rectangle<float> (centreX - 150.0f, 106.0f, 300.0f, 12.0f), Justification::centred, MojoColours::inkSoft);
    }

    MojoBoxAudioProcessor& proc;
    MojoLookAndFeel& lnf;
    VuMeter vu;
    MojoKnob inputKnob, outputKnob, mixKnob, osKnob, driveKnob, bassKnob, highKnob, selectKnob, depthKnob,
             weaveKnob, tubeInKnob, tubeKnob;
    std::array<SlideSwitch, 5> bypassSwitches;
    ToggleSwitch autoSwitch, meterSwitch;
    SlideSwitch woodTypeSwitch;
    std::vector<std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>> sliderAtt;
    std::vector<std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment>> buttonAtt;
    Image background;
    float bgScale = 1.0f;
};

//==============================================================================
MojoBoxAudioProcessorEditor::MojoBoxAudioProcessorEditor (MojoBoxAudioProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    panel = std::make_unique<Panel> (p, lnf);
    addAndMakeVisible (*panel);

    setResizable (true, true);
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio ((double) baseW / (double) baseH);
        c->setSizeLimits (roundToInt (baseW * 0.6), roundToInt (baseH * 0.6), roundToInt (baseW * 2.0), roundToInt (baseH * 2.0));
    }
    const double scale = jlimit (0.6, 2.0, (double) proc.apvts.state.getProperty ("uiScale", 1.0));
    setSize (roundToInt (baseW * scale), roundToInt (baseH * scale));
}

MojoBoxAudioProcessorEditor::~MojoBoxAudioProcessorEditor()
{
    panel.reset();
    setLookAndFeel (nullptr);
}

void MojoBoxAudioProcessorEditor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    panel->setTransform (AffineTransform::scale (s));
    panel->setBounds (0, 0, baseW, baseH);
    proc.apvts.state.setProperty ("uiScale", (double) s, nullptr);
}

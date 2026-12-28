#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

//==============================================================================
//  Paleta: negro carbón, acero cepillado y rojo sangre
//==============================================================================
namespace col
{
    inline const juce::Colour bg       { 0xff09090b };
    inline const juce::Colour panelTop { 0xff2b2c31 };
    inline const juce::Colour panelBot { 0xff131315 };
    inline const juce::Colour steelHi  { 0xffa0a4ac };
    inline const juce::Colour steel    { 0xff6c7078 };
    inline const juce::Colour steelDk  { 0xff2c2d31 };
    inline const juce::Colour blood    { 0xffc8101a };
    inline const juce::Colour glow     { 0xffff3b30 };
    inline const juce::Colour ember    { 0xffff7a1a };
    inline const juce::Colour bone     { 0xffe9e5dc };
    inline const juce::Colour text     { 0xffb4b7be };
    inline const juce::Colour dim      { 0xff7b7e86 };
    inline const juce::Colour screen   { 0xff0b0b0d };
}

namespace gfx
{
inline juce::Font titleFont (float h)
{
    juce::Font f (juce::FontOptions ("Impact", h, juce::Font::plain));
    f.setExtraKerningFactor (0.07f);
    return f;
}

inline juce::Font uiFont (float h, bool bold = true)
{
    juce::Font f (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
    f.setExtraKerningFactor (0.04f);
    return f;
}

// Textura de "acero cepillado": se repite en mosaico sobre los paneles
inline juce::Image makeBrushedTexture()
{
    juce::Image img (juce::Image::ARGB, 256, 256, true);
    juce::Graphics g (img);
    juce::Random rnd (1337);
    for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 256;)
        {
            const int len = 8 + rnd.nextInt (90);
            const bool light = rnd.nextBool();
            g.setColour ((light ? juce::Colours::white : juce::Colours::black).withAlpha (rnd.nextFloat() * 0.6f));
            g.fillRect (x, y, len, 1);
            x += len;
        }
    return img;
}

inline void drawScrew (juce::Graphics& g, juce::Point<float> c, float angle)
{
    const float r = 4.5f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffb0b4bc), c.x - 2, c.y - 2,
                                              juce::Colour (0xff25262a), c.x + r, c.y + r, true));
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    g.setColour (juce::Colour (0xff09090a));
    g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 1.f);
    juce::Path slot;
    slot.addRectangle (-r * 0.8f, -0.8f, r * 1.6f, 1.6f);
    g.fillPath (slot, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

inline void drawMetalPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::Image& tex)
{
    juce::Path p;
    p.addRoundedRectangle (r, 7.f);

    g.setColour (juce::Colours::black.withAlpha (0.5f));            // sombra
    g.fillRoundedRectangle (r.translated (0.f, 2.f), 7.f);

    g.setGradientFill (juce::ColourGradient (col::panelTop, r.getX(), r.getY(), col::panelBot, r.getX(), r.getBottom(), false));
    g.fillPath (p);
    g.setTiledImageFill (tex, 0, 0, 0.11f);
    g.fillPath (p);

    g.setColour (juce::Colour (0x40ffffff));                         // brillo del borde superior
    g.drawLine (r.getX() + 8.f, r.getY() + 1.f, r.getRight() - 8.f, r.getY() + 1.f, 1.f);
    g.setColour (juce::Colour (0xff050506));
    g.strokePath (p, juce::PathStrokeType (1.6f));

    drawScrew (g, { r.getX() + 9.f,     r.getY() + 9.f },      0.4f);
    drawScrew (g, { r.getRight() - 9.f, r.getY() + 9.f },      1.9f);
    drawScrew (g, { r.getX() + 9.f,     r.getBottom() - 9.f }, 2.6f);
    drawScrew (g, { r.getRight() - 9.f, r.getBottom() - 9.f }, 0.9f);
}

inline void drawScreen (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff141417), r.getX(), r.getY(), col::screen, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 4.f);
    g.setColour (juce::Colour (0xff000000));
    g.drawRoundedRectangle (r.reduced (0.5f), 4.f, 1.5f);
    g.setColour (juce::Colour (0x22ffffff));
    g.drawRoundedRectangle (r.expanded (1.f), 5.f, 1.f);
}
} // namespace gfx

//==============================================================================
//  LookAndFeel: knobs de acero dentados con aguja roja, botones con LED
//==============================================================================
class MetalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MetalLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId, col::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, col::text);
        setColour (juce::TextButton::textColourOffId, col::bone);
        setColour (juce::TextButton::textColourOnId, col::bone);
        setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0e0e10));
        setColour (juce::TextEditor::textColourId, col::bone);
        setColour (juce::TextEditor::outlineColourId, col::blood);
        setColour (juce::TextEditor::focusedOutlineColourId, col::glow);
        setColour (juce::TextEditor::highlightColourId, col::blood);
        setColour (juce::CaretComponent::caretColourId, col::glow);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        using namespace juce;
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        g.setGradientFill (ColourGradient (down ? Colour (0xff4a1414) : (over ? Colour (0xff3d3f46) : Colour (0xff2e3035)), 0.f, r.getY(),
                                           Colour (0xff131315), 0.f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 4.f);
        g.setColour (Colour (0xff050506));
        g.drawRoundedRectangle (r, 4.f, 1.5f);
        g.setColour (over || down ? col::blood : Colour (0x30ffffff));
        g.drawRoundedRectangle (r.reduced (1.5f), 3.f, 1.f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return gfx::uiFont (13.f); }

    juce::Font getLabelFont (juce::Label& l) override
    {
        if (dynamic_cast<juce::Slider*> (l.getParentComponent()) != nullptr)
            return gfx::uiFont (12.5f, false);
        return l.getFont();
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        using namespace juce;
        const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (1.f);
        const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);
        const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
        const bool enabled = s.isEnabled();

        // --- carril + arco de valor ---
        const float arcR = r - 2.5f;
        Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.f, startAngle, endAngle, true);
        g.setColour (Colour (0xff040405));
        g.strokePath (track, PathStrokeType (4.5f, PathStrokeType::curved, PathStrokeType::rounded));

        float a0 = startAngle, a1 = angle;
        if (bipolar)
        {
            const float mid = startAngle + 0.5f * (endAngle - startAngle);
            a0 = jmin (mid, angle);  a1 = jmax (mid, angle);
        }
        if (a1 - a0 > 0.01f)
        {
            Path val;
            val.addCentredArc (c.x, c.y, arcR, arcR, 0.f, a0, a1, true);
            g.setColour (col::glow.withAlpha (enabled ? 0.28f : 0.08f));
            g.strokePath (val, PathStrokeType (8.f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (enabled ? col::glow : col::dim);
            g.strokePath (val, PathStrokeType (3.f, PathStrokeType::curved, PathStrokeType::rounded));
        }

        // --- cuerpo del knob: engranaje dentado ("knurled") ---
        const float rk = arcR - 5.f;
        g.setColour (Colours::black.withAlpha (0.65f));
        g.fillEllipse (c.x - rk - 1.f, c.y - rk + 2.f, rk * 2.f + 2.f, rk * 2.f + 2.f);

        const int teeth = 22;
        Path gear;
        for (int i = 0; i < teeth * 2; ++i)
        {
            const float a  = (float) i * MathConstants<float>::pi / (float) teeth;
            const float rr = (i % 2 == 0) ? rk : rk - 3.2f;
            const float px = c.x + std::sin (a) * rr, py = c.y - std::cos (a) * rr;
            if (i == 0) gear.startNewSubPath (px, py); else gear.lineTo (px, py);
        }
        gear.closeSubPath();
        g.setGradientFill (ColourGradient (Colour (0xff80848c), c.x - rk * 0.7f, c.y - rk * 0.9f,
                                           Colour (0xff141517), c.x + rk * 0.7f, c.y + rk, false));
        g.fillPath (gear);
        g.setColour (Colour (0xff050506));
        g.strokePath (gear, PathStrokeType (1.2f));

        // --- tapa central ---
        const float rc = rk * 0.66f;
        g.setGradientFill (ColourGradient (Colour (0xff1b1c1f), c.x, c.y - rc, Colour (0xff3d3f46), c.x, c.y + rc, false));
        g.fillEllipse (c.x - rc, c.y - rc, rc * 2.f, rc * 2.f);
        g.setColour (Colour (0x30ffffff));
        g.drawEllipse (c.x - rc, c.y - rc, rc * 2.f, rc * 2.f, 1.f);
        g.setColour (Colour (0xff050506));
        g.drawEllipse (c.x - rc - 1.f, c.y - rc - 1.f, rc * 2.f + 2.f, rc * 2.f + 2.f, 1.f);

        // --- aguja ---
        Path needle;
        needle.addRoundedRectangle (-1.8f, -rc * 0.95f, 3.6f, rc * 0.62f, 1.6f);
        const auto xf = AffineTransform::rotation (angle).translated (c.x, c.y);
        g.setColour (col::glow.withAlpha (enabled ? 0.35f : 0.f));
        g.strokePath (needle, PathStrokeType (4.f), xf);
        g.setColour (enabled ? col::bone : col::dim);
        g.fillPath (needle, xf);
        g.setColour (enabled ? col::glow : col::steel);
        Path tip;
        tip.addRoundedRectangle (-1.8f, -rc * 0.95f, 3.6f, rc * 0.25f, 1.4f);
        g.fillPath (tip, xf);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool /*down*/) override
    {
        using namespace juce;
        auto r = b.getLocalBounds().toFloat();
        const float led = jmin (r.getHeight() - 8.f, 15.f);
        const Rectangle<float> ledR (r.getX() + 4.f, r.getCentreY() - led * 0.5f, led, led);
        const bool on = b.getToggleState();

        if (on)
        {
            g.setColour (col::glow.withAlpha (0.30f));
            g.fillEllipse (ledR.expanded (5.f));
        }
        g.setGradientFill (ColourGradient (on ? col::glow.brighter (0.5f) : Colour (0xff2a1a1a), ledR.getCentreX(), ledR.getY(),
                                           on ? col::blood.darker (0.5f) : Colours::black, ledR.getCentreX(), ledR.getBottom(), false));
        g.fillEllipse (ledR);
        g.setColour (Colour (0xff0b0b0d));
        g.drawEllipse (ledR, 2.f);
        g.setColour (Colour (0x40ffffff));
        g.drawEllipse (ledR.expanded (1.f), 1.f);

        g.setFont (gfx::titleFont (17.f));
        g.setColour (on ? col::bone : (over ? col::text : col::dim));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (ledR.getRight() + 8.f), Justification::centredLeft, false);
    }
};

//==============================================================================
//  Knob con nombre arriba y valor abajo (editable con doble clic en el número)
//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& apvts, const char* paramId, const juce::String& name, bool bipolar = false, int textWidth = 64)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, textWidth, 16);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.setMouseDragSensitivity (220);
        slider.getProperties().set ("bipolar", bipolar);
        addAndMakeVisible (slider);

        label.setText (name.toUpperCase(), juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (gfx::uiFont (11.f));
        label.setColour (juce::Label::textColourId, col::steelHi);
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (14));
        slider.setBounds (r);
    }

    juce::Slider slider;

private:
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
//  Medidor LED segmentado (nivel, o reducción de ganancia que cae desde arriba)
//==============================================================================
class MeterBar : public juce::Component
{
public:
    MeterBar (int numChannels, bool isGainReduction, float rangeDb)
        : channels (numChannels), gr (isGainReduction), range (rangeDb)
    {
        disp.fill (0.f);  peak.fill (0.f);  hold.fill (0.f);
        setInterceptsMouseClicks (false, false);
    }

    // Medidores de nivel: valores lineales. Para GR: dB positivos.
    void update (float v0, float v1, float dt)
    {
        const float in[2] = { v0, v1 };
        for (int c = 0; c < channels; ++c)
            step (c, gr ? in[c] : juce::Decibels::gainToDecibels (in[c], -range) + range, dt);
        repaint();
    }

    // Medidores directamente en dB (LUFS / RMS): -range .. 0
    void updateDb (float db0, float db1, float dt)
    {
        const float in[2] = { db0, db1 };
        for (int c = 0; c < channels; ++c)
            step (c, in[c] + range, dt);
        repaint();
    }

    void setFallRate (float dbPerSecond) { fall = dbPerSecond; }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        gfx::drawScreen (g, r);
        r = r.reduced (3.f);

        const int nSeg = 30;
        const float gap = 1.5f;
        const float chW = (r.getWidth() - gap * (float) (channels - 1)) / (float) channels;
        const float segH = (r.getHeight() - gap * (float) (nSeg - 1)) / (float) nSeg;

        for (int c = 0; c < channels; ++c)
        {
            const float x = r.getX() + (float) c * (chW + gap);
            const int lit = (int) std::ceil (disp[(size_t) c] / range * (float) nSeg - 0.01f);
            const int pk  = (int) std::ceil (peak[(size_t) c] / range * (float) nSeg - 0.01f);

            for (int s = 0; s < nSeg; ++s)
            {
                const float frac = (float) s / (float) (nSeg - 1);              // 0 = abajo
                Colour on = gr ? col::ember : (frac < 0.62f ? col::blood : frac < 0.86f ? col::ember : Colour (0xffffd23f));
                const bool isLit = s < lit;      // nivel: sube desde abajo · GR: baja desde arriba (la posición y ya lo gestiona)
                const bool isPeak = ! gr && pk > 0 && s == pk - 1;
                const float y = gr ? r.getY() + (float) s * (segH + gap)
                                   : r.getBottom() - (float) (s + 1) * segH - (float) s * gap;
                g.setColour (isLit || isPeak ? on.brighter (isPeak ? 0.4f : 0.f) : Colour (0xff1c1214));
                g.fillRect (x, y, chW, segH);
            }
        }
    }

private:
    void step (int c, float v, float dt)
    {
        const auto i = (size_t) c;
        v = juce::jlimit (0.f, range, v);
        disp[i] = std::max (v, disp[i] - (fall > 0.f ? fall : (gr ? 70.f : 40.f)) * dt);
        if (v >= peak[i]) { peak[i] = v; hold[i] = 0.9f; }
        else if ((hold[i] -= dt) <= 0.f) peak[i] = std::max (0.f, peak[i] - 25.f * dt);
    }

    int channels;
    bool gr;
    float range;
    float fall = 0.f;
    std::array<float, 2> disp, peak, hold;
};

//==============================================================================
//  LookAndFeel del medidor: como el metálico, con desplegable y botones a juego
//==============================================================================
class BalanceLookAndFeel : public MetalLookAndFeel
{
public:
    BalanceLookAndFeel()
    {
        using namespace juce;
        setColour (ComboBox::textColourId, col::bone);
        setColour (ComboBox::backgroundColourId, Colour (0xff17181b));
        setColour (ComboBox::outlineColourId, Colour (0xff050506));
        setColour (ComboBox::arrowColourId, col::glow);
        setColour (PopupMenu::backgroundColourId, Colour (0xff17181b));
        setColour (PopupMenu::textColourId, col::bone);
        setColour (PopupMenu::highlightedBackgroundColourId, col::blood);
        setColour (PopupMenu::highlightedTextColourId, col::bone);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        using namespace juce;
        const auto r = Rectangle<float> (0.f, 0.f, (float) w, (float) h);
        g.setGradientFill (ColourGradient (Colour (0xff222327), 0.f, 0.f, Colour (0xff0e0e10), 0.f, (float) h, false));
        g.fillRoundedRectangle (r.reduced (0.5f), 4.f);
        g.setColour (Colour (0xff050506));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.f, 1.6f);
        g.setColour (Colour (0x30ffffff));
        g.drawRoundedRectangle (r.reduced (2.f), 3.f, 1.f);
        Path tri;
        const float cx = (float) w - 16.f, cy = (float) h * 0.5f;
        tri.addTriangle (cx - 5.f, cy - 3.f, cx + 5.f, cy - 3.f, cx, cy + 4.f);
        g.setColour (col::glow);
        g.fillPath (tri);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return gfx::uiFont (13.f, true); }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (10, 1, box.getWidth() - 32, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }
    juce::Font getPopupMenuFont() override { return gfx::uiFont (13.f, true); }
};

//==============================================================================
//  Pantalla principal: vista BROAD (4 bandas con zona objetivo) y vista FINE (curva completa)
//==============================================================================
class BalanceDisplay : public juce::Component
{
public:
    explicit BalanceDisplay (BalanceProcessor& p) : proc (p) { live.fill (0.f);  bands.fill (0.f); }

    void tick()
    {
        const int v = proc.targetVersion.load();
        if (v != seenVersion) { seenVersion = v;  tgt = proc.getTarget(); }
        frames = proc.liveFrames.load();
        if (frames > 0)
        {
            double E[bal::kBands];
            for (int k = 0; k < bal::kBands; ++k) E[k] = (double) proc.liveE[(size_t) k].load();
            float c[bal::kBands], b4[4];
            bal::relativeCurve (E, c);
            bal::relativeBands4 (E, b4);
            const float a = first ? 1.f : 0.3f;
            for (int k = 0; k < bal::kBands; ++k) live[(size_t) k] += (c[k] - live[(size_t) k]) * a;
            for (int i = 0; i < 4; ++i) bands[(size_t) i] += (b4[i] - bands[(size_t) i]) * a;
            first = false;
        }
        repaint();
    }

    bool isFine() const { return proc.apvts.getRawParameterValue (ids::view)->load() > 0.5f; }
    const bal::TargetData& target() const { return tgt; }

    void paint (juce::Graphics& g) override
    {
        const auto full = getLocalBounds().toFloat();
        gfx::drawScreen (g, full);
        if (frames <= 0)
        {
            g.setColour (col::dim);
            g.setFont (gfx::titleFont (22.f));
            g.drawText ("PLAY AUDIO THROUGH THE PLUGIN", full, juce::Justification::centred, false);
            return;
        }
        if (isFine()) paintFine (g, full.reduced (12.f, 10.f)); else paintBroad (g, full.reduced (12.f, 8.f));
    }

    //---------------------------------------------------------- solo de banda (mantener pulsado el nombre)
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = (! isFine()) ? labelAt (e.position) : -1;
        if (h != hover) { hover = h; repaint(); }
        setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = (! isFine()) ? labelAt (e.position) : -1;
        if (i >= 0) { soloing = i;  proc.soloBand.store (i + 1);  repaint(); }
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (soloing >= 0) { soloing = -1;  proc.soloBand.store (0);  repaint(); }
    }

private:
    float tolerance() const { return proc.apvts.getRawParameterValue (ids::tol)->load(); }

    juce::Rectangle<float> broadArea() const { return getLocalBounds().toFloat().reduced (12.f, 8.f); }
    int labelAt (juce::Point<float> p) const
    {
        const auto r = broadArea();
        const float colW = r.getWidth() / 4.f;
        if (p.y > r.getY() + 46.f) return -1;
        return juce::jlimit (0, 3, (int) ((p.x - r.getX()) / colW));
    }

    void paintBroad (juce::Graphics& g, juce::Rectangle<float> r)
    {
        using namespace juce;
        const char* names[4]  = { "LOW", "LOW-MID", "HIGH-MID", "HIGH" };
        const char* ranges[4] = { "20 - 250 Hz", "250 Hz - 2 kHz", "2 - 8 kHz", "8 - 20 kHz" };
        const float colW = r.getWidth() / 4.f;
        const auto plot = r.withTrimmedTop (50.f).withTrimmedBottom (4.f);
        auto Y = [&] (float db) { return jmap (jlimit (-14.f, 14.f, db), 14.f, -14.f, plot.getY(), plot.getBottom()); };

        for (int d = -12; d <= 12; d += 6)
        {
            g.setColour (Colour (d == 0 ? 0x30ffffff : 0x10ffffff));
            g.drawHorizontalLine ((int) Y ((float) d), plot.getX() + 24.f, plot.getRight());
            g.setColour (col::dim);
            g.setFont (gfx::uiFont (10.f, false));
            g.drawText ((d > 0 ? "+" : "") + String (d), Rectangle<float> (plot.getX(), Y ((float) d) - 7.f, 22.f, 14.f), Justification::centredRight, false);
        }

        for (int i = 0; i < 4; ++i)
        {
            const float x0 = r.getX() + (float) i * colW;
            const auto col4 = Rectangle<float> (x0 + 30.f, plot.getY(), colW - 40.f, plot.getHeight());
            const float zoneHalf = juce::jmax (tgt.bandSpread[(size_t) i], tolerance());
            const bool inside = tgt.valid && std::abs (bands[(size_t) i] - tgt.bandMean[(size_t) i]) <= zoneHalf;

            const auto lab = Rectangle<float> (x0 + 6.f, r.getY(), colW - 12.f, 44.f);
            const bool isSolo = (i == soloing), isHover = (i == hover);
            if (isSolo || isHover)
            {
                g.setColour (isSolo ? col::blood.withAlpha (0.55f) : Colour (0x18ffffff));
                g.fillRoundedRectangle (lab, 5.f);
            }
            g.setFont (gfx::titleFont (20.f));
            g.setColour (isSolo ? col::bone : inside ? col::bone : (tgt.valid ? col::steel : col::steelHi));
            g.drawText (names[i], lab.withHeight (26.f), Justification::centred, false);
            g.setFont (gfx::uiFont (10.f, false));
            g.setColour (col::dim);
            g.drawText (isSolo ? "SOLO" : ranges[i], lab.withTrimmedTop (26.f), Justification::centred, false);

            if (tgt.valid)
            {
                const float yt = Y (tgt.bandMean[(size_t) i] + zoneHalf), yb = Y (tgt.bandMean[(size_t) i] - zoneHalf);
                const auto zone = Rectangle<float> (col4.getX(), yt, col4.getWidth(), yb - yt);
                g.setGradientFill (ColourGradient (Colour (0xff4a7fb8).withAlpha (0.55f), 0.f, zone.getY(), Colour (0xff25456b).withAlpha (0.55f), 0.f, zone.getBottom(), false));
                g.fillRoundedRectangle (zone, 4.f);
                g.setColour (Colour (0xff86b6ea).withAlpha (0.75f));
                g.drawRoundedRectangle (zone, 4.f, 1.4f);
                g.setColour (Colour (0x40ffffff));
                g.drawHorizontalLine ((int) Y (tgt.bandMean[(size_t) i]), zone.getX() + 3.f, zone.getRight() - 3.f);
            }

            const float y = Y (bands[(size_t) i]);
            const Colour lc = (! tgt.valid || inside) ? col::bone : col::glow;
            g.setColour (lc.withAlpha (0.28f));
            g.fillRoundedRectangle (col4.getX() - 4.f, y - 5.f, col4.getWidth() + 8.f, 10.f, 4.f);
            g.setColour (lc);
            g.fillRoundedRectangle (col4.getX() - 4.f, y - 2.f, col4.getWidth() + 8.f, 4.f, 2.f);

            if (tgt.valid)
            {
                const float dev = bands[(size_t) i] - tgt.bandMean[(size_t) i];
                g.setFont (gfx::uiFont (12.f));
                g.setColour (inside ? col::steelHi : col::glow);
                g.drawText ((dev > 0 ? "+" : "") + String (dev, 1) + " dB", Rectangle<float> (col4.getX(), plot.getBottom() - 18.f, col4.getWidth(), 16.f), Justification::centred, false);
            }
        }
    }

    void paintFine (juce::Graphics& g, juce::Rectangle<float> r)
    {
        using namespace juce;
        const auto plot = r.withTrimmedLeft (28.f).withTrimmedBottom (16.f);
        auto X = [&] (double f) { return plot.getX() + plot.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0)); };
        auto Y = [&] (float db) { return jmap (jlimit (-20.f, 20.f, db), 20.f, -20.f, plot.getY(), plot.getBottom()); };

        for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
        {
            g.setColour (Colour (f == 100.0 || f == 1000.0 || f == 10000.0 ? 0x22ffffff : 0x0fffffff));
            g.drawVerticalLine ((int) X (f), plot.getY(), plot.getBottom());
            g.setColour (col::dim);
            g.setFont (gfx::uiFont (10.f, false));
            g.drawText (f >= 1000.0 ? String ((int) (f / 1000.0)) + "k" : String ((int) f), Rectangle<float> (X (f) - 20.f, plot.getBottom() + 1.f, 40.f, 14.f), Justification::centred, false);
        }
        for (int d = -18; d <= 18; d += 6)
        {
            g.setColour (Colour (d == 0 ? 0x30ffffff : 0x10ffffff));
            g.drawHorizontalLine ((int) Y ((float) d), plot.getX(), plot.getRight());
            g.setColour (col::dim);
            g.drawText ((d > 0 ? "+" : "") + String (d), Rectangle<float> (r.getX(), Y ((float) d) - 7.f, 24.f, 14.f), Justification::centredRight, false);
        }
        g.setColour (Colour (0x30ffffff));
        for (float f : bal::kXover)
            for (float y = plot.getY(); y < plot.getBottom(); y += 8.f) g.drawVerticalLine ((int) X (f), y, y + 3.f);

        if (tgt.valid)
        {
            Path top, bottom;
            for (int k = 0; k < bal::kBands; ++k)
            {
                const float half = juce::jmax (tgt.spread[(size_t) k], tolerance());
                const float x = X (bal::bandCenter (k));
                const float yt = Y (tgt.mean[(size_t) k] + half), yb = Y (tgt.mean[(size_t) k] - half);
                if (k == 0) { top.startNewSubPath (x, yt); bottom.startNewSubPath (x, yb); } else { top.lineTo (x, yt); bottom.lineTo (x, yb); }
            }
            Path zone = top;
            for (int k = bal::kBands - 1; k >= 0; --k)
            {
                const float half = juce::jmax (tgt.spread[(size_t) k], tolerance());
                zone.lineTo (X (bal::bandCenter (k)), Y (tgt.mean[(size_t) k] - half));
            }
            zone.closeSubPath();
            g.setGradientFill (ColourGradient (Colour (0xff4a7fb8).withAlpha (0.5f), 0.f, plot.getY(), Colour (0xff25456b).withAlpha (0.5f), 0.f, plot.getBottom(), false));
            g.fillPath (zone);
            g.setColour (Colour (0xff86b6ea).withAlpha (0.7f));
            g.strokePath (top, PathStrokeType (1.3f));
            g.strokePath (bottom, PathStrokeType (1.3f));
        }

        Path curve;
        for (int k = 0; k < bal::kBands; ++k)
        {
            const Point<float> p (X (bal::bandCenter (k)), Y (live[(size_t) k]));
            if (k == 0) curve.startNewSubPath (p); else curve.lineTo (p);
        }
        g.setColour (col::bone.withAlpha (0.18f));
        g.strokePath (curve, PathStrokeType (6.f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (col::bone);
        g.strokePath (curve, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));
        if (tgt.valid)
        {
            auto outside = [&] (int j) { return std::abs (live[(size_t) j] - tgt.mean[(size_t) j]) > juce::jmax (tgt.spread[(size_t) j], tolerance()); };
            for (int k = 1; k < bal::kBands; ++k)
                if (outside (k) || outside (k - 1))
                {
                    g.setColour (col::glow);
                    g.drawLine (X (bal::bandCenter (k - 1)), Y (live[(size_t) (k - 1)]), X (bal::bandCenter (k)), Y (live[(size_t) k]), 2.6f);
                }
        }
    }

    BalanceProcessor& proc;
    bal::TargetData tgt;
    std::array<float, bal::kBands> live {};
    std::array<float, 4> bands {};
    int seenVersion = -1, frames = 0, hover = -1, soloing = -1;
    bool first = true;
};

//==============================================================================
//  Medidor de crest factor de los graves (izquierda = muy dinámico, derecha = muy comprimido)
//==============================================================================
class CrestBar : public juce::Component
{
public:
    explicit CrestBar (BalanceProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }

    void tick (const bal::TargetData& t)
    {
        tgt = t;
        valid = proc.liveCrestValid.load();
        if (valid) { const float c = proc.liveCrest.load(); value = first ? c : value + (c - value) * 0.25f; first = false; }
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto full = getLocalBounds().toFloat();
        gfx::drawScreen (g, full);
        const auto r = Rectangle<float> (full.getX() + 14.f, full.getY() + 12.f, full.getWidth() - 28.f, 24.f);
        auto X = [&] (float c) { return jmap (jlimit (6.f, 22.f, c), 22.f, 6.f, r.getX(), r.getRight()); };

        g.setColour (Colour (0xff121214));
        g.fillRoundedRectangle (r, 4.f);
        if (tgt.valid && tgt.hasCrest)
        {
            const float half = juce::jmax (tgt.crestSpread, 1.5f);
            const float x0 = X (tgt.crestMean + half), x1 = X (tgt.crestMean - half);
            g.setGradientFill (ColourGradient (Colour (0xff4a7fb8).withAlpha (0.6f), 0.f, r.getY(), Colour (0xff25456b).withAlpha (0.6f), 0.f, r.getBottom(), false));
            g.fillRect (x0, r.getY(), x1 - x0, r.getHeight());
            g.setColour (Colour (0xff86b6ea).withAlpha (0.8f));
            g.drawRect (x0, r.getY(), x1 - x0, r.getHeight(), 1.3f);
        }
        g.setColour (Colour (0x44ffffff));
        for (float c : { 6.f, 10.f, 14.f, 18.f, 22.f }) g.drawVerticalLine ((int) X (c), r.getBottom() - 5.f, r.getBottom());
        g.setFont (gfx::uiFont (9.f, false));
        g.setColour (col::dim);
        for (float c : { 6.f, 10.f, 14.f, 18.f, 22.f })
            g.drawText (String ((int) c), Rectangle<float> (X (c) - 12.f, r.getBottom() + 1.f, 24.f, 12.f), Justification::centred, false);

        if (valid)
        {
            const bool inside = tgt.valid && tgt.hasCrest && std::abs (value - tgt.crestMean) <= juce::jmax (tgt.crestSpread, 1.5f);
            const Colour c = (! tgt.valid || ! tgt.hasCrest || inside) ? col::bone : col::glow;
            g.setColour (c.withAlpha (0.3f));
            g.fillRoundedRectangle (X (value) - 5.f, r.getY() - 3.f, 10.f, r.getHeight() + 6.f, 4.f);
            g.setColour (c);
            g.fillRoundedRectangle (X (value) - 2.f, r.getY() - 2.f, 4.f, r.getHeight() + 4.f, 2.f);
        }
        g.setFont (gfx::uiFont (10.f));
        g.setColour (col::steelHi);
        g.drawText ("TOO DYNAMIC", Rectangle<float> (full.getX() + 12.f, full.getBottom() - 18.f, 120.f, 14.f), Justification::centredLeft, false);
        g.drawText ("TOO COMPRESSED", Rectangle<float> (full.getRight() - 132.f, full.getBottom() - 18.f, 120.f, 14.f), Justification::centredRight, false);
    }

    bool hasValue() const { return valid; }
    float getValue() const { return value; }

private:
    BalanceProcessor& proc;
    bal::TargetData tgt;
    bool valid = false, first = true;
    float value = 12.f;
};

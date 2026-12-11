#include "PluginEditor.h"

using namespace juce;

namespace UI
{
    OrionLookAndFeel::OrionLookAndFeel()
    {
        setColour (Slider::textBoxTextColourId, ink.withAlpha (0.85f));
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
        setColour (Label::textColourId, ink.withAlpha (0.8f));
        setColour (ComboBox::backgroundColourId, Colour (0xff12183f));
        setColour (ComboBox::textColourId, ink);
        setColour (ComboBox::outlineColourId, ink.withAlpha (0.25f));
        setColour (ComboBox::arrowColourId, gold);
        setColour (PopupMenu::backgroundColourId, Colour (0xff12183f));
        setColour (PopupMenu::textColourId, ink);
        setColour (PopupMenu::highlightedBackgroundColourId, gold.withAlpha (0.3f));
    }

    Label* OrionLookAndFeel::createSliderTextBox (Slider& s)
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (FontOptions (13.0f));
        l->setJustificationType (Justification::centred);
        l->setColour (Label::outlineColourId, Colours::transparentBlack);
        l->setColour (Label::outlineWhenEditingColourId, ink.withAlpha (0.4f));
        return l;
    }

    void OrionLookAndFeel::drawLabel (Graphics& g, Label& l)
    {
        if (l.isBeingEdited()) { LookAndFeel_V4::drawLabel (g, l); return; }
        g.setFont (l.getFont());
        g.setColour (l.findColour (Label::textColourId));
        g.drawText (l.getText(), l.getLocalBounds(), l.getJustificationType(), false);
    }

    void OrionLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                             float a0, float a1, Slider& s)
    {
        const auto accent = s.findColour (Slider::rotarySliderFillColourId);
        auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float r = jmin (area.getWidth(), area.getHeight()) * 0.5f;
        const auto c = area.getCentre();
        const float ang = a0 + pos * (a1 - a0);

        // Aro: pista y valor
        const float ring = r - 2.0f;
        Path track; track.addCentredArc (c.x, c.y, ring, ring, 0.0f, a0, a1, true);
        g.setColour (ink.withAlpha (0.12f));
        g.strokePath (track, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
        Path val; val.addCentredArc (c.x, c.y, ring, ring, 0.0f, a0, ang, true);
        g.setColour (accent.withAlpha (0.25f));
        g.strokePath (val, PathStrokeType (7.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (val, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));

        // Cuerpo: cristal oscuro
        const float kr = ring - 8.0f;
        g.setGradientFill (ColourGradient (Colour (0xff3a3f7a), c.x - kr * 0.4f, c.y - kr * 0.6f,
                                           Colour (0xff0c1033), c.x + kr * 0.5f, c.y + kr * 0.8f, true));
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
        g.setColour (ink.withAlpha (0.22f));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.18f), c.x, c.y - kr, Colours::transparentWhite, c.x, c.y, false));
        g.fillEllipse (c.x - kr * 0.8f, c.y - kr * 0.95f, kr * 1.6f, kr * 1.0f);

        // Estrellita indicadora
        const Point<float> dir (std::sin (ang), -std::cos (ang));
        const auto tip = c + dir * (kr * 0.68f);
        g.setColour (accent);
        g.drawLine ({ c + dir * (kr * 0.28f), tip }, 2.0f);
        Path star; star.addStar (tip, 4, kr * 0.07f, kr * 0.2f, ang);
        g.fillPath (star);
    }

    KnobUnit::KnobUnit (AudioProcessorValueTreeState& s, const char* id, const String& name, Colour accent)
    {
        label.setText (name, dontSendNotification);
        label.setJustificationType (Justification::centred);
        label.setFont (FontOptions (12.0f, Font::bold));
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);

        slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        slider.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        slider.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18);
        slider.setColour (Slider::rotarySliderFillColourId, accent);
        slider.setDoubleClickReturnValue (true, s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
        slider.setVelocityBasedMode (false);
        label.setColour (Label::textColourId, accent.withAlpha (0.9f));
        addAndMakeVisible (slider);
        attach = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    }

    void KnobUnit::resized()
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (16));
        slider.setBounds (r);
    }
}

namespace UI
{
    PowerButton::PowerButton (AudioProcessorValueTreeState& s, const char* id, Colour a) : Button (id), accent (a)
    {
        setClickingTogglesState (true);
        attach = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (s, id, *this);
    }

    void PowerButton::paintButton (Graphics& g, bool over, bool)
    {
        auto r = getLocalBounds().toFloat().reduced (1.5f);
        const bool on = getToggleState();
        const float rad = r.getHeight() * 0.5f;
        if (on)
        {
            g.setColour (accent.withAlpha (0.25f));
            g.fillRoundedRectangle (r.expanded (1.0f), rad + 1.0f);
            g.setColour (accent);
            g.fillRoundedRectangle (r, rad);
        }
        else
        {
            g.setColour (Colour (0xff0b0e2a));
            g.fillRoundedRectangle (r, rad);
            g.setColour (ink.withAlpha (over ? 0.6f : 0.35f));
            g.drawRoundedRectangle (r, rad, 1.2f);
        }
        // puntito de "led"
        const float d = r.getHeight() * 0.36f;
        g.setColour (on ? Colour (0xff10132f) : ink.withAlpha (0.35f));
        g.fillEllipse (r.getX() + rad - d * 0.5f, r.getCentreY() - d * 0.5f, d, d);
        g.setFont (FontOptions (12.0f, Font::bold));
        g.setColour (on ? Colour (0xff10132f) : ink.withAlpha (0.6f));
        g.drawText (on ? "ON" : "OFF", r.withTrimmedLeft (rad + d * 0.4f), Justification::centred);
    }
}

//==============================================================================
namespace
{
    constexpr int W = 1160, H = 600;
    constexpr int lowKey = 36, highKey = 96;
}

OrionEditor::OrionEditor (OrionProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      aTone  (p.apvts, PID::aTone,  "TONE",   UI::gold), aDecay (p.apvts, PID::aDecay, "DECAY", UI::gold), aVar (p.apvts, PID::aVar, "VARIA", UI::rose),
      bTone  (p.apvts, PID::bTone,  "TONE",   UI::ice),  bDecay (p.apvts, PID::bDecay, "DECAY", UI::ice),  bVar (p.apvts, PID::bVar, "VARIA", UI::rose),
      cTone  (p.apvts, PID::cTone,  "TONE",   UI::sage), cDecay (p.apvts, PID::cDecay, "DECAY", UI::sage), cVar (p.apvts, PID::cVar, "VARIA", UI::rose),
      cLevel (p.apvts, PID::cLevel, "NIVEL",  UI::sage),
      blend  (p.apvts, PID::blend,  "BLEND  A < > B", UI::ink),
      seed   (p.apvts, PID::seed,   "ORION",  UI::rose), space (p.apvts, PID::space, "SPACE", UI::ink), volume (p.apvts, PID::volume, "VOL", UI::ink),
      aPower (p.apvts, PID::aOn, UI::gold), bPower (p.apvts, PID::bOn, UI::ice), cPower (p.apvts, PID::cOn, UI::sage),
      keyboard (p.keyState, MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    setSize (W, H);

    seed.slider.textFromValueFunction = [] (double v) { return "# " + String (roundToInt (v)); };
    seed.slider.updateText();
    seed.slider.setTooltip ("Cambia el numero para repartir los timbres de otra forma entre las teclas");

    for (auto* k : { &aTone, &aDecay, &aVar, &bTone, &bDecay, &bVar, &cTone, &cDecay, &cVar, &cLevel, &blend, &seed, &space, &volume })
        addAndMakeVisible (*k);
    for (auto* b : { &aPower, &bPower, &cPower })
    {
        addAndMakeVisible (*b);
        b->onStateChange = [this] { repaint(); };
    }

    keyboard.setAvailableRange (lowKey, highKey);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setWantsKeyboardFocus (false);
    keyboard.setColour (MidiKeyboardComponent::whiteNoteColourId, Colour (0xffe9e6f7));
    keyboard.setColour (MidiKeyboardComponent::blackNoteColourId, Colour (0xff0e1133));
    keyboard.setColour (MidiKeyboardComponent::keySeparatorLineColourId, Colour (0xff6b6aa0));
    keyboard.setColour (MidiKeyboardComponent::keyDownOverlayColourId, UI::gold.withAlpha (0.75f));
    keyboard.setColour (MidiKeyboardComponent::mouseOverKeyOverlayColourId, UI::ice.withAlpha (0.25f));
    keyboard.setColour (MidiKeyboardComponent::shadowColourId, Colour (0x66000000));
    keyboard.setColour (MidiKeyboardComponent::upDownButtonBackgroundColourId, Colours::transparentBlack);
    addAndMakeVisible (keyboard);

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    lastParams = proc.readParams();
    startTimerHz (12);
}

OrionEditor::~OrionEditor() { setLookAndFeel (nullptr); }

void OrionEditor::timerCallback()
{
    const auto p = proc.readParams();
    if (std::memcmp (&p, &lastParams, sizeof (p)) != 0)
    {
        lastParams = p;
        repaint();
    }
}

void OrionEditor::resized()
{
    cardA   = { 24,  100, 270, 310 };
    cardB   = { 306, 100, 270, 310 };
    cardC   = { 588, 100, 330, 310 };
    cardMid = { 930, 100, 206, 310 };

    auto row = [] (Rectangle<int> card, std::initializer_list<UI::KnobUnit*> knobs)
    {
        const int n = (int) knobs.size();
        const int w = (card.getWidth() - 16) / n;
        int i = 0;
        for (auto* k : knobs) k->setBounds (card.getX() + 8 + w * i++, card.getY() + 54, w, 138);
    };
    row (cardA, { &aTone, &aDecay, &aVar });
    row (cardB, { &bTone, &bDecay, &bVar });
    row (cardC, { &cTone, &cDecay, &cVar, &cLevel });

    for (auto [btn, card] : { std::pair<UI::PowerButton*, Rectangle<int>> { &aPower, cardA }, { &bPower, cardB }, { &cPower, cardC } })
        btn->setBounds (card.getRight() - 84, card.getY() + 14, 70, 26);

    blend.setBounds (cardMid.getX() + 18, cardMid.getY() + 40, 170, 178);
    const int sw = 62, sy = cardMid.getY() + 226;
    seed.setBounds   (cardMid.getX() + 10,          sy, sw, 78);
    space.setBounds  (cardMid.getX() + 10 + sw,     sy, sw, 78);
    volume.setBounds (cardMid.getX() + 10 + sw * 2, sy, sw, 78);

    auto prof = [] (Rectangle<int> c) { return Rectangle<float> ((float) c.getX() + 14.0f, (float) c.getY() + 208.0f, (float) c.getWidth() - 28.0f, 70.0f); };
    profileA = prof (cardA); profileB = prof (cardB); profileC = prof (cardC);

    presetBox.setBounds (W - 24 - 200, 28, 200, 28);
    keyboard.setBounds (24, 432, W - 48, 140);
    keyboard.setKeyWidth ((float) (W - 48) / 36.0f);
    renderBackground();
}

//==============================================================================
void OrionEditor::renderBackground()
{
    const float scale = jlimit (1.0f, 3.0f, Component::getApproximateScaleFactorForComponent (this));
    lastScale = scale;
    background = Image (Image::ARGB, roundToInt ((float) W * scale), roundToInt ((float) H * scale), true);
    Graphics g (background);
    g.addTransform (AffineTransform::scale (scale));

    g.setGradientFill (ColourGradient (UI::navyTop, 0.0f, 0.0f, UI::navyBottom, 0.0f, (float) H, false));
    g.fillAll();

    // Nebulosa suave
    g.setGradientFill (ColourGradient (Colour (0x338a5cff), 700.0f, 60.0f, Colours::transparentBlack, 700.0f, 330.0f, true));
    g.fillRect (0, 0, W, H);
    g.setGradientFill (ColourGradient (Colour (0x2a2f8aff), 120.0f, 380.0f, Colours::transparentBlack, 120.0f, 640.0f, true));
    g.fillRect (0, 0, W, H);

    // Estrellas
    Random rnd (4242);
    for (int i = 0; i < 260; ++i)
    {
        const float x = rnd.nextFloat() * (float) W, y = rnd.nextFloat() * (float) H;
        const float s = 0.5f + rnd.nextFloat() * rnd.nextFloat() * 2.0f;
        g.setColour (Colours::white.withAlpha (0.15f + rnd.nextFloat() * 0.55f));
        g.fillEllipse (x, y, s, s);
    }

    // Constelacion de Orion (arriba, entre el titulo y el selector)
    struct S { float x, y, r; Colour c; };
    const Rectangle<float> box (640.0f, 12.0f, 130.0f, 76.0f);
    auto P = [&] (float x, float y) { return Point<float> (box.getX() + x * box.getWidth(), box.getY() + y * box.getHeight()); };
    const Point<float> meissa = P (0.5f, 0.0f), betel = P (0.18f, 0.12f), bell = P (0.82f, 0.14f),
                       alnitak = P (0.40f, 0.52f), alnilam = P (0.5f, 0.5f), mintaka = P (0.6f, 0.48f),
                       saiph = P (0.28f, 0.98f), rigel = P (0.84f, 0.92f);
    g.setColour (UI::ink.withAlpha (0.28f));
    auto line = [&] (Point<float> a, Point<float> b) { g.drawLine ({ a, b }, 1.0f); };
    line (meissa, betel); line (meissa, bell); line (betel, alnitak); line (bell, mintaka);
    line (alnitak, alnilam); line (alnilam, mintaka); line (alnitak, saiph); line (mintaka, rigel);
    auto star = [&] (Point<float> p, float r, Colour c)
    {
        g.setGradientFill (ColourGradient (c.withAlpha (0.6f), p.x, p.y, Colours::transparentBlack, p.x + r * 3.0f, p.y, true));
        g.fillEllipse (p.x - r * 3.0f, p.y - r * 3.0f, r * 6.0f, r * 6.0f);
        g.setColour (c);
        g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
    };
    star (betel, 3.2f, Colour (0xffffa970)); star (rigel, 3.2f, Colour (0xffa9d6ff));
    star (bell, 2.2f, UI::ink); star (meissa, 1.6f, UI::ink); star (saiph, 2.0f, UI::ink);
    star (alnitak, 2.0f, UI::ink); star (alnilam, 2.2f, UI::ink); star (mintaka, 2.0f, UI::ink);

    // Titulo
    g.setColour (UI::ink);
    g.setFont (FontOptions (30.0f, Font::plain));
    g.drawText (String::fromUTF8 ("S U P E R   O R I O N"), 28, 18, 480, 40, Justification::centredLeft);
    g.setColour (UI::ink.withAlpha (0.55f));
    g.setFont (FontOptions (13.0f));
    g.drawText ("soft keys  -  tres capas  -  cada tecla suena distinta", 30, 56, 480, 20, Justification::centredLeft);

    // Tarjetas
    auto card = [&] (Rectangle<int> r, Colour accent, const String& title, const String& sub)
    {
        auto f = r.toFloat();
        g.setGradientFill (ColourGradient (Colour (0x66202a6a), f.getX(), f.getY(), Colour (0x66100f3a), f.getX(), f.getBottom(), false));
        g.fillRoundedRectangle (f, 20.0f);
        g.setColour (accent.withAlpha (0.35f));
        g.drawRoundedRectangle (f.reduced (0.5f), 20.0f, 1.2f);
        g.setColour (accent);
        g.setFont (FontOptions (15.0f, Font::bold));
        g.drawText (title, r.getX() + 18, r.getY() + 12, 140, 22, Justification::centredLeft);
        g.setColour (UI::ink.withAlpha (0.5f));
        g.setFont (FontOptions (12.0f));
        g.drawText (sub, r.getX() + 18, r.getY() + 30, 200, 18, Justification::centredLeft);
    };
    card (cardA, UI::gold, "CAPA A", "fieltro, suave, redondo");
    card (cardB, UI::ice, "CAPA B", "cristal, aire, rarito");
    card (cardC, UI::sage, "CAPA C", "piano real grabado, organico");
    card (cardMid, UI::ink, "MEZCLA", "");

    // Marco de los perfiles
    for (auto pr : { profileA, profileB, profileC })
    {
        g.setColour (Colour (0x55060820));
        g.fillRoundedRectangle (pr.expanded (4.0f, 4.0f), 10.0f);
    }
    g.setColour (UI::ink.withAlpha (0.45f));
    g.setFont (FontOptions (11.0f));
    for (auto pr : { profileA, profileB, profileC })
        g.drawText ("brillo de cada tecla (grave > agudo)", pr.getX() - 4.0f, pr.getBottom() + 7.0f, pr.getWidth(), 14.0f, Justification::centred);

    g.setColour (UI::ink.withAlpha (0.45f));
    g.drawText ("VARIA = cuanto cambia cada tecla   -   ORION = otro reparto de timbres   -   BLEND mezcla A y B, NIVEL sube la C",
                24, cardMid.getBottom() + 3, W - 48, 14, Justification::centred);
    g.setColour (UI::ink.withAlpha (0.3f));
    g.setFont (FontOptions (10.0f));
    g.drawText ("Capa C: Salamander Grand Piano (Alexander Holm, CC-BY 3.0)", 24, H - 22, W - 48, 14, Justification::centredRight);
}

void OrionEditor::drawProfile (Graphics& g, Rectangle<float> area, int layer, Colour c) const
{
    const auto& p = lastParams;
    const orion::LayerParams lp { layer == 0 ? p.aTone : (layer == 1 ? p.bTone : p.cTone),
                                  layer == 0 ? p.aDecay : (layer == 1 ? p.bDecay : p.cDecay),
                                  layer == 0 ? p.aVar : (layer == 1 ? p.bVar : p.cVar), layer, p.seed };
    const int n = highKey - lowKey + 1;
    const float bw = area.getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const float fc = orion::layerCutoff (lp, lowKey + i, 0.8f);
        const float t = jlimit (0.0f, 1.0f, (std::log2 (fc) - 7.6f) / 5.6f);
        const float hgt = 3.0f + t * (area.getHeight() - 4.0f);
        g.setColour (c.withAlpha (0.35f + 0.6f * t));
        g.fillRoundedRectangle (area.getX() + (float) i * bw + 0.5f, area.getBottom() - hgt, jmax (1.5f, bw - 1.0f), hgt, 1.0f);
    }
}

void OrionEditor::paint (Graphics& g)
{
    if (background.isNull() || std::abs (Component::getApproximateScaleFactorForComponent (this) - lastScale) > 0.01f)
        renderBackground();
    g.drawImageTransformed (background, AffineTransform::scale (1.0f / lastScale));
    drawProfile (g, profileA, 0, UI::gold);
    drawProfile (g, profileB, 1, UI::ice);
    drawProfile (g, profileC, 2, UI::sage);
}

// Capa apagada: tarjeta oscurecida (el boton de encender queda limpio)
void OrionEditor::paintOverChildren (Graphics& g)
{
    for (auto [btn, card] : { std::pair<UI::PowerButton*, Rectangle<int>> { &aPower, cardA }, { &bPower, cardB }, { &cPower, cardC } })
    {
        if (btn->getToggleState()) continue;
        Path p;
        p.setUsingNonZeroWinding (false);
        p.addRoundedRectangle (card.toFloat(), 20.0f);
        auto hole = btn->getBounds().toFloat().reduced (1.0f);
        p.addRoundedRectangle (hole, hole.getHeight() * 0.5f);
        g.setColour (Colour (0xb0050716));
        g.fillPath (p);
    }
}

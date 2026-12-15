#include "PluginEditor.h"
#include "BinaryData.h"

using namespace shem;
using namespace shemui;

// =================================================================== assets
static juce::Image loadPng (const void* data, int size)
{
    return juce::ImageCache::getFromMemory (data, size);
}

ShemAssets::ShemAssets()
{
    extraBold = juce::Typeface::createSystemTypefaceFor (BinaryData::MontserratExtraBold_ttf, BinaryData::MontserratExtraBold_ttfSize);
    semiBold  = juce::Typeface::createSystemTypefaceFor (BinaryData::MontserratSemiBold_ttf, BinaryData::MontserratSemiBold_ttfSize);
    regular   = juce::Typeface::createSystemTypefaceFor (BinaryData::MontserratRegular_ttf, BinaryData::MontserratRegular_ttfSize);
    paint    = loadPng (BinaryData::paint_sage_png, BinaryData::paint_sage_pngSize);
    wear     = loadPng (BinaryData::wear_overlay_png, BinaryData::wear_overlay_pngSize);
    metal    = loadPng (BinaryData::brushed_metal_png, BinaryData::brushed_metal_pngSize);
    plateTex = loadPng (BinaryData::plate_black_png, BinaryData::plate_black_pngSize);
    woodTex  = loadPng (BinaryData::wood_png, BinaryData::wood_pngSize);
    logo     = loadPng (BinaryData::logo_png, BinaryData::logo_pngSize);
}

juce::Font ShemAssets::font (juce::Typeface::Ptr tf, float h, float kerning) const
{
    return juce::Font (juce::FontOptions (tf).withHeight (h).withKerningFactor (kerning));
}

// tiled texture fill; scale < 1 packs more texels per pixel (stays crisp at 150 % zoom)
static void fillTexture (juce::Graphics& g, const juce::Image& img, juce::Rectangle<float> r, float scale = 0.5f,
                         float dx = 0, float dy = 0, float alpha = 1.0f)
{
    if (! img.isValid()) return;
    juce::Graphics::ScopedSaveState s (g);
    g.setFillType (juce::FillType (img, juce::AffineTransform::scale (scale).translated (dx, dy)));
    g.setOpacity (alpha);
    g.fillRect (r);
}

// =================================================================== LookAndFeel
ShemLookAndFeel::ShemLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, cream);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, plateLight);
    setColour (juce::Label::textColourId, ink);
    setColour (juce::ComboBox::backgroundColourId, plate);
    setColour (juce::ComboBox::textColourId, cream);
    setColour (juce::ComboBox::outlineColourId, plateLight);
    setColour (juce::ComboBox::arrowColourId, cream);
    setColour (juce::PopupMenu::backgroundColourId, plate);
    setColour (juce::PopupMenu::textColourId, cream);
    setColour (juce::PopupMenu::headerTextColourId, sage);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, plateLight);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextButton::textColourOffId, cream);
    setColour (juce::TextButton::textColourOnId, meterGlow);
    setColour (juce::TooltipWindow::backgroundColourId, plate);
    setColour (juce::TooltipWindow::textColourId, cream);
    setColour (juce::TooltipWindow::outlineColourId, plateLight);
    setColour (juce::TextEditor::backgroundColourId, plate);
    setColour (juce::TextEditor::textColourId, cream);
    setColour (juce::TextEditor::highlightColourId, plateLight);
    setColour (juce::CaretComponent::caretColourId, cream);
}

void ShemLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float a0, float a1, juce::Slider& s)
{
    auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float d = juce::jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float rScale = d * 0.5f;              // printed scale radius
    const float r = rScale * 0.80f;              // knob skirt radius
    const float ang = a0 + pos * (a1 - a0);
    const bool stepped = (bool) s.getProperties().getWithDefault ("stepped", false);
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);

    // ---- printed scale (ink on the enamel) ----
    int ticks = 10;
    if (stepped) { int st = (int) std::lround (s.getMaximum() - s.getMinimum()); if (st > 0 && st <= 16) ticks = st; }
    for (int i = 0; i <= ticks; ++i)
    {
        float t = a0 + (a1 - a0) * (float) i / (float) ticks;
        bool major = (i == 0 || i == ticks || (bipolar && i * 2 == ticks));
        auto p1 = c.getPointOnCircumference (rScale - (major ? 5.0f : 3.5f), t);
        auto p2 = c.getPointOnCircumference (rScale, t);
        g.setColour (ink.withAlpha (major ? 0.85f : 0.55f));
        g.drawLine ({ p1, p2 }, major ? 1.5f : 1.0f);
    }
    // position arc (thin, signal red) – makes the setting readable at a glance
    {
        float from = bipolar ? (a0 + a1) * 0.5f : a0;
        juce::Path arc; arc.addCentredArc (c.x, c.y, rScale - 7.5f, rScale - 7.5f, 0, juce::jmin (from, ang), juce::jmax (from, ang), true);
        g.setColour (signalRed.withAlpha (0.85f));
        g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }

    // ---- shadow ----
    {
        juce::ColourGradient sh (juce::Colours::black.withAlpha (0.45f), c.x + 2, c.y + 4, juce::Colours::transparentBlack, c.x + 2 + r * 1.25f, c.y + 4, true);
        g.setGradientFill (sh);
        g.fillEllipse (c.x - r * 1.2f + 2, c.y - r * 1.2f + 4, r * 2.4f, r * 2.4f);
    }
    // ---- skirt with knurling ----
    g.setColour (bakelite);
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    {
        const int knurls = 36;
        for (int i = 0; i < knurls; ++i)
        {
            float t = juce::MathConstants<float>::twoPi * (float) i / knurls;
            auto p1 = c.getPointOnCircumference (r * 0.84f, t), p2 = c.getPointOnCircumference (r * 0.99f, t);
            float lit = 0.5f + 0.5f * std::cos (t + 2.3f);        // light from upper-left
            g.setColour (juce::Colour (0xff3a2a20).withAlpha (0.25f + 0.55f * lit));
            g.drawLine ({ p1, p2 }, 1.0f);
        }
    }
    g.setColour (juce::Colour (0xff050200));
    g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 1.0f);
    // ---- domed cap ----
    const float rc = r * 0.74f;
    {
        juce::ColourGradient dome (juce::Colour (0xff4a382c), c.x - rc * 0.45f, c.y - rc * 0.55f,
                                   bakelite, c.x + rc * 0.35f, c.y + rc * 0.9f, true);
        g.setGradientFill (dome);
        g.fillEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2, 1.0f);
        // specular
        juce::ColourGradient spec (juce::Colours::white.withAlpha (0.20f), c.x - rc * 0.35f, c.y - rc * 0.5f,
                                   juce::Colours::transparentWhite, c.x - rc * 0.35f, c.y + rc * 0.1f, false);
        g.setGradientFill (spec);
        g.fillEllipse (c.x - rc * 0.75f, c.y - rc * 0.85f, rc * 1.2f, rc * 0.8f);
    }
    // ---- indicator: engraved cream line across cap + skirt notch ----
    {
        auto p1 = c.getPointOnCircumference (rc * 0.18f, ang), p2 = c.getPointOnCircumference (r * 0.97f, ang);
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawLine ({ p1.translated (0.6f, 0.8f), p2.translated (0.6f, 0.8f) }, 2.6f);
        g.setColour (cream); g.drawLine ({ p1, p2 }, 2.2f);
    }
}

juce::Label* ShemLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setColour (juce::Label::textColourId, cream);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::textWhenEditingColourId, cream);
    l->setFont (assets->font (assets->regular, 10.5f));
    l->setJustificationType (juce::Justification::centred);
    return l;
}

void ShemLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
    fillTexture (g, assets->plateTex, r);
    g.setColour (juce::Colours::black.withAlpha (0.55f)); g.drawRect (r, 1.0f);
    g.setColour (plateLight.withAlpha (0.6f)); g.drawLine (1, (float) h - 1, (float) w - 1, (float) h - 1, 1.0f);
    juce::Path tri; float cx = (float) w - 14.0f, cy = (float) h * 0.5f;
    tri.addTriangle (cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId)); g.fillPath (tri);
}

juce::Font ShemLookAndFeel::getComboBoxFont (juce::ComboBox&) { return assets->font (assets->semiBold, 13.0f); }
void ShemLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& l)
{
    l.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2);
    l.setFont (getComboBoxFont (box));
}
juce::Font ShemLookAndFeel::getPopupMenuFont() { return assets->font (assets->regular, 14.0f); }
juce::Font ShemLookAndFeel::getTextButtonFont (juce::TextButton&, int h) { return assets->font (assets->extraBold, juce::jmin (12.0f, h * 0.48f), 0.06f); }

void ShemLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    // mechanical push button: chrome bezel, black cap, lamp when toggled on
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    juce::ColourGradient bez (juce::Colour (0xffd9d6cc), r.getX(), r.getY(), juce::Colour (0xff6d6a60), r.getX(), r.getBottom(), false);
    g.setGradientFill (bez); g.fillRoundedRectangle (r, 3.0f);
    auto cap = r.reduced (2.5f).translated (0, down ? 1.0f : 0.0f);
    const bool on = b.getToggleState();
    juce::ColourGradient cg (on ? juce::Colour (0xff5a1612) : juce::Colour (0xff3a2a20), cap.getX(), cap.getY(),
                             on ? juce::Colour (0xff2a0806) : bakelite, cap.getX(), cap.getBottom(), false);
    g.setGradientFill (cg); g.fillRoundedRectangle (cap, 2.5f);
    if (on)
    {
        g.setColour (signalRedHi.withAlpha (0.35f));
        g.fillRoundedRectangle (cap.reduced (1.5f), 2.0f);
    }
    if (over) { g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (cap, 2.5f); }
    g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawRoundedRectangle (cap, 2.5f, 1.0f);
}

// =================================================================== knob
ShemKnob::ShemKnob (ShemsintProcessor& p, int index, bool big) : param (index), proc (p), large (big)
{
    const ParamDef& d = paramDefs()[index];
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.getProperties().set ("bipolar", d.min < 0 && d.type == 0);
    slider.getProperties().set ("stepped", d.type != 0);
    slider.setMouseDragSensitivity (large ? 300 : 220);
    slider.setVelocityBasedMode (false);
    slider.setDoubleClickReturnValue (true, d.def);
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, d.id, slider);
    slider.textFromValueFunction = [index] (double v) { return ShemsintProcessor::formatValue (index, (float) v); };
    slider.onValueChange = [this] { repaint(); };
    slider.addMouseListener (this, false);
    addChildComponent (interceptor);
    setTooltip (juce::String (d.name) + "  (double-click: default, right-click: MIDI Learn)");
}

ShemKnob::~ShemKnob() { slider.removeMouseListener (this); }

void ShemKnob::resized()
{
    auto r = getLocalBounds();
    if (large) slider.setBounds (r.withTrimmedTop (16).withTrimmedBottom (20));
    else       slider.setBounds (r.getX() + 4, 14, r.getWidth() - 8, r.getHeight() - 14 - 20);
    interceptor.setBounds (getLocalBounds());
}

void ShemKnob::paint (juce::Graphics& g)
{
    const ParamDef& d = paramDefs()[param];
    // legend (printed)
    g.setColour (ink);
    g.setFont (assets->font (assets->semiBold, large ? 12.5f : 9.5f, 0.04f));
    juce::String name = large ? juce::String ("MASTER") : juce::String (d.name).toUpperCase();
    g.drawFittedText (name, 0, 0, getWidth(), large ? 16 : 13, juce::Justification::centred, 1, 0.8f);
    // value window: black plate with cream readout
    auto win = juce::Rectangle<float> (6.0f, (float) getHeight() - 18.0f, (float) getWidth() - 12.0f, 15.0f);
    if (large) win = win.withSizeKeepingCentre (juce::jmin (90.0f, win.getWidth()), 16.0f);
    fillTexture (g, assets->plateTex, win);
    g.setColour (juce::Colours::black.withAlpha (0.8f)); g.drawRect (win, 1.0f);
    g.setColour (sageLight.withAlpha (0.35f)); g.drawLine (win.getX(), win.getBottom() + 0.5f, win.getRight(), win.getBottom() + 0.5f, 1.0f);
    g.setColour (cream);
    g.setFont (assets->font (assets->regular, large ? 11.5f : 10.0f));
    g.drawFittedText (ShemsintProcessor::formatValue (param, (float) slider.getValue()), win.toNearestInt().reduced (2, 0),
                      juce::Justification::centred, 1, 0.7f);
}

void ShemKnob::paintOverChildren (juce::Graphics& g)
{
    if (mappedCC >= 0)
    {
        g.setColour (signalRed);
        g.setFont (assets->font (assets->extraBold, 8.0f));
        g.drawText ("CC" + juce::String (mappedCC), getWidth() - 30, 12, 28, 10, juce::Justification::centredRight);
    }
    if (learnMode)
    {
        auto c = slider.getBounds().toFloat().getCentre();
        float rr = juce::jmin (slider.getWidth(), slider.getHeight()) * 0.5f;
        g.setColour (learnTarget ? signalRedHi : signalRed.withAlpha (0.55f));
        g.drawEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2, learnTarget ? 3.0f : 1.5f);
    }
}

void ShemKnob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (auto* content = findParentComponentOfClass<ShemContent>()) content->showControlMenu (param, this);
        return;
    }
    if (learnMode)
        if (auto* content = findParentComponentOfClass<ShemContent>()) content->selectLearnTarget (param);
}

void ShemKnob::setLearnState (bool lm, bool target, int cc)
{
    if (lm == learnMode && target == learnTarget && cc == mappedCC) return;
    learnMode = lm; learnTarget = target; mappedCC = cc;
    interceptor.setVisible (learnMode);      // in learn mode a click selects instead of turning
    repaint();
}

// =================================================================== switch
ShemSwitch::ShemSwitch (ShemsintProcessor& p, int index) : param (index), proc (p)
{
    auto* rp = proc.getParam (index);
    attachment = std::make_unique<juce::ParameterAttachment> (*rp, [this] (float v) { value = v; repaint(); }, nullptr);
    attachment->sendInitialUpdate();
    setTooltip (juce::String (paramDefs()[index].name) + "  (click to switch, right-click: MIDI Learn)");
}

void ShemSwitch::paint (juce::Graphics& g)
{
    const ParamDef& d = paramDefs()[param];
    auto items = juce::StringArray::fromTokens (d.choices, "|", "");
    const bool on = value > 0.5f;
    g.setColour (ink);
    g.setFont (assets->font (assets->semiBold, 9.5f, 0.04f));
    g.drawFittedText (juce::String (d.name).toUpperCase(), 0, 0, getWidth(), 13, juce::Justification::centred, 1, 0.8f);

    const float cx = getWidth() * 0.5f, cy = 14.0f + (getHeight() - 14.0f - 20.0f) * 0.5f;
    // state legends: ON/upper state above, OFF/lower state below (like a console toggle)
    g.setFont (assets->font (assets->semiBold, 9.0f));
    g.setColour (on ? ink : ink.withAlpha (0.45f));
    g.drawFittedText (items[1].toUpperCase(), 0, (int) (cy - 30), getWidth(), 11, juce::Justification::centred, 1, 0.7f);
    g.setColour (! on ? ink : ink.withAlpha (0.45f));
    g.drawFittedText (items[0].toUpperCase(), 0, (int) (cy + 20), getWidth(), 11, juce::Justification::centred, 1, 0.7f);

    // mounting plate (black) + chrome hex nut
    auto plateR = juce::Rectangle<float> (cx - 13, cy - 16, 26, 32);
    fillTexture (g, assets->plateTex, plateR);
    g.setColour (juce::Colours::black); g.drawRect (plateR, 1.0f);
    juce::ColourGradient nut (juce::Colour (0xffe6e3da), cx - 7, cy - 7, juce::Colour (0xff57544c), cx + 7, cy + 7, false);
    g.setGradientFill (nut); g.fillEllipse (cx - 8, cy - 8, 16, 16);
    g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawEllipse (cx - 8, cy - 8, 16, 16, 1.0f);
    // bat handle
    const float dir = on ? -1.0f : 1.0f;
    juce::Path bat;
    bat.startNewSubPath (cx - 3.0f, cy);
    bat.lineTo (cx - 2.2f, cy + dir * 15.0f);
    bat.lineTo (cx + 2.2f, cy + dir * 15.0f);
    bat.lineTo (cx + 3.0f, cy);
    bat.closeSubPath();
    g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillPath (bat, juce::AffineTransform::translation (1.5f, 2.0f));
    juce::ColourGradient chrome (juce::Colour (0xfff4f2ea), cx - 3, cy, juce::Colour (0xff6f6b60), cx + 3, cy, false);
    chrome.addColour (0.45, juce::Colour (0xffbdb9ad));
    g.setGradientFill (chrome); g.fillPath (bat);
    g.setColour (juce::Colour (0xfff7f5ef)); g.fillEllipse (cx - 3.6f, cy + dir * 15.0f - 3.6f, 7.2f, 7.2f);
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (cx - 3.6f, cy + dir * 15.0f - 3.6f, 7.2f, 7.2f, 0.8f);

    // state window
    auto win = juce::Rectangle<float> (6.0f, (float) getHeight() - 18.0f, (float) getWidth() - 12.0f, 15.0f);
    fillTexture (g, assets->plateTex, win);
    g.setColour (juce::Colours::black.withAlpha (0.8f)); g.drawRect (win, 1.0f);
    g.setColour (on ? meterGlow : cream.withAlpha (0.7f));
    g.setFont (assets->font (assets->regular, 10.0f));
    g.drawFittedText (items[on ? 1 : 0], win.toNearestInt(), juce::Justification::centred, 1, 0.7f);

    if (mappedCC >= 0)
    {
        g.setColour (signalRed); g.setFont (assets->font (assets->extraBold, 8.0f));
        g.drawText ("CC" + juce::String (mappedCC), getWidth() - 30, 12, 28, 10, juce::Justification::centredRight);
    }
    if (learnMode)
    {
        g.setColour (learnTarget ? signalRedHi : signalRed.withAlpha (0.55f));
        g.drawRoundedRectangle (plateR.expanded (4), 4.0f, learnTarget ? 3.0f : 1.5f);
    }
}

void ShemSwitch::mouseDown (const juce::MouseEvent& e)
{
    auto* content = findParentComponentOfClass<ShemContent>();
    if (e.mods.isPopupMenu()) { if (content) content->showControlMenu (param, this); return; }
    if (learnMode) { if (content) content->selectLearnTarget (param); return; }
    attachment->setValueAsCompleteGesture (value > 0.5f ? 0.0f : 1.0f);
}

void ShemSwitch::setLearnState (bool lm, bool target, int cc)
{
    if (lm == learnMode && target == learnTarget && cc == mappedCC) return;
    learnMode = lm; learnTarget = target; mappedCC = cc; repaint();
}

// =================================================================== VU meter
void ShemMeter::setLevel (float peak, float dt)
{
    // VU-like ballistics on a dBFS scale: ~300 ms integration
    float db = juce::Decibels::gainToDecibels (peak, -40.0f);
    float k = 1.0f - std::exp (-dt / 0.3f);
    float nd = needleDb + (db - needleDb) * (db > needleDb ? juce::jmin (1.0f, k * 2.5f) : k);
    if (std::abs (nd - needleDb) > 0.05f) { needleDb = nd; repaint(); }
}

void ShemMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    // cream bezel (photo: meter surround) + black frame
    g.setColour (bakelite); g.fillRoundedRectangle (r, 3.0f);
    auto bez = r.reduced (3.0f);
    g.setColour (cream); g.fillRoundedRectangle (bez, 2.0f);
    auto face = bez.reduced (5.0f);
    juce::ColourGradient glow (meterGlow.brighter (0.15f), face.getCentreX(), face.getBottom(), juce::Colour (0xffe9b98c), face.getX(), face.getY(), true);
    g.setGradientFill (glow); g.fillRect (face);
    g.setColour (juce::Colours::black.withAlpha (0.55f)); g.drawRect (face, 1.0f);

    // scale: -40 … +3 dBFS, red above 0
    const auto pivot = juce::Point<float> (face.getCentreX(), face.getBottom() + face.getHeight() * 0.55f);
    const float rad = face.getHeight() * 1.18f;
    auto angFor = [] (float db) { float t = juce::jlimit (0.0f, 1.0f, (db + 40.0f) / 43.0f); t = std::pow (t, 1.6f); return -0.78f + t * 1.56f; };
    juce::Path arcBlack, arcRed;
    arcBlack.addCentredArc (pivot.x, pivot.y, rad, rad, 0, angFor (-40), angFor (0), true);
    arcRed.addCentredArc (pivot.x, pivot.y, rad, rad, 0, angFor (0), angFor (3), true);
    g.setColour (ink); g.strokePath (arcBlack, juce::PathStrokeType (1.2f));
    g.setColour (signalRed); g.strokePath (arcRed, juce::PathStrokeType (3.0f));
    g.setFont (assets->font (assets->semiBold, 8.0f));
    for (float db : { -40.0f, -20.0f, -10.0f, -6.0f, -3.0f, 0.0f, 3.0f })
    {
        float a = angFor (db);
        auto p1 = pivot.getPointOnCircumference (rad, a), p2 = pivot.getPointOnCircumference (rad + 5, a);
        g.setColour (db > 0 ? signalRed : ink); g.drawLine ({ p1, p2 }, 1.2f);
        auto tp = pivot.getPointOnCircumference (rad + 11, a);
        g.drawText (db > 0 ? "+3" : juce::String ((int) db), juce::Rectangle<float> (22, 10).withCentre (tp), juce::Justification::centred);
    }
    g.setColour (ink.withAlpha (0.8f));
    g.setFont (assets->font (assets->extraBold, 9.0f));
    g.drawText ("dBFS  " + channel, face.withTrimmedTop (face.getHeight() * 0.55f), juce::Justification::centred);

    // needle
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (face.toNearestInt());
        float a = angFor (needleDb);
        auto tip = pivot.getPointOnCircumference (rad + 6, a);
        auto base = pivot.getPointOnCircumference (face.getHeight() * 0.62f, a);
        g.setColour (juce::Colours::black.withAlpha (0.25f)); g.drawLine ({ base.translated (1.5f, 1.5f), tip.translated (1.5f, 1.5f) }, 1.4f);
        g.setColour (juce::Colour (0xff120a06)); g.drawLine ({ base, tip }, 1.3f);
    }
    // glass reflection
    juce::ColourGradient gl (juce::Colours::white.withAlpha (0.22f), face.getX(), face.getY(), juce::Colours::transparentWhite, face.getX(), face.getCentreY(), false);
    g.setGradientFill (gl); g.fillRect (face.withHeight (face.getHeight() * 0.45f));
    // clip lamp
    g.setColour (clip ? signalRedHi : signalRed.darker (0.6f));
    g.fillEllipse (face.getRight() - 11, face.getY() + 4, 7, 7);
}

// =================================================================== content
static constexpr int kCellW = 66, kCellH = 92, kTitleH = 26, kPad = 8, kGap = 10, kLeft = 40, kTop = 80;

static bool isSwitchParam (int i)
{
    const ParamDef& d = paramDefs()[i];
    return d.type == 2 && juce::StringArray::fromTokens (d.choices, "|", "").size() == 2;
}

ShemContent::ShemContent (ShemsintProcessor& p) : proc (p)
{
    buildSections();
    for (auto& s : sections)
        for (int id : s.params)
        {
            if (isSwitchParam (id)) { switches.push_back (std::make_unique<ShemSwitch> (proc, id)); addAndMakeVisible (*switches.back()); }
            else                    { knobs.push_back (std::make_unique<ShemKnob> (proc, id)); addAndMakeVisible (*knobs.back()); }
        }
    masterKnob = std::make_unique<ShemKnob> (proc, MST_VOL, true);
    addAndMakeVisible (*masterKnob);
    for (int id : { PATCH_LVL, MST_TUNE, MIDI_CH, MIDI_OUT })
    {
        outKnobs.push_back (std::make_unique<ShemKnob> (proc, id));
        addAndMakeVisible (*outKnobs.back());
    }
    addAndMakeVisible (meterL); addAndMakeVisible (meterR);

    juce::String lastCat;
    for (int i = 0; i < numPresets(); ++i)
    {
        const auto& info = presetInfo (i);
        if (lastCat != info.category) { presetBox.addSectionHeading (info.category); lastCat = info.category; }
        presetBox.addItem (juce::String (i + 1).paddedLeft ('0', 3) + "   " + info.name, i + 1);
    }
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { int id = presetBox.getSelectedId(); if (id > 0) proc.loadPreset (id - 1); };
    prevBtn.onClick = [this] { int n = numPresets(); proc.loadPreset ((proc.getCurrentProgram() + n - 1) % n);
                               presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification); };
    nextBtn.onClick = [this] { int n = numPresets(); proc.loadPreset ((proc.getCurrentProgram() + 1) % n);
                               presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification); };
    for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &prevBtn, &nextBtn, &zoomBox, &learnBtn }) addAndMakeVisible (c);
    presetBox.setTooltip ("Factory presets (also selectable via MIDI Program Change)");

    int zi = 1;
    for (int z : { 50, 75, 100, 125, 150 }) zoomBox.addItem ("ZOOM " + juce::String (z) + " %", zi++);
    zoomBox.onChange = [this] { float z = 0.25f + 0.25f * (float) zoomBox.getSelectedId(); if (onZoom) onZoom (z); };
    zoomBox.setTooltip ("GUI size");

    learnBtn.setClickingTogglesState (true);
    learnBtn.setTooltip ("MIDI Learn: switch on, click a control, move a hardware knob. Right-click a control to clear.");
    learnBtn.onClick = [this] { proc.midiLearn.setLearnMode (learnBtn.getToggleState()); refreshLearnState(); };
    setSize (kW, kH);              // after all children exist (resized() lays them out)
    refreshLearnState();
}

ShemContent::~ShemContent() = default;

void ShemContent::buildSections()
{
    auto sec = [] (const char* t, int cols, std::vector<int> ps) { ShemSection s; s.title = juce::String::fromUTF8 (t); s.cols = cols; s.params = std::move (ps); return s; };
    std::vector<std::vector<ShemSection>> rows;
    rows.push_back ({
        sec ("OSC 1 \xc2\xb7 ASM-1", 4, { O1_SHAPE, O1_OCT, O1_SEMI, O1_FINE, O1_PW, O1_WT, O1_LEVEL, O1_SUB }),
        sec ("OSC 2 \xc2\xb7 CEM3340", 4, { O2_SHAPE, O2_OCT, O2_SEMI, O2_FINE, O2_PW, O2_WT, O2_LEVEL, O2_SYNC }),
        sec ("OSC 3 \xc2\xb7 MOOG", 3, { O3_SHAPE, O3_OCT, O3_SEMI, O3_FINE, O3_LEVEL, O3_LOW }),
        sec ("CROSS MOD", 2, { FM_AMT, PM_AMT, XMOD_AMT, RING_LVL }),
        sec ("NOISE \xc2\xb7 MIXER", 2, { NOISE_COL, NOISE_LVL, MIX_DRIVE }),
        sec ("SHAPING", 2, { SHP_AMT, FOLD_AMT, FOLD_SYM, DIST_AMT }),
        sec ("VCA", 2, { AMP_LEVEL, AMP_VEL, AMP_SPREAD, AMP_MODE }),
        sec ("VOICE", 4, { V_MODE, V_POLY, V_GLIDE, V_GLMODE, V_UNIDET, V_ANALOG, V_BEND }) });
    rows.push_back ({
        sec ("VCF \xc2\xb7 STEINER / ASM-1 / LADDER / COMB / FORMANT", 5,
             { FLT_TYPE, FLT_MODE, FLT_CUT, FLT_RES, FLT_ENV, FLT_KEY, FLT_VEL, FLT_DRIVE, FLT_LFO, FLT_HPF }),
        sec ("AMP ENV", 2, { AE_A, AE_D, AE_S, AE_R }),
        sec ("FILTER ENV", 2, { FE_A, FE_D, FE_S, FE_R }),
        sec ("MOD ENV \xc2\xb7 MULTI-STAGE", 4, { ME_DLY, ME_A, ME_H, ME_D, ME_S, ME_R, ME_LOOP }),
        sec ("LFO 1", 3, { L1_SHAPE, L1_RATE, L1_SYNC, L1_DIV, L1_MODE, L1_DELAY }),
        sec ("LFO 2", 3, { L2_SHAPE, L2_RATE, L2_SYNC, L2_DIV, L2_MODE, L2_DELAY }),
        sec ("LFO 3", 3, { L3_SHAPE, L3_RATE, L3_SYNC, L3_DIV, L3_MODE, L3_DELAY }),
        sec ("QUICK", 1, { VIB_AMT, PWM_AMT }) });
    std::vector<int> matrix;
    for (int s = 0; s < 8; ++s) matrix.push_back (M1_SRC + s * 3);
    for (int s = 0; s < 8; ++s) matrix.push_back (M1_DST + s * 3);
    for (int s = 0; s < 8; ++s) matrix.push_back (M1_AMT + s * 3);
    rows.push_back ({
        sec ("MODULATION MATRIX", 8, matrix),
        sec ("ARPEGGIATOR", 4, { ARP_ON, ARP_MODE, ARP_OCT, ARP_RATE, ARP_GATE, ARP_SWING, ARP_LATCH }),
        sec ("AX84 P1 \xc2\xb7 TUBE AMP", 4, { TB_ON, TB_GAIN, TB_BASS, TB_MID, TB_TREBLE, TB_SAG, TB_MASTER, TB_MIX }),
        sec ("CHORUS", 1, { CH_MODE, CH_MIX }) });

    int y = kTop;
    for (auto& row : rows)
    {
        int x = kLeft, rowH = 0;
        for (auto& s : row)
        {
            int nrows = ((int) s.params.size() + s.cols - 1) / s.cols;
            int w = s.cols * kCellW + 2 * kPad, h = kTitleH + nrows * kCellH + kPad;
            s.bounds = { x, y, w, h };
            x += w + kGap; rowH = juce::jmax (rowH, h);
            sections.push_back (s);
        }
        y += rowH + kGap;
    }
    // last row: every section gets the full row height, OUTPUT module fills the remaining width
    const auto& matrixSec = sections[sections.size() - 4];
    for (size_t i = sections.size() - 4; i < sections.size(); ++i) sections[i].bounds.setHeight (matrixSec.bounds.getHeight());
    const auto& last = sections.back();
    outputArea = { last.bounds.getRight() + kGap, last.bounds.getY(), kW - kLeft - (last.bounds.getRight() + kGap), last.bounds.getHeight() };
}

void ShemContent::resized()
{
    size_t k = 0, sw = 0;
    for (auto& sc : sections)
        for (size_t i = 0; i < sc.params.size(); ++i)
        {
            int col = (int) i % sc.cols, row = (int) i / sc.cols;
            juce::Rectangle<int> cell (sc.bounds.getX() + kPad + col * kCellW, sc.bounds.getY() + kTitleH + row * kCellH, kCellW, kCellH);
            if (isSwitchParam (sc.params[i])) switches[sw++]->setBounds (cell);
            else knobs[k++]->setBounds (cell);
        }

    // header
    presetBox.setBounds (kW / 2 - 190, 22, 380, 30);
    prevBtn.setBounds (presetBox.getX() - 40, 22, 34, 30);
    nextBtn.setBounds (presetBox.getRight() + 6, 22, 34, 30);
    zoomBox.setBounds (kW - kLeft - 150, 22, 150, 30);

    // OUTPUT · MIDI module
    auto o = outputArea.reduced (kPad).withTrimmedTop (kTitleH - kPad + 2);
    auto meters = o.removeFromTop (96);
    int mw = (meters.getWidth() - 10) / 2;
    meterL.setBounds (meters.removeFromLeft (mw));
    meters.removeFromLeft (10);
    meterR.setBounds (meters.removeFromLeft (mw));
    o.removeFromTop (6);
    lampsArea = o.removeFromTop (30);
    o.removeFromTop (4);
    auto master = o.removeFromRight (118);
    masterKnob->setBounds (master.withTrimmedBottom (2));
    auto knobsRow = o.removeFromTop (kCellH);
    for (auto& k : outKnobs) k->setBounds (knobsRow.removeFromLeft (kCellW));
    learnBtn.setBounds (o.getX() + 2, o.getY() + 6, 120, 30);
    statusArea = o;
}

void ShemContent::drawScrew (juce::Graphics& g, float cx, float cy, float r, float angle) const
{
    juce::ColourGradient head (juce::Colour (0xffe8e5dc), cx - r * 0.5f, cy - r * 0.6f, juce::Colour (0xff5c584e), cx + r * 0.6f, cy + r * 0.7f, false);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (cx - r + 1, cy - r + 1.5f, r * 2, r * 2);
    g.setGradientFill (head); g.fillEllipse (cx - r, cy - r, r * 2, r * 2);
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 0.8f);
    auto p1 = juce::Point<float> (cx, cy).getPointOnCircumference (r * 0.75f, angle);
    auto p2 = juce::Point<float> (cx, cy).getPointOnCircumference (r * 0.75f, angle + juce::MathConstants<float>::pi);
    g.setColour (juce::Colour (0xff2b2822)); g.drawLine ({ p1, p2 }, 1.6f);
    g.setColour (juce::Colours::white.withAlpha (0.35f)); g.drawLine ({ p1.translated (0.6f, 0.6f), p2.translated (0.6f, 0.6f) }, 0.6f);
}

void ShemContent::drawPanel (juce::Graphics& g, juce::Rectangle<float> r, bool recessed) const
{
    // embossed enamel module: slightly lighter paint, bevel light top-left, shadow bottom-right
    fillTexture (g, assets->paint, r, 0.5f, r.getX() * 0.37f, r.getY() * 0.61f);
    g.setColour (recessed ? juce::Colours::black.withAlpha (0.06f) : juce::Colours::white.withAlpha (0.05f));
    g.fillRect (r);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawLine (r.getX(), r.getY() + 0.5f, r.getRight(), r.getY() + 0.5f, 1.0f);
    g.drawLine (r.getX() + 0.5f, r.getY(), r.getX() + 0.5f, r.getBottom(), 1.0f);
    g.setColour (juce::Colour (0xff3b3a2a).withAlpha (0.55f));
    g.drawLine (r.getX(), r.getBottom() - 0.5f, r.getRight(), r.getBottom() - 0.5f, 1.2f);
    g.drawLine (r.getRight() - 0.5f, r.getY(), r.getRight() - 0.5f, r.getBottom(), 1.2f);
    // engraved inner line
    g.setColour (ink.withAlpha (0.22f));
    g.drawRect (r.reduced (4.0f), 1.0f);
}

void ShemContent::drawTitlePlate (juce::Graphics& g, juce::Rectangle<int> b, const juce::String& t) const
{
    auto font = assets->font (assets->extraBold, 10.5f, 0.08f);
    float tw = juce::GlyphArrangement::getStringWidth (font, t) + 22.0f;
    auto plateR = juce::Rectangle<float> ((float) b.getX() + 8.0f, (float) b.getY() + 6.0f, juce::jmin (tw, (float) b.getWidth() - 16.0f), 15.0f);
    fillTexture (g, assets->plateTex, plateR);
    g.setColour (juce::Colours::black.withAlpha (0.8f)); g.drawRect (plateR, 1.0f);
    g.setColour (plateLight.withAlpha (0.5f)); g.drawLine (plateR.getX() + 1, plateR.getY() + 1, plateR.getRight() - 1, plateR.getY() + 1, 0.8f);
    g.setColour (cream); g.setFont (font);
    g.drawFittedText (t, plateR.toNearestInt().reduced (8, 0), juce::Justification::centredLeft, 1, 0.75f);
}

void ShemContent::drawLamp (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour on, float level) const
{
    level = juce::jlimit (0.0f, 1.0f, level);
    g.setColour (juce::Colour (0xff6d6a60)); g.fillEllipse (c.x - r - 2, c.y - r - 2, (r + 2) * 2, (r + 2) * 2);   // bezel
    juce::Colour off = on.darker (2.2f);
    juce::Colour col = off.interpolatedWith (on, level);
    juce::ColourGradient lens (col.brighter (0.5f * level + 0.1f), c.x - r * 0.4f, c.y - r * 0.4f, col.darker (0.4f), c.x + r, c.y + r, true);
    g.setGradientFill (lens); g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    if (level > 0.05f) { g.setColour (on.withAlpha (0.25f * level)); g.fillEllipse (c.x - r * 2, c.y - r * 2, r * 4, r * 4); }
    g.setColour (juce::Colours::white.withAlpha (0.35f)); g.fillEllipse (c.x - r * 0.5f, c.y - r * 0.65f, r * 0.6f, r * 0.45f);
}

void ShemContent::paint (juce::Graphics& g)
{
    const auto full = getLocalBounds().toFloat();
    // wood cheeks (photo: wooden base)
    fillTexture (g, assets->woodTex, full.withWidth (24.0f), 0.5f);
    fillTexture (g, assets->woodTex, full.withLeft (full.getRight() - 24.0f), 0.5f, 7.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawLine (24.0f, 0, 24.0f, full.getBottom(), 2.0f);
    g.drawLine (full.getRight() - 24.0f, 0, full.getRight() - 24.0f, full.getBottom(), 2.0f);
    // brushed-metal frame
    auto frame = full.reduced (24.0f, 0.0f);
    fillTexture (g, assets->metal, frame, 0.5f);
    // faceplate: sage enamel
    auto face = frame.reduced (8.0f, 8.0f);
    fillTexture (g, assets->paint, face, 0.5f);
    g.setColour (juce::Colours::black.withAlpha (0.55f)); g.drawRect (face, 1.2f);

    // header + bottom plates (black, like the channel plates)
    auto header = face.withHeight (60.0f).reduced (6.0f, 6.0f);
    auto bottom = face.withTop (face.getBottom() - 34.0f).reduced (6.0f, 5.0f);
    for (auto r : { header, bottom })
    {
        fillTexture (g, assets->plateTex, r);
        g.setColour (juce::Colours::black); g.drawRect (r, 1.0f);
        g.setColour (plateLight.withAlpha (0.45f)); g.drawLine (r.getX() + 1, r.getY() + 1, r.getRight() - 1, r.getY() + 1, 1.0f);
    }

    // ---- branding: logo + SHEMSINT + "8 voice synthesizer" ----
    {
        const float logoH = 34.0f;
        float logoW = assets->logo.isValid() ? logoH * (float) assets->logo.getWidth() / (float) assets->logo.getHeight() : 0.0f;
        auto lr = juce::Rectangle<float> (header.getX() + 14.0f, header.getCentreY() - logoH * 0.5f, logoW, logoH);
        if (assets->logo.isValid()) g.drawImage (assets->logo, lr, juce::RectanglePlacement::centred);
        auto titleFont = assets->font (assets->extraBold, 31.0f, 0.02f);
        float tx = lr.getRight() + 12.0f;
        float tw = juce::GlyphArrangement::getStringWidth (titleFont, "SHEMSINT");
        g.setColour (cream); g.setFont (titleFont);
        g.drawText ("SHEMSINT", juce::Rectangle<float> (tx, header.getY(), tw + 4, header.getHeight()), juce::Justification::centredLeft);
        auto subFont = assets->font (assets->regular, 13.0f, 0.03f);
        g.setColour (sage); g.setFont (subFont);
        g.drawText ("8 voice synthesizer", juce::Rectangle<float> (tx + tw + 14.0f, header.getY() + 3.0f, 200, header.getHeight()), juce::Justification::centredLeft);
    }

    // ---- sections ----
    for (const auto& s : sections) { drawPanel (g, s.bounds.toFloat(), false); drawTitlePlate (g, s.bounds, s.title); }
    drawPanel (g, outputArea.toFloat(), false);
    drawTitlePlate (g, outputArea, juce::String::fromUTF8 ("OUTPUT \xc2\xb7 MIDI"));

    // wear overlay (scratches, grime) over the whole faceplate, beneath the controls
    fillTexture (g, assets->wear, face, 0.75f, 0, 0, 0.85f);

    // screws: faceplate corners
    const float sr = 5.5f;
    drawScrew (g, face.getX() + 11, face.getY() + 30, sr, 0.4f);
    drawScrew (g, face.getRight() - 11, face.getY() + 30, sr, 1.1f);
    drawScrew (g, face.getX() + 11, face.getBottom() - 17, sr, 2.0f);
    drawScrew (g, face.getRight() - 11, face.getBottom() - 17, sr, 0.9f);

    // ---- OUTPUT module: lamps row ----
    {
        auto la = lampsArea.toFloat();
        g.setColour (ink); g.setFont (assets->font (assets->semiBold, 9.0f, 0.04f));
        g.drawText ("VOICES", la.withWidth (48.0f), juce::Justification::centredLeft);
        for (int i = 0; i < 8; ++i)
            drawLamp (g, { la.getX() + 60.0f + i * 19.0f, la.getCentreY() }, 5.0f, juce::Colour (0xffffb347), voiceLamp[i]);
        float x2 = la.getX() + 60.0f + 8 * 19.0f + 14.0f;
        g.setColour (ink); g.drawText ("MIDI", juce::Rectangle<float> (x2, la.getY(), 30, la.getHeight()), juce::Justification::centredLeft);
        drawLamp (g, { x2 + 36.0f, la.getCentreY() }, 5.0f, juce::Colour (0xff7cff6a), midiLamp ? 1.0f : 0.0f);
        float x3 = x2 + 56.0f;
        g.setColour (ink); g.drawText ("CLIP", juce::Rectangle<float> (x3, la.getY(), 30, la.getHeight()), juce::Justification::centredLeft);
        drawLamp (g, { x3 + 34.0f, la.getCentreY() }, 5.0f, signalRedHi, clipHold > 0 ? 1.0f : 0.0f);
        // host sync readout
        auto win = juce::Rectangle<float> (x3 + 54.0f, la.getY() + 6.0f, la.getRight() - (x3 + 54.0f), 18.0f);
        if (win.getWidth() > 40)
        {
            fillTexture (g, assets->plateTex, win);
            g.setColour (juce::Colours::black); g.drawRect (win, 1.0f);
            g.setColour (proc.hostPlaying.load() ? meterGlow : cream.withAlpha (0.75f));
            g.setFont (assets->font (assets->regular, 10.5f));
            g.drawFittedText ((proc.hostPlaying.load() ? juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xb6 ")) : juce::String::fromUTF8 ("\xe2\x96\xa0 "))
                              + juce::String (proc.hostBpm.load(), 1) + " BPM", win.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
        // learn status line
        g.setColour (learnBtn.getToggleState() ? signalRed : ink.withAlpha (0.7f));
        g.setFont (assets->font (assets->semiBold, 9.5f));
        g.drawFittedText (learnStatus, statusArea.withLeft (learnBtn.getRight() + 10).withY (learnBtn.getY()).withHeight (learnBtn.getHeight()),
                          juce::Justification::centredLeft, 2, 0.8f);
    }

    // ---- bottom plate: fiftyONE³ (superscript 3) bottom-right ----
    {
        auto f = assets->font (assets->semiBold, 17.0f, 0.02f);
        auto f3 = assets->font (assets->semiBold, 10.5f);
        float w1 = juce::GlyphArrangement::getStringWidth (f, "fiftyONE");
        float w3 = juce::GlyphArrangement::getStringWidth (f3, "3");
        float right = bottom.getRight() - 16.0f;
        float base = bottom.getCentreY() + 6.0f;            // text baseline
        g.setColour (cream);
        g.setFont (f);  g.drawSingleLineText ("fiftyONE", (int) (right - w3 - 1 - w1), (int) base);
        g.setFont (f3); g.drawSingleLineText ("3", (int) (right - w3), (int) (base - 7.0f));
        g.setColour (sage.withAlpha (0.8f));
        g.setFont (assets->font (assets->regular, 10.0f, 0.05f));
        g.drawText (juce::String::fromUTF8 ("SHEMSINT  \xc2\xb7  ANALOG MODELLED POLYPHONIC SYNTHESIZER"), bottom.reduced (16.0f, 0.0f), juce::Justification::centredLeft);
    }
}

void ShemContent::refreshLearnState()
{
    const bool lm = proc.midiLearn.isLearnMode();
    const int target = proc.midiLearn.learningParam();
    for (auto& k : knobs) k->setLearnState (lm, k->param == target, proc.midiLearn.ccForParam (k->param));
    for (auto& s : switches) s->setLearnState (lm, s->param == target, proc.midiLearn.ccForParam (s->param));
    for (auto& k : outKnobs) k->setLearnState (lm, k->param == target, proc.midiLearn.ccForParam (k->param));
    masterKnob->setLearnState (lm, MST_VOL == target, proc.midiLearn.ccForParam (MST_VOL));
    learnBtn.setToggleState (lm, juce::dontSendNotification);
    if (! lm) learnStatus = juce::String::fromUTF8 ("MIDI LEARN off  \xc2\xb7  right-click a control for MIDI options");
    else if (target < 0) learnStatus = "Click the control you want to assign";
    else learnStatus = "Move a MIDI controller for " + juce::String (paramDefs()[target].name).toUpperCase();
    repaint (outputArea);
}

void ShemContent::selectLearnTarget (int param)
{
    proc.midiLearn.startLearning (param);
    refreshLearnState();
}

void ShemContent::showControlMenu (int param, juce::Component* target)
{
    juce::PopupMenu m;
    const int cc = proc.midiLearn.ccForParam (param);
    m.addSectionHeader (juce::String (paramDefs()[param].name).toUpperCase());
    m.addItem (1, "MIDI Learn...");
    m.addItem (2, cc >= 0 ? "Clear MIDI mapping (CC " + juce::String (cc) + ")" : "Clear MIDI mapping", cc >= 0);
    m.addItem (3, "Clear all MIDI mappings");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target),
        [this, param] (int r)
        {
            if (r == 1) { proc.midiLearn.setLearnMode (true); proc.midiLearn.startLearning (param); }
            if (r == 2) proc.midiLearn.clearParam (param);
            if (r == 3) proc.midiLearn.clearAll();
            refreshLearnState();
        });
}

void ShemContent::updateMeters (float dt)
{
    const float l = proc.meterL.exchange (0.0f), r = proc.meterR.exchange (0.0f);
    meterL.setLevel (l, dt); meterR.setLevel (r, dt);
    const int ov = proc.overs.exchange (0);
    if (ov > 0) clipHold = 45; else if (clipHold > 0) --clipHold;
    meterL.setClip (clipHold > 0); meterR.setClip (clipHold > 0);
    bool changed = false;
    for (int i = 0; i < 8; ++i)
    {
        float v = proc.voiceLevels[(size_t) i].load();
        float nv = voiceLamp[i] + (v - voiceLamp[i]) * 0.5f;
        if (std::abs (nv - voiceLamp[i]) > 0.01f) { voiceLamp[i] = nv; changed = true; }
    }
    int act = proc.midiActivity.load();
    if (act > 0) proc.midiActivity = act - 1;
    if ((act > 0) != midiLamp) { midiLamp = act > 0; changed = true; }
    if (proc.hostBpm.load() != lastBpm || proc.hostPlaying.load() != lastPlay) { lastBpm = proc.hostBpm.load(); lastPlay = proc.hostPlaying.load(); changed = true; }
    if (changed || clipHold > 0) repaint (lampsArea.expanded (4));
    // learning finished on the message thread? refresh highlight
    if (proc.midiLearn.learningParam() != lastTarget) { lastTarget = proc.midiLearn.learningParam(); refreshLearnState(); }
}

// =================================================================== editor
ShemsintEditor::ShemsintEditor (ShemsintProcessor& p) : AudioProcessorEditor (&p), proc (p), content (p)
{
    setLookAndFeel (&lnf);
    content.setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.onZoom = [this] (float z) { setZoom (z); };
    juce::Component::SafePointer<ShemsintEditor> safe (this);
    proc.onMidiMapChanged = [safe] { juce::MessageManager::callAsync ([safe] { if (safe) safe->content.refreshLearnState(); }); };

    setResizable (false, false);
    float z = proc.editorScale.load();
    // first open on a small screen: pick the largest zoom step that fits
    if (auto* disp = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        auto area = disp->userArea;
        while (z > 0.5f && (ShemContent::kW * z > area.getWidth() * 0.98f || ShemContent::kH * z > area.getHeight() * 0.95f)) z -= 0.25f;
    }
    setZoom (z);
    lastTime = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (30);

    // Test hook (no effect in normal use): SHEMSINT_SNAPSHOT_DIR=<dir> renders the editor at every
    // zoom step to PNG and checks size + mouse hit-testing, writing gui_zoom_report.txt
    if (auto dir = juce::SystemStats::getEnvironmentVariable ("SHEMSINT_SNAPSHOT_DIR", {}); dir.isNotEmpty())
        runSnapshotTest (juce::File (dir));
}

void ShemsintEditor::runSnapshotTest (const juce::File& dir)
{
    dir.createDirectory();
    juce::String report;
    const bool wasVisible = isVisible();
    setVisible (true);              // hit-testing only works on visible components
    const float restore = proc.editorScale.load();
    for (int pct : { 50, 75, 100, 125, 150 })
    {
        setZoom ((float) pct / 100.0f);
        const bool sizeOk = std::abs (getWidth() - ShemContent::kW * pct / 100) <= 1 && std::abs (getHeight() - ShemContent::kH * pct / 100) <= 1;
        // hit-test every control's centre through the zoom transform
        int hits = 0, total = 0;
        for (auto* c : content.getChildren())
        {
            if (dynamic_cast<ShemKnob*> (c) == nullptr && dynamic_cast<ShemSwitch*> (c) == nullptr) continue;
            ++total;
            auto centreInEditor = getLocalPoint (c, c->getLocalBounds().getCentre());
            auto* hit = getComponentAt (centreInEditor);
            if (hit != nullptr && (hit == c || c->isParentOf (hit))) ++hits;
        }
        auto img = content.createComponentSnapshot (content.getLocalBounds(), true, (float) pct / 100.0f);
        juce::File f = dir.getChildFile ("gui_zoom_" + juce::String (pct) + ".png");
        f.deleteFile();
        { juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os); }
        report << "zoom " << pct << " %: editor " << getWidth() << " x " << getHeight() << (sizeOk ? " OK" : " WRONG")
               << ", snapshot " << img.getWidth() << " x " << img.getHeight()
               << ", mouse hit-test " << hits << " / " << total << (hits == total ? " OK" : " FAIL") << "\n";
    }
    setZoom (restore);
    setVisible (wasVisible);
    dir.getChildFile ("gui_zoom_report.txt").replaceWithText (report);
}

ShemsintEditor::~ShemsintEditor()
{
    proc.onMidiMapChanged = nullptr;
    content.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void ShemsintEditor::setZoom (float z)
{
    z = juce::jlimit (0.5f, 1.5f, std::round (z * 4.0f) / 4.0f);
    proc.editorScale = z;
    content.zoomBox.setSelectedId ((int) std::lround ((z - 0.25f) / 0.25f), juce::dontSendNotification);
    setSize ((int) std::lround (ShemContent::kW * z), (int) std::lround (ShemContent::kH * z));
}

void ShemsintEditor::paint (juce::Graphics& g) { g.fillAll (bakelite); }

void ShemsintEditor::resized()
{
    const float s = (float) getWidth() / (float) ShemContent::kW;
    content.setTransform (juce::AffineTransform::scale (s));
    content.setBounds (0, 0, ShemContent::kW, ShemContent::kH);
}

void ShemsintEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) juce::jlimit (0.001, 0.2, (now - lastTime) * 0.001);
    lastTime = now;
    int prog = proc.getCurrentProgram();
    if (prog != lastProgram) { content.presetBox.setSelectedId (prog + 1, juce::dontSendNotification); lastProgram = prog; }
    content.updateMeters (dt);
}

// SHEMSINT – fiftyONE³  ·  editor
// Vintage industrial console look: palette sampled from the supplied reference photograph
// (sage enamel panels, black bakelite knobs, cream meter faces, warm black plates, wood cheeks).
#pragma once
#include "PluginProcessor.h"

namespace shemui
{
// ---- palette (sampled from the reference photo, see docs/PALETTE.md) ----
const juce::Colour sage       { 0xffb1ba98 };   // enamel panel paint (median)
const juce::Colour sageShadow { 0xff9ca783 };   // paint in shadow (10th percentile)
const juce::Colour sageLight  { 0xffc0c7a6 };   // paint highlight (90th percentile)
const juce::Colour cream      { 0xffe0d4b6 };   // meter bezel / engraving
const juce::Colour meterGlow  { 0xfff3cca8 };   // back-lit meter face
const juce::Colour bakelite   { 0xff130904 };   // knob black
const juce::Colour plate      { 0xff1c110c };   // black channel plates
const juce::Colour plateLight { 0xff594335 };   // worn edge of the black plates
const juce::Colour wood       { 0xff825739 };   // wooden base
const juce::Colour signalRed  { 0xff933332 };   // red knob / clip lamp
const juce::Colour signalRedHi{ 0xffbf574c };
const juce::Colour ink        { 0xff2a1d14 };   // printed legends on the paint
}

struct ShemAssets
{
    ShemAssets();
    juce::Typeface::Ptr extraBold, semiBold, regular;
    juce::Image paint, wear, metal, plateTex, woodTex, logo;
    juce::Font font (juce::Typeface::Ptr tf, float h, float kerning = 0.0f) const;
};

class ShemLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ShemLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    juce::SharedResourcePointer<ShemAssets> assets;
};

class ShemContent;

// ------------------------------------------------------------------ knob (black bakelite)
class ShemKnob : public juce::Component, public juce::SettableTooltipClient
{
public:
    ShemKnob (ShemsintProcessor&, int paramIndex, bool large = false);
    ~ShemKnob() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void setLearnState (bool learnMode, bool isTarget, int cc);
    const int param;
    juce::Slider slider;
private:
    ShemsintProcessor& proc;
    bool large;
    bool learnMode = false, learnTarget = false; int mappedCC = -1;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    struct Interceptor : juce::Component { ShemKnob& k; Interceptor (ShemKnob& o) : k (o) {} void mouseDown (const juce::MouseEvent& e) override { k.mouseDown (e.getEventRelativeTo (&k)); } };
    Interceptor interceptor { *this };
    juce::SharedResourcePointer<ShemAssets> assets;
};

// ------------------------------------------------------------------ bat-handle toggle switch
class ShemSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    ShemSwitch (ShemsintProcessor&, int paramIndex);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void setLearnState (bool learnMode, bool isTarget, int cc);
    const int param;
    bool isOn() const { return value > 0.5f; }
private:
    ShemsintProcessor& proc;
    float value = 0;
    bool learnMode = false, learnTarget = false; int mappedCC = -1;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    juce::SharedResourcePointer<ShemAssets> assets;
};

// ------------------------------------------------------------------ VU meter (cream back-lit face)
class ShemMeter : public juce::Component
{
public:
    explicit ShemMeter (juce::String ch) : channel (std::move (ch)) {}
    void setLevel (float peakLinear, float dtSeconds);
    void setClip (bool c) { if (c != clip) { clip = c; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    juce::String channel;
    float needleDb = -40.0f; bool clip = false;
    juce::SharedResourcePointer<ShemAssets> assets;
};

// ------------------------------------------------------------------ editor content (fixed base size, zoomed by transform)
struct ShemSection
{
    juce::String title;
    juce::Rectangle<int> bounds;
    int cols = 1;
    std::vector<int> params;
};

class ShemContent : public juce::Component
{
public:
    explicit ShemContent (ShemsintProcessor&);
    ~ShemContent() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refreshLearnState();
    void updateMeters (float dt);
    void selectLearnTarget (int param);
    void showControlMenu (int param, juce::Component* target);

    static constexpr int kW = 1796, kH = 904;
    juce::ComboBox presetBox, zoomBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, learnBtn { "MIDI LEARN" };
    std::function<void (float)> onZoom;

private:
    ShemsintProcessor& proc;
    std::vector<ShemSection> sections;
    std::vector<std::unique_ptr<ShemKnob>> knobs;
    std::vector<std::unique_ptr<ShemSwitch>> switches;
    std::unique_ptr<ShemKnob> masterKnob;
    std::vector<std::unique_ptr<ShemKnob>> outKnobs;          // Patch Level, Tune, MIDI Ch, MIDI Out
    float lastBpm = 0; bool lastPlay = false; int lastTarget = -2;
    ShemMeter meterL { "L" }, meterR { "R" };
    juce::Rectangle<int> outputArea, lampsArea, statusArea;
    float voiceLamp[8] {}; bool midiLamp = false; int clipHold = 0;
    juce::String learnStatus;
    juce::SharedResourcePointer<ShemAssets> assets;
    void buildSections();
    void drawScrew (juce::Graphics&, float cx, float cy, float r, float angle) const;
    void drawPanel (juce::Graphics&, juce::Rectangle<float>, bool recessed) const;
    void drawTitlePlate (juce::Graphics&, juce::Rectangle<int> sectionBounds, const juce::String&) const;
    void drawLamp (juce::Graphics&, juce::Point<float> c, float r, juce::Colour on, float level) const;
};

class ShemsintEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ShemsintEditor (ShemsintProcessor&);
    ~ShemsintEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void setZoom (float scale);
    void runSnapshotTest (const juce::File& dir);

private:
    void timerCallback() override;
    ShemsintProcessor& proc;
    ShemLookAndFeel lnf;
    ShemContent content;
    juce::TooltipWindow tooltips { this, 600 };
    int lastProgram = -1;
    double lastTime = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShemsintEditor)
};

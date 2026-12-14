#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

namespace sadui
{
using APVTS = juce::AudioProcessorValueTreeState;

/** V4 look, but knobs marked "bipolar" (pan, EQ gain) fill from the centre. */
class GcoLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    static void makeBipolar (juce::Slider& s) { s.getProperties().set ("bipolar", true); }
};

class LevelMeter : public juce::Component
{
public:
    void push (float peak);
    void paint (juce::Graphics&) override;

private:
    float levelDb = -100.0f, holdDb = -100.0f;
    int holdFrames = 0;
};

class Pad : public juce::Component,
            public juce::SettableTooltipClient
{
public:
    Pad (GCODrumsProcessor&, int articulation, juce::Colour);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void flash (float velocity01);
    void tick();

private:
    GCODrumsProcessor& proc;
    const int articulation;
    const juce::Colour colour;
    float glow = 0.0f;
};

class ChannelStrip : public juce::Component
{
public:
    ChannelStrip (APVTS&, int channel, juce::Colour);
    void paint (juce::Graphics&) override;
    void resized() override;

    /** Lights the FX button when EQ/comp is on; shows it pressed while its panel is open. */
    void refreshFx (bool panelOpenHere);

    LevelMeter meter;
    std::function<void (int)> onFx;

private:
    const int channel;
    const juce::Colour colour;
    juce::Label name;
    juce::ComboBox output;
    juce::Slider pan, fader;
    juce::TextButton mute { "M" }, solo { "S" }, phase { juce::String::fromUTF8 ("\xc3\x98") };
    juce::TextButton fxButton { "EQ / COMP" };
    std::atomic<float>* eqOnParam = nullptr;
    std::atomic<float>* compOnParam = nullptr;

    std::unique_ptr<APVTS::ComboBoxAttachment> outputAtt;
    std::unique_ptr<APVTS::SliderAttachment> panAtt, faderAtt;
    std::unique_ptr<APVTS::ButtonAttachment> muteAtt, soloAtt, phaseAtt;
};

class EqCurve : public juce::Component
{
public:
    explicit EqCurve (GCODrumsProcessor& p) : proc (p) {}
    void setChannel (int c) { channel = c; repaint(); }
    void paint (juce::Graphics&) override;

private:
    GCODrumsProcessor& proc;
    int channel = 0;
};

/** Knob with a caption above and the value below. */
struct FxKnob
{
    juce::Slider slider;
    juce::Label caption;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

/** EQ + compressor editor for one channel, shown over the kit photo. */
class FxPanel : public juce::Component,
                private juce::Timer
{
public:
    FxPanel (GCODrumsProcessor&);
    void setChannel (int channel);
    int getChannel() const { return channel; }

    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void()> onClose;

private:
    void timerCallback() override;

    GCODrumsProcessor& proc;
    int channel = -1;

    juce::Label title;
    juce::TextButton closeButton { "Close" };
    juce::TextButton eqOn { "EQ" }, compOn { "COMP" };
    std::unique_ptr<APVTS::ButtonAttachment> eqOnAtt, compOnAtt;

    EqCurve curve;
    struct BandUi
    {
        juce::Label caption;
        juce::ComboBox type;
        FxKnob freq, gain, q;
        std::unique_ptr<APVTS::ComboBoxAttachment> typeAtt;
    };
    std::array<BandUi, sad::numEqBands> bands;
    std::array<FxKnob, 5> compKnobs;   // threshold, ratio, attack, release, makeup
    float grDb = 0.0f;
    juce::Rectangle<int> eqArea, compArea, grArea;
};

class MasterStrip : public juce::Component
{
public:
    explicit MasterStrip (APVTS&);
    void paint (juce::Graphics&) override;
    void resized() override;

    LevelMeter meter;

private:
    juce::Label name;
    juce::Slider fader;
    std::unique_ptr<APVTS::SliderAttachment> faderAtt;
};
} // namespace sadui

//==============================================================================
/** The whole UI at its design size. The editor scales it to the window size. */
class GCODrumsPanel : public juce::Component,
                      private juce::Timer
{
public:
    static constexpr int designWidth = 1440, designHeight = 900;

    explicit GCODrumsPanel (GCODrumsProcessor&);
    ~GCODrumsPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void chooseFolder();
    void toggleFx (int channel);

    GCODrumsProcessor& proc;
    sadui::GcoLookAndFeel lnf;

    juce::TooltipWindow tooltips { this, 600 };
    juce::Label title, kit, status;
    juce::Image background, logo;
    juce::Rectangle<int> logoArea;
    juce::TextButton folderButton { "Samples folder..." };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::OwnedArray<sadui::Pad> pads;
    std::array<int, sad::NumArticulations> lastHits {};
    juce::OwnedArray<sadui::ChannelStrip> strips;
    sadui::MasterStrip master;
    sadui::FxPanel fxPanel;

    juce::Rectangle<int> closeArea, sharedArea, masterArea;
    int padsTop = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GCODrumsPanel)
};

//==============================================================================
/** Resizable window: the panel is scaled keeping its proportions (like GCO BusComp). */
class GCODrumsEditor : public juce::AudioProcessorEditor
{
public:
    explicit GCODrumsEditor (GCODrumsProcessor&);
    void resized() override;

private:
    GCODrumsProcessor& proc;
    GCODrumsPanel panel;
    juce::ComponentBoundsConstrainer constrainer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GCODrumsEditor)
};

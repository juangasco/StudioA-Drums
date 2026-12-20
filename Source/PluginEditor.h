#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_dsp/juce_dsp.h>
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
    /** articulations: the drums this pad flashes for (several for a selector slot, e.g. both snares).
        selector: the kit selector this pad plays through, or -1. */
    Pad (GCODrumsProcessor&, std::vector<int> articulations, juce::String label, int note, int selector, juce::Colour);

    const std::vector<int>& getArticulations() const { return articulations; }
    int getSelector() const { return selector; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void flash (float velocity01);
    void tick();

private:
    GCODrumsProcessor& proc;
    const std::vector<int> articulations;
    const juce::String label;
    const int note, selector;
    const juce::Colour colour;
    float glow = 0.0f, lastTune = 0.0f;
};

/** TRIGGER page: one row per audio input (gate threshold over a level meter, drum, retrigger, dynamics, thru). */
class TriggerPanel : public juce::Component,
                     private juce::Timer
{
public:
    explicit TriggerPanel (GCODrumsProcessor&);
    ~TriggerPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Row
    {
        juce::TextButton on { "ON" };
        juce::Label name;
        juce::ComboBox target;
        juce::Slider threshold, retrig, dyn, close, thru;
        float level = -100.0f, led = 0.0f;
        int lastHits = 0;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> targetAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> thrAtt, retrigAtt, dynAtt, closeAtt, thruAtt;
        juce::Rectangle<int> meterArea, ledArea;
    };

    GCODrumsProcessor& proc;
    juce::OwnedArray<Row> rows;
    juce::Rectangle<int> headerArea, helpArea;
};

class ChannelStrip : public juce::Component
{
public:
    /** fxTarget: index passed to onFx (a channel, or GCODrumsProcessor::busFxIndex). */
    ChannelStrip (APVTS&, const juce::String& paramId, const juce::String& title, int fxTarget,
                  const juce::StringArray& outputs, juce::Colour);
    void paint (juce::Graphics&) override;
    void resized() override;

    /** Lights the FX button when EQ/comp is on; shows it pressed while its panel is open. */
    void refreshFx (bool fxOpenHere, bool editOpenHere = false, bool hasOwnSamples = false, bool sendOpenHere = false);

    LevelMeter meter;
    std::function<void (int)> onFx;
    std::function<void (int)> onEdit;   // mic channels only: samples, tune, envelope
    std::function<void (int)> onSend;   // close mics only: the drum's level on the OH and rooms

private:
    const int channel;
    const juce::Colour colour;
    juce::Label name;
    juce::ComboBox output;
    juce::Slider pan, fader;
    juce::TextButton mute { "M" }, solo { "S" }, phase { juce::String::fromUTF8 ("\xc3\x98") };
    juce::TextButton fxButton { "FX" }, editButton { "EDIT" }, sendButton { "SEND" };
    std::vector<std::atomic<float>*> sendParams;   // this drum's sends (lights SEND when one is not 0 dB)
    std::atomic<float>* eqOnParam = nullptr;
    std::atomic<float>* compOnParam = nullptr;
    std::atomic<float>* envOnParam = nullptr;

    std::unique_ptr<APVTS::ComboBoxAttachment> outputAtt;
    std::unique_ptr<APVTS::SliderAttachment> panAtt, faderAtt;
    std::unique_ptr<APVTS::ButtonAttachment> muteAtt, soloAtt, phaseAtt;
};

/** EQ curve with draggable band points and a real-time analyzer (RTA) behind it.
    Drag a point: frequency + gain. Mouse wheel over a point: Q. Double-click: gain to 0. */
class EqCurve : public juce::Component
{
public:
    explicit EqCurve (GCODrumsProcessor&);
    void setTarget (int fxIndex, const juce::String& paramPrefix);
    void updateAnalyzer();

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat(); }
    float xFor (double f) const;
    double freqForX (float x) const;
    float yFor (double db) const;
    double dbForY (float y) const;
    int bandAt (juce::Point<float>) const;
    juce::RangedAudioParameter* param (int band, const char* suffix) const;
    void setParam (juce::RangedAudioParameter*, float value);

    GCODrumsProcessor& proc;
    int target = 0;
    juce::String prefix;
    int dragBand = -1, hoverBand = -1;

    static constexpr int fftOrder = 12, fftSize = 1 << fftOrder;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> history, incoming, fftData, spectrumDb;
};

/** Draws the shape of a channel's ADSR. */
class EnvView : public juce::Component
{
public:
    explicit EnvView (GCODrumsProcessor& p) : proc (p) {}
    void setChannel (int c) { channel = c; repaint(); }
    void paint (juce::Graphics&) override;

private:
    GCODrumsProcessor& proc;
    int channel = 0;
};

/** SAMPLES page of the FX panel: for one mic channel and one drum, a grid of velocity layers (rows)
    by round robins (columns). Each cell can take any audio file (click or drag & drop); its X puts
    the library sample back. Kept in the plugin state and in presets. */
class SamplesPage : public juce::Component,
                    public juce::FileDragAndDropTarget,
                    public juce::SettableTooltipClient,
                    private juce::Timer
{
public:
    explicit SamplesPage (GCODrumsProcessor&);
    ~SamplesPage() override;
    void setChannel (int channel);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragMove (const juce::StringArray&, int x, int y) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;

    static constexpr int numColumns = 3;   // RR1..RR3

private:
    struct Cell
    {
        juce::Rectangle<int> area, clearArea;
        int layer = 0, rr = 0;
        bool available = false, empty = false;
        juce::File file;
        bool changed() const { return empty || file != juce::File(); }
    };

    void timerCallback() override;
    void refresh();
    void layoutCells();
    int cellAt (juce::Point<int>) const;
    int currentDrum() const;
    static bool isAudioFile (const juce::String& path);

    GCODrumsProcessor& proc;
    int channel = -1;
    std::vector<int> drums;          // drums recorded on this channel (the body selector)
    std::vector<int> grid;           // round robins per velocity layer of the chosen drum
    std::vector<Cell> cells;
    juce::ComboBox body;
    juce::TextButton resetAll { "Reset all" }, clearAll { "Clear all" };
    void copyCell (int from, int to);
    juce::File fileOf (const Cell&) const;   // the cell's own file, or the library's
    int copySource = -1;                     // Cmd-click: the slot to copy from
    bool copyDragging = false;
    juce::Rectangle<int> gridArea, headerArea, helpArea;
    int hover = -1, dropTarget = -1, lastRevision = -1, selectedIndex = 0;
    juce::String lastKey;
    std::unique_ptr<juce::FileChooser> chooser;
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
    ~FxPanel() override;
    void setChannel (int channel);   // a mixer channel or GCODrumsProcessor::masterFxIndex
    /** FX: EQ/COMP and DRIVE/TRANSIENT (any strip). Edit: SAMPLES, PITCH and ENVELOPE (mic channels). */
    enum Mode { fxMode = 0, editModeId = 1, sendModeId = 2 };
    void setTarget (int channel, int mode);
    bool isEditMode() const { return editMode; }
    bool isSendMode() const { return sendMode; }
    void visibilityChanged() override;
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

    juce::ComboBox compType;
    std::unique_ptr<APVTS::ComboBoxAttachment> compTypeAtt;

    // Page 2: drive, transient designer, and the envelope (mic channels) or the limiter (master)
    int page = 0;
    juce::TextButton page1 { "EQ / COMP" }, page2 { "DRIVE / TRANSIENT" }, page3 { "PITCH" }, page4 { "SAMPLES" }, page5 { "ENVELOPE" };
    bool editMode = false;
    void updateTitle();
    SamplesPage samplesPage;
    juce::OwnedArray<FxKnob> pitchKnobs;   // one per drum recorded on this channel
    juce::OwnedArray<FxKnob> sendKnobs;    // SEND: one per OH / room mic
    juce::Label sendNote;
    bool sendMode = false;
    juce::Rectangle<int> pitchArea;
    juce::TextButton satOn { "DRIVE" }, trOn { "TRANSIENT" }, limOn { "LIMITER" };
    std::unique_ptr<APVTS::ButtonAttachment> satOnAtt, trOnAtt, limOnAtt;
    juce::ComboBox satType;
    std::unique_ptr<APVTS::ComboBoxAttachment> satTypeAtt;
    std::array<FxKnob, 3> satKnobs;    // drive, mix, out
    std::array<FxKnob, 2> trKnobs;     // attack, sustain
    std::array<FxKnob, 3> limKnobs;    // gain, ceiling, release
    juce::Rectangle<int> satArea, trArea, limArea, limGrArea;
    float limGrBar = 0.0f, limGrHold = 0.0f;
    int limGrHoldFrames = 0;
    bool isMasterTarget = false;
    void setPage (int);
    void updateVisibility();

    juce::TextButton envOn { "ENVELOPE" };
    std::unique_ptr<APVTS::ButtonAttachment> envOnAtt;
    juce::TextButton linkMics, linkRooms { "LINK OH & ROOMS" };
    std::unique_ptr<APVTS::ButtonAttachment> linkMicsAtt, linkRoomsAtt;
    juce::Label envLinkNote;
    int envSource = -1;          // the channel whose envelope the knobs show (this one, or its linked master)
    void attachEnvelope();
    EnvView envView;
    std::array<FxKnob, 4> envKnobs;    // attack, decay, sustain, release
    bool hasEnv = false;
    juce::Rectangle<int> envArea;
    float grBar = 0.0f, grHold = 0.0f;   // bar with slow fall; number = last peak, held
    int grHoldFrames = 0;
    juce::Rectangle<int> eqArea, compArea, grArea;
};

class MasterStrip : public juce::Component
{
public:
    explicit MasterStrip (APVTS&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refreshFx (bool panelOpenHere);

    LevelMeter meter;
    std::function<void()> onFx;

private:
    juce::Label name;
    juce::Slider fader;
    juce::TextButton fxButton { "FX" };
    juce::Rectangle<int> noteArea;   // the "Main out only" note, under FX
    std::atomic<float>* eqOnParam = nullptr;
    std::atomic<float>* compOnParam = nullptr;
    std::unique_ptr<APVTS::SliderAttachment> faderAtt;
};
} // namespace sadui

//==============================================================================
/** The whole UI at its design size. The editor scales it to the window size. */
class GCODrumsPanel : public juce::Component,
                      private juce::Timer
{
public:
    static constexpr int designWidth = 1560, designHeight = 900;

    explicit GCODrumsPanel (GCODrumsProcessor&);
    ~GCODrumsPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void chooseFolder();
    void toggleFx (int channel);
    void toggleEdit (int channel);
    void toggleSend (int channel);
    std::array<bool, sad::NumChannels> ownSamples {};
    int samplesRevisionSeen = -1, ownSamplesCheck = 0;

    GCODrumsProcessor& proc;
    sadui::GcoLookAndFeel lnf;

    juce::TooltipWindow tooltips { this, 600 };
    juce::Label title, kit, version, status;
    juce::Image background, logo;
    juce::Rectangle<int> logoArea;
    juce::TextButton folderButton { "Samples folder..." };
    juce::ComboBox sampleSet;   // Normalized / Original, shown when both sets are installed
    int setCheck = 59;
    bool sampleSetShown = false;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::OwnedArray<sadui::Pad> pads;
    std::vector<std::vector<sadui::Pad*>> padSlots;   // one or two pads (half height) per slot
    juce::OwnedArray<juce::ComboBox> selectorBoxes;
    juce::OwnedArray<juce::Label> selectorLabels;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> selectorAtts;
    std::array<int, sad::NumArticulations> lastHits {};
    juce::OwnedArray<sadui::ChannelStrip> strips, busStrips;
    sadui::MasterStrip master;
    sadui::FxPanel fxPanel;

    juce::Rectangle<int> closeArea, busArea, sharedArea, masterArea;
    juce::TextButton mixerTab { "MIXER" }, triggerTab { "TRIGGER" };
    juce::ComboBox presetBox;
    juce::TextButton presetSave { "SAVE" };
    juce::Array<juce::File> presetList;
    std::unique_ptr<juce::FileChooser> extraChooser;
    void refreshPresets();
    sadui::TriggerPanel triggerPanel;
    bool showTrigger = false;
    void showPage (bool trigger);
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

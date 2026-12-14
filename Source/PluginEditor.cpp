#include "PluginEditor.h"
#include "BinaryData.h"

using namespace sadui;

namespace colours
{
    const juce::Colour background { 0xff15171a };
    const juce::Colour panel      { 0xdc1c1f23 };   // translucent over the photo
    const juce::Colour panelEdge  { 0xff2c3036 };
    const juce::Colour text       { 0xffd8dade };
    const juce::Colour dim        { 0xff8a9099 };
    const juce::Colour close      { 0xffe0a040 };   // close mics
    const juce::Colour shared     { 0xff4fa3d1 };   // OH / rooms
    const juce::Colour master     { 0xffd0d4da };
}

//==============================================================================
void LevelMeter::push (float peak)
{
    const float db = juce::Decibels::gainToDecibels (peak, -100.0f);
    levelDb = db > levelDb ? db : juce::jmax (-100.0f, levelDb - 1.5f);   // ~45 dB/s fall at 30 fps

    if (db >= holdDb) { holdDb = db; holdFrames = 45; }
    else if (--holdFrames <= 0) holdDb = juce::jmax (-100.0f, holdDb - 1.0f);

    repaint();
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (r, 2.0f);

    auto toY = [&] (float db) { return juce::jmap (juce::jlimit (-60.0f, 6.0f, db), -60.0f, 6.0f, r.getBottom(), r.getY()); };

    const float y = toY (levelDb);
    juce::ColourGradient grad (juce::Colour (0xff3fbf6f), 0, r.getBottom(), juce::Colour (0xffe0453a), 0, toY (6.0f), false);
    grad.addColour (juce::jmap (-12.0f, -60.0f, 6.0f, 0.0f, 1.0f), juce::Colour (0xff9fd24a));
    grad.addColour (juce::jmap (-3.0f,  -60.0f, 6.0f, 0.0f, 1.0f), juce::Colour (0xffe8c440));
    g.setGradientFill (grad);
    g.fillRect (r.withTop (y).reduced (1.0f, 0.0f));

    if (holdDb > -60.0f)
    {
        g.setColour (holdDb > 0.0f ? juce::Colour (0xffe0453a) : colours::text);
        g.fillRect (r.getX() + 1.0f, toY (holdDb), r.getWidth() - 2.0f, 1.5f);
    }

    g.setColour (juce::Colours::white.withAlpha (0.15f));
    g.fillRect (r.getX(), toY (0.0f), r.getWidth(), 1.0f);
}

//==============================================================================


Pad::Pad (GCODrumsProcessor& p, int a, juce::Colour c) : proc (p), articulation (a), colour (c)
{
    setRepaintsOnMouseActivity (true);
    setTooltip ("Click to play. Click higher for a harder hit.");
}

void Pad::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (colours::panel.interpolatedWith (colour.withAlpha (0.9f), 0.10f + 0.6f * glow));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (isMouseOver() ? colour : colour.withAlpha (0.55f));
    g.drawRoundedRectangle (r, 8.0f, 1.5f);

    g.setColour (colours::text);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText (sad::articulationName (articulation), r.removeFromTop (r.getHeight() * 0.6f), juce::Justification::centredBottom);

    g.setColour (colours::dim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("GM " + juce::String (sad::articulationNote (articulation)), r, juce::Justification::centredTop);
}

void Pad::mouseDown (const juce::MouseEvent& e)
{
    const int vel = juce::jlimit (1, 127, juce::roundToInt (juce::jmap ((float) e.y, 0.0f, (float) getHeight(), 127.0f, 15.0f)));
    proc.triggerFromUI (sad::articulationNote (articulation), vel);
}

void Pad::flash (float v) { glow = juce::jmax (glow, 0.35f + 0.65f * v); repaint(); }

void Pad::tick()
{
    if (glow > 0.0f)
    {
        glow = juce::jmax (0.0f, glow - 0.08f);
        repaint();
    }
}

//==============================================================================
ChannelStrip::ChannelStrip (APVTS& state, int ch, juce::Colour c) : channel (ch), colour (c)
{
    const juce::String id (sad::channelId (ch));

    name.setText (sad::channelName (ch), juce::dontSendNotification);
    name.setJustificationType (juce::Justification::centred);
    name.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    name.setColour (juce::Label::textColourId, colours::text);
    addAndMakeVisible (name);

    output.addItemList (GCODrumsProcessor::outputChoices(), 1);
    output.setTooltip ("Output: Main mix or this channel's own direct output");
    addAndMakeVisible (output);
    outputAtt = std::make_unique<APVTS::ComboBoxAttachment> (state, id + "_out", output);

    pan.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    pan.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 16);
    pan.setColour (juce::Slider::rotarySliderFillColourId, colour);
    pan.setColour (juce::Slider::thumbColourId, colour);
    pan.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    pan.setDoubleClickReturnValue (true, 0.0);
    addAndMakeVisible (pan);
    panAtt = std::make_unique<APVTS::SliderAttachment> (state, id + "_pan", pan);

    for (auto* b : { &mute, &solo, &phase })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    mute.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffc8503c));
    solo.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffd8b830));
    phase.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff6a7ed8));
    mute.setTooltip ("Mute");
    solo.setTooltip ("Solo");
    phase.setTooltip ("Invert polarity");
    muteAtt  = std::make_unique<APVTS::ButtonAttachment> (state, id + "_mute",  mute);
    soloAtt  = std::make_unique<APVTS::ButtonAttachment> (state, id + "_solo",  solo);
    phaseAtt = std::make_unique<APVTS::ButtonAttachment> (state, id + "_phase", phase);

    fader.setSliderStyle (juce::Slider::LinearVertical);
    fader.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 18);
    fader.setColour (juce::Slider::trackColourId, colour.withAlpha (0.7f));
    fader.setColour (juce::Slider::thumbColourId, colours::text);
    fader.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    fader.setDoubleClickReturnValue (true, 0.0);
    addAndMakeVisible (fader);
    faderAtt = std::make_unique<APVTS::SliderAttachment> (state, id + "_vol", fader);

    addAndMakeVisible (meter);
}

void ChannelStrip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (colours::panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (colour);
    g.fillRoundedRectangle (r.removeFromTop (3.0f), 1.5f);
}

void ChannelStrip::resized()
{
    auto r = getLocalBounds().reduced (6);
    r.removeFromTop (3);
    name.setBounds (r.removeFromTop (20));
    output.setBounds (r.removeFromTop (22));
    r.removeFromTop (6);
    pan.setBounds (r.removeFromTop (66).withSizeKeepingCentre (64, 66));
    r.removeFromTop (4);

    auto buttons = r.removeFromTop (22);
    const int bw = buttons.getWidth() / 3;
    mute.setBounds (buttons.removeFromLeft (bw).reduced (1, 0));
    solo.setBounds (buttons.removeFromLeft (bw).reduced (1, 0));
    phase.setBounds (buttons.reduced (1, 0));
    r.removeFromTop (8);

    auto meterArea = r.removeFromRight (10);
    meter.setBounds (meterArea.withTrimmedBottom (24).withTrimmedTop (6));
    fader.setBounds (r);
}

//==============================================================================
MasterStrip::MasterStrip (APVTS& state)
{
    name.setText ("MASTER", juce::dontSendNotification);
    name.setJustificationType (juce::Justification::centred);
    name.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    name.setColour (juce::Label::textColourId, colours::text);
    addAndMakeVisible (name);

    fader.setSliderStyle (juce::Slider::LinearVertical);
    fader.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 18);
    fader.setColour (juce::Slider::trackColourId, colours::master.withAlpha (0.6f));
    fader.setColour (juce::Slider::thumbColourId, colours::text);
    fader.setDoubleClickReturnValue (true, 0.0);
    addAndMakeVisible (fader);
    faderAtt = std::make_unique<APVTS::SliderAttachment> (state, "master_vol", fader);

    addAndMakeVisible (meter);
}

void MasterStrip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (colours::panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (colours::master);
    g.fillRoundedRectangle (r.removeFromTop (3.0f), 1.5f);

    g.setColour (colours::dim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawFittedText ("Main out only.\nDirect outs are\npost channel fader.",
                      getLocalBounds().reduced (8).withTrimmedTop (30).removeFromTop (60), juce::Justification::centredTop, 3);
}

void MasterStrip::resized()
{
    auto r = getLocalBounds().reduced (6);
    r.removeFromTop (3);
    name.setBounds (r.removeFromTop (20));
    r.removeFromTop (130);
    auto meterArea = r.removeFromRight (12);
    meter.setBounds (meterArea.withTrimmedBottom (24).withTrimmedTop (6));
    fader.setBounds (r);
}

//==============================================================================
GCODrumsPanel::GCODrumsPanel (GCODrumsProcessor& p)
    : proc (p), master (p.apvts)
{
    lnf.setColourScheme ({ colours::background, colours::panel, colours::panel,
                           colours::dim, colours::text, colours::close,
                           juce::Colours::black, colours::panelEdge, colours::text });
    lnf.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2a2e34));
    lnf.setColour (juce::ComboBox::outlineColourId, colours::panelEdge);
    lnf.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2a2e34));
    lnf.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    lnf.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff30343a));
    lnf.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff0e0f11));
    setLookAndFeel (&lnf);

    background = juce::ImageCache::getFromMemory (BinaryData::background_jpg, BinaryData::background_jpgSize);
    logo = juce::ImageCache::getFromMemory (BinaryData::gco_logo_png, BinaryData::gco_logo_pngSize);

    title.setText ("GCO DRUMS", juce::dontSendNotification);
    title.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, colours::text);
    addAndMakeVisible (title);

    kit.setText (sad::kitName(), juce::dontSendNotification);
    kit.setFont (juce::FontOptions (14.0f));
    kit.setColour (juce::Label::textColourId, colours::close);
    addAndMakeVisible (kit);

    status.setColour (juce::Label::textColourId, colours::dim);
    status.setFont (juce::FontOptions (12.5f));
    status.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (status);

    folderButton.onClick = [this] { chooseFolder(); };
    addAndMakeVisible (folderButton);

    const juce::Colour padColours[] = { colours::close, colours::close.brighter (0.25f), colours::close.brighter (0.25f),
                                        colours::close.brighter (0.5f), colours::close.brighter (0.5f),
                                        colours::close.brighter (0.5f), colours::close.brighter (0.5f) };
    for (int a = 0; a < sad::NumArticulations; ++a)
    {
        addAndMakeVisible (pads.add (new Pad (proc, a, padColours[a])));
        lastHits[(size_t) a] = proc.getHitCount (a);
    }

    for (int c = 0; c < sad::NumChannels; ++c)
        addAndMakeVisible (strips.add (new ChannelStrip (proc.apvts, c, c < sad::numCloseChannels ? colours::close : colours::shared)));

    addAndMakeVisible (master);

    setSize (designWidth, designHeight);
    startTimerHz (30);
}

GCODrumsPanel::~GCODrumsPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void GCODrumsPanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    // Photo of the kit: scaled to the window width and shifted so the drums sit
    // between the header and the pads. Darkened under the pads and the mixer.
    const float w = (float) getWidth();
    const float photoBottom = (float) padsTop;
    if (background.isValid())
    {
        const float h = w * (float) background.getHeight() / (float) background.getWidth();
        g.drawImage (background, juce::Rectangle<float> (0.0f, 40.0f - 0.40f * h, w, h), juce::RectanglePlacement::stretchToFit);
    }

    juce::ColourGradient shade (juce::Colours::black.withAlpha (0.55f), 0.0f, 0.0f,
                                juce::Colours::black.withAlpha (0.45f), 0.0f, photoBottom, false);
    shade.addColour (0.25, juce::Colours::black.withAlpha (0.05f));
    g.setGradientFill (shade);
    g.fillRect (getLocalBounds().toFloat().withBottom (photoBottom));
    g.setColour (juce::Colours::black.withAlpha (0.86f));
    g.fillRect (getLocalBounds().toFloat().withTop (photoBottom));

    if (logo.isValid())
        g.drawImage (logo, logoArea.toFloat(), juce::RectanglePlacement::centred);

    auto label = [&] (juce::Rectangle<int> area, const juce::String& text, juce::Colour c)
    {
        auto band = area.removeFromTop (18);
        g.setColour (c);
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawText (text, band, juce::Justification::centredLeft);
        g.setColour (c.withAlpha (0.35f));
        const int lineX = band.getX() + juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text) + 10;
        g.fillRect (lineX, band.getCentreY(), juce::jmax (0, band.getRight() - lineX - 6), 1);
    };

    label (closeArea,  "CLOSE MICS", colours::close);
    label (sharedArea, "SHARED  -  OVERHEADS & ROOMS", colours::shared);
    label (masterArea, "OUT", colours::master);
}

void GCODrumsPanel::resized()
{
    auto r = getLocalBounds().reduced (14);

    auto header = r.removeFromTop (46);
    logoArea = header.removeFromLeft (46).withSizeKeepingCentre (46, 46);
    header.removeFromLeft (10);
    auto titleArea = header.removeFromLeft (300);
    title.setBounds (titleArea.removeFromTop (26));
    kit.setBounds (titleArea);
    folderButton.setBounds (header.removeFromRight (150).removeFromTop (30).withTrimmedTop (2));
    header.removeFromRight (10);
    status.setBounds (header.removeFromTop (30));

    r.removeFromTop (310);   // the kit photo shows here
    padsTop = r.getY() - 6;
    auto padRow = r.removeFromTop (62);
    const int padGap = 8;
    const int pw = (padRow.getWidth() - (sad::NumArticulations - 1) * padGap) / sad::NumArticulations;
    for (auto* pad : pads)
    {
        pad->setBounds (padRow.removeFromLeft (pw));
        padRow.removeFromLeft (padGap);
    }

    r.removeFromTop (12);
    const int gap = 16;
    const int stripW = (r.getWidth() - 2 * gap) / (sad::NumChannels + 1);

    closeArea  = r.removeFromLeft (stripW * sad::numCloseChannels);
    r.removeFromLeft (gap);
    sharedArea = r.removeFromLeft (stripW * (sad::NumChannels - sad::numCloseChannels));
    r.removeFromLeft (gap);
    masterArea = r;

    auto place = [&] (juce::Rectangle<int> area, int first, int count)
    {
        area.removeFromTop (20);
        for (int i = 0; i < count; ++i)
            strips[first + i]->setBounds (area.removeFromLeft (stripW));
    };
    place (closeArea, 0, sad::numCloseChannels);
    place (sharedArea, sad::numCloseChannels, sad::NumChannels - sad::numCloseChannels);
    master.setBounds (masterArea.withTrimmedTop (20));
}

void GCODrumsPanel::timerCallback()
{
    for (int c = 0; c < sad::NumChannels; ++c)
        strips[c]->meter.push (proc.takeChannelMeter (c));
    master.meter.push (proc.takeMasterMeter());

    for (int a = 0; a < sad::NumArticulations; ++a)
    {
        const int n = proc.getHitCount (a);
        if (n != lastHits[(size_t) a])
        {
            lastHits[(size_t) a] = n;
            pads[a]->flash (1.0f);
        }
        pads[a]->tick();
    }

    const auto text = proc.getStatusText() + "   " + proc.getSamplesFolder().getFullPathName();
    if (status.getText() != text)
    {
        status.setText (text, juce::dontSendNotification);
        status.setTooltip (text);
    }
}

void GCODrumsPanel::chooseFolder()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose the GCO Drums samples folder", proc.getSamplesFolder());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f.isDirectory())
                                  proc.setSamplesFolder (f);
                          });
}

//==============================================================================
GCODrumsEditor::GCODrumsEditor (GCODrumsProcessor& p)
    : AudioProcessorEditor (p), proc (p), panel (p)
{
    addAndMakeVisible (panel);

    constexpr double w = GCODrumsPanel::designWidth, h = GCODrumsPanel::designHeight;
    constrainer.setMinimumSize (juce::roundToInt (w * 0.4), juce::roundToInt (h * 0.4));
    constrainer.setMaximumSize (juce::roundToInt (w * 1.5), juce::roundToInt (h * 1.5));
    constrainer.setFixedAspectRatio (w / h);
    setConstrainer (&constrainer);
    setResizable (true, true);

    const double s = juce::jlimit (0.4, 1.5, (double) proc.uiScale.load());
    setSize (juce::roundToInt (w * s), juce::roundToInt (h * s));
}

void GCODrumsEditor::resized()
{
    const float s = (float) getWidth() / (float) GCODrumsPanel::designWidth;
    proc.uiScale.store (s);
    panel.setTransform (juce::AffineTransform::scale (s));
    panel.setTopLeftPosition (0, 0);
}

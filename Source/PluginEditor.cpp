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
    const juce::Colour bus        { 0xffd06a4a };   // kick / snare buses
}

//==============================================================================
void GcoLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                       float startAngle, float endAngle, juce::Slider& slider)
{
    const auto outline = slider.findColour (juce::Slider::rotarySliderOutlineColourId);
    const auto fill    = slider.findColour (juce::Slider::rotarySliderFillColourId);

    auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (10.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) / 2.0f;
    const float toAngle = startAngle + sliderPos * (endAngle - startAngle);
    const float lineW = juce::jmin (8.0f, radius * 0.5f);
    const float arcRadius = radius - lineW * 0.5f;
    const auto centre = bounds.getCentre();
    const juce::PathStrokeType stroke (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Path background;
    background.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (outline);
    g.strokePath (background, stroke);

    if (slider.isEnabled())
    {
        const bool bipolar = slider.getProperties().getWithDefault ("bipolar", false);
        const float fromAngle = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;

        if (std::abs (toAngle - fromAngle) > 0.01f)
        {
            juce::Path value;
            value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                 juce::jmin (fromAngle, toAngle), juce::jmax (fromAngle, toAngle), true);
            g.setColour (fill);
            g.strokePath (value, stroke);
        }
    }

    const auto thumb = centre.getPointOnCircumference (arcRadius, toAngle);
    g.setColour (slider.findColour (juce::Slider::thumbColourId));
    g.fillEllipse (juce::Rectangle<float> (lineW * 2.0f, lineW * 2.0f).withCentre (thumb));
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


Pad::Pad (GCODrumsProcessor& p, std::vector<int> arts, juce::String text, int n, int sel, juce::Colour c)
    : proc (p), articulations (std::move (arts)), label (std::move (text)), note (n), selector (sel), colour (c)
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

    double tv = 0.0;
    if (auto* t = proc.apvts.getRawParameterValue (GCODrumsProcessor::tuneParamId (articulations.front())))
        tv = t->load();

    if (getHeight() < 45)
    {
        // half pad (two drums share one slot): name and note on one line
        g.setColour (colours::text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        const juce::String n = "  GM " + juce::String (note);
        const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), label)
                      + juce::GlyphArrangement::getStringWidth (juce::FontOptions (11.0f), n);
        auto line = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), w + 2.0f), r.getHeight());
        g.drawText (label, line, juce::Justification::centredLeft);
        g.setColour (colours::dim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (n, line, juce::Justification::centredRight);
        return;
    }

    g.setColour (colours::text);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText (label, r.removeFromTop (r.getHeight() * 0.6f), juce::Justification::centredBottom);

    juce::String sub = "GM " + juce::String (note);
    if (std::abs (tv) > 0.005)
        sub << "  -  " << (tv > 0.0 ? "+" : "") << juce::String (tv, 1) << " st";
    if (selector >= 0)
        if (auto* v = proc.apvts.getRawParameterValue (sad::selectorId (selector)))
            sub << "  -  " << sad::selectorOptionName (selector, juce::jlimit (0, sad::selectorNumOptions (selector) - 1, (int) v->load()));
    g.setColour (colours::dim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (sub, r, juce::Justification::centredTop);
}

void Pad::mouseDown (const juce::MouseEvent& e)
{
    const int vel = juce::jlimit (1, 127, juce::roundToInt (juce::jmap ((float) e.y, 0.0f, (float) getHeight(), 127.0f, 15.0f)));
    proc.triggerFromUI (note, vel);
}

void Pad::flash (float v) { glow = juce::jmax (glow, 0.35f + 0.65f * v); repaint(); }

void Pad::tick()
{
    if (auto* t = proc.apvts.getRawParameterValue (GCODrumsProcessor::tuneParamId (articulations.front())))
        if (std::abs (t->load() - lastTune) > 0.001f) { lastTune = t->load(); repaint(); }
    if (glow > 0.0f)
    {
        glow = juce::jmax (0.0f, glow - 0.08f);
        repaint();
    }
}

//==============================================================================
ChannelStrip::ChannelStrip (APVTS& state, const juce::String& id, const juce::String& title, int fxTarget,
                            const juce::StringArray& outputs, juce::Colour c)
    : channel (fxTarget), colour (c)
{
    name.setText (title, juce::dontSendNotification);
    name.setJustificationType (juce::Justification::centred);
    name.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    name.setColour (juce::Label::textColourId, colours::text);
    addAndMakeVisible (name);

    output.addItemList (outputs, 1);
    output.setTooltip ("Output: the main mix (or the drum's bus), or a direct output");
    addAndMakeVisible (output);
    outputAtt = std::make_unique<APVTS::ComboBoxAttachment> (state, id + "_out", output);

    pan.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    pan.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 16);
    pan.setColour (juce::Slider::rotarySliderFillColourId, colour);
    pan.setColour (juce::Slider::thumbColourId, colour);
    pan.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    pan.setDoubleClickReturnValue (true, 0.0);
    GcoLookAndFeel::makeBipolar (pan);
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

    eqOnParam   = state.getRawParameterValue (id + "_eq_on");
    compOnParam = state.getRawParameterValue (id + "_comp_on");
    envOnParam  = state.getRawParameterValue (id + "_env_on");   // null for buses
    fxButton.setTooltip (envOnParam != nullptr ? "Open this channel's EQ, compressor, drive and transient"
                                               : "Open this bus's EQ, compressor, drive and transient");
    fxButton.setColour (juce::TextButton::buttonOnColourId, colour.withAlpha (0.85f));
    fxButton.onClick = [this] { if (onFx) onFx (channel); };
    addAndMakeVisible (fxButton);

    if (envOnParam != nullptr)   // the drums' own channels (not the buses)
    {
        editButton.setTooltip ("Edit this channel's samples, tune and envelope");
        editButton.setColour (juce::TextButton::buttonOnColourId, colour.withAlpha (0.85f));
        editButton.onClick = [this] { if (onEdit) onEdit (channel); };
        addAndMakeVisible (editButton);
    }

    if (envOnParam != nullptr && channel >= 0 && channel < sad::numCloseChannels)   // close mics: sends to the OH and rooms
    {
        const int m = GCODrumsProcessor::linkGroupMaster (channel);
        for (int s = sad::numCloseChannels; s < sad::NumChannels; ++s)
            if (auto* p = state.getRawParameterValue (GCODrumsProcessor::sendId (m, s)))
                sendParams.push_back (p);
        sendButton.setTooltip ("How loud this drum plays on the overheads and rooms");
        sendButton.setColour (juce::TextButton::buttonOnColourId, colour.withAlpha (0.85f));
        sendButton.onClick = [this] { if (onSend) onSend (channel); };
        addAndMakeVisible (sendButton);
    }
}

void ChannelStrip::refreshFx (bool fxOpenHere, bool editOpenHere, bool hasOwnSamples, bool sendOpenHere)
{
    auto show = [this] (juce::TextButton& b, bool open, bool active)
    {
        b.setToggleState (open, juce::dontSendNotification);
        const auto text = active ? colour.brighter (0.4f) : colours::dim;
        if (b.findColour (juce::TextButton::textColourOffId) != text)
        {
            b.setColour (juce::TextButton::textColourOffId, text);
            b.setColour (juce::TextButton::buttonColourId, active ? colour.withAlpha (0.22f) : juce::Colour (0xff2a2e34));
        }
    };
    show (fxButton, fxOpenHere, eqOnParam->load() > 0.5f || compOnParam->load() > 0.5f);
    if (envOnParam != nullptr)
        show (editButton, editOpenHere, envOnParam->load() > 0.5f || hasOwnSamples);
    if (! sendParams.empty())
    {
        bool changed = false;
        for (auto* p : sendParams)
            changed = changed || std::abs (p->load()) > 0.05f;
        show (sendButton, sendOpenHere, changed);
    }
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
    // Name - EDIT - FX - SEND - PAN - SOLO MUTE PHASE - FADER - OUTPUT
    // (EDIT and SEND leave an empty space where a strip has none, so the faders line up)
    auto r = getLocalBounds().reduced (6);
    r.removeFromTop (3);
    name.setBounds (r.removeFromTop (20));
    r.removeFromTop (4);
    editButton.setBounds (r.removeFromTop (22).reduced (1, 0));
    r.removeFromTop (3);
    fxButton.setBounds (r.removeFromTop (22).reduced (1, 0));
    r.removeFromTop (3);
    sendButton.setBounds (r.removeFromTop (22).reduced (1, 0));
    r.removeFromTop (6);
    pan.setBounds (r.removeFromTop (66).withSizeKeepingCentre (64, 66));
    r.removeFromTop (4);

    auto buttons = r.removeFromTop (22);
    const int bw = buttons.getWidth() / 3;
    solo.setBounds (buttons.removeFromLeft (bw).reduced (1, 0));
    mute.setBounds (buttons.removeFromLeft (bw).reduced (1, 0));
    phase.setBounds (buttons.reduced (1, 0));
    r.removeFromTop (6);

    output.setBounds (r.removeFromBottom (22));
    r.removeFromBottom (4);

    auto meterArea = r.removeFromRight (10);
    meter.setBounds (meterArea.withTrimmedBottom (24).withTrimmedTop (6));
    fader.setBounds (r);
}

//==============================================================================
EqCurve::EqCurve (GCODrumsProcessor& p) : proc (p)
{
    history.assign ((size_t) fftSize, 0.0f);
    incoming.assign (16384, 0.0f);
    fftData.assign ((size_t) fftSize * 2, 0.0f);
    spectrumDb.assign ((size_t) fftSize / 2 + 1, -120.0f);
}

void EqCurve::setTarget (int fxIndex, const juce::String& paramPrefix)
{
    target = fxIndex;
    prefix = paramPrefix;
    dragBand = hoverBand = -1;
    std::fill (history.begin(), history.end(), 0.0f);
    std::fill (spectrumDb.begin(), spectrumDb.end(), -120.0f);
    repaint();
}

static constexpr float curveRangeDb = 18.0f;
static constexpr float rtaTopDb = 0.0f, rtaBottomDb = -84.0f;

float EqCurve::xFor (double f) const
{
    const auto r = plotArea();
    return r.getX() + r.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0));
}

double EqCurve::freqForX (float x) const
{
    const auto r = plotArea();
    return 20.0 * std::pow (1000.0, (double) ((x - r.getX()) / r.getWidth()));
}

float EqCurve::yFor (double db) const
{
    const auto r = plotArea();
    return juce::jmap ((float) juce::jlimit (-curveRangeDb, curveRangeDb, (float) db), -curveRangeDb, curveRangeDb, r.getBottom() - 2.0f, r.getY() + 2.0f);
}

double EqCurve::dbForY (float y) const
{
    const auto r = plotArea();
    return juce::jmap (y, r.getBottom() - 2.0f, r.getY() + 2.0f, -curveRangeDb, curveRangeDb);
}

juce::RangedAudioParameter* EqCurve::param (int band, const char* suffix) const
{
    return proc.apvts.getParameter (prefix + "_b" + juce::String (band + 1) + suffix);
}

void EqCurve::setParam (juce::RangedAudioParameter* p, float value)
{
    if (p != nullptr)
        p->setValueNotifyingHost (p->convertTo0to1 (p->getNormalisableRange().snapToLegalValue (value)));
}

int EqCurve::bandAt (juce::Point<float> pos) const
{
    const auto s = proc.getFxSettings (target);
    int best = -1;
    float bestDist = 12.0f;
    for (int b = 0; b < sad::numEqBands; ++b)
    {
        const auto& band = s.bands[(size_t) b];
        const juce::Point<float> c (xFor (juce::jlimit (20.0, 20000.0, (double) band.freq)),
                                    yFor (sad::bandUsesGain (band.type) ? band.gain : 0.0));
        const float d = c.getDistanceFrom (pos);
        if (d < bestDist) { bestDist = d; best = b; }
    }
    return best;
}

void EqCurve::mouseMove (const juce::MouseEvent& e)
{
    const int b = bandAt (e.position);
    if (b != hoverBand)
    {
        hoverBand = b;
        setMouseCursor (b >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void EqCurve::mouseExit (const juce::MouseEvent&)
{
    if (dragBand < 0 && hoverBand >= 0) { hoverBand = -1; repaint(); }
}

void EqCurve::mouseDown (const juce::MouseEvent& e)
{
    dragBand = bandAt (e.position);
    if (dragBand < 0)
        return;

    // Grabbing a point turns the EQ on.
    if (auto* on = proc.apvts.getParameter (prefix + "_eq_on"); on != nullptr && on->getValue() < 0.5f)
        on->setValueNotifyingHost (1.0f);

    if (auto* f = param (dragBand, "_freq")) f->beginChangeGesture();
    if (auto* g = param (dragBand, "_gain")) g->beginChangeGesture();
}

void EqCurve::mouseDrag (const juce::MouseEvent& e)
{
    if (dragBand < 0)
        return;

    const auto s = proc.getFxSettings (target);
    setParam (param (dragBand, "_freq"), (float) juce::jlimit (20.0, 20000.0, freqForX (e.position.x)));
    if (sad::bandUsesGain (s.bands[(size_t) dragBand].type))
        setParam (param (dragBand, "_gain"), (float) juce::jlimit (-15.0, 15.0, dbForY (e.position.y)));
    repaint();
}

void EqCurve::mouseUp (const juce::MouseEvent&)
{
    if (dragBand < 0)
        return;
    if (auto* f = param (dragBand, "_freq")) f->endChangeGesture();
    if (auto* g = param (dragBand, "_gain")) g->endChangeGesture();
    dragBand = -1;
}

void EqCurve::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int b = bandAt (e.position);
    if (auto* g = b >= 0 ? param (b, "_gain") : nullptr)
    {
        g->beginChangeGesture();
        setParam (g, 0.0f);
        g->endChangeGesture();
        repaint();
    }
}

void EqCurve::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const int b = dragBand >= 0 ? dragBand : bandAt (e.position);
    auto* q = b >= 0 ? param (b, "_q") : nullptr;
    if (q == nullptr)
        return;

    const float current = q->convertFrom0to1 (q->getValue());
    const float delta = (std::abs (wheel.deltaY) > 1.0e-6f ? wheel.deltaY : wheel.deltaX) * (wheel.isReversed ? -1.0f : 1.0f);
    q->beginChangeGesture();
    setParam (q, current * std::pow (2.0f, delta * 2.0f));
    q->endChangeGesture();
    repaint();
}

void EqCurve::updateAnalyzer()
{
    const int n = proc.readAnalyzer (incoming.data(), (int) incoming.size());

    if (n > 0)
    {
        // Slide the newest samples into the analysis window.
        const int keep = juce::jmax (0, fftSize - n);
        if (keep > 0)
            std::memmove (history.data(), history.data() + (fftSize - keep), (size_t) keep * sizeof (float));
        const int take = juce::jmin (n, fftSize);
        std::memcpy (history.data() + keep, incoming.data() + (n - take), (size_t) take * sizeof (float));

        std::copy (history.begin(), history.end(), fftData.begin());
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (fftData.data());
    }

    for (size_t i = 0; i < spectrumDb.size(); ++i)
    {
        const float db = n > 0 ? juce::Decibels::gainToDecibels (fftData[i] * 4.0f / (float) fftSize, -120.0f) : -120.0f;
        spectrumDb[i] = db > spectrumDb[i] ? db : juce::jmax (-120.0f, spectrumDb[i] - 2.0f);   // fast rise, slow fall
    }
}

void EqCurve::paint (juce::Graphics& g)
{
    auto r = plotArea();
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r, 4.0f);

    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    const auto s = proc.getFxSettings (target);

    // RTA (post-EQ) behind everything
    {
        juce::Path rta;
        const int steps = juce::jmax (2, (int) r.getWidth() / 2);
        rta.startNewSubPath (r.getX(), r.getBottom());
        for (int i = 0; i <= steps; ++i)
        {
            const float x = r.getX() + r.getWidth() * (float) i / (float) steps;
            const double f = freqForX (x);
            const double binPos = f * fftSize / sr;
            const int bin = juce::jlimit (0, (int) spectrumDb.size() - 2, (int) binPos);
            const float frac = (float) (binPos - bin);
            float db = spectrumDb[(size_t) bin] + frac * (spectrumDb[(size_t) bin + 1] - spectrumDb[(size_t) bin]);
            db += 3.0f * (float) std::log2 (f / 1000.0);   // +3 dB/oct tilt so drums read naturally
            rta.lineTo (x, juce::jmap (juce::jlimit (rtaBottomDb, rtaTopDb, db), rtaBottomDb, rtaTopDb, r.getBottom(), r.getY()));
        }
        rta.lineTo (r.getRight(), r.getBottom());
        rta.closeSubPath();
        g.setColour (colours::shared.withAlpha (0.18f));
        g.fillPath (rta);
        g.setColour (colours::shared.withAlpha (0.45f));
        g.strokePath (rta, juce::PathStrokeType (1.0f));
    }

    g.setFont (juce::FontOptions (10.0f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawVerticalLine (juce::roundToInt (xFor (f)), r.getY(), r.getBottom());
        g.setColour (colours::dim.withAlpha (0.7f));
        g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f),
                    juce::Rectangle<float> (xFor (f) + 2.0f, r.getBottom() - 14.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
    }
    for (int db : { -12, -6, 0, 6, 12 })
    {
        g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.18f : 0.07f));
        g.drawHorizontalLine (juce::roundToInt (yFor (db)), r.getX(), r.getRight());
    }

    juce::Path p;
    const int steps = juce::jmax (2, (int) r.getWidth());
    for (int i = 0; i <= steps; ++i)
    {
        const double f = 20.0 * std::pow (1000.0, (double) i / steps);
        const float x = r.getX() + r.getWidth() * (float) i / (float) steps;
        const float y = yFor (s.responseDb (f, sr));
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (s.eqOn ? colours::close : colours::dim.withAlpha (0.6f));
    g.strokePath (p, juce::PathStrokeType (2.0f));

    // One numbered point per band, at its frequency and gain. Drag them.
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    for (int b = 0; b < sad::numEqBands; ++b)
    {
        const auto& band = s.bands[(size_t) b];
        const float x = xFor (juce::jlimit (20.0, 20000.0, (double) band.freq));
        const float y = yFor (sad::bandUsesGain (band.type) ? band.gain : 0.0);
        const bool hot = (b == hoverBand || b == dragBand);
        auto dot = juce::Rectangle<float> (hot ? 18.0f : 14.0f, hot ? 18.0f : 14.0f).withCentre ({ x, y });
        g.setColour (hot ? colours::close.withAlpha (0.9f) : juce::Colours::black.withAlpha (0.7f));
        g.fillEllipse (dot);
        g.setColour (hot ? juce::Colours::black : (s.eqOn ? colours::close : colours::dim));
        g.drawEllipse (dot, 1.2f);
        g.drawText (juce::String (b + 1), dot, juce::Justification::centred);
    }
}

//==============================================================================
void EnvView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r, 4.0f);
    r = r.reduced (4.0f, 5.0f);

    const auto e = proc.getEnvSettings (channel);

    // Fixed time scale (0..4 s) so a shorter release really looks shorter.
    // The note-off (dashed line) is drawn after the attack and part of the decay.
    constexpr double total = 4.0;
    const double noteOff = juce::jmin (e.attackMs * 0.001 + juce::jmin (e.decayMs * 0.001, 1.0) + 0.1, 2.0);

    // 1-second grid
    g.setFont (juce::FontOptions (9.0f));
    for (int s = 1; s < (int) total; ++s)
    {
        const float x = r.getX() + r.getWidth() * (float) (s / total);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
        g.setColour (colours::dim.withAlpha (0.6f));
        g.drawText (juce::String (s) + "s", juce::Rectangle<float> (x + 2.0f, r.getY(), 20.0f, 10.0f), juce::Justification::centredLeft);
    }

    juce::Path p;
    const int steps = juce::jmax (2, (int) r.getWidth());
    for (int i = 0; i <= steps; ++i)
    {
        const double t = total * i / steps;
        const float x = r.getX() + r.getWidth() * (float) i / (float) steps;
        const float y = r.getBottom() - r.getHeight() * e.at (t, noteOff);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }

    const float offX = r.getX() + r.getWidth() * (float) (noteOff / total);
    g.setColour (colours::dim.withAlpha (0.5f));
    for (float y = r.getY(); y < r.getBottom(); y += 6.0f)
        g.drawVerticalLine (juce::roundToInt (offX), y, y + 3.0f);

    g.setColour (e.on ? colours::close : colours::dim.withAlpha (0.6f));
    g.strokePath (p, juce::PathStrokeType (1.8f));
}

//==============================================================================
FxPanel::FxPanel (GCODrumsProcessor& p) : proc (p), curve (p), samplesPage (p), envView (p)
{
    title.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, colours::text);
    addAndMakeVisible (title);

    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);

    for (auto* b : { &page1, &page2, &page3, &page4, &page5 })
    {
        b->setClickingTogglesState (false);
        b->setColour (juce::TextButton::buttonOnColourId, colours::close.withAlpha (0.35f));
        addAndMakeVisible (*b);
    }
    page1.onClick = [this] { setPage (0); };
    page2.onClick = [this] { setPage (1); };
    page3.onClick = [this] { setPage (2); };
    page3.setTooltip ("Tune of this channel (+/-12 semitones)");
    page4.onClick = [this] { setPage (3); };
    page5.onClick = [this] { setPage (4); };
    page5.setTooltip ("ADSR envelope of this channel's samples");
    page4.setTooltip ("Other samples for this channel: any file per velocity layer and round robin");
    addChildComponent (samplesPage);

    for (auto* b : { &eqOn, &compOn, &satOn, &trOn, &limOn, &envOn })
    {
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonOnColourId, colours::close.withAlpha (0.85f));
        b->setTooltip ("Turn on / bypass");
        addAndMakeVisible (*b);
    }

    addAndMakeVisible (curve);

    auto setupKnob = [this] (FxKnob& k, const char* name)
    {
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 16);
        k.slider.setColour (juce::Slider::rotarySliderFillColourId, colours::close);
        k.slider.setColour (juce::Slider::thumbColourId, colours::close);
        k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k.slider.onValueChange = [this] { curve.repaint(); };
        addAndMakeVisible (k.slider);

        k.caption.setText (name, juce::dontSendNotification);
        k.caption.setJustificationType (juce::Justification::centred);
        k.caption.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        k.caption.setColour (juce::Label::textColourId, colours::dim);
        addAndMakeVisible (k.caption);
    };

    for (size_t b = 0; b < bands.size(); ++b)
    {
        auto& band = bands[b];
        band.caption.setText ("BAND " + juce::String ((int) b + 1), juce::dontSendNotification);
        band.caption.setJustificationType (juce::Justification::centred);
        band.caption.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        band.caption.setColour (juce::Label::textColourId, colours::close);
        addAndMakeVisible (band.caption);

        for (int t = 0; t < sad::NumBandTypes; ++t)
            band.type.addItem (sad::bandTypeName (t), t + 1);
        band.type.onChange = [this] { curve.repaint(); };
        addAndMakeVisible (band.type);

        setupKnob (band.freq, "FREQ");
        setupKnob (band.gain, "GAIN");
        GcoLookAndFeel::makeBipolar (band.gain.slider);
        setupKnob (band.q, "Q");
        for (auto* k : { &band.freq, &band.gain, &band.q })
            k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 62, 16);
    }

    const char* compNames[] = { "THRESHOLD", "RATIO", "ATTACK", "RELEASE", "MAKEUP" };
    for (size_t i = 0; i < compKnobs.size(); ++i) setupKnob (compKnobs[i], compNames[i]);
    for (int t = 0; t < sad::NumCompTypes; ++t)
        compType.addItem (sad::compTypeName (t), t + 1);
    compType.setTooltip ("Compressor type");
    addAndMakeVisible (compType);

    for (int t = 0; t < sad::NumSatTypes; ++t)
        satType.addItem (sad::satTypeName (t), t + 1);
    satType.setTooltip ("Drive type");
    addAndMakeVisible (satType);
    const char* satNames[] = { "DRIVE", "MIX", "OUTPUT" };
    for (size_t i = 0; i < satKnobs.size(); ++i) setupKnob (satKnobs[i], satNames[i]);
    const char* trNames[] = { "ATTACK", "SUSTAIN" };
    for (size_t i = 0; i < trKnobs.size(); ++i)
    {
        setupKnob (trKnobs[i], trNames[i]);
        GcoLookAndFeel::makeBipolar (trKnobs[i].slider);
    }
    const char* limNames[] = { "GAIN", "CEILING", "RELEASE" };
    for (size_t i = 0; i < limKnobs.size(); ++i) setupKnob (limKnobs[i], limNames[i]);

    envOn.onClick = [this] { envView.repaint(); };
    for (auto* b : { &linkMics, &linkRooms })
    {
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonOnColourId, colours::close.withAlpha (0.45f));
        addChildComponent (*b);
    }
    linkMics.setTooltip ("The mics of this drum share one envelope: the first mic's (Kick In / Snare Top)");
    linkRooms.setTooltip ("This drum's hits on the OH and rooms also get its envelope (to cut their tails too)");
    linkMics.onClick = [this] { attachEnvelope(); envView.repaint(); };
    sendNote.setFont (juce::FontOptions (12.0f));
    sendNote.setColour (juce::Label::textColourId, colours::dim);
    addChildComponent (sendNote);
    envLinkNote.setFont (juce::FontOptions (11.0f));
    envLinkNote.setColour (juce::Label::textColourId, colours::close);
    addChildComponent (envLinkNote);
    addAndMakeVisible (envView);
    const char* envNames[] = { "ATTACK", "DECAY", "SUSTAIN", "RELEASE" };
    for (size_t i = 0; i < envKnobs.size(); ++i)
    {
        setupKnob (envKnobs[i], envNames[i]);
        envKnobs[i].slider.onValueChange = [this] { envView.repaint(); };
    }

    eqOn.onClick = [this] { curve.repaint(); };
    setChannel (0);
}

void FxPanel::attachEnvelope()
{
    const bool isMic = channel >= 0 && channel < sad::NumChannels;
    const int src = isMic ? proc.envSourceChannel (channel) : -1;
    if (src == envSource)
        return;
    envSource = src;

    envOnAtt.reset();
    for (auto& k : envKnobs) k.attachment.reset();
    if (src < 0)
        return;
    auto& state = proc.apvts;
    const juce::String id = sad::channelId (src);
    envOnAtt = std::make_unique<APVTS::ButtonAttachment> (state, id + "_env_on", envOn);
    const char* envIds[] = { "_env_a", "_env_d", "_env_s", "_env_r" };
    for (size_t i = 0; i < envKnobs.size(); ++i)
    {
        const juce::String pid = id + envIds[i];
        envKnobs[i].attachment = std::make_unique<APVTS::SliderAttachment> (state, pid, envKnobs[i].slider);
        if (auto* param = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (pid)))
            envKnobs[i].slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    }
    envView.setChannel (src);
    envLinkNote.setText (src != channel ? "Linked: " + juce::String (sad::channelName (src)) + "'s envelope" : juce::String(),
                         juce::dontSendNotification);
}

void FxPanel::setTarget (int c, int mode)
{
    const int current = editMode ? editModeId : sendMode ? sendModeId : fxMode;
    if (mode != current || channel < 0)
    {
        editMode = mode == editModeId;
        sendMode = mode == sendModeId;
        page = editMode ? 3 : sendMode ? 5 : 0;   // Edit and Send: one window each; FX opens on EQ / COMP
    }
    setChannel (c);
    updateTitle();
    updateVisibility();
    resized();
    repaint();
}

void FxPanel::updateTitle()
{
    title.setText (title.getName() + (editMode ? "  -  Edit" : sendMode ? "  -  Send" : ""), juce::dontSendNotification);
}

void FxPanel::setPage (int p)
{
    page = p;
    updateVisibility();
    resized();
    repaint();
}

void FxPanel::updateVisibility()
{
    const bool p1 = page == 0, p2 = page == 1, p3 = page == 2, p4 = page == 3;
    page1.setToggleState (p1, juce::dontSendNotification);
    page2.setToggleState (p2, juce::dontSendNotification);
    page3.setToggleState (p3, juce::dontSendNotification);
    page4.setToggleState (p4, juce::dontSendNotification);
    page5.setToggleState (page == 4, juce::dontSendNotification);
    juce::ignoreUnused (p3);
    page1.setVisible (! editMode && ! sendMode);
    page2.setVisible (! editMode && ! sendMode);
    for (auto* k : sendKnobs) { k->slider.setVisible (sendMode); k->caption.setVisible (sendMode); }
    sendNote.setVisible (sendMode);
    for (auto* b : { &page3, &page4, &page5 })
        b->setVisible (false);   // Edit is one window: samples, pitch and envelope together
    const bool edit = editMode && p4;
    samplesPage.setVisible (edit);
    for (auto* k : pitchKnobs) { k->slider.setVisible (edit); k->caption.setVisible (edit); }

    for (juce::Component* c : std::initializer_list<juce::Component*> { &eqOn, &compOn, &curve, &compType })
        c->setVisible (p1);
    for (auto& band : bands)
        for (juce::Component* c : std::initializer_list<juce::Component*> { &band.caption, &band.type, &band.freq.slider, &band.freq.caption,
                                                                             &band.gain.slider, &band.gain.caption, &band.q.slider, &band.q.caption })
            c->setVisible (p1);
    for (auto& k : compKnobs) { k.slider.setVisible (p1); k.caption.setVisible (p1); }

    for (juce::Component* c : std::initializer_list<juce::Component*> { &satOn, &satType, &trOn })
        c->setVisible (p2);
    for (auto& k : satKnobs) { k.slider.setVisible (p2); k.caption.setVisible (p2); }
    for (auto& k : trKnobs)  { k.slider.setVisible (p2); k.caption.setVisible (p2); }

    limOn.setVisible (p2 && isMasterTarget);
    for (auto& k : limKnobs) { k.slider.setVisible (p2 && isMasterTarget); k.caption.setVisible (p2 && isMasterTarget); }

    const bool p5 = edit && hasEnv;
    const int master = GCODrumsProcessor::linkGroupMaster (channel);
    linkMics.setVisible (p5 && master >= 0 && GCODrumsProcessor::micsLinkId (master).isNotEmpty());
    linkRooms.setVisible (p5 && master >= 0);
    envLinkNote.setVisible (p5);
    envOn.setVisible (p5);
    envView.setVisible (p5);
    for (auto& k : envKnobs) { k.slider.setVisible (p5); k.caption.setVisible (p5); }
}

void FxPanel::setChannel (int c)
{
    if (c == channel)
        return;
    channel = c;

    const bool isMaster = (c == GCODrumsProcessor::masterFxIndex);
    const bool isBus = (c > GCODrumsProcessor::masterFxIndex);
    const int bus = c - GCODrumsProcessor::masterFxIndex - 1;
    const juce::String id   = isMaster ? juce::String ("master") : isBus ? juce::String (sad::groupBusId (bus))   : juce::String (sad::channelId (c));
    const juce::String name = isMaster ? juce::String ("Master") : isBus ? juce::String (sad::groupBusName (bus)) : juce::String (sad::channelName (c));
    hasEnv = ! isMaster && ! isBus;   // the envelope shapes samples, so only mic channels have it
    isMasterTarget = isMaster;
    title.setName (name);
    updateTitle();
    page2.setButtonText (isMaster ? "DRIVE / TRANSIENT / LIMITER" : "DRIVE / TRANSIENT");
    if ((! hasEnv && editMode) || (sendMode && ! (c >= 0 && c < sad::numCloseChannels)))
    {
        editMode = sendMode = false;   // buses and the master have no Edit; only close mics have Send
        page = 0;
    }
    if (hasEnv)
        samplesPage.setChannel (c);

    auto& state = proc.apvts;
    auto attachSlider = [&] (FxKnob& k, const juce::String& pid)
    {
        k.attachment.reset();
        k.attachment = std::make_unique<APVTS::SliderAttachment> (state, pid, k.slider);
        if (auto* param = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (pid)))
            k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    };
    auto attachButton = [&] (std::unique_ptr<APVTS::ButtonAttachment>& att, juce::Button& b, const juce::String& pid)
    {
        att.reset();
        att = std::make_unique<APVTS::ButtonAttachment> (state, pid, b);
    };
    auto attachCombo = [&] (std::unique_ptr<APVTS::ComboBoxAttachment>& att, juce::ComboBox& box, const juce::String& pid)
    {
        att.reset();
        att = std::make_unique<APVTS::ComboBoxAttachment> (state, pid, box);
    };

    attachButton (eqOnAtt, eqOn, id + "_eq_on");
    attachButton (compOnAtt, compOn, id + "_comp_on");
    attachCombo (compTypeAtt, compType, id + "_comp_type");
    for (size_t b = 0; b < bands.size(); ++b)
    {
        auto& band = bands[b];
        const juce::String bid = id + "_b" + juce::String ((int) b + 1);
        attachCombo (band.typeAtt, band.type, bid + "_type");
        attachSlider (band.freq, bid + "_freq");
        attachSlider (band.gain, bid + "_gain");
        attachSlider (band.q, bid + "_q");
    }
    const char* compIds[] = { "_thr", "_ratio", "_att", "_rel", "_makeup" };
    for (size_t i = 0; i < compKnobs.size(); ++i) attachSlider (compKnobs[i], id + compIds[i]);

    attachButton (satOnAtt, satOn, id + "_sat_on");
    attachCombo (satTypeAtt, satType, id + "_sat_type");
    const char* satIds[] = { "_sat_drive", "_sat_mix", "_sat_out" };
    for (size_t i = 0; i < satKnobs.size(); ++i) attachSlider (satKnobs[i], id + satIds[i]);
    attachButton (trOnAtt, trOn, id + "_tr_on");
    attachSlider (trKnobs[0], id + "_tr_att");
    attachSlider (trKnobs[1], id + "_tr_sus");

    limOnAtt.reset();
    for (auto& k : limKnobs) k.attachment.reset();
    if (isMaster)
    {
        attachButton (limOnAtt, limOn, "master_lim_on");
        attachSlider (limKnobs[0], "master_lim_gain");
        attachSlider (limKnobs[1], "master_lim_ceil");
        attachSlider (limKnobs[2], "master_lim_rel");
    }

    envSource = -1;
    linkMicsAtt.reset();
    linkRoomsAtt.reset();
    if (hasEnv)
    {
        const int m = GCODrumsProcessor::linkGroupMaster (c);
        if (m >= 0)
        {
            if (GCODrumsProcessor::micsLinkId (m).isNotEmpty())
            {
                linkMics.setButtonText (m == sad::KickIn ? "LINK KICK MICS" : "LINK SNARE MICS");
                attachButton (linkMicsAtt, linkMics, GCODrumsProcessor::micsLinkId (m));
            }
            attachButton (linkRoomsAtt, linkRooms, GCODrumsProcessor::roomsLinkId (m));
        }
    }
    attachEnvelope();

    // PITCH page: the tune of this channel
    pitchKnobs.clear();
    if (! isMaster && ! isBus)
    {
        auto* k = pitchKnobs.add (new FxKnob());
        k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 16);
        k->slider.setColour (juce::Slider::rotarySliderFillColourId, colours::close);
        k->slider.setColour (juce::Slider::thumbColourId, colours::close);
        k->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        GcoLookAndFeel::makeBipolar (k->slider);
        addChildComponent (k->slider);
        k->caption.setText ("TUNE", juce::dontSendNotification);
        k->caption.setJustificationType (juce::Justification::centred);
        k->caption.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        k->caption.setColour (juce::Label::textColourId, colours::dim);
        addChildComponent (k->caption);
        attachSlider (*k, GCODrumsProcessor::channelTuneId (c));
    }

    // SEND: this drum's level on each OH / room mic (kick and snare: one set for all their mics)
    sendKnobs.clear();
    if (c >= 0 && c < sad::numCloseChannels)
    {
        const int m = GCODrumsProcessor::linkGroupMaster (c);
        for (int s = sad::numCloseChannels; s < sad::NumChannels; ++s)
        {
            auto* k = sendKnobs.add (new FxKnob());
            k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 16);
            k->slider.setColour (juce::Slider::rotarySliderFillColourId, colours::close);
            k->slider.setColour (juce::Slider::thumbColourId, colours::close);
            k->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            addChildComponent (k->slider);
            k->caption.setText (juce::String (sad::channelName (s)).toUpperCase(), juce::dontSendNotification);
            k->caption.setJustificationType (juce::Justification::centred);
            k->caption.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            k->caption.setColour (juce::Label::textColourId, colours::dim);
            addChildComponent (k->caption);
            attachSlider (*k, GCODrumsProcessor::sendId (m, s));
        }
        juce::String note = "How loud this drum plays on the overheads and rooms (double-click: 0 dB).";
        if (m == sad::KickIn)   note << " Shared by all the kick mics.";
        if (m == sad::SnareTop) note << " Shared by all the snare mics (snare, side stick and rimshot).";
        sendNote.setText (note, juce::dontSendNotification);
    }

    curve.setTarget (c, id);
    if (isVisible())
        proc.setAnalyzerTarget (c);
    grBar = grHold = limGrBar = limGrHold = 0.0f;
    grHoldFrames = limGrHoldFrames = 0;
    proc.takeGainReduction (c);

    updateVisibility();
    resized();
    repaint();
    startTimerHz (30);
}

FxPanel::~FxPanel()
{
    proc.setAnalyzerTarget (-1);
}

void FxPanel::visibilityChanged()
{
    proc.setAnalyzerTarget (isVisible() ? channel : -1);
}

static void heldMeter (float in, float& bar, float& hold, int& frames)
{
    // Bar: jumps up, falls slowly (~8 dB/s). Number: the last peak, held for a second.
    bar = in > bar ? in : juce::jmax (0.0f, bar - 0.27f);
    if (in >= hold || --frames <= 0)
        if (in > 0.05f || frames <= -30)
        {
            hold = in;
            frames = 30;
        }
}

void FxPanel::timerCallback()
{
    if (! isVisible() || channel < 0)
        return;

    if (editMode)
        attachEnvelope();   // the mic link may have changed (preset, automation)
    curve.updateAnalyzer();
    if (page == 0)
        curve.repaint();

    for (auto& band : bands)
    {
        const bool usesGain = sad::bandUsesGain (band.type.getSelectedId() - 1);
        if (band.gain.slider.isEnabled() != usesGain)
        {
            band.gain.slider.setEnabled (usesGain);
            band.gain.slider.setAlpha (usesGain ? 1.0f : 0.35f);
            band.gain.caption.setAlpha (usesGain ? 1.0f : 0.35f);
        }
    }

    // Knobs that the selected compressor type does not use are dimmed.
    const int type = juce::jmax (0, compType.getSelectedId() - 1);
    const bool uses[] = { true, sad::compTypeUsesRatio (type), sad::compTypeUsesAttack (type), sad::compTypeUsesRelease (type), true };
    for (size_t i = 0; i < compKnobs.size(); ++i)
        if (compKnobs[i].slider.isEnabled() != uses[i])
        {
            compKnobs[i].slider.setEnabled (uses[i]);
            compKnobs[i].slider.setAlpha (uses[i] ? 1.0f : 0.35f);
            compKnobs[i].caption.setAlpha (uses[i] ? 1.0f : 0.35f);
        }

    heldMeter (proc.takeGainReduction (channel), grBar, grHold, grHoldFrames);
    if (isMasterTarget)
        heldMeter (proc.takeLimiterGr(), limGrBar, limGrHold, limGrHoldFrames);

    if (page == 0)
        repaint (grArea.expanded (20, 20));   // includes the value above and the label below
    else if (isMasterTarget)
        repaint (limGrArea.expanded (20, 20));
}

static void drawGrMeter (juce::Graphics& g, juce::Rectangle<int> area, float bar, float hold)
{
    auto m = area.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (m, 2.0f);
    g.setColour (juce::Colour (0xffe0453a).withAlpha (0.9f));
    g.fillRect (m.withHeight (m.getHeight() * juce::jlimit (0.0f, 1.0f, bar / 24.0f)).reduced (1.0f, 0.0f));
    g.setColour (colours::dim);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText ("GR", m.withY (m.getBottom() + 2.0f).withHeight (12.0f).expanded (8.0f, 0.0f), juce::Justification::centred);
    if (hold > 0.05f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.fillRect (m.getX() + 1.0f, m.getY() + m.getHeight() * juce::jlimit (0.0f, 1.0f, hold / 24.0f) - 1.0f, m.getWidth() - 2.0f, 2.0f);
    }
    g.setColour (hold > 0.05f ? juce::Colour (0xffe0453a).brighter (0.3f) : colours::dim);
    g.drawText ((hold > 0.05f ? "-" : "") + juce::String (hold, 1), m.withY (m.getY() - 14.0f).withHeight (12.0f).expanded (16.0f, 0.0f), juce::Justification::centred);
}

void FxPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xf0121417));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (colours::close.withAlpha (0.6f));
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.2f);

    g.setColour (colours::panelEdge);
    if (page == 3)
    {
        // Edit: samples | pitch | envelope
        g.fillRect (pitchArea.getX() - 14, pitchArea.getY(), 1, pitchArea.getHeight());
        g.fillRect (envArea.getX() - 14, envArea.getY(), 1, envArea.getHeight());
        g.setColour (colours::dim);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText ("PITCH", pitchArea.withHeight (26), juce::Justification::centred);
    }
    else if (page == 0)
    {
        g.fillRect (compArea.getX() - 14, compArea.getY(), 1, compArea.getHeight());
        drawGrMeter (g, grArea, grBar, grHold);
    }
    else if (page != 5)
    {
        g.fillRect (trArea.getX() - 14, trArea.getY(), 1, trArea.getHeight());
        if (! limArea.isEmpty())
            g.fillRect (limArea.getX() - 14, limArea.getY(), 1, limArea.getHeight());
        if (isMasterTarget)
            drawGrMeter (g, limGrArea, limGrBar, limGrHold);
    }
}

void FxPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    auto top = r.removeFromTop (28);
    closeButton.setBounds (top.removeFromRight (70).reduced (0, 2));
    top.removeFromRight (16);
    if (! editMode)
    {
        page2.setBounds (top.removeFromRight (230).reduced (0, 2));
        top.removeFromRight (6);
        page1.setBounds (top.removeFromRight (120).reduced (0, 2));
    }
    title.setBounds (top);
    r.removeFromTop (6);

    const int knobW = 84, rowH = (r.getHeight() - 28) / 2;
    auto placeKnob = [&] (FxKnob& k, juce::Rectangle<int> cell)
    {
        k.caption.setBounds (cell.removeFromTop (14));
        k.slider.setBounds (cell);
    };
    auto row = [&] (juce::Rectangle<int> col, int n) { return col.withHeight (rowH).withY (col.getY() + n * rowH).reduced (4, 2); };

    const int total = r.getWidth();
    if (page == 5)
    {
        // Send: a row of knobs, one per OH / room mic
        auto knobRow = r.withHeight (juce::jmin (r.getHeight(), 110));
        for (auto* k : sendKnobs)
        {
            placeKnob (*k, knobRow.removeFromLeft (100).withSizeKeepingCentre (84, 100));
            knobRow.removeFromLeft (10);
        }
        sendNote.setBounds (r.getX(), r.getY() + 120, r.getWidth(), 20);
    }
    if (page == 3)
    {
        // Edit, one window: samples on the left, then pitch, then the envelope (all compact)
        samplesPage.setBounds (r.removeFromLeft (juce::jmin (860, juce::roundToInt (total * 0.58f))));
        r.removeFromLeft (28);
        pitchArea = r.removeFromLeft (90);
        r.removeFromLeft (28);
        envArea = r.withWidth (juce::jmin (r.getWidth(), 420));

        auto pitch = pitchArea.withTrimmedTop (30);
        for (auto* k : pitchKnobs)
            placeKnob (*k, pitch.removeFromTop (100).withSizeKeepingCentre (80, 100));

        auto env = envArea;
        auto envHeader = env.removeFromTop (26);
        envOn.setBounds (envHeader.removeFromLeft (100).reduced (0, 2));
        envHeader.removeFromLeft (8);
        if (linkMics.isVisible())
        {
            linkMics.setBounds (envHeader.removeFromLeft (128).reduced (0, 2));
            envHeader.removeFromLeft (6);
        }
        if (linkRooms.isVisible())
            linkRooms.setBounds (envHeader.removeFromLeft (136).reduced (0, 2));
        envLinkNote.setBounds (envArea.getX(), envArea.getBottom() - 18, envArea.getWidth(), 18);
        env.removeFromTop (4);
        envView.setBounds (env.removeFromTop (50));
        env.removeFromTop (6);
        const int ew = env.getWidth() / 4;
        for (int i = 0; i < 4; ++i)
            placeKnob (envKnobs[(size_t) i], juce::Rectangle<int> (env.getX() + i * ew, env.getY(), ew, 100)
                                                 .withSizeKeepingCentre (juce::jmin (ew - 4, 80), 100));
    }
    else if (page == 2)
    {
        pitchArea = r;
        auto area = r.withTrimmedTop (28);
        const int n = juce::jmax (1, pitchKnobs.size());
        const int w = juce::jmin (130, area.getWidth() / n);
        auto pitchRow = area.withSizeKeepingCentre (w * n, juce::jmin (area.getHeight(), 130));
        for (auto* k : pitchKnobs)
            placeKnob (*k, pitchRow.removeFromLeft (w).reduced (8, 0));
    }
    else if (page == 0)
    {
        eqArea = r.removeFromLeft (juce::roundToInt (total * 0.64f));
        r.removeFromLeft (28);
        compArea = r;

        // EQ: toggle + curve on the left, then one column per band (type, freq, gain + q)
        auto eq = eqArea;
        auto eqHeader = eq.removeFromTop (28);
        eqOn.setBounds (eqHeader.removeFromLeft (70).reduced (0, 3));
        curve.setBounds (eq.removeFromLeft (juce::jmin (340, eq.getWidth() * 2 / 5)).reduced (0, 4));
        eq.removeFromLeft (12);

        const int bandW = eq.getWidth() / sad::numEqBands;
        for (int b = 0; b < sad::numEqBands; ++b)
        {
            auto col = juce::Rectangle<int> (eq.getX() + b * bandW, eq.getY(), bandW, eq.getHeight()).reduced (4, 0);
            auto& band = bands[(size_t) b];
            band.caption.setBounds (col.removeFromTop (14));
            band.type.setBounds (col.removeFromTop (22));
            col.removeFromTop (4);
            const int knobH = col.getHeight() / 2;
            placeKnob (band.freq, col.removeFromTop (knobH).withSizeKeepingCentre (juce::jmin (90, col.getWidth()), knobH));
            placeKnob (band.gain, col.removeFromLeft (col.getWidth() / 2));
            placeKnob (band.q, col);
        }

        // Compressor: toggle + type, knobs (THR RATIO MAKEUP / ATTACK RELEASE), GR meter on the right
        auto comp = compArea;
        auto compHeader = comp.removeFromTop (28);
        compOn.setBounds (compHeader.removeFromLeft (80).reduced (0, 3));
        compHeader.removeFromLeft (8);
        compType.setBounds (compHeader.removeFromLeft (130).reduced (0, 3));
        grArea = comp.removeFromRight (16).withTrimmedTop (18).withTrimmedBottom (18);
        comp.removeFromRight (14);
        const int cw = juce::jmin (knobW + 16, comp.getWidth() / 3);
        auto ccol = [&] (int i) { return juce::Rectangle<int> (comp.getX() + i * cw, comp.getY(), cw, comp.getHeight()); };
        placeKnob (compKnobs[0], row (ccol (0), 0));   // threshold
        placeKnob (compKnobs[1], row (ccol (1), 0));   // ratio
        placeKnob (compKnobs[4], row (ccol (2), 0));   // makeup
        placeKnob (compKnobs[2], row (ccol (0), 1));   // attack
        placeKnob (compKnobs[3], row (ccol (1), 1));   // release
    }
    else
    {
        const bool third = isMasterTarget;
        satArea = r.removeFromLeft (juce::roundToInt (total * (third ? 0.36f : 0.55f)));
        r.removeFromLeft (28);
        trArea = r.removeFromLeft (juce::roundToInt (total * (third ? 0.24f : 0.40f)));
        r.removeFromLeft (28);
        limArea = isMasterTarget ? r : juce::Rectangle<int>();

        // Drive: toggle + type, then DRIVE MIX OUTPUT
        auto sat = satArea;
        auto satHeader = sat.removeFromTop (28);
        satOn.setBounds (satHeader.removeFromLeft (80).reduced (0, 3));
        satHeader.removeFromLeft (8);
        satType.setBounds (satHeader.removeFromLeft (140).reduced (0, 3));
        const int sw = sat.getWidth() / 3;
        for (int i = 0; i < 3; ++i)
            placeKnob (satKnobs[(size_t) i], juce::Rectangle<int> (sat.getX() + i * sw, sat.getY(), sw, sat.getHeight())
                                                 .withSizeKeepingCentre (juce::jmin (sw - 4, 100), juce::jmin (sat.getHeight(), 120)));

        // Transient: toggle, ATTACK SUSTAIN
        auto tr = trArea;
        auto trHeader = tr.removeFromTop (28);
        trOn.setBounds (trHeader.removeFromLeft (110).reduced (0, 3));
        const int tw = tr.getWidth() / 2;
        for (int i = 0; i < 2; ++i)
            placeKnob (trKnobs[(size_t) i], juce::Rectangle<int> (tr.getX() + i * tw, tr.getY(), tw, tr.getHeight())
                                                .withSizeKeepingCentre (juce::jmin (tw - 4, 100), juce::jmin (tr.getHeight(), 120)));

        if (isMasterTarget)
        {
            auto lim = limArea;
            auto limHeader = lim.removeFromTop (28);
            limOn.setBounds (limHeader.removeFromLeft (100).reduced (0, 3));
            limGrArea = lim.removeFromRight (16).withTrimmedTop (18).withTrimmedBottom (18);
            lim.removeFromRight (14);
            const int lw = lim.getWidth() / 3;
            for (int i = 0; i < 3; ++i)
                placeKnob (limKnobs[(size_t) i], juce::Rectangle<int> (lim.getX() + i * lw, lim.getY(), lw, lim.getHeight())
                                                     .withSizeKeepingCentre (juce::jmin (lw - 4, 100), juce::jmin (lim.getHeight(), 120)));
        }
    }
}

//==============================================================================
SamplesPage::SamplesPage (GCODrumsProcessor& p) : proc (p)
{
    body.setTooltip ("Drum whose samples this channel plays");
    body.onChange = [this] { copySource = -1; refresh(); };
    addAndMakeVisible (body);

    resetAll.setTooltip ("Put the plugin's own samples back in every slot of this channel");
    resetAll.onClick = [this]
    {
        if (channel >= 0)
            proc.clearCellSamples (channel, -1);
    };
    addAndMakeVisible (resetAll);

    clearAll.setTooltip ("Empty every slot of this channel (all its drums): nothing plays until you load samples");
    clearAll.onClick = [this]
    {
        if (channel < 0)
            return;
        std::vector<sad::SampleOverride> list;
        for (const int art : drums)
        {
            const auto g = proc.getLibraryGrid (art);
            for (int l = 0; l < (int) g.size(); ++l)
                for (int rr = 0; rr < juce::jmin (numColumns, g[(size_t) l]); ++rr)
                    list.push_back ({ art, channel, l, rr, {}, true });
        }
        proc.setCellSamples (list);
    };
    addAndMakeVisible (clearAll);
}

SamplesPage::~SamplesPage()
{
    stopTimer();
}

void SamplesPage::setChannel (int c)
{
    const int previousDrum = currentDrum();
    channel = c;
    drums.clear();
    body.clear (juce::dontSendNotification);
    for (int a = 0; a < sad::NumArticulations; ++a)
        if (sad::drumUsesChannel (a, c))
        {
            drums.push_back (a);
            body.addItem (juce::String (sad::articulationName (a)), (int) drums.size());
        }
    // keep the same drum when it is also on this channel
    int id = 1;
    for (size_t i = 0; i < drums.size(); ++i)
        if (drums[i] == previousDrum)
            id = (int) i + 1;
    body.setSelectedId (id, juce::dontSendNotification);
    selectedIndex = id - 1;
    copySource = -1;
    lastRevision = -1;
    refresh();
    startTimerHz (4);
}

int SamplesPage::currentDrum() const
{
    const int i = selectedIndex;
    return i >= 0 && i < (int) drums.size() ? drums[(size_t) i] : -1;
}

void SamplesPage::timerCallback()
{
    if (! isShowing())
        return;
    // sample loads and preset/session changes (they can replace the cells)
    const int rev = proc.getSamplesRevision();
    juce::String key;
    for (const auto& o : proc.getSampleOverrides())
        if (o.channel == channel)
            key << o.articulation << ':' << o.layer << ':' << o.roundRobin << '=' << o.file.getFullPathName() << ';';
    if (rev != lastRevision || key != lastKey)
    {
        lastRevision = rev;
        lastKey = key;
        refresh();
    }
}

void SamplesPage::refresh()
{
    const int selected = body.getSelectedId();
    if (selected > 0)
        selectedIndex = selected - 1;
    const int art = selectedIndex >= 0 && selectedIndex < (int) drums.size() ? drums[(size_t) selectedIndex] : -1;
    grid = art >= 0 ? proc.getLibraryGrid (art) : std::vector<int>();

    // drums with replaced samples get a dot in the selector
    for (size_t i = 0; i < drums.size(); ++i)
    {
        bool any = false;
        for (const auto& o : proc.getSampleOverrides())
            any = any || (o.channel == channel && o.articulation == drums[i]);
        body.changeItemText ((int) i + 1, juce::String (sad::articulationName (drums[i])) + (any ? juce::String::fromUTF8 ("  \xe2\x97\x8f") : juce::String()));
    }
    // a ComboBox reports its selection only while the shown text matches the item's text
    body.setSelectedId (selectedIndex + 1, juce::dontSendNotification);

    layoutCells();
    repaint();
}

void SamplesPage::layoutCells()
{
    cells.clear();
    const int art = currentDrum();
    const int numLayers = (int) grid.size();
    if (art < 0 || numLayers == 0 || gridArea.isEmpty())
        return;

    const int labelW = 84;
    const int rowH = juce::jmin (26, gridArea.getHeight() / numLayers);
    const int colW = (gridArea.getWidth() - labelW) / numColumns;
    for (int l = 0; l < numLayers; ++l)
        for (int rr = 0; rr < numColumns; ++rr)
        {
            Cell cell;
            cell.layer = l;
            cell.rr = rr;
            cell.available = rr < grid[(size_t) l];   // only where the library has that hit (its other mics)
            cell.area = juce::Rectangle<int> (gridArea.getX() + labelW + rr * colW, gridArea.getY() + l * rowH, colW, rowH).reduced (3, 2);
            cell.file = cell.available ? proc.getCellSample (channel, art, l, rr) : juce::File();
            cell.empty = cell.available && proc.isCellEmpty (channel, art, l, rr);
            cell.clearArea = ! cell.empty ? cell.area.withLeft (cell.area.getRight() - cell.area.getHeight()).reduced (4)
                                            : juce::Rectangle<int>();
            cells.push_back (cell);
        }
}

int SamplesPage::cellAt (juce::Point<int> p) const
{
    for (size_t i = 0; i < cells.size(); ++i)
        if (cells[i].available && cells[i].area.contains (p))
            return (int) i;
    return -1;
}

bool SamplesPage::isAudioFile (const juce::String& path)
{
    return juce::File (path).hasFileExtension ("wav;aif;aiff;flac");
}

void SamplesPage::paint (juce::Graphics& g)
{
    const int art = currentDrum();
    g.setFont (juce::FontOptions (12.0f));
    g.setColour (colours::dim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawFittedText ("Click: choose a file (or drop files).  X or right-click: empty.  Reset all: the plugin's samples.  "
                      "Cmd/Ctrl-click a slot, then another (or Cmd/Ctrl-drag): copy.",
                      helpArea, juce::Justification::centredLeft, 2);

    if (art < 0)
        return;
    if (grid.empty())
    {
        g.drawText ("Load the samples folder first: the grid shows the velocity layers and round robins of the library.",
                    gridArea.withHeight (30), juce::Justification::centredLeft);
        return;
    }

    // column titles
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    for (int rr = 0; rr < numColumns && rr < (int) cells.size(); ++rr)
        g.drawText ("RR" + juce::String (rr + 1), cells[(size_t) rr].area.withY (headerArea.getY()).withHeight (headerArea.getHeight()),
                    juce::Justification::centred);
    g.drawText ("VEL", headerArea.withWidth (80), juce::Justification::centredLeft);

    const int numLayers = (int) grid.size();
    for (const auto& cell : cells)
    {
        if (cell.rr == 0)
        {
            const int lo = cell.layer == 0 ? 1 : sad::layerUpperLimit (cell.layer - 1, numLayers) + 1;
            const int hi = sad::layerUpperLimit (cell.layer, numLayers);
            auto label = juce::Rectangle<int> (gridArea.getX(), cell.area.getY(), 82, cell.area.getHeight());
            g.setColour (colours::close);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText ("V" + juce::String (cell.layer + 1), label.removeFromLeft (28), juce::Justification::centredLeft);
            g.setColour (colours::dim);
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (juce::String (lo) + "-" + juce::String (hi), label, juce::Justification::centredLeft);
        }

        const int index = (int) (&cell - cells.data());
        auto r = cell.area.toFloat();
        const bool replaced = cell.changed();
        if (! cell.available)
        {
            g.setColour (juce::Colours::black.withAlpha (0.25f));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (colours::dim.withAlpha (0.4f));
            g.setFont (juce::FontOptions (11.0f));
            g.drawText ("-", cell.area, juce::Justification::centred);
            continue;
        }

        const bool hot = index == hover || index == dropTarget || index == copySource;
        g.setColour (replaced ? colours::close.withAlpha (hot ? 0.35f : 0.22f) : juce::Colour (hot ? 0xff30353c : 0xff22262b));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (index == dropTarget || index == copySource ? colours::close : replaced ? colours::close.withAlpha (0.7f) : colours::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, index == dropTarget || index == copySource ? 2.0f : 1.0f);
        if (index == copySource)
        {
            g.setColour (colours::close);
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.drawText ("COPY", cell.area.reduced (6, 0), juce::Justification::centredRight);
        }

        auto textArea = cell.area.reduced (8, 0);
        if (! cell.clearArea.isEmpty())
        {
            // X: empty the slot
            textArea.setRight (cell.clearArea.getX() - 4);
            auto x = cell.clearArea.toFloat();
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillRoundedRectangle (x, 3.0f);
            g.setColour (replaced ? colours::text : colours::dim);
            const auto c = x.reduced (x.getWidth() * 0.28f);
            g.drawLine (c.getX(), c.getY(), c.getRight(), c.getBottom(), 1.6f);
            g.drawLine (c.getRight(), c.getY(), c.getX(), c.getBottom(), 1.6f);
        }
        if (replaced)
        {
            g.setFont (juce::FontOptions (11.5f));
            if (cell.empty)
            {
                g.setColour (colours::dim);
                g.drawText ("Empty", textArea, juce::Justification::centredLeft, true);
            }
            else
            {
                const bool missing = ! cell.file.existsAsFile();
                g.setColour (missing ? juce::Colour (0xffe0453a) : colours::text);
                g.drawText ((missing ? "missing: " : "") + cell.file.getFileName(), textArea, juce::Justification::centredLeft, true);
            }
        }
        else
        {
            g.setColour (colours::dim);
            g.setFont (juce::FontOptions (11.5f));
            g.drawText ("Original", textArea, juce::Justification::centredLeft);
        }
    }
}

void SamplesPage::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (28);
    body.setBounds (top.removeFromLeft (200).reduced (0, 2));
    top.removeFromLeft (10);
    clearAll.setBounds (top.removeFromLeft (90).reduced (0, 2));
    top.removeFromLeft (6);
    resetAll.setBounds (top.removeFromLeft (90).reduced (0, 2));
    helpArea = r.removeFromBottom (28);
    r.removeFromTop (6);
    headerArea = r.removeFromTop (16);
    r.removeFromTop (2);
    gridArea = r.withWidth (juce::jmin (r.getWidth(), 1100));
    layoutCells();
}

void SamplesPage::mouseMove (const juce::MouseEvent& e)
{
    const int i = cellAt (e.getPosition());
    if (i != hover)
    {
        hover = i;
        if (i < 0)
            setTooltip ({});
        else
        {
            const auto& cell = cells[(size_t) i];
            setTooltip (cell.empty ? juce::String ("Empty: nothing plays on this channel. Click or drop a file to load one.")
                        : cell.file != juce::File() ? cell.file.getFullPathName() + "\nX or right-click: empty"
                                                    : juce::String ("The plugin's sample. Click or drop a file to replace it. X or right-click: empty."));
        }
        repaint();
    }
}

void SamplesPage::mouseExit (const juce::MouseEvent&)
{
    hover = -1;
    repaint();
}

juce::File SamplesPage::fileOf (const Cell& cell) const
{
    if (cell.file != juce::File())
        return cell.file;
    return proc.getLibraryFile (channel, currentDrum(), cell.layer, cell.rr);
}

void SamplesPage::copyCell (int from, int to)
{
    const int art = currentDrum();
    if (from < 0 || to < 0 || from == to || art < 0)
        return;
    const auto& to_ = cells[(size_t) to];
    if (cells[(size_t) from].empty)
    {
        proc.setCellEmpty (channel, art, to_.layer, to_.rr);
        return;
    }
    const auto f = fileOf (cells[(size_t) from]);
    if (f.existsAsFile())
        proc.setCellSample (channel, art, to_.layer, to_.rr, f);
}

void SamplesPage::mouseDown (const juce::MouseEvent& e)
{
    const int i = cellAt (e.getPosition());
    const int art = currentDrum();
    copyDragging = false;
    if (i < 0 || art < 0)
    {
        if (copySource >= 0) { copySource = -1; repaint(); }
        return;
    }
    const auto cell = cells[(size_t) i];

    // right-click: clear (empty) the slot
    if (e.mods.isPopupMenu())
    {
        copySource = -1;
        if (! cell.empty)
            proc.setCellEmpty (channel, art, cell.layer, cell.rr);
        repaint();
        return;
    }

    // Cmd/Ctrl: copy from slot to slot (click one then another, or drag)
    if (e.mods.isCommandDown())
    {
        if (copySource >= 0 && copySource != i)
        {
            copyCell (copySource, i);
            copySource = -1;
        }
        else
        {
            copySource = i;
            copyDragging = true;
        }
        repaint();
        return;
    }
    copySource = -1;

    if (cell.clearArea.contains (e.getPosition()))
    {
        proc.setCellEmpty (channel, art, cell.layer, cell.rr);   // X: empty
        return;
    }

    const auto start = cell.file != juce::File() ? cell.file : proc.getSamplesFolder();
    chooser = std::make_unique<juce::FileChooser> ("Sample for " + juce::String (sad::channelName (channel)) + ", "
                                                       + sad::articulationName (art) + " V" + juce::String (cell.layer + 1)
                                                       + " RR" + juce::String (cell.rr + 1),
                                                   start, "*.wav;*.aif;*.aiff;*.flac");
    const int ch = channel;
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, ch, art, cell] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile() && ch == channel)
                proc.setCellSample (ch, art, cell.layer, cell.rr, f);
        });
}

void SamplesPage::mouseDrag (const juce::MouseEvent& e)
{
    if (! copyDragging || copySource < 0 || ! e.mouseWasDraggedSinceMouseDown())
        return;
    setMouseCursor (juce::MouseCursor::CopyingCursor);
    const int i = cellAt (e.getPosition());
    const int target = i != copySource ? i : -1;
    if (target != dropTarget)
    {
        dropTarget = target;
        repaint();
    }
}

void SamplesPage::mouseUp (const juce::MouseEvent& e)
{
    if (! copyDragging)
        return;
    copyDragging = false;
    setMouseCursor (juce::MouseCursor::NormalCursor);
    dropTarget = -1;
    const int i = cellAt (e.getPosition());
    if (e.mouseWasDraggedSinceMouseDown() && i >= 0 && i != copySource)
    {
        copyCell (copySource, i);   // Cmd-drag
        copySource = -1;
    }
    // otherwise the slot stays picked: Cmd-click another one to copy it there
    repaint();
}

bool SamplesPage::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (isAudioFile (f))
            return true;
    return false;
}

void SamplesPage::fileDragMove (const juce::StringArray&, int x, int y)
{
    const int i = cellAt ({ x, y });
    if (i != dropTarget)
    {
        dropTarget = i;
        repaint();
    }
}

void SamplesPage::fileDragExit (const juce::StringArray&)
{
    dropTarget = -1;
    repaint();
}

void SamplesPage::filesDropped (const juce::StringArray& files, int x, int y)
{
    dropTarget = -1;
    const int first = cellAt ({ x, y });
    const int art = currentDrum();
    if (first < 0 || art < 0)
    {
        repaint();
        return;
    }
    // several files fill the next cells (along the row, then the next rows)
    juce::StringArray audio;
    for (const auto& f : files)
        if (isAudioFile (f))
            audio.add (f);
    audio.sortNatural();
    std::vector<sad::SampleOverride> list;
    for (int i = first, n = 0; i < (int) cells.size() && n < audio.size(); ++i)
        if (cells[(size_t) i].available)
            list.push_back ({ art, channel, cells[(size_t) i].layer, cells[(size_t) i].rr, juce::File (audio[n++]) });
    proc.setCellSamples (list);
}

//==============================================================================
TriggerPanel::TriggerPanel (GCODrumsProcessor& p) : proc (p)
{
    auto& state = proc.apvts;
    juce::StringArray targets;
    for (int a : GCODrumsProcessor::triggerTargets())
        targets.add (juce::String (sad::slotName (a)));

    for (int t = 0; t < sad::numTriggerInputs; ++t)
    {
        auto* row = rows.add (new Row());
        const juce::String id = "trig" + juce::String (t + 1);

        row->on.setClickingTogglesState (true);
        row->on.setColour (juce::TextButton::buttonOnColourId, colours::close.withAlpha (0.85f));
        addAndMakeVisible (row->on);
        row->onAtt = std::make_unique<APVTS::ButtonAttachment> (state, id + "_on", row->on);

        row->name.setText ("IN " + juce::String (t + 1) + "  " + juce::String (sad::triggerInputName (t)).toUpperCase(), juce::dontSendNotification);
        row->name.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        row->name.setColour (juce::Label::textColourId, colours::text);
        addAndMakeVisible (row->name);

        row->target.addItemList (targets, 1);
        row->target.setTooltip ("Drum this input plays");
        addAndMakeVisible (row->target);
        row->targetAtt = std::make_unique<APVTS::ComboBoxAttachment> (state, id + "_target", row->target);

        row->threshold.setSliderStyle (juce::Slider::LinearHorizontal);
        row->threshold.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 18);
        row->threshold.setColour (juce::Slider::trackColourId, juce::Colours::transparentBlack);
        row->threshold.setColour (juce::Slider::backgroundColourId, juce::Colours::transparentBlack);
        row->threshold.setColour (juce::Slider::thumbColourId, colours::close);
        row->threshold.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        row->threshold.setTooltip ("Gate open: hits louder than this trigger the drum");
        addAndMakeVisible (row->threshold);
        row->thrAtt = std::make_unique<APVTS::SliderAttachment> (state, id + "_thr", row->threshold);

        auto knob = [this] (juce::Slider& s, const char* tip)
        {
            s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 18);
            s.setColour (juce::Slider::rotarySliderFillColourId, colours::close);
            s.setColour (juce::Slider::thumbColourId, colours::close);
            s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            s.setTooltip (tip);
            addAndMakeVisible (s);
        };
        knob (row->retrig, "Retrigger: minimum time between two hits");
        knob (row->dyn, "Dynamics: how many dB above the threshold reach full velocity");
        knob (row->close, "Gate close: the input must fall below this level before the next hit");
        knob (row->thru, "Thru: the input mixed into the main output, before the master (-inf = off)");
        row->retrigAtt = std::make_unique<APVTS::SliderAttachment> (state, id + "_retrig", row->retrig);
        row->dynAtt    = std::make_unique<APVTS::SliderAttachment> (state, id + "_dyn", row->dyn);
        row->closeAtt  = std::make_unique<APVTS::SliderAttachment> (state, id + "_close", row->close);
        row->thruAtt   = std::make_unique<APVTS::SliderAttachment> (state, id + "_thru", row->thru);
        row->thru.setDoubleClickReturnValue (true, -60.0);
        row->lastHits = proc.getTriggerHits (t);
    }
    startTimerHz (30);
}

TriggerPanel::~TriggerPanel()
{
    stopTimer();
}

void TriggerPanel::timerCallback()
{
    if (! isShowing())
        return;
    for (int t = 0; t < rows.size(); ++t)
    {
        auto* row = rows[t];
        const float db = juce::Decibels::gainToDecibels (proc.takeTriggerMeter (t), -100.0f);
        row->level = db > row->level ? db : juce::jmax (-100.0f, row->level - 1.5f);
        const int hits = proc.getTriggerHits (t);
        if (hits != row->lastHits) { row->lastHits = hits; row->led = 1.0f; }
        else row->led = juce::jmax (0.0f, row->led - 0.1f);
    }
    repaint();
}

void TriggerPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colours::panel);
    g.fillRoundedRectangle (r, 6.0f);

    g.setColour (colours::dim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    if (! rows.isEmpty())
    {
        // column titles line up with the controls of the first row
        const auto* r0 = rows[0];
        auto col = [&] (const juce::Component& c, const char* text, juce::Justification j)
        {
            g.drawText (text, headerArea.withX (c.getX()).withWidth (c.getWidth()), j);
        };
        col (r0->name, "INPUT", juce::Justification::centredLeft);
        col (r0->target, "DRUM", juce::Justification::centredLeft);
        col (r0->threshold, "INPUT LEVEL  /  GATE OPEN", juce::Justification::centredLeft);
        col (r0->close, "GATE CLOSE", juce::Justification::centred);
        col (r0->retrig, "RETRIGGER", juce::Justification::centred);
        col (r0->dyn, "DYNAMICS", juce::Justification::centred);
        col (r0->thru, "THRU", juce::Justification::centred);
    }

    for (int t = 0; t < rows.size(); ++t)
    {
        auto* row = rows[t];
        // level meter under the threshold slider (same -60..0 dB scale)
        auto m = row->meterArea.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (m, 3.0f);
        const float x = juce::jmap (juce::jlimit (-60.0f, 0.0f, row->level), -60.0f, 0.0f, 0.0f, m.getWidth());
        const bool above = row->level >= (float) row->threshold.getValue();
        g.setColour ((above ? colours::close : colours::shared).withAlpha (0.75f));
        g.fillRoundedRectangle (m.withWidth (x), 3.0f);

        // hit LED
        auto led = row->ledArea.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (led);
        g.setColour (colours::close.withAlpha (0.15f + 0.85f * row->led));
        g.fillEllipse (led.reduced (2.0f));

        if (! proc.isTriggerInputConnected (t))
        {
            g.setColour (colours::dim.withAlpha (0.7f));
            g.setFont (juce::FontOptions (10.0f));
            g.drawText ("input not connected", row->name.getBounds().translated (0, 16), juce::Justification::centredLeft);
        }
        if (t > 0)
        {
            g.setColour (colours::panelEdge);
            g.fillRect (12, row->on.getY() - 8, getWidth() - 24, 1);
        }
    }

    g.setColour (colours::dim);
    g.setFont (juce::FontOptions (11.5f));
    g.drawFittedText ("Route your drum tracks to the plugin's trigger inputs in your DAW (side-chain / extra inputs): input 1 = kick, 2 = snare, "
                      "then the toms. Each hit above the threshold plays the chosen drum (with all its mics) and is also sent to MIDI out. "
                      "Thru mixes the input itself into the main output. In Logic, instruments get one side-chain input: it feeds input 1.",
                      helpArea, juce::Justification::centredLeft, 2);
}

void TriggerPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    helpArea = r.removeFromBottom (36);
    headerArea = r.removeFromTop (20);
    r.removeFromTop (6);
    const int rowH = juce::jmin (78, r.getHeight() / juce::jmax (1, rows.size()));
    for (auto* row : rows)
    {
        auto a = r.removeFromTop (rowH).reduced (0, 6);
        row->on.setBounds (a.removeFromLeft (50).withSizeKeepingCentre (46, 24));
        a.removeFromLeft (10);
        row->name.setBounds (a.removeFromLeft (170).withTrimmedBottom (a.getHeight() / 2 - 2));
        row->target.setBounds (a.removeFromLeft (160).withSizeKeepingCentre (160, 24));
        a.removeFromLeft (10);
        // gate open (threshold bar), gate close, retrigger, dynamics, thru, hit LED
        const int knobH = juce::jmin (44, a.getHeight());
        auto thr = a.removeFromLeft (juce::jmin (380, a.getWidth() / 2)).withSizeKeepingCentre (juce::jmin (380, a.getWidth() / 2), 26);
        a.removeFromLeft (16);
        row->ledArea = a.removeFromRight (40).withSizeKeepingCentre (16, 16);
        const int kw = juce::jmin (130, a.getWidth() / 4);
        for (auto* k : { &row->close, &row->retrig, &row->dyn, &row->thru })
            k->setBounds (a.removeFromLeft (kw).withSizeKeepingCentre (kw, knobH));
        row->threshold.setBounds (thr);
        row->meterArea = thr.withTrimmedRight (64).reduced (6, 7);   // under the slider track, left of its text box
    }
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

    eqOnParam   = state.getRawParameterValue ("master_eq_on");
    compOnParam = state.getRawParameterValue ("master_comp_on");
    fxButton.setTooltip ("Open the master EQ and compressor");
    fxButton.setColour (juce::TextButton::buttonOnColourId, colours::master.withAlpha (0.85f));
    fxButton.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    fxButton.onClick = [this] { if (onFx) onFx(); };
    addAndMakeVisible (fxButton);
}

void MasterStrip::refreshFx (bool panelOpenHere)
{
    const bool active = eqOnParam->load() > 0.5f || compOnParam->load() > 0.5f;
    fxButton.setToggleState (panelOpenHere, juce::dontSendNotification);
    const auto text = active ? colours::close.brighter (0.4f) : colours::dim;
    if (fxButton.findColour (juce::TextButton::textColourOffId) != text)
    {
        fxButton.setColour (juce::TextButton::textColourOffId, text);
        fxButton.setColour (juce::TextButton::buttonColourId, active ? colours::close.withAlpha (0.22f) : juce::Colour (0xff2a2e34));
    }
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
    g.drawFittedText ("Main out only.\nDirect outs are\npost channel fader.", noteArea, juce::Justification::centredTop, 3);
}

void MasterStrip::resized()
{
    auto r = getLocalBounds().reduced (6);
    r.removeFromTop (3);
    name.setBounds (r.removeFromTop (20));
    r.removeFromTop (4 + 22 + 3);    // the channels' EDIT row
    fxButton.setBounds (r.removeFromTop (22).reduced (1, 0));
    noteArea = r.withHeight (3 + 22 + 6 + 66 + 4 + 22 + 6).withTrimmedTop (10).withTrimmedBottom (40);   // under FX
    r.removeFromTop (3 + 22 + 6 + 66 + 4 + 22 + 6);   // SEND, pan and the buttons rows
    r.removeFromBottom (22 + 4);     // the channels' output selector
    auto meterArea = r.removeFromRight (12);
    meter.setBounds (meterArea.withTrimmedBottom (24).withTrimmedTop (6));
    fader.setBounds (r);
}

//==============================================================================
GCODrumsPanel::GCODrumsPanel (GCODrumsProcessor& p)
    : proc (p), master (p.apvts), fxPanel (p), triggerPanel (p)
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

    title.setText (sad::titleText(), juce::dontSendNotification);
    title.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, colours::text);
    addAndMakeVisible (title);

   #ifdef JucePlugin_VersionString
    const juce::String versionText = "v" JucePlugin_VersionString;
   #else
    const juce::String versionText;
   #endif
   #if SAD_KIT_MIRIFICO
    kit.setText (versionText, juce::dontSendNotification);   // the orange line under the name: the version
    kit.setFont (juce::FontOptions (14.0f));
   #else
    kit.setText (sad::kitName(), juce::dontSendNotification);
    kit.setFont (juce::FontOptions (12.5f));
    version.setText (versionText, juce::dontSendNotification);   // under the kit line
    version.setFont (juce::FontOptions (11.0f));
    version.setColour (juce::Label::textColourId, colours::close);
    version.setBorderSize ({ 0, 5, 0, 5 });
    addAndMakeVisible (version);
    kit.setBorderSize ({ 0, 5, 0, 5 });
   #endif
    kit.setColour (juce::Label::textColourId, colours::close);
    addAndMakeVisible (kit);

    status.setColour (juce::Label::textColourId, colours::dim);
    status.setFont (juce::FontOptions (12.5f));
    status.setJustificationType (juce::Justification::centredRight);
    status.setBorderSize ({ 1, 2, 1, 0 });   // the path ends right next to the folder button
    addAndMakeVisible (status);

    folderButton.onClick = [this] { chooseFolder(); };
    sampleSet.addItem ("Normalized samples", 1);
    sampleSet.addItem ("Original samples", 2);
    sampleSet.setSelectedId (proc.isOriginalSampleSet() ? 2 : 1, juce::dontSendNotification);
    sampleSet.setTooltip ("Sample set: normalized (louder, same balance) or the levels as recorded");
    sampleSet.onChange = [this] { proc.setOriginalSampleSet (sampleSet.getSelectedId() == 2); };
    addChildComponent (sampleSet);
    addAndMakeVisible (folderButton);

    // One pad per drum; drums that share a selector slot (e.g. two snares) share one pad.
    for (int a = 0; a < sad::NumArticulations; ++a)
    {
        lastHits[(size_t) a] = proc.getHitCount (a);
        int row = 0;
        const int s = sad::selectorOf (a, row);
        if (s >= 0 && a != sad::selectorOption (s, 0, row))
            continue;

        // two drums in one slot (side stick / rimshot): the second one is added with the first
        if (const int partner = sad::padPartner (a); partner >= 0 && partner < a)
            continue;

        std::vector<int> arts { a };
        juce::String text = sad::articulationName (a);
        if (s >= 0)
        {
            arts.clear();
            for (int i = 0; i < sad::selectorNumOptions (s); ++i)
                arts.push_back (sad::selectorOption (s, i, row));
            text = sad::selectorRowName (s, row);
        }
        const auto colour = a == 0 ? colours::close : colours::close.brighter (padSlots.size() < 3 ? 0.25f : 0.5f);
        std::vector<sadui::Pad*> slot { pads.add (new Pad (proc, arts, text, sad::articulationNote (a), s, colour)) };
        if (const int partner = sad::padPartner (a); partner >= 0)
        {
            lastHits[(size_t) partner] = proc.getHitCount (partner);
            slot.push_back (pads.add (new Pad (proc, { partner }, sad::articulationName (partner), sad::articulationNote (partner), -1, colour)));
        }
        for (auto* padComp : slot)
            addAndMakeVisible (padComp);
        padSlots.push_back (slot);
    }

    // Kit selectors (e.g. which snare plays)
    for (int s = 0; s < sad::numSelectors; ++s)
    {
        auto* l = selectorLabels.add (new juce::Label ({}, juce::String (sad::selectorName (s)).toUpperCase()));
        l->setFont (juce::FontOptions (12.0f, juce::Font::bold));
        l->setColour (juce::Label::textColourId, colours::close);
        l->setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (l);

        auto* box = selectorBoxes.add (new juce::ComboBox());
        for (int i = 0; i < sad::selectorNumOptions (s); ++i)
            box->addItem (sad::selectorOptionName (s, i), i + 1);
        box->onChange = [this] { for (auto* pad : pads) pad->repaint(); };
        addAndMakeVisible (box);
        selectorAtts.add (new APVTS::ComboBoxAttachment (proc.apvts, sad::selectorId (s), *box));
    }

    for (int c = 0; c < sad::NumChannels; ++c)
        addAndMakeVisible (strips.add (new ChannelStrip (proc.apvts, sad::channelId (c), sad::channelName (c), c,
                                                         GCODrumsProcessor::outputChoicesFor (c),
                                                         c < sad::numCloseChannels ? colours::close : colours::shared)));
    for (int b = 0; b < sad::NumGroupBuses; ++b)
        addAndMakeVisible (busStrips.add (new ChannelStrip (proc.apvts, sad::groupBusId (b), sad::groupBusName (b),
                                                            GCODrumsProcessor::busFxIndex (b),
                                                            GCODrumsProcessor::outputChoices(), colours::bus)));

    addAndMakeVisible (master);

    for (auto* s : strips)
    {
        s->onFx = [this] (int c) { toggleFx (c); };
        s->onEdit = [this] (int c) { toggleEdit (c); };
        s->onSend = [this] (int c) { toggleSend (c); };
    }
    for (auto* s : busStrips)
        s->onFx = [this] (int c) { toggleFx (c); };
    master.onFx = [this] { toggleFx (GCODrumsProcessor::masterFxIndex); };
    fxPanel.onClose = [this] { fxPanel.setVisible (false); };
    addChildComponent (fxPanel);

    // Presets
    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.setTooltip ("Load a preset (" + GCODrumsProcessor::getPresetFolder().getFullPathName() + ")");
    presetBox.onChange = [this]
    {
        const int i = presetBox.getSelectedId() - 1;
        if (i >= 0 && i < presetList.size())
            proc.loadPreset (presetList[i]);
    };
    addAndMakeVisible (presetBox);
    presetSave.setTooltip ("Save the current settings as a preset");
    presetSave.onClick = [this]
    {
        extraChooser = std::make_unique<juce::FileChooser> ("Save preset", GCODrumsProcessor::getPresetFolder().getChildFile ("My preset.gcopreset"), "*.gcopreset");
        extraChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
            [this] (const juce::FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (f == juce::File())
                    return;
                proc.savePreset (f.withFileExtension ("gcopreset"));
                refreshPresets();
            });
    };
    addAndMakeVisible (presetSave);
    GCODrumsProcessor::getPresetFolder().createDirectory();
    refreshPresets();

    for (auto* b : { &mixerTab, &triggerTab })
    {
        b->setColour (juce::TextButton::buttonOnColourId, colours::close.withAlpha (0.4f));
        addAndMakeVisible (*b);
    }
    mixerTab.onClick   = [this] { showPage (false); };
    triggerTab.onClick = [this] { showPage (true); };
    addChildComponent (triggerPanel);
    showPage (false);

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
        g.drawImage (background, juce::Rectangle<float> (0.0f, 40.0f - sad::photoOffset * h, w, h), juce::RectanglePlacement::stretchToFit);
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

    if (showTrigger)
    {
        label (closeArea.getUnion (masterArea), "TRIGGER  -  AUDIO TO DRUMS", colours::close);
        return;
    }
    label (closeArea,  "CLOSE MICS", colours::close);
    label (busArea,    "BUSES", colours::bus);
    label (sharedArea, "SHARED  -  OH & ROOMS", colours::shared);
    label (masterArea, "OUT", colours::master);
}

void GCODrumsPanel::resized()
{
    auto r = getLocalBounds().reduced (14);

    auto header = r.removeFromTop (46);
    logoArea = header.removeFromLeft (46).withSizeKeepingCentre (46, 46);
    header.removeFromLeft (10);
    {   // plugin name + kit, as wide as their text
        const int w = 8 + juce::jmax (juce::GlyphArrangement::getStringWidthInt (title.getFont(), title.getText()),
                                      juce::GlyphArrangement::getStringWidthInt (kit.getFont(), kit.getText()));
        auto titleArea = header.removeFromLeft (w);
        if (version.isVisible())
        {
            title.setBounds (titleArea.removeFromTop (22));
            kit.setBounds (titleArea.removeFromTop (13));
            version.setBounds (titleArea);
        }
        else
        {
            title.setBounds (titleArea.removeFromTop (26));
            kit.setBounds (titleArea);
        }
        header.removeFromLeft (20);
    }
    {   // MIXER / TRIGGER, right of the name
        auto tabs = header.removeFromLeft (190).withSizeKeepingCentre (190, 28);
        mixerTab.setBounds (tabs.removeFromLeft (92));
        tabs.removeFromLeft (6);
        triggerTab.setBounds (tabs.removeFromLeft (92));
        header.removeFromLeft (14);
    }
    {   // presets, next to the tabs
        auto pr = header.removeFromLeft (290).withSizeKeepingCentre (290, 28);
        presetBox.setBounds (pr.removeFromLeft (210));
        pr.removeFromLeft (6);
        presetSave.setBounds (pr);
        header.removeFromLeft (14);
    }

    // samples folder: button on the right, the set selector (if shown) and the path right next to it
    folderButton.setBounds (header.removeFromRight (150).removeFromTop (30).withTrimmedTop (2));
    header.removeFromRight (6);
    if (sampleSetShown)
    {
        sampleSet.setBounds (header.removeFromRight (170).removeFromTop (30).withTrimmedTop (2));
        header.removeFromRight (6);
    }
    status.setBounds (header.removeFromTop (30).withTrimmedTop (2));

    r.removeFromTop (310);   // the kit photo shows here
    padsTop = r.getY() - 6;
    auto padRow = r.removeFromTop (62);
    const int padGap = 8;
    const int numSlots = (int) padSlots.size();
    const int pw = (padRow.getWidth() - (numSlots - 1) * padGap) / juce::jmax (1, numSlots);
    for (const auto& slot : padSlots)
    {
        auto area = padRow.removeFromLeft (pw);
        padRow.removeFromLeft (padGap);
        const int n = (int) slot.size();
        const int h = (area.getHeight() - (n - 1) * 2) / n;   // half pads, one over the other
        for (auto* pad : slot)
        {
            pad->setBounds (area.removeFromTop (h));
            area.removeFromTop (2);
        }
    }

    // Kit selectors (e.g. which snare) sit right under their drum's pad.
    if (! selectorBoxes.isEmpty())
    {
        auto selRow = r.removeFromTop (30);
        for (int s = 0; s < selectorBoxes.size(); ++s)
            for (auto* pad : pads)
                if (pad->getSelector() == s)
                {
                    auto area = juce::Rectangle<int> (pad->getX(), selRow.getY() + 4, pad->getWidth(), 24).reduced (2, 0);
                    selectorLabels[s]->setBounds (area.removeFromLeft (64));
                    selectorBoxes[s]->setBounds (area);
                    break;
                }
    }

    r.removeFromTop (12);
    const int gap = 16;
    const int stripW = (r.getWidth() - 3 * gap) / ((int) sad::NumChannels + (int) sad::NumGroupBuses + 1);

    closeArea  = r.removeFromLeft (stripW * sad::numCloseChannels);
    r.removeFromLeft (gap);
    busArea    = r.removeFromLeft (stripW * sad::NumGroupBuses);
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
    {
        auto a = busArea.withTrimmedTop (20);
        for (auto* s : busStrips)
            s->setBounds (a.removeFromLeft (stripW));
    }
    master.setBounds (masterArea.withTrimmedTop (20));
    triggerPanel.setBounds (closeArea.getUnion (masterArea).withTrimmedTop (20));

    // The FX panel opens over the kit photo.
    fxPanel.setBounds (14, title.getBottom() + 26, getWidth() - 28, padsTop - title.getBottom() - 26 - 4);
}

void GCODrumsPanel::refreshPresets()
{
    presetList = GCODrumsProcessor::getPresetFolder().findChildFiles (juce::File::findFiles, false, "*.gcopreset");
    presetList.sort();
    presetBox.clear (juce::dontSendNotification);
    for (int i = 0; i < presetList.size(); ++i)
        presetBox.addItem (presetList[i].getFileNameWithoutExtension(), i + 1);
}

void GCODrumsPanel::timerCallback()
{
    if (++setCheck % 60 == 0)   // about every 2 s: show the set selector only when both sets are there
    {
        const bool both = proc.hasBothSampleSets();
        sampleSet.setVisible (both);
        if (both != sampleSetShown)
        {
            sampleSetShown = both;
            resized();
        }
        sampleSet.setSelectedId (proc.isOriginalSampleSet() ? 2 : 1, juce::dontSendNotification);
    }
    // channels with their own samples light their EDIT button
    if (proc.getSamplesRevision() != samplesRevisionSeen || ++ownSamplesCheck >= 15)
    {
        samplesRevisionSeen = proc.getSamplesRevision();
        ownSamplesCheck = 0;
        ownSamples = {};
        for (const auto& o : proc.getSampleOverrides())
            ownSamples[(size_t) o.channel] = true;
    }
    const bool fxOpen = fxPanel.isVisible() && ! fxPanel.isEditMode() && ! fxPanel.isSendMode(),
               editOpen = fxPanel.isVisible() && fxPanel.isEditMode(),
               sendOpen = fxPanel.isVisible() && fxPanel.isSendMode();
    for (int c = 0; c < sad::NumChannels; ++c)
    {
        strips[c]->meter.push (proc.takeChannelMeter (c));
        strips[c]->refreshFx (fxOpen && fxPanel.getChannel() == c, editOpen && fxPanel.getChannel() == c, ownSamples[(size_t) c],
                              sendOpen && fxPanel.getChannel() == c);
    }
    for (int b = 0; b < sad::NumGroupBuses; ++b)
    {
        busStrips[b]->meter.push (proc.takeBusMeter (b));
        busStrips[b]->refreshFx (fxOpen && fxPanel.getChannel() == GCODrumsProcessor::busFxIndex (b));
    }
    master.meter.push (proc.takeMasterMeter());
    master.refreshFx (fxOpen && fxPanel.getChannel() == GCODrumsProcessor::masterFxIndex);

    for (auto* pad : pads)
    {
        for (int a : pad->getArticulations())
        {
            const int n = proc.getHitCount (a);
            if (n != lastHits[(size_t) a])
            {
                lastHits[(size_t) a] = n;
                pad->flash (1.0f);
            }
        }
        pad->tick();
    }

    const auto text = proc.getStatusText() + "   " + proc.getSamplesFolder().getFullPathName();
    if (status.getText() != text)
    {
        status.setText (text, juce::dontSendNotification);
        status.setTooltip (text);
    }
}

void GCODrumsPanel::showPage (bool trigger)
{
    showTrigger = trigger;
    mixerTab.setToggleState (! trigger, juce::dontSendNotification);
    triggerTab.setToggleState (trigger, juce::dontSendNotification);
    for (auto* s : strips) s->setVisible (! trigger);
    for (auto* s : busStrips) s->setVisible (! trigger);
    master.setVisible (! trigger);
    triggerPanel.setVisible (trigger);
    if (trigger)
        fxPanel.setVisible (false);   // the FX panel belongs to the mixer page
    repaint();
}

void GCODrumsPanel::toggleFx (int c)
{
    if (fxPanel.isVisible() && fxPanel.getChannel() == c && ! fxPanel.isEditMode() && ! fxPanel.isSendMode())
    {
        fxPanel.setVisible (false);
        return;
    }
    fxPanel.setTarget (c, FxPanel::fxMode);
    fxPanel.setVisible (true);
    fxPanel.toFront (false);
}

void GCODrumsPanel::toggleEdit (int c)
{
    if (fxPanel.isVisible() && fxPanel.getChannel() == c && fxPanel.isEditMode())
    {
        fxPanel.setVisible (false);
        return;
    }
    fxPanel.setTarget (c, FxPanel::editModeId);
    fxPanel.setVisible (true);
    fxPanel.toFront (false);
}

void GCODrumsPanel::toggleSend (int c)
{
    if (fxPanel.isVisible() && fxPanel.getChannel() == c && fxPanel.isSendMode())
    {
        fxPanel.setVisible (false);
        return;
    }
    fxPanel.setTarget (c, FxPanel::sendModeId);
    fxPanel.setVisible (true);
    fxPanel.toFront (false);
}

void GCODrumsPanel::chooseFolder()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose the samples folder", proc.getSamplesFolder());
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

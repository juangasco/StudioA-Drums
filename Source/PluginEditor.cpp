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

    g.setColour (colours::text);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText (label, r.removeFromTop (r.getHeight() * 0.6f), juce::Justification::centredBottom);

    juce::String sub = "GM " + juce::String (note);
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
    fxButton.setTooltip ("Open this channel's EQ, compressor and envelope");
    fxButton.setColour (juce::TextButton::buttonOnColourId, colour.withAlpha (0.85f));
    fxButton.onClick = [this] { if (onFx) onFx (channel); };
    addAndMakeVisible (fxButton);
}

void ChannelStrip::refreshFx (bool panelOpenHere)
{
    const bool active = eqOnParam->load() > 0.5f || compOnParam->load() > 0.5f
                     || (envOnParam != nullptr && envOnParam->load() > 0.5f);
    fxButton.setToggleState (panelOpenHere, juce::dontSendNotification);
    const auto text = active ? colour.brighter (0.4f) : colours::dim;
    if (fxButton.findColour (juce::TextButton::textColourOffId) != text)
    {
        fxButton.setColour (juce::TextButton::textColourOffId, text);
        fxButton.setColour (juce::TextButton::buttonColourId, active ? colour.withAlpha (0.22f) : juce::Colour (0xff2a2e34));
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
    r.removeFromTop (4);
    fxButton.setBounds (r.removeFromTop (22).reduced (1, 0));
    r.removeFromTop (6);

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
FxPanel::FxPanel (GCODrumsProcessor& p) : proc (p), curve (p), envView (p)
{
    title.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, colours::text);
    addAndMakeVisible (title);

    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);

    for (auto* b : { &eqOn, &compOn })
    {
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonOnColourId, colours::close.withAlpha (0.85f));
        b->setTooltip ("Turn on / bypass");
        addAndMakeVisible (*b);
    }

    addAndMakeVisible (curve);

    const char* compNames[] = { "THRESHOLD", "RATIO", "ATTACK", "RELEASE", "MAKEUP" };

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
    for (size_t i = 0; i < compKnobs.size(); ++i) setupKnob (compKnobs[i], compNames[i]);

    envOn.setClickingTogglesState (true);
    envOn.setColour (juce::TextButton::buttonOnColourId, colours::close.withAlpha (0.85f));
    envOn.setTooltip ("Turn on / bypass");
    envOn.onClick = [this] { envView.repaint(); };
    addAndMakeVisible (envOn);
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
    title.setText (name + (hasEnv ? "  -  EQ / COMPRESSOR / ENVELOPE" : "  -  EQ / COMPRESSOR"), juce::dontSendNotification);

    envOnAtt.reset();
    for (auto& k : envKnobs)
        k.attachment.reset();
    if (hasEnv)
    {
        envOnAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, id + "_env_on", envOn);
        const char* envIds[] = { "_env_a", "_env_d", "_env_s", "_env_r" };
        for (size_t i = 0; i < envKnobs.size(); ++i)
        {
            envKnobs[i].attachment = std::make_unique<APVTS::SliderAttachment> (proc.apvts, id + envIds[i], envKnobs[i].slider);
            if (auto* param = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id + envIds[i])))
                envKnobs[i].slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        }
        envView.setChannel (c);
    }
    envOn.setVisible (hasEnv);
    envView.setVisible (hasEnv);
    for (auto& k : envKnobs)
    {
        k.slider.setVisible (hasEnv);
        k.caption.setVisible (hasEnv);
    }
    resized();
    repaint();

    auto& state = proc.apvts;
    eqOnAtt.reset();
    compOnAtt.reset();
    eqOnAtt   = std::make_unique<APVTS::ButtonAttachment> (state, id + "_eq_on", eqOn);
    compOnAtt = std::make_unique<APVTS::ButtonAttachment> (state, id + "_comp_on", compOn);

    const char* compIds[] = { "_thr", "_ratio", "_att", "_rel", "_makeup" };
    for (size_t b = 0; b < bands.size(); ++b)
    {
        auto& band = bands[b];
        const juce::String bid = id + "_b" + juce::String ((int) b + 1);
        band.typeAtt.reset();
        band.freq.attachment.reset();
        band.gain.attachment.reset();
        band.q.attachment.reset();
        band.typeAtt = std::make_unique<APVTS::ComboBoxAttachment> (state, bid + "_type", band.type);
        band.freq.attachment = std::make_unique<APVTS::SliderAttachment> (state, bid + "_freq", band.freq.slider);
        band.gain.attachment = std::make_unique<APVTS::SliderAttachment> (state, bid + "_gain", band.gain.slider);
        band.q.attachment    = std::make_unique<APVTS::SliderAttachment> (state, bid + "_q",    band.q.slider);
    }
    for (size_t i = 0; i < compKnobs.size(); ++i)
    {
        compKnobs[i].attachment.reset();
        compKnobs[i].attachment = std::make_unique<APVTS::SliderAttachment> (state, id + compIds[i], compKnobs[i].slider);
    }

    // Double-click resets to the parameter's default.
    auto setDefault = [&] (FxKnob& k, const char* suffix)
    {
        if (auto* param = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (id + suffix)))
            k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    };
    for (size_t b = 0; b < bands.size(); ++b)
    {
        const juce::String bid = "_b" + juce::String ((int) b + 1);
        setDefault (bands[b].freq, (bid + "_freq").toRawUTF8());
        setDefault (bands[b].gain, (bid + "_gain").toRawUTF8());
        setDefault (bands[b].q,    (bid + "_q").toRawUTF8());
    }
    for (size_t i = 0; i < compKnobs.size(); ++i) setDefault (compKnobs[i], compIds[i]);

    curve.setTarget (c, id);
    if (isVisible())
        proc.setAnalyzerTarget (c);
    grBar = grHold = 0.0f;
    grHoldFrames = 0;
    proc.takeGainReduction (c);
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

void FxPanel::timerCallback()
{
    if (! isVisible() || channel < 0)
        return;

    curve.updateAnalyzer();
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

    // Bar: jumps up, falls slowly (~8 dB/s). Number: the last peak, held for a second.
    const float gr = proc.takeGainReduction (channel);
    grBar = gr > grBar ? gr : juce::jmax (0.0f, grBar - 0.27f);
    if (gr >= grHold || --grHoldFrames <= 0)
    {
        if (gr > 0.05f || grHoldFrames <= -30)
        {
            grHold = gr;
            grHoldFrames = 30;
        }
    }
    repaint (grArea.expanded (20, 20));   // includes the value above and the label below
}

void FxPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xf0121417));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (colours::close.withAlpha (0.6f));
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.2f);

    g.setColour (colours::panelEdge);
    g.fillRect (compArea.getX() - 14, compArea.getY(), 1, compArea.getHeight());
    if (hasEnv)
        g.fillRect (envArea.getX() - 14, envArea.getY(), 1, envArea.getHeight());

    // Gain reduction meter (0..24 dB, top down)
    auto m = grArea.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (m, 2.0f);
    const float h = m.getHeight() * juce::jlimit (0.0f, 1.0f, grBar / 24.0f);
    g.setColour (juce::Colour (0xffe0453a).withAlpha (0.9f));
    g.fillRect (m.withHeight (h).reduced (1.0f, 0.0f));
    g.setColour (colours::dim);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText ("GR", m.withY (m.getBottom() + 2.0f).withHeight (12.0f).expanded (8.0f, 0.0f), juce::Justification::centred);
    // Peak-hold tick on the bar
    if (grHold > 0.05f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.fillRect (m.getX() + 1.0f, m.getY() + m.getHeight() * juce::jlimit (0.0f, 1.0f, grHold / 24.0f) - 1.0f, m.getWidth() - 2.0f, 2.0f);
    }
    g.setColour (grHold > 0.05f ? juce::Colour (0xffe0453a).brighter (0.3f) : colours::dim);
    g.drawText ((grHold > 0.05f ? "-" : "") + juce::String (grHold, 1), m.withY (m.getY() - 14.0f).withHeight (12.0f).expanded (16.0f, 0.0f), juce::Justification::centred);
}

void FxPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    auto top = r.removeFromTop (28);
    closeButton.setBounds (top.removeFromRight (70).reduced (0, 2));
    title.setBounds (top);
    r.removeFromTop (6);

    const int total = r.getWidth();
    eqArea = r.removeFromLeft (juce::roundToInt (total * (hasEnv ? 0.55f : 0.64f)));
    r.removeFromLeft (28);
    compArea = hasEnv ? r.removeFromLeft (juce::roundToInt (total * 0.24f)) : r;
    if (hasEnv)
        r.removeFromLeft (28);
    envArea = hasEnv ? r : juce::Rectangle<int>();

    const int knobW = 84, rowH = (eqArea.getHeight() - 28) / 2;
    auto placeKnob = [&] (FxKnob& k, juce::Rectangle<int> cell)
    {
        k.caption.setBounds (cell.removeFromTop (14));
        k.slider.setBounds (cell);
    };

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

    // Compressor: toggle, knobs (THR RATIO MAKEUP / ATTACK RELEASE), GR meter on the right
    auto row = [&] (juce::Rectangle<int> col, int n) { return col.withHeight (rowH).withY (col.getY() + n * rowH).reduced (4, 2); };
    auto comp = compArea;
    auto compHeader = comp.removeFromTop (28);
    compOn.setBounds (compHeader.removeFromLeft (80).reduced (0, 3));
    grArea = comp.removeFromRight (16).withTrimmedTop (18).withTrimmedBottom (18);
    comp.removeFromRight (14);
    const int cw = juce::jmin (knobW + 16, comp.getWidth() / 3);
    auto ccol = [&] (int i) { return juce::Rectangle<int> (comp.getX() + i * cw, comp.getY(), cw, comp.getHeight()); };
    placeKnob (compKnobs[0], row (ccol (0), 0));   // threshold
    placeKnob (compKnobs[1], row (ccol (1), 0));   // ratio
    placeKnob (compKnobs[4], row (ccol (2), 0));   // makeup
    placeKnob (compKnobs[2], row (ccol (0), 1));   // attack
    placeKnob (compKnobs[3], row (ccol (1), 1));   // release

    // Envelope: toggle, shape, then A D / S R
    if (hasEnv)
    {
        auto env = envArea;
        auto envHeader = env.removeFromTop (28);
        envOn.setBounds (envHeader.removeFromLeft (70).reduced (0, 3));
        envView.setBounds (env.removeFromTop (juce::jmin (60, env.getHeight() / 4)).reduced (0, 2));
        env.removeFromTop (4);
        const int ew = env.getWidth() / 4, eh = env.getHeight();
        for (int i = 0; i < 4; ++i)
            placeKnob (envKnobs[(size_t) i], juce::Rectangle<int> (env.getX() + i * ew, env.getY(), ew, eh).reduced (2, 0)
                                                 .withSizeKeepingCentre (juce::jmin (ew - 4, 84), juce::jmin (eh, 100)));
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
    g.drawFittedText ("Main out only.\nDirect outs are\npost channel fader.",
                      getLocalBounds().reduced (8).withTrimmedTop (30).removeFromTop (60), juce::Justification::centredTop, 3);
}

void MasterStrip::resized()
{
    auto r = getLocalBounds().reduced (6);
    r.removeFromTop (3);
    name.setBounds (r.removeFromTop (20));
    r.removeFromTop (121);
    fxButton.setBounds (r.removeFromTop (22).reduced (1, 0));
    r.removeFromTop (6);
    auto meterArea = r.removeFromRight (12);
    meter.setBounds (meterArea.withTrimmedBottom (24).withTrimmedTop (6));
    fader.setBounds (r);
}

//==============================================================================
GCODrumsPanel::GCODrumsPanel (GCODrumsProcessor& p)
    : proc (p), master (p.apvts), fxPanel (p)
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

    // One pad per drum; drums that share a selector slot (e.g. two snares) share one pad.
    for (int a = 0; a < sad::NumArticulations; ++a)
    {
        lastHits[(size_t) a] = proc.getHitCount (a);
        int row = 0;
        const int s = sad::selectorOf (a, row);
        if (s >= 0 && a != sad::selectorOption (s, 0, row))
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
        const auto colour = a == 0 ? colours::close : colours::close.brighter (pads.size() < 3 ? 0.25f : 0.5f);
        addAndMakeVisible (pads.add (new Pad (proc, arts, text, sad::articulationNote (a), s, colour)));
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
        s->onFx = [this] (int c) { toggleFx (c); };
    for (auto* s : busStrips)
        s->onFx = [this] (int c) { toggleFx (c); };
    master.onFx = [this] { toggleFx (GCODrumsProcessor::masterFxIndex); };
    fxPanel.onClose = [this] { fxPanel.setVisible (false); };
    addChildComponent (fxPanel);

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
    auto titleArea = header.removeFromLeft (400);
    title.setBounds (titleArea.removeFromTop (26));
    kit.setBounds (titleArea);
    folderButton.setBounds (header.removeFromRight (150).removeFromTop (30).withTrimmedTop (2));
    header.removeFromRight (10);
    status.setBounds (header.removeFromTop (30));

    r.removeFromTop (310);   // the kit photo shows here
    padsTop = r.getY() - 6;
    auto padRow = r.removeFromTop (62);
    const int padGap = 8;
    const int pw = (padRow.getWidth() - (pads.size() - 1) * padGap) / juce::jmax (1, pads.size());
    for (auto* pad : pads)
    {
        pad->setBounds (padRow.removeFromLeft (pw));
        padRow.removeFromLeft (padGap);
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

    // The FX panel opens over the kit photo.
    fxPanel.setBounds (14, title.getBottom() + 26, getWidth() - 28, padsTop - title.getBottom() - 26 - 4);
}

void GCODrumsPanel::timerCallback()
{
    for (int c = 0; c < sad::NumChannels; ++c)
    {
        strips[c]->meter.push (proc.takeChannelMeter (c));
        strips[c]->refreshFx (fxPanel.isVisible() && fxPanel.getChannel() == c);
    }
    for (int b = 0; b < sad::NumGroupBuses; ++b)
    {
        busStrips[b]->meter.push (proc.takeBusMeter (b));
        busStrips[b]->refreshFx (fxPanel.isVisible() && fxPanel.getChannel() == GCODrumsProcessor::busFxIndex (b));
    }
    master.meter.push (proc.takeMasterMeter());
    master.refreshFx (fxPanel.isVisible() && fxPanel.getChannel() == GCODrumsProcessor::masterFxIndex);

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

void GCODrumsPanel::toggleFx (int c)
{
    if (fxPanel.isVisible() && fxPanel.getChannel() == c)
    {
        fxPanel.setVisible (false);
        return;
    }
    fxPanel.setChannel (c);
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

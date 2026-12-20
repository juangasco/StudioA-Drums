#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace sad;

//==============================================================================
class GCODrumsProcessor::LoaderThread : public juce::Thread
{
public:
    LoaderThread (GCODrumsProcessor& o, juce::File f, std::vector<sad::SampleOverride> ov)
        : juce::Thread ("GCO Drums sample loader"), owner (o), folder (std::move (f)), overrides (std::move (ov)) {}

    ~LoaderThread() override { cancel(); }

    void cancel()
    {
        shouldCancel = true;
        stopThread (10000);
    }

    void run() override
    {
        auto lib = Library::load (folder, overrides, shouldCancel);
        if (lib == nullptr || shouldCancel)
        {
            owner.loading = false;
            return;
        }

        juce::String text = lib->numFiles > 0 ? lib->summary() : juce::String ("No samples loaded");
        if (! lib->warnings.isEmpty())
            text << "  |  " << lib->warnings[0]
                 << (lib->warnings.size() > 1 ? " (+" + juce::String (lib->warnings.size() - 1) + " more)" : juce::String());

        const auto grid = lib->grid;
        const auto files = lib->sourceFiles;
        auto* raw = lib.get();
        {
            const juce::ScopedLock sl (owner.ownedLock);
            owner.ownedLibraries.push_back (std::move (lib));
        }
        owner.pendingLibrary.store (raw);   // anything it replaces is freed by the timer

        {
            const juce::ScopedLock sl (owner.statusLock);
            owner.status = text;
            owner.libraryGrid = grid;
            owner.libraryFiles = files;
        }
        owner.samplesRevision.fetch_add (1);
        owner.loading = false;
    }

private:
    GCODrumsProcessor& owner;
    juce::File folder;
    std::vector<sad::SampleOverride> overrides;
    std::atomic<bool> shouldCancel { false };
};

//==============================================================================
juce::AudioProcessor::BusesProperties GCODrumsProcessor::makeBuses()
{
    // 34 outputs, all on by default: Main 1-2, then each channel (Kick In 3-4, ...), then the buses
    auto buses = BusesProperties()
                     .withOutput ("Main", juce::AudioChannelSet::stereo(), true);

    for (int c = 0; c < NumChannels; ++c)
        buses = buses.withOutput (channelName (c), juce::AudioChannelSet::stereo(), true);
    for (int b = 0; b < NumGroupBuses; ++b)
        buses = buses.withOutput (groupBusName (b), juce::AudioChannelSet::stereo(), true);
    for (int t = 0; t < numTriggerInputs; ++t)
        buses = buses.withInput ("Trigger " + juce::String (t + 1) + " " + triggerInputName (t), juce::AudioChannelSet::stereo(), false);

    return buses;
}

juce::StringArray GCODrumsProcessor::outputChoices()
{
    // output pairs: Main 1-2, then Kick In 3-4, ...
    auto pair = [] (int bus) { return juce::String (bus * 2 + 1) + "-" + juce::String (bus * 2 + 2); };
    juce::StringArray choices { "Main" };   // 1-2
    for (int c = 0; c < NumChannels; ++c)
        choices.add ("Out " + pair (c + 1) + " " + channelName (c));
    for (int b = 0; b < NumGroupBuses; ++b)
        choices.add ("Out " + pair (NumChannels + 1 + b) + " " + groupBusName (b));
    return choices;
}

juce::StringArray GCODrumsProcessor::outputChoicesFor (int channel)
{
    auto choices = outputChoices();
    const int bus = groupBusForChannel (channel);
    if (bus >= 0)
        choices.set (0, "Bus");   // this channel's Kick Bus / Snare Bus
    return choices;
}

juce::AudioProcessorValueTreeState::ParameterLayout GCODrumsProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto volumeRange = juce::NormalisableRange<float> (-60.0f, 12.0f, 0.1f);
    volumeRange.setSkewForCentre (-12.0f);

    auto dbText = [] (float v, int) { return v <= -60.0f ? juce::String ("-inf") : juce::String (v, 1) + " dB"; };
    auto panText = [] (float v, int)
    {
        if (std::abs (v) < 0.005f) return juce::String ("C");
        return juce::String (juce::roundToInt (std::abs (v) * 100.0f)) + (v < 0 ? "L" : "R");
    };

    auto skewed = [] (float lo, float hi, float centre)
    {
        juce::NormalisableRange<float> r (lo, hi, 0.0f);
        r.setSkewForCentre (centre);
        return r;
    };
    auto linear = [] (float lo, float hi) { return juce::NormalisableRange<float> (lo, hi, 0.0f); };

    using TextFn = std::function<juce::String (float, int)>;
    TextFn hzText    = [] (float v, int) { return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
    TextFn gainText  = [] (float v, int) { return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB"; };
    TextFn dbPlain   = [] (float v, int) { return juce::String (v, 1) + " dB"; };
    TextFn qText     = [] (float v, int) { return juce::String (v, 2); };
    TextFn ratioText = [] (float v, int) { return juce::String (v, 1) + ":1"; };
    TextFn pctText   = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; };
    TextFn pctSigned = [] (float v, int) { return (v > 0.5f ? "+" : "") + juce::String (juce::roundToInt (v)) + " %"; };
    TextFn stText    = [] (float v, int) { return (v > 0.005f ? "+" : "") + juce::String (v, 1) + " st"; };
    TextFn msText    = [] (float v, int) { return v < 10.0f ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms"; };

    auto makeFloat = [] (const juce::String& pid, const juce::String& pname, juce::NormalisableRange<float> range, float def, TextFn text)
    {
        return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { pid, 1 }, pname, range, def,
                                                            juce::AudioParameterFloatAttributes().withStringFromValueFunction (text));
    };

    // EQ (4 bands) + compressor parameters for one channel or the master
    auto addFx = [&] (juce::AudioProcessorParameterGroup& grp, const juce::String& id, const juce::String& name)
    {
        auto* group = &grp;
        // EQ
        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id + "_eq_on", 1 }, name + " EQ On", false));
        struct BandDefault { int type; float freq, q; };
        const BandDefault defaults[] = { { LowShelf, 100.0f, 0.71f }, { Bell, 400.0f, 1.0f },
                                         { Bell, 2500.0f, 1.0f }, { HighShelf, 8000.0f, 0.71f } };
        juce::StringArray types;
        for (int t = 0; t < NumBandTypes; ++t)
            types.add (bandTypeName (t));

        for (int b = 0; b < numEqBands; ++b)
        {
            const juce::String bid = id + "_b" + juce::String (b + 1), bname = name + " Band " + juce::String (b + 1);
            group->addChild (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bid + "_type", 1 }, bname + " Type", types, defaults[b].type));
            group->addChild (makeFloat (bid + "_freq", bname + " Freq", skewed (20.0f, 20000.0f, 1000.0f), defaults[b].freq, hzText));
            group->addChild (makeFloat (bid + "_gain", bname + " Gain", linear (-15.0f, 15.0f), 0.0f, gainText));
            group->addChild (makeFloat (bid + "_q",    bname + " Q",    skewed (0.3f, 6.0f, 1.0f), defaults[b].q, qText));
        }

        // Compressor
        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id + "_comp_on", 1 }, name + " Comp On", false));
        {
            juce::StringArray compTypes;
            for (int t = 0; t < NumCompTypes; ++t) compTypes.add (compTypeName (t));
            group->addChild (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id + "_comp_type", 1 }, name + " Comp Type", compTypes, 0));
        }
        group->addChild (makeFloat (id + "_thr",    name + " Threshold", linear (-60.0f, 0.0f),           -18.0f, dbPlain));
        group->addChild (makeFloat (id + "_ratio",  name + " Ratio",     skewed (1.0f, 20.0f, 4.0f),        4.0f,  ratioText));
        group->addChild (makeFloat (id + "_att",    name + " Attack",    skewed (0.1f, 100.0f, 10.0f),     10.0f,  msText));
        group->addChild (makeFloat (id + "_rel",    name + " Release",   skewed (10.0f, 1000.0f, 150.0f), 120.0f,  msText));
        group->addChild (makeFloat (id + "_makeup", name + " Makeup",    linear (0.0f, 24.0f),              0.0f,  dbPlain));

        // Transient designer
        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id + "_tr_on", 1 }, name + " Transient On", false));
        group->addChild (makeFloat (id + "_tr_att", name + " Transient Attack",  linear (-100.0f, 100.0f), 0.0f, pctSigned));
        group->addChild (makeFloat (id + "_tr_sus", name + " Transient Sustain", linear (-100.0f, 100.0f), 0.0f, pctSigned));

        // Saturation
        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id + "_sat_on", 1 }, name + " Drive On", false));
        {
            juce::StringArray satTypes;
            for (int t = 0; t < NumSatTypes; ++t) satTypes.add (satTypeName (t));
            group->addChild (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id + "_sat_type", 1 }, name + " Drive Type", satTypes, 0));
        }
        group->addChild (makeFloat (id + "_sat_drive", name + " Drive",     linear (0.0f, 36.0f),    6.0f,   dbPlain));
        group->addChild (makeFloat (id + "_sat_mix",   name + " Drive Mix", linear (0.0f, 100.0f),   100.0f, pctText));
        group->addChild (makeFloat (id + "_sat_out",   name + " Drive Out", linear (-24.0f, 12.0f),  0.0f,   dbPlain));

    };

    for (int c = 0; c < NumChannels; ++c)
    {
        const juce::String id (channelId (c)), name (channelName (c));
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (id, name, " | ");

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id + "_vol", 1 }, name + " Volume", volumeRange, 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id + "_pan", 1 }, name + " Pan", juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (panText)));

        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id + "_mute", 1 },  name + " Mute",  false));
        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id + "_solo", 1 },  name + " Solo",  false));
        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id + "_phase", 1 }, name + " Phase", false));
        group->addChild (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { id + "_out", 1 }, name + " Output", outputChoicesFor (c), 0));

        addFx (*group, id, name);

        // ADSR envelope for this mic
        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id + "_env_on", 1 }, name + " Env On", false));
        group->addChild (makeFloat (id + "_env_a", name + " Attack",  skewed (0.0f, 200.0f, 20.0f),    0.0f,   msText));
        group->addChild (makeFloat (id + "_env_d", name + " Decay",   skewed (5.0f, 5000.0f, 400.0f),  500.0f, msText));
        group->addChild (makeFloat (id + "_env_s", name + " Sustain", linear (0.0f, 100.0f),           100.0f, pctText));
        group->addChild (makeFloat (id + "_env_r", name + " Release", skewed (5.0f, 5000.0f, 400.0f),  3000.0f, msText));

        layout.add (std::move (group));
    }

    for (int b = 0; b < NumGroupBuses; ++b)
    {
        const juce::String id (groupBusId (b)), name (groupBusName (b));
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (id, name, " | ");
        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id + "_vol", 1 }, name + " Volume", volumeRange, 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id + "_pan", 1 }, name + " Pan", juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (panText)));
        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id + "_mute", 1 },  name + " Mute",  false));
        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id + "_solo", 1 },  name + " Solo",  false));
        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id + "_phase", 1 }, name + " Phase", false));
        group->addChild (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { id + "_out", 1 }, name + " Output", outputChoices(), 0));
        addFx (*group, id, name);
        layout.add (std::move (group));
    }

    // Kit selectors (e.g. which snare plays on 38/40)
    for (int s = 0; s < numSelectors; ++s)
    {
        juce::StringArray options;
        for (int i = 0; i < selectorNumOptions (s); ++i)
            options.add (selectorOptionName (s, i));
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { selectorId (s), 1 }, selectorName (s), options, 0));
    }

    auto masterGroup = std::make_unique<juce::AudioProcessorParameterGroup> ("master", "Master", " | ");
    masterGroup->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_vol", 1 }, "Master Volume", volumeRange, 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));
    addFx (*masterGroup, "master", "Master");
    masterGroup->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "master_lim_on", 1 }, "Limiter On", false));
    masterGroup->addChild (makeFloat ("master_lim_gain", "Limiter Gain",    linear (0.0f, 24.0f),     0.0f,   dbPlain));
    masterGroup->addChild (makeFloat ("master_lim_ceil", "Limiter Ceiling", linear (-12.0f, 0.0f),   -0.3f,   dbPlain));
    masterGroup->addChild (makeFloat ("master_lim_rel",  "Limiter Release", skewed (5.0f, 1000.0f, 100.0f), 100.0f, msText));
    layout.add (std::move (masterGroup));

    // Envelope links (see linkGroupMaster)
    auto linkGroup = std::make_unique<juce::AudioProcessorParameterGroup> ("envlink", "Envelope links", " | ");
    for (int c = 0; c < sad::NumChannels; ++c)
        if (linkGroupMaster (c) == c)
        {
            if (micsLinkId (c).isNotEmpty())
                linkGroup->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { micsLinkId (c), 1 },
                                         juce::String (c == sad::KickIn ? "Kick" : "Snare") + " Env Link Mics", false));
            linkGroup->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { roomsLinkId (c), 1 },
                                     juce::String (sad::channelName (c)) + " Env Link OH & Rooms", false));
        }
    layout.add (std::move (linkGroup));

    // Sends: how loud each drum plays on the OH and room mics (kick and snare: one set per drum, for all its mics)
    auto sendGroup = std::make_unique<juce::AudioProcessorParameterGroup> ("sends", "Sends", " | ");
    const auto sendRange = juce::NormalisableRange<float> (-60.0f, 6.0f, 0.0f, 2.5f);
    for (int m = 0; m < sad::NumChannels; ++m)
        if (linkGroupMaster (m) == m)
            for (int s = sad::numCloseChannels; s < sad::NumChannels; ++s)
                sendGroup->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { sendId (m, s), 1 },
                    juce::String (m == sad::KickIn ? "Kick" : m == sad::SnareTop ? "Snare" : sad::channelName (m)) + " Send " + sad::channelName (s),
                    sendRange, 0.0f,
                    juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                        { return v <= -59.95f ? juce::String ("-inf") : juce::String (v, 1) + " dB"; })));
    layout.add (std::move (sendGroup));

    // Tune per channel (+/-12 semitones)
    auto tuneGroup = std::make_unique<juce::AudioProcessorParameterGroup> ("tune", "Tune", " | ");
    for (int c = 0; c < sad::NumChannels; ++c)
        tuneGroup->addChild (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { channelTuneId (c), 1 }, juce::String (sad::channelName (c)) + " Tune",
            juce::NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return std::abs (v) < 0.005f ? juce::String ("0 st") : juce::String (v, 2) + " st"; })));
    layout.add (std::move (tuneGroup));

    // Trigger inputs
    juce::StringArray targets;
    for (int a : triggerTargets())
        targets.add (juce::String (slotName (a)).toLowerCase().replace ("snare off", "Snare Off").replace ("snare", "Snare")
                         .replace ("kick", "Kick").replace ("tom", "Tom").replace ("side stick", "Side Stick"));
    auto trigGroup = std::make_unique<juce::AudioProcessorParameterGroup> ("trigger", "Trigger", " | ");
    for (int t = 0; t < numTriggerInputs; ++t)
    {
        const juce::String id = "trig" + juce::String (t + 1), name = "Trigger " + juce::String (t + 1);
        int def = 0;
        const auto tl = triggerTargets();
        for (int i = 0; i < (int) tl.size(); ++i) if (tl[(size_t) i] == slotOf (triggerDefaultTarget (t))) def = i;
        trigGroup->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id + "_on", 1 }, name + " On", false));
        trigGroup->addChild (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id + "_target", 1 }, name + " Drum", targets, def));
        trigGroup->addChild (makeFloat (id + "_thr",   name + " Threshold", linear (-60.0f, 0.0f), -24.0f, dbPlain));
        trigGroup->addChild (makeFloat (id + "_retrig", name + " Retrigger", skewed (5.0f, 250.0f, 40.0f), 40.0f, msText));
        trigGroup->addChild (makeFloat (id + "_dyn",   name + " Dynamics",  linear (6.0f, 60.0f), 30.0f, dbPlain));
        trigGroup->addChild (makeFloat (id + "_close", name + " Gate Close", linear (-60.0f, 0.0f), -40.0f, dbPlain));
        trigGroup->addChild (makeFloat (id + "_thru",  name + " Thru",       volumeRange, -60.0f, dbText));
    }
    layout.add (std::move (trigGroup));

    return layout;
}

//==============================================================================
void GCODrumsProcessor::bindFx (ChannelParams& p, const juce::String& id)
{
    p.eqOn = apvts.getRawParameterValue (id + "_eq_on");
    for (int b = 0; b < numEqBands; ++b)
    {
        const juce::String bid = id + "_b" + juce::String (b + 1);
        auto& band = p.bands[(size_t) b];
        band.type = apvts.getRawParameterValue (bid + "_type");
        band.freq = apvts.getRawParameterValue (bid + "_freq");
        band.gain = apvts.getRawParameterValue (bid + "_gain");
        band.q    = apvts.getRawParameterValue (bid + "_q");
    }
    p.compOn    = apvts.getRawParameterValue (id + "_comp_on");
    p.threshold = apvts.getRawParameterValue (id + "_thr");
    p.ratio     = apvts.getRawParameterValue (id + "_ratio");
    p.attack    = apvts.getRawParameterValue (id + "_att");
    p.release   = apvts.getRawParameterValue (id + "_rel");
    p.makeup    = apvts.getRawParameterValue (id + "_makeup");
    p.compType  = apvts.getRawParameterValue (id + "_comp_type");
    p.trOn      = apvts.getRawParameterValue (id + "_tr_on");
    p.trAttack  = apvts.getRawParameterValue (id + "_tr_att");
    p.trSustain = apvts.getRawParameterValue (id + "_tr_sus");
    p.satOn     = apvts.getRawParameterValue (id + "_sat_on");
    p.satType   = apvts.getRawParameterValue (id + "_sat_type");
    p.satDrive  = apvts.getRawParameterValue (id + "_sat_drive");
    p.satMix    = apvts.getRawParameterValue (id + "_sat_mix");
    p.satOut    = apvts.getRawParameterValue (id + "_sat_out");
}

GCODrumsProcessor::GCODrumsProcessor()
    : AudioProcessor (makeBuses()),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (int c = 0; c < NumChannels; ++c)
    {
        const juce::String id (channelId (c));
        auto& p = params[(size_t) c];
        p.volume = apvts.getRawParameterValue (id + "_vol");
        p.pan    = apvts.getRawParameterValue (id + "_pan");
        p.mute   = apvts.getRawParameterValue (id + "_mute");
        p.solo   = apvts.getRawParameterValue (id + "_solo");
        p.phase  = apvts.getRawParameterValue (id + "_phase");
        p.output = apvts.getRawParameterValue (id + "_out");

        bindFx (p, id);
        p.envOn      = apvts.getRawParameterValue (id + "_env_on");
        p.envAttack  = apvts.getRawParameterValue (id + "_env_a");
        p.envDecay   = apvts.getRawParameterValue (id + "_env_d");
        p.envSustain = apvts.getRawParameterValue (id + "_env_s");
        p.envRelease = apvts.getRawParameterValue (id + "_env_r");
    }
    masterVolume = apvts.getRawParameterValue ("master_vol");
    for (int s = 0; s < numSelectors; ++s)
        selectorParams[(size_t) s] = apvts.getRawParameterValue (selectorId (s));

    limOn      = apvts.getRawParameterValue ("master_lim_on");
    limGain    = apvts.getRawParameterValue ("master_lim_gain");
    limCeil    = apvts.getRawParameterValue ("master_lim_ceil");
    limRelease = apvts.getRawParameterValue ("master_lim_rel");

    for (int a = 0; a < NumArticulations; ++a)
        if (a == 0)
            for (int c = 0; c < sad::NumChannels; ++c)
                chTuneParams[(size_t) c] = apvts.getRawParameterValue (channelTuneId (c));
    for (int c = 0; c < sad::NumChannels; ++c)
        if (linkGroupMaster (c) == c)
        {
            if (micsLinkId (c).isNotEmpty())
                micsLinkParams[(size_t) c] = apvts.getRawParameterValue (micsLinkId (c));
            roomsLinkParams[(size_t) c] = apvts.getRawParameterValue (roomsLinkId (c));
            for (int s = sad::numCloseChannels; s < sad::NumChannels; ++s)
                sendParams[(size_t) c][(size_t) s] = apvts.getRawParameterValue (sendId (c, s));
        }

    for (int t = 0; t < numTriggerInputs; ++t)
    {
        const juce::String id = "trig" + juce::String (t + 1);
        auto& tp = trigParams[(size_t) t];
        tp.on     = apvts.getRawParameterValue (id + "_on");
        tp.target = apvts.getRawParameterValue (id + "_target");
        tp.thr    = apvts.getRawParameterValue (id + "_thr");
        tp.retrig = apvts.getRawParameterValue (id + "_retrig");
        tp.dyn    = apvts.getRawParameterValue (id + "_dyn");
        tp.close  = apvts.getRawParameterValue (id + "_close");
        tp.thru   = apvts.getRawParameterValue (id + "_thru");
    }
    bindFx (masterFxParams, "master");

    for (int b = 0; b < NumGroupBuses; ++b)
    {
        const juce::String id (groupBusId (b));
        auto& p = busParams[(size_t) b];
        p.volume = apvts.getRawParameterValue (id + "_vol");
        p.pan    = apvts.getRawParameterValue (id + "_pan");
        p.mute   = apvts.getRawParameterValue (id + "_mute");
        p.solo   = apvts.getRawParameterValue (id + "_solo");
        p.phase  = apvts.getRawParameterValue (id + "_phase");
        p.output = apvts.getRawParameterValue (id + "_out");
        bindFx (p, id);
    }

    analyzerBuffer.assign ((size_t) analyzerFifo.getTotalSize(), 0.0f);

    for (auto& a : lastRoundRobin)
        a.fill (-1);

    juce::PropertiesFile::Options opts;
    opts.applicationName     = sad::settingsName();
    opts.folderName          = sad::settingsName();
    opts.filenameSuffix      = "settings";
    opts.osxLibrarySubFolder = "Application Support";
    globalSettings = std::make_unique<juce::PropertiesFile> (opts);

    uiScale.store ((float) globalSettings->getDoubleValue ("uiScale", 0.7));

    originalSet = globalSettings->getValue ("sampleSet") == "Original";
    const auto saved = globalSettings->getValue ("samplesPath");
    // a saved folder that no longer exists falls back to the default (where the installer puts the samples)
    const juce::File savedFolder (saved.isNotEmpty() ? juce::File (saved) : juce::File());
    setSamplesFolder (savedFolder.isDirectory() ? savedFolder : defaultSamplesFolder());

    startTimer (250);
}

GCODrumsProcessor::~GCODrumsProcessor()
{
    stopTimer();
    if (loader != nullptr)
        loader->cancel();
    loader.reset();
}

juce::File GCODrumsProcessor::defaultSamplesFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory)
               .getChildFile (sad::settingsName()).getChildFile ("Samples");
}

//==============================================================================
void GCODrumsProcessor::setSamplesFolder (const juce::File& folder)
{
    samplesFolder = folder;
    if (globalSettings != nullptr && folder.isDirectory())
    {
        globalSettings->setValue ("samplesPath", folder.getFullPathName());
        globalSettings->saveIfNeeded();
    }
    startLoading (folder);
}

juce::File GCODrumsProcessor::getSamplesFolder() const { return samplesFolder; }

juce::String GCODrumsProcessor::getStatusText() const
{
    if (loading)
        return "Loading samples...";
    const juce::ScopedLock sl (statusLock);
    return status;
}

juce::File GCODrumsProcessor::findSetFolder (const juce::File& folder, const juce::String& name)
{
    for (const auto& d : folder.findChildFiles (juce::File::findDirectories, false))
        if (d.getFileName().equalsIgnoreCase (name))
            return d;
    return {};
}

bool GCODrumsProcessor::hasBothSampleSets() const
{
    return findSetFolder (samplesFolder, "Normalized Samples").isDirectory()
        && findSetFolder (samplesFolder, "Original Samples").isDirectory();
}

void GCODrumsProcessor::setOriginalSampleSet (bool original)
{
    if (originalSet.exchange (original) == original)
        return;
    if (globalSettings != nullptr)
    {
        globalSettings->setValue ("sampleSet", original ? "Original" : "Normalized");
        globalSettings->saveIfNeeded();
    }
    startLoading (samplesFolder);
}

void GCODrumsProcessor::startLoading (const juce::File& chosenFolder)
{
    auto folder = chosenFolder;
    if (hasBothSampleSets())
        folder = findSetFolder (chosenFolder, originalSet.load() ? "Original Samples" : "Normalized Samples");

    if (loader != nullptr)
        loader->cancel();

    loading = true;
    loader = std::make_unique<LoaderThread> (*this, folder, getSampleOverrides());
    samplesRevision.fetch_add (1);
    loader->startThread (juce::Thread::Priority::low);
}

void GCODrumsProcessor::timerCallback()
{
    updateLatency();

    // Free libraries that the audio thread no longer uses.
    const juce::SpinLock::ScopedLockType swap (swapLock);
    const juce::ScopedLock sl (ownedLock);
    auto* inUse = libraryInUse.load();
    auto* pending = pendingLibrary.load();

    ownedLibraries.erase (std::remove_if (ownedLibraries.begin(), ownedLibraries.end(),
                                          [&] (const std::unique_ptr<Library>& l)
                                          { return l.get() != inUse && l.get() != pending; }),
                          ownedLibraries.end());
}

void GCODrumsProcessor::installPendingLibrary()
{
    if (pendingLibrary.load() == nullptr)
        return;

    const juce::SpinLock::ScopedTryLockType lock (swapLock);
    if (! lock.isLocked())
        return;   // try again next block

    if (auto* lib = pendingLibrary.exchange (nullptr))
    {
        currentLibrary = lib;
        libraryInUse.store (lib);

        for (auto& v : voices)
            v.stop();
        for (auto& a : lastRoundRobin)
            a.fill (-1);
    }
}

//==============================================================================
void GCODrumsProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    hostSampleRate = sampleRate;
    for (auto& b : channelBuffers)
        b.setSize (2, juce::jmax (samplesPerBlock, 512), false, true, false);

    lastGainL.fill (0.0f);
    lastGainR.fill (0.0f);

    const int maxBlock = juce::jmax (samplesPerBlock, 512);
    for (auto& fx : channelFx)
        fx.prepare (sampleRate, maxBlock);
    masterFx.prepare (sampleRate, maxBlock);
    limiter.prepare (sampleRate);
    for (auto& b : trigInputs)
        b.setSize (1, maxBlock, false, true, false);
    thruBuffer.setSize (2, maxBlock, false, true, false);
    for (auto& st : trigState)
        st = {};
    pendingOffs.clear();
    pendingOffs.reserve (64);
    for (auto& fx : busFx)
        fx.prepare (sampleRate, maxBlock);
    for (auto& b : busBuffers)
        b.setSize (2, juce::jmax (samplesPerBlock, 512), false, true, false);
    lastBusGainL.fill (0.0f);
    lastBusGainR.fill (0.0f);
    lastMasterGain = 0.0f;

    for (auto& v : voices)
        v.stop();
}

bool GCODrumsProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    for (auto& in : layouts.inputBuses)   // trigger inputs: off, mono or stereo
        if (! in.isDisabled() && in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
            return false;

    if (layouts.outputBuses.isEmpty() || layouts.outputBuses[0] != juce::AudioChannelSet::stereo())
        return false;

    for (int i = 1; i < layouts.outputBuses.size(); ++i)
    {
        const auto& set = layouts.outputBuses.getReference (i);
        if (! set.isDisabled() && set != juce::AudioChannelSet::stereo())
            return false;
    }

    return true;
}

//==============================================================================
void GCODrumsProcessor::triggerFromUI (int note, int velocity)
{
    const auto scope = padFifo.write (1);
    if (scope.blockSize1 > 0) padEvents[(size_t) scope.startIndex1] = { note, velocity };
    if (scope.blockSize2 > 0) padEvents[(size_t) scope.startIndex2] = { note, velocity };
}

void GCODrumsProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();

    // Trigger inputs share the buffer with the outputs: read them before clearing.
    anyTrigger = readTriggerInputs (buffer, numSamples);
    buffer.clear();

    if (numSamples <= 0)
        return;

    installPendingLibrary();

    // Audio triggers become MIDI notes too (so they also reach MIDI out), plus their note-offs.
    if (anyTrigger)
        detectTriggers (midi, numSamples);
    flushPendingNoteOffs (midi, numSamples);

    // Pad hits from the UI become real MIDI, so they also reach MIDI out (GM drum channel 10).
    {
        const auto scope = padFifo.read (padFifo.getNumReady());
        auto addPad = [&] (int index)
        {
            const auto [note, vel] = padEvents[(size_t) index];
            midi.addEvent (juce::MidiMessage::noteOn (10, note, (juce::uint8) vel), 0);
            midi.addEvent (juce::MidiMessage::noteOff (10, note), numSamples - 1);
        };
        for (int i = 0; i < scope.blockSize1; ++i) addPad (scope.startIndex1 + i);
        for (int i = 0; i < scope.blockSize2; ++i) addPad (scope.startIndex2 + i);
    }

    for (auto& b : channelBuffers)
    {
        if (b.getNumSamples() < numSamples)
            b.setSize (2, numSamples, false, false, true);
        b.clear (0, numSamples);
    }
    for (auto& b : busBuffers)
    {
        if (b.getNumSamples() < numSamples)
            b.setSize (2, numSamples, false, false, true);
        b.clear (0, numSamples);
    }
    for (int c = 0; c < NumChannels; ++c)
    {
        envCache[(size_t) c] = getEnvSettings (envSourceChannel (c));
        roomsLinked[(size_t) c] = roomsLinkParams[(size_t) c] != nullptr && roomsLinkParams[(size_t) c]->load() > 0.5f;
        for (int s = 0; s < NumChannels; ++s)
        {
            const auto* p = sendParams[(size_t) c][(size_t) s];
            sendGains[(size_t) c][(size_t) s] = p == nullptr ? 1.0f : juce::Decibels::decibelsToGain (p->load(), -59.95f);
        }
    }

    // Sample-accurate: render up to each MIDI event, then handle it.
    // The MIDI buffer is left untouched, so everything that comes in goes out (MIDI thru).
    int pos = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (0, numSamples, meta.samplePosition);
        if (t > pos)
        {
            renderVoices (pos, t - pos);
            pos = t;
        }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples)
        renderVoices (pos, numSamples - pos);

    mixToOutputs (buffer, numSamples);
}

void GCODrumsProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())   // any MIDI channel; velocity 0 is already a note-off
    {
        int art = articulationForNote (m.getNoteNumber());
        int row = 0;
        if (const int s = selectorOf (art, row); s >= 0)   // e.g. the snare chosen in the selector
            art = selectorOption (s, juce::jlimit (0, selectorNumOptions (s) - 1, (int) selectorParams[(size_t) s]->load()), row);
        if (art >= 0)
            trigger (art, m.getVelocity(), m.getNoteNumber());
    }
    else if (m.isNoteOff())
    {
        // Starts the ADSR release of the hits played by this note.
        for (auto& v : voices)
            if (v.isActive() && v.note == m.getNoteNumber() && v.releaseAt < 0.0)
                v.releaseAt = v.position / (v.hit->sampleRate * v.pitch);
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        for (auto& v : voices)
            if (v.isActive() && ! v.releasing)
            {
                v.releasing = true;
                v.fadeStep = 1.0f / (float) juce::jmax (1.0, 0.02 * hostSampleRate);
            }
    }
}

void GCODrumsProcessor::trigger (int art, int velocity, int note)
{
    auto* lib = currentLibrary;
    if (lib == nullptr)
        return;

    const auto& layers = lib->articulations[(size_t) art].layers;
    const int numLayers = (int) layers.size();
    if (numLayers == 0)
        return;

    velocity = juce::jlimit (1, 127, velocity);
    const int layer = layerForVelocity (velocity, numLayers);
    // a layer with no hits left (every slot empty): the nearest layer that has some, softer first
    int playLayer = layer;
    for (int d = 1; layers[(size_t) playLayer].roundRobins.empty() && d < numLayers; ++d)
    {
        if (layer - d >= 0 && ! layers[(size_t) (layer - d)].roundRobins.empty())      playLayer = layer - d;
        else if (layer + d < numLayers && ! layers[(size_t) (layer + d)].roundRobins.empty()) playLayer = layer + d;
    }
    const auto& rrs = layers[(size_t) playLayer].roundRobins;
    const int numRR = (int) rrs.size();

    // Random round robin that never repeats the previous one.
    int& last = lastRoundRobin[(size_t) art][(size_t) juce::jmin (playLayer, 31)];
    int rr = 0;
    if (numRR > 1)
    {
        rr = random.nextInt (last >= 0 && last < numRR ? numRR - 1 : numRR);
        if (last >= 0 && rr >= last) ++rr;
    }
    last = rr;

    // Smooth the steps between layers: soften the hit toward the bottom of its range.
    const int lo = layer == 0 ? 1 : layerUpperLimit (layer - 1, numLayers) + 1;
    const int hi = layerUpperLimit (layer, numLayers);
    const float t = hi > lo ? (float) (velocity - lo) / (float) (hi - lo) : 1.0f;
    const float rangeDb = layer == 0 ? 12.0f : 3.0f;
    const float gain = juce::Decibels::decibelsToGain (-rangeDb * (1.0f - t));

    // Keep at most N ringing hits per drum: fade the oldest out quickly.
    const float stealFade = 1.0f / (float) juce::jmax (1.0, 0.005 * hostSampleRate);
    int sameArt = 0;
    Voice* oldestSame = nullptr;
    for (auto& v : voices)
        if (v.isActive() && v.articulation == art && ! v.releasing)
        {
            ++sameArt;
            if (oldestSame == nullptr || v.startedAt < oldestSame->startedAt)
                oldestSame = &v;
        }
    if (sameArt >= maxVoicesPerArticulation && oldestSame != nullptr)
    {
        oldestSame->releasing = true;
        oldestSame->fadeStep = stealFade;
    }

    Voice* slot = nullptr;
    for (auto& v : voices)
        if (! v.isActive()) { slot = &v; break; }

    if (slot == nullptr)
        for (auto& v : voices)
            if (slot == nullptr || v.startedAt < slot->startedAt)
                slot = &v;

    slot->hit = &rrs[(size_t) rr];
    slot->position = 0.0;
    slot->gain = gain;
    slot->articulation = art;
    slot->note = note;
    slot->releaseAt = -1.0;
    slot->pitch = 1.0;
    double minRatio = 1.0;
    slot->owner = ownerChannel (art);
    const double ownerTune = slot->owner >= 0 ? (double) chTuneParams[(size_t) slot->owner]->load() : 0.0;
    for (int c = 0; c < sad::NumChannels; ++c)
    {
        // OH and rooms: their own tune plus the drum's (so they stay with its close mic)
        const double st = (double) chTuneParams[(size_t) c]->load() + (c >= sad::numCloseChannels ? ownerTune : 0.0);
        const double r = std::pow (2.0, st / 12.0);
        slot->chRatio[(size_t) c] = r;
        if (slot->hit->mics[(size_t) c] != nullptr)
            minRatio = juce::jmin (minRatio, r);
    }
    slot->endPos = slot->hit->length / minRatio;
    slot->startedAt = ++voiceClock;
    slot->releasing = false;
    slot->fade = 1.0f;
    slot->fadeStep = 0.0f;

    hitCounters[(size_t) art].fetch_add (1);
}

//==============================================================================
static inline float sampleAt (const float* d, int len, int i) noexcept
{
    return (i >= 0 && i < len) ? d[i] : 0.0f;
}

static inline float hermite (const float* d, int len, double pos) noexcept
{
    const int i = (int) pos;
    const float t = (float) (pos - i);
    const float xm1 = sampleAt (d, len, i - 1), x0 = sampleAt (d, len, i),
                x1  = sampleAt (d, len, i + 1), x2 = sampleAt (d, len, i + 2);
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * t + c2) * t + c1) * t + x0;
}

void GCODrumsProcessor::renderVoices (int start, int num)
{
    for (auto& v : voices)
        if (v.isActive())
            renderVoice (v, start, num);
}

void GCODrumsProcessor::renderVoice (Voice& v, int start, int num)
{
    const auto& hit = *v.hit;
    const double inc = hit.sampleRate / hostSampleRate * v.pitch;   // tune: all mics of the hit together

    for (int c = 0; c < NumChannels; ++c)
    {
        const auto* src = hit.mics[(size_t) c].get();
        if (src == nullptr)
            continue;

        const int len = src->getNumSamples();
        const float* s0 = src->getReadPointer (0);
        const float* s1 = src->getNumChannels() > 1 ? src->getReadPointer (1) : s0;
        float* outL = channelBuffers[(size_t) c].getWritePointer (0, start);
        float* outR = channelBuffers[(size_t) c].getWritePointer (1, start);

        const double rC = v.chRatio[(size_t) c];
        const double incC = inc * rC;
        const bool exactC = std::abs (incC - 1.0) < 1.0e-12;
        double p = v.position * rC;
        float fade = v.fade;

        // ADSR: evaluated every 16 samples and interpolated in between.
        const auto& env = envCache[(size_t) c];
        // OH & rooms linked to the drum: its envelope too
        // send: how loud this drum plays on this OH / room mic
        const float sendGain = (c >= sad::numCloseChannels && v.owner >= 0) ? sendGains[(size_t) v.owner][(size_t) c] : 1.0f;
        if (sendGain <= 0.0f)
            continue;
        const sad::EnvSettings* env2 = (c >= sad::numCloseChannels && v.owner >= 0 && roomsLinked[(size_t) v.owner]
                                        && envCache[(size_t) v.owner].on) ? &envCache[(size_t) v.owner] : nullptr;
        // envelope time runs in output time, so tune does not change the ADSR timing
        const double t0 = v.position / (hit.sampleRate * v.pitch), dt = 1.0 / hostSampleRate;
        float envA = 1.0f, envB = 1.0f;
        const bool anyEnv = env.on || env2 != nullptr;

        for (int i = 0; i < num; ++i)
        {
            if (p >= len)
                break;

            float envGain = 1.0f;
            if (anyEnv)
            {
                const int k = i & 15;
                if (k == 0)
                {
                    auto both = [&] (double t)
                    {
                        return (env.on ? env.at (t, v.releaseAt) : 1.0f) * (env2 != nullptr ? env2->at (t, v.releaseAt) : 1.0f);
                    };
                    envA = both (t0 + i * dt);
                    envB = both (t0 + juce::jmin (i + 16, num) * dt);
                }
                envGain = envA + (envB - envA) * (float) k / 16.0f;
            }

            const float g = v.gain * sendGain * fade * envGain;
            if (exactC)
            {
                const int idx = (int) p;
                outL[i] += s0[idx] * g;
                outR[i] += s1[idx] * g;
            }
            else
            {
                const float a = hermite (s0, len, p);
                outL[i] += a * g;
                outR[i] += (s1 == s0 ? a : hermite (s1, len, p)) * g;
            }

            p += incC;
            if (v.releasing)
            {
                fade -= v.fadeStep;
                if (fade <= 0.0f)
                    break;
            }
        }
    }

    v.position += inc * num;
    if (v.releasing)
    {
        v.fade -= v.fadeStep * (float) num;
        if (v.fade <= 0.0f)
            v.stop();
    }
    if (v.position >= v.endPos)
        v.stop();
}

//==============================================================================
void GCODrumsProcessor::routeTo (juce::AudioBuffer<float>& buffer, int outputIndex, const juce::AudioBuffer<float>& src, int numSamples)
{
    // Main, or a direct output (falls back to Main if that output is not enabled in the host).
    int bus = outputIndex;
    if (bus <= 0 || bus >= getBusCount (false) || ! getBus (false, bus)->isEnabled())
        bus = 0;

    auto dest = getBusBuffer (buffer, false, bus);
    if (dest.getNumChannels() == 0)
        return;

    dest.addFrom (0, 0, src, 0, 0, numSamples);
    dest.addFrom (juce::jmin (1, dest.getNumChannels() - 1), 0, src, 1, 0, numSamples);
}

void GCODrumsProcessor::applyStripGain (juce::AudioBuffer<float>& b, int numSamples, const ChannelParams& p,
                                        bool audible, float& lastL, float& lastR)
{
    const float volDb = p.volume->load();
    float g = (! audible || p.mute->load() > 0.5f || volDb <= -60.0f) ? 0.0f : juce::Decibels::decibelsToGain (volDb);
    if (p.phase->load() > 0.5f)
        g = -g;

    // Balance-style pan: centre leaves both sides at unity.
    const float pan = p.pan->load();
    const float gL = g * (pan > 0.0f ? 1.0f - pan : 1.0f);
    const float gR = g * (pan < 0.0f ? 1.0f + pan : 1.0f);

    b.applyGainRamp (0, 0, numSamples, lastL, gL);
    b.applyGainRamp (1, 0, numSamples, lastR, gR);
    lastL = gL;
    lastR = gR;
}

void GCODrumsProcessor::mixToOutputs (juce::AudioBuffer<float>& buffer, int numSamples)
{
    // Solo: a soloed channel or bus is heard; soloing a bus also lets its channels through,
    // and soloing a channel also lets its bus through.
    std::array<bool, NumGroupBuses> busSolo {}, memberSolo {};
    bool anySolo = false;
    for (int c = 0; c < NumChannels; ++c)
        if (params[(size_t) c].solo->load() > 0.5f)
        {
            anySolo = true;
            if (const int gb = groupBusForChannel (c); gb >= 0)
                memberSolo[(size_t) gb] = true;
        }
    for (int b = 0; b < NumGroupBuses; ++b)
        if (busParams[(size_t) b].solo->load() > 0.5f)
            anySolo = busSolo[(size_t) b] = true;

    auto processFx = [&] (sad::ChannelFx& fx, int target, juce::AudioBuffer<float>& b)
    {
        const auto s = getFxSettings (target);
        if (s.eqOn || s.compOn || s.trOn || s.satOn)
        {
            const float gr = fx.process (b, numSamples, s);
            auto& grm = gainReduction[(size_t) target];
            if (gr > grm.load())
                grm.store (gr);
        }
        if (analyzerTarget.load() == target)
            pushAnalyzer (b, numSamples);
    };

    auto meterPeak = [&] (const juce::AudioBuffer<float>& b, std::atomic<float>& meter)
    {
        const float peak = juce::jmax (b.getMagnitude (0, 0, numSamples), b.getMagnitude (1, 0, numSamples));
        if (peak > meter.load())
            meter.store (peak);
    };

    for (int c = 0; c < NumChannels; ++c)
    {
        const auto& p = params[(size_t) c];
        auto& cb = channelBuffers[(size_t) c];
        const int gb = groupBusForChannel (c);

        processFx (channelFx[(size_t) c], c, cb);   // inserts are pre-fader

        const bool audible = ! anySolo || p.solo->load() > 0.5f || (gb >= 0 && busSolo[(size_t) gb]);
        applyStripGain (cb, numSamples, p, audible, lastGainL[(size_t) c], lastGainR[(size_t) c]);
        meterPeak (cb, channelMeters[(size_t) c]);

        const int out = (int) p.output->load();
        if (out == 0 && gb >= 0)
        {
            auto& bb = busBuffers[(size_t) gb];
            bb.addFrom (0, 0, cb, 0, 0, numSamples);
            bb.addFrom (1, 0, cb, 1, 0, numSamples);
        }
        else
        {
            routeTo (buffer, out, cb, numSamples);
        }
    }

    for (int b = 0; b < NumGroupBuses; ++b)
    {
        const auto& p = busParams[(size_t) b];
        auto& bb = busBuffers[(size_t) b];

        processFx (busFx[(size_t) b], busFxIndex (b), bb);

        const bool audible = ! anySolo || busSolo[(size_t) b] || memberSolo[(size_t) b];
        applyStripGain (bb, numSamples, p, audible, lastBusGainL[(size_t) b], lastBusGainR[(size_t) b]);
        meterPeak (bb, busMeters[(size_t) b]);
        routeTo (buffer, (int) p.output->load(), bb, numSamples);
    }

    auto main = getBusBuffer (buffer, false, 0);

    // Trigger inputs mixed in ("thru"), before the master inserts.
    if (anyTrigger && main.getNumChannels() >= 2)
        for (int ch = 0; ch < 2; ++ch)
            main.addFrom (ch, 0, thruBuffer, ch, 0, numSamples);

    // Master inserts (before the master fader).
    const auto mfx = getFxSettings (masterFxIndex);
    if ((mfx.eqOn || mfx.compOn || mfx.trOn || mfx.satOn) && main.getNumChannels() >= 2)
    {
        const float gr = masterFx.process (main, numSamples, mfx);
        auto& grm = gainReduction[(size_t) masterFxIndex];
        if (gr > grm.load())
            grm.store (gr);
    }
    if (analyzerTarget.load() == masterFxIndex && main.getNumChannels() >= 2)
        pushAnalyzer (main, numSamples);
    const float mv = masterVolume->load();
    const float mg = mv <= -60.0f ? 0.0f : juce::Decibels::decibelsToGain (mv);
    main.applyGainRamp (0, numSamples, lastMasterGain, mg);
    lastMasterGain = mg;

    // Master limiter (last). Its lookahead is reported as latency while it is on.
    if (limOn->load() > 0.5f && main.getNumChannels() >= 2)
    {
        const float gr = limiter.process (main, numSamples, limGain->load(), limCeil->load(), limRelease->load());
        if (gr > limiterGr.load())
            limiterGr.store (gr);
    }

    const float mpeak = main.getNumChannels() > 0 ? main.getMagnitude (0, numSamples) : 0.0f;
    if (mpeak > masterMeter.load())
        masterMeter.store (mpeak);
}

int GCODrumsProcessor::linkGroupMaster (int c)
{
    if (c < 0 || c >= sad::numCloseChannels) return -1;
    if (sad::channelFeedsKickBus (c))  return sad::KickIn;
    if (sad::channelFeedsSnareBus (c)) return sad::SnareTop;
    return c;
}

int GCODrumsProcessor::ownerChannel (int art)
{
    for (int c = 0; c < sad::numCloseChannels; ++c)
        if (sad::drumUsesChannel (art, c))
            return linkGroupMaster (c);
    return -1;
}

juce::String GCODrumsProcessor::micsLinkId (int master)
{
    if (master == sad::KickIn)   return "kick_env_link_mics";
    if (master == sad::SnareTop) return "snare_env_link_mics";
    return {};
}

juce::String GCODrumsProcessor::sendId (int master, int shared)
{
    return juce::String (sad::channelId (master)) + "_send_" + sad::channelId (shared);
}

juce::String GCODrumsProcessor::roomsLinkId (int master)
{
    return juce::String (sad::channelId (master)) + "_env_link_rooms";
}

int GCODrumsProcessor::envSourceChannel (int c) const
{
    const int m = linkGroupMaster (c);
    if (m >= 0 && m != c && micsLinkParams[(size_t) m] != nullptr && micsLinkParams[(size_t) m]->load() > 0.5f)
        return m;
    return c;
}

sad::EnvSettings GCODrumsProcessor::getEnvSettings (int ch) const
{
    const auto& p = params[(size_t) ch];
    sad::EnvSettings e;
    e.on        = p.envOn->load() > 0.5f;
    e.attackMs  = p.envAttack->load();
    e.decayMs   = p.envDecay->load();
    e.sustain   = p.envSustain->load() * 0.01f;
    e.releaseMs = p.envRelease->load();
    return e;
}

void GCODrumsProcessor::pushAnalyzer (const juce::AudioBuffer<float>& b, int numSamples)
{
    const auto scope = analyzerFifo.write (juce::jmin (numSamples, analyzerFifo.getFreeSpace()));
    const float* l = b.getReadPointer (0);
    const float* r = b.getReadPointer (b.getNumChannels() > 1 ? 1 : 0);
    for (int i = 0; i < scope.blockSize1; ++i) analyzerBuffer[(size_t) (scope.startIndex1 + i)] = 0.5f * (l[i] + r[i]);
    for (int i = 0; i < scope.blockSize2; ++i)
    {
        const int j = scope.blockSize1 + i;
        analyzerBuffer[(size_t) (scope.startIndex2 + i)] = 0.5f * (l[j] + r[j]);
    }
}

int GCODrumsProcessor::readAnalyzer (float* dest, int maxSamples)
{
    const auto scope = analyzerFifo.read (juce::jmin (maxSamples, analyzerFifo.getNumReady()));
    for (int i = 0; i < scope.blockSize1; ++i) dest[i] = analyzerBuffer[(size_t) (scope.startIndex1 + i)];
    for (int i = 0; i < scope.blockSize2; ++i) dest[scope.blockSize1 + i] = analyzerBuffer[(size_t) (scope.startIndex2 + i)];
    return scope.blockSize1 + scope.blockSize2;
}

void GCODrumsProcessor::setAnalyzerTarget (int target)
{
    analyzerTarget.store (target);
    analyzerFifo.reset();
}

sad::FxSettings GCODrumsProcessor::getFxSettings (int ch) const
{
    const auto& p = ch == masterFxIndex ? masterFxParams
                  : ch > masterFxIndex ? busParams[(size_t) (ch - masterFxIndex - 1)]
                                       : params[(size_t) ch];
    sad::FxSettings s;
    s.eqOn      = p.eqOn->load() > 0.5f;
    for (int b = 0; b < numEqBands; ++b)
    {
        const auto& src = p.bands[(size_t) b];
        auto& dst = s.bands[(size_t) b];
        dst.type = juce::jlimit (0, NumBandTypes - 1, (int) src.type->load());
        dst.freq = src.freq->load();
        dst.gain = src.gain->load();
        dst.q    = src.q->load();
    }
    s.compOn    = p.compOn->load() > 0.5f;
    s.threshold = p.threshold->load();
    s.ratio     = p.ratio->load();
    s.attackMs  = p.attack->load();
    s.releaseMs = p.release->load();
    s.makeup    = p.makeup->load();
    s.compType  = juce::jlimit (0, NumCompTypes - 1, (int) p.compType->load());
    s.trOn      = p.trOn->load() > 0.5f;
    s.trAttack  = p.trAttack->load();
    s.trSustain = p.trSustain->load();
    s.satOn     = p.satOn->load() > 0.5f;
    s.satType   = juce::jlimit (0, NumSatTypes - 1, (int) p.satType->load());
    s.satDrive  = p.satDrive->load();
    s.satMix    = p.satMix->load();
    s.satOut    = p.satOut->load();
    return s;
}

//==============================================================================
juce::String GCODrumsProcessor::channelTuneId (int channel)
{
    return "tune_ch" + juce::String (channel + 1);
}

juce::File GCODrumsProcessor::getPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile (juce::String (sad::settingsName()) + " Presets");
}

void GCODrumsProcessor::savePreset (const juce::File& f)
{
    f.getParentDirectory().createDirectory();
    if (auto xml = apvts.copyState().createXml())
        xml->writeTo (f);
}

bool GCODrumsProcessor::loadPreset (const juce::File& f)
{
    auto xml = juce::parseXML (f);
    if (xml == nullptr)
        return false;
    auto st = juce::ValueTree::fromXml (*xml);
    if (! st.isValid() || ! st.hasType (apvts.state.getType()))
        return false;
    apvts.replaceState (st);
    startLoading (samplesFolder);   // the preset's own samples (SAMPLES page)
    return true;
}

//==============================================================================
// SAMPLES page: per-cell overrides, kept in the state (sessions and presets) as
// <SAMPLES><SAMPLE drum="KIK" ch="kickin" v="1" rr="1" path="..."/></SAMPLES>
static const juce::Identifier samplesTreeId ("SAMPLES"), sampleId ("SAMPLE");

static int articulationForPrefix (const juce::String& p)
{
    for (int a = 0; a < sad::NumArticulations; ++a)
        if (p.equalsIgnoreCase (sad::articulationPrefix (a)))
            return a;
    return -1;
}

static int channelForId (const juce::String& id)
{
    for (int c = 0; c < sad::NumChannels; ++c)
        if (id == sad::channelId (c))
            return c;
    return -1;
}

static juce::ValueTree findCell (const juce::ValueTree& tree, int ch, int art, int layer, int rr)
{
    for (auto child : tree)
        if (child.hasType (sampleId)
            && articulationForPrefix (child.getProperty ("drum").toString()) == art
            && channelForId (child.getProperty ("ch").toString()) == ch
            && (int) child.getProperty ("v") == layer + 1
            && (int) child.getProperty ("rr") == rr + 1)
            return child;
    return {};
}

void GCODrumsProcessor::setCellSample (int ch, int art, int layer, int rr, const juce::File& file)
{
    setCellSamples ({ { art, ch, layer, rr, file } });
}

void GCODrumsProcessor::setCellEmpty (int ch, int art, int layer, int rr)
{
    setCellSamples ({ { art, ch, layer, rr, {}, true } });
}

bool GCODrumsProcessor::isCellEmpty (int ch, int art, int layer, int rr) const
{
    const auto cell = findCell (apvts.state.getChildWithName (samplesTreeId), ch, art, layer, rr);
    return cell.isValid() && (bool) cell.getProperty ("empty");
}

void GCODrumsProcessor::setCellSamples (const std::vector<sad::SampleOverride>& list)
{
    if (list.empty())
        return;
    auto tree = apvts.state.getOrCreateChildWithName (samplesTreeId, nullptr);
    for (const auto& o : list)
        writeCell (tree, o.channel, o.articulation, o.layer, o.roundRobin, o.file, o.empty);
    startLoading (samplesFolder);
}

void GCODrumsProcessor::writeCell (juce::ValueTree tree, int ch, int art, int layer, int rr, const juce::File& file, bool empty)
{
    auto cell = findCell (tree, ch, art, layer, rr);
    if (cell.isValid())
        tree.removeChild (cell, nullptr);
    if (empty || file.existsAsFile())
    {
        juce::ValueTree t (sampleId);
        t.setProperty ("drum", sad::articulationPrefix (art), nullptr);
        t.setProperty ("ch", sad::channelId (ch), nullptr);
        t.setProperty ("v", layer + 1, nullptr);
        t.setProperty ("rr", rr + 1, nullptr);
        if (empty)
            t.setProperty ("empty", true, nullptr);
        else
            t.setProperty ("path", file.getFullPathName(), nullptr);
        tree.appendChild (t, nullptr);
    }
}

juce::File GCODrumsProcessor::getCellSample (int ch, int art, int layer, int rr) const
{
    const auto cell = findCell (apvts.state.getChildWithName (samplesTreeId), ch, art, layer, rr);
    return cell.isValid() && ! (bool) cell.getProperty ("empty") ? juce::File (cell.getProperty ("path").toString()) : juce::File();
}

void GCODrumsProcessor::clearCellSamples (int ch, int art)
{
    auto tree = apvts.state.getChildWithName (samplesTreeId);
    bool changed = false;
    for (int i = tree.getNumChildren(); --i >= 0;)
    {
        const auto child = tree.getChild (i);
        if (channelForId (child.getProperty ("ch").toString()) == ch
            && (art < 0 || articulationForPrefix (child.getProperty ("drum").toString()) == art))
        {
            tree.removeChild (i, nullptr);
            changed = true;
        }
    }
    if (changed)
        startLoading (samplesFolder);
}

std::vector<sad::SampleOverride> GCODrumsProcessor::getSampleOverrides() const
{
    std::vector<sad::SampleOverride> list;
    for (const auto& child : apvts.state.getChildWithName (samplesTreeId))
    {
        sad::SampleOverride o;
        o.articulation = articulationForPrefix (child.getProperty ("drum").toString());
        o.channel = channelForId (child.getProperty ("ch").toString());
        o.layer = (int) child.getProperty ("v") - 1;
        o.roundRobin = (int) child.getProperty ("rr") - 1;
        o.empty = (bool) child.getProperty ("empty");
        if (! o.empty && child.getProperty ("path").toString().isNotEmpty())
            o.file = juce::File (child.getProperty ("path").toString());
        if (! o.empty && o.file == juce::File())
            continue;
        if (o.articulation >= 0 && o.channel >= 0 && o.layer >= 0 && o.roundRobin >= 0)
            list.push_back (o);
    }
    return list;
}

juce::String GCODrumsProcessor::sampleOverridesKey (const juce::ValueTree& state)
{
    const auto tree = state.getChildWithName (samplesTreeId);
    return tree.isValid() ? tree.toXmlString() : juce::String();
}

juce::File GCODrumsProcessor::getLibraryFile (int ch, int art, int layer, int rr) const
{
    const juce::ScopedLock sl (statusLock);
    const auto it = libraryFiles.find ({ art, ch, layer, rr });
    return it != libraryFiles.end() ? it->second : juce::File();
}

std::vector<int> GCODrumsProcessor::getLibraryGrid (int art) const
{
    const juce::ScopedLock sl (statusLock);
    return libraryGrid[(size_t) juce::jlimit (0, sad::NumArticulations - 1, art)];
}

juce::String GCODrumsProcessor::tuneParamId (int articulation)
{
    return "tune_" + juce::String (articulationPrefix (slotOf (articulation))).toLowerCase();
}

std::vector<int> GCODrumsProcessor::triggerTargets()
{
    std::vector<int> t;
    for (int a = 0; a < NumArticulations; ++a)
        if (isSlotLeader (a))
            t.push_back (a);
    return t;
}

bool GCODrumsProcessor::readTriggerInputs (juce::AudioBuffer<float>& buffer, int numSamples)
{
    bool any = false;
    for (int t = 0; t < numTriggerInputs; ++t)
    {
        auto& dst = trigInputs[(size_t) t];
        trigActive[(size_t) t] = false;
        trigThru[(size_t) t] = false;
        const bool on = trigParams[(size_t) t].on->load() >= 0.5f;
        const bool thru = trigParams[(size_t) t].thru->load() > -60.0f;   // the input is heard even with the trigger off
        if (t + 1 > getBusCount (true) || ! getBus (true, t)->isEnabled() || ! (on || thru))
            continue;

        auto in = getBusBuffer (buffer, true, t);
        if (in.getNumChannels() == 0)
            continue;
        if (dst.getNumSamples() < numSamples)
            dst.setSize (1, numSamples, false, false, true);

        dst.copyFrom (0, 0, in, 0, 0, numSamples);
        if (in.getNumChannels() > 1)
        {
            dst.addFrom (0, 0, in, 1, 0, numSamples);
            dst.applyGain (0, 0, numSamples, 0.5f);
        }
        trigActive[(size_t) t] = on;
        trigThru[(size_t) t] = thru;
        any = true;
    }
    return any;
}

void GCODrumsProcessor::detectTriggers (juce::MidiBuffer& midi, int numSamples)
{
    if (thruBuffer.getNumSamples() < numSamples)
        thruBuffer.setSize (2, numSamples, false, false, true);
    thruBuffer.clear (0, numSamples);

    const auto targets = triggerTargets();
    const int window = juce::jmax (1, (int) (0.001 * hostSampleRate));   // 1 ms to find the hit's peak

    for (int t = 0; t < numTriggerInputs; ++t)
    {
        const auto& tp = trigParams[(size_t) t];

        // thru: the trigger input mixed into the main output (before the master)
        if (trigThru[(size_t) t])
        {
            const float g = juce::Decibels::decibelsToGain (tp.thru->load(), -60.0f);
            thruBuffer.addFrom (0, 0, trigInputs[(size_t) t], 0, 0, numSamples, g);
            thruBuffer.addFrom (1, 0, trigInputs[(size_t) t], 0, 0, numSamples, g);
        }

        if (! trigActive[(size_t) t])
        {
            float meter = trigInputs[(size_t) t].getMagnitude (0, 0, numSamples);
            if (meter > trigMeters[(size_t) t].load())
                trigMeters[(size_t) t].store (meter);
            continue;
        }

        auto& st = trigState[(size_t) t];
        const float* x = trigInputs[(size_t) t].getReadPointer (0);
        const float thr = juce::Decibels::decibelsToGain (tp.thr->load());
        // gate close: the level must fall below it before the next hit (at least just under gate open)
        const float rearm = juce::jmin (juce::Decibels::decibelsToGain (tp.close->load()), thr * 0.99f);
        const int retrig = (int) (tp.retrig->load() * 0.001f * (float) hostSampleRate);
        const float dyn = tp.dyn->load(), thrDb = tp.thr->load();
        const int note = articulationNote (targets[(size_t) juce::jlimit (0, (int) targets.size() - 1, (int) tp.target->load())]);
        float meter = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float a = std::abs (x[i]);
            meter = juce::jmax (meter, a);
            if (st.cooldown > 0) --st.cooldown;

            if (st.collecting > 0)
            {
                st.peak = juce::jmax (st.peak, a);
                if (--st.collecting == 0)
                {
                    // velocity from how far the peak goes above the threshold
                    const float over = juce::Decibels::gainToDecibels (st.peak, -100.0f) - thrDb;
                    const int vel = juce::jlimit (1, 127, juce::roundToInt (10.0f + 117.0f * juce::jlimit (0.0f, 1.0f, over / dyn)));
                    midi.addEvent (juce::MidiMessage::noteOn (10, note, (juce::uint8) vel), i);
                    pendingOffs.push_back ({ note, (int) (0.1 * hostSampleRate) + i });
                    trigHits[(size_t) t].fetch_add (1);
                }
            }
            else if (st.armed && st.cooldown == 0 && a >= thr)
            {
                st.collecting = window;
                st.peak = a;
                st.armed = false;
                st.cooldown = retrig;
            }
            else if (! st.armed && st.cooldown == 0 && a < rearm)
            {
                st.armed = true;
            }
        }

        if (meter > trigMeters[(size_t) t].load())
            trigMeters[(size_t) t].store (meter);

    }
}

void GCODrumsProcessor::flushPendingNoteOffs (juce::MidiBuffer& midi, int numSamples)
{
    for (size_t i = 0; i < pendingOffs.size();)
    {
        auto& p = pendingOffs[i];
        if (p.samplesLeft < numSamples)
        {
            midi.addEvent (juce::MidiMessage::noteOff (10, p.note), juce::jmax (0, p.samplesLeft));
            pendingOffs[i] = pendingOffs.back();
            pendingOffs.pop_back();
        }
        else
        {
            p.samplesLeft -= numSamples;
            ++i;
        }
    }
}

void GCODrumsProcessor::updateLatency()
{
    const int latency = limOn != nullptr && limOn->load() > 0.5f ? limiter.getLatency() : 0;
    if (latency != getLatencySamples())
        setLatencySamples (latency);
}

//==============================================================================
void GCODrumsProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("samplesPath", samplesFolder.getFullPathName(), nullptr);
    state.setProperty ("uiScale", (double) uiScale.load(), nullptr);
    if (globalSettings != nullptr)
        globalSettings->setValue ("uiScale", (double) uiScale.load());
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void GCODrumsProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (! state.isValid() || ! state.hasType (apvts.state.getType()))
            return;

        const juce::String path = state.getProperty ("samplesPath").toString();
        if (state.hasProperty ("uiScale"))
            uiScale.store ((float) (double) state.getProperty ("uiScale"));
        const bool samplesChanged = sampleOverridesKey (state) != sampleOverridesKey (apvts.state);
        apvts.replaceState (state);

        if (path.isNotEmpty() && juce::File (path).isDirectory() && juce::File (path) != samplesFolder)
            setSamplesFolder (juce::File (path));
        else if (samplesChanged && samplesFolder != juce::File())
            startLoading (samplesFolder);
    }
}

juce::AudioProcessorEditor* GCODrumsProcessor::createEditor()
{
    return new GCODrumsEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GCODrumsProcessor();
}

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "DrumLibrary.h"
#include "ChannelFx.h"

//==============================================================================
class GCODrumsProcessor : public juce::AudioProcessor,
                              private juce::Timer
{
public:
    GCODrumsProcessor();
    ~GCODrumsProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return sad::productName(); }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==============================================================================
    // Used by the editor
    juce::AudioProcessorValueTreeState apvts;

    /** Queue a hit from the UI pads. It is played and also sent to MIDI out. */
    void triggerFromUI (int note, int velocity);

    void setSamplesFolder (const juce::File& folder);
    juce::File getSamplesFolder() const;

    // When the samples folder holds both "Normalized Samples" and "Original Samples",
    // only one set is loaded (choosing both would duplicate every sample).
    bool hasBothSampleSets() const;
    bool isOriginalSampleSet() const { return originalSet.load(); }
    void setOriginalSampleSet (bool original);
    static juce::File findSetFolder (const juce::File& folder, const juce::String& name);
    juce::String getStatusText() const;
    bool isLoading() const { return loading.load(); }

    /** Peak since the last call (the UI polls and decays it). */
    float takeChannelMeter (int ch) { return channelMeters[(size_t) ch].exchange (0.0f); }
    float takeMasterMeter()         { return masterMeter.exchange (0.0f); }
    int   getHitCount (int articulation) const { return hitCounters[(size_t) articulation].load(); }
    float takeGainReduction (int ch)      { return gainReduction[(size_t) ch].exchange (0.0f); }

    /** FX targets: 0..NumChannels-1 are the mixer channels, then the master, then the group buses.
        Used by getFxSettings / takeGainReduction / the analyzer. */
    static constexpr int masterFxIndex = sad::NumChannels;
    static constexpr int busFxIndex (int bus) { return sad::NumChannels + 1 + bus; }
    static constexpr int numFxTargets = (int) sad::NumChannels + 1 + (int) sad::NumGroupBuses;

    float takeBusMeter (int bus) { return busMeters[(size_t) bus].exchange (0.0f); }
    float takeLimiterGr()        { return limiterGr.exchange (0.0f); }
    float takeTriggerMeter (int t) { return trigMeters[(size_t) t].exchange (0.0f); }
    int   getTriggerHits (int t) const { return trigHits[(size_t) t].load(); }
    bool  isTriggerInputConnected (int t) const { return t < getBusCount (true) && getBus (true, t)->isEnabled(); }

    /** Parameter ID of a drum's tune knob ("tune_kik", "tune_snrb"...). */
    static juce::String tuneParamId (int articulation);
    /** Parameter ID of a channel's tune ("tune_ch1"...). */
    static juce::String channelTuneId (int channel);

    // Presets: the whole mixer/FX/trigger state (and per-channel samples) in one file
    static juce::File getPresetFolder();
    void savePreset (const juce::File&);
    bool loadPreset (const juce::File&);

    // SAMPLES page: any file in place of one cell (channel, drum, velocity layer, round robin; 0-based).
    // An empty File puts the library sample back. Kept in the state, so sessions and presets have them.
    void setCellSample (int channel, int articulation, int layer, int roundRobin, const juce::File&);
    juce::File getCellSample (int channel, int articulation, int layer, int roundRobin) const;
    void setCellSamples (const std::vector<sad::SampleOverride>&);   // several cells, one reload
    void setCellEmpty (int channel, int articulation, int layer, int roundRobin);   // plays nothing
    bool isCellEmpty (int channel, int articulation, int layer, int roundRobin) const;
    void clearCellSamples (int channel, int articulation);   // back to the library; articulation -1: every drum of the channel
    std::vector<sad::SampleOverride> getSampleOverrides() const;
    /** Round robins of each velocity layer of a drum in the library (empty until it is loaded). */
    std::vector<int> getLibraryGrid (int articulation) const;
    /** The library's own file for one cell (empty if the library has none). */
    juce::File getLibraryFile (int channel, int articulation, int layer, int roundRobin) const;
    /** Changes when samples start or finish loading (the UI refreshes on it). */
    int getSamplesRevision() const { return samplesRevision.load(); }
    /** Drums a trigger input can play (one per pad), in the order of the trigger's drum menu. */
    static std::vector<int> triggerTargets();

    /** ADSR of a mic channel (for drawing). */
    sad::EnvSettings getEnvSettings (int ch) const;

    // Envelope links. Kick and snare mics: the group shares the first mic's envelope (Kick In / Snare Top).
    // OH & rooms: a drum's hits on the shared mics also get its envelope.
    static int linkGroupMaster (int channel);          // Kick In for the kick mics, Snare Top for the snare mics, the channel for a tom, -1 for OH/rooms
    static int ownerChannel (int articulation);       // the master close mic of a drum
    static juce::String micsLinkId (int master);      // "" when the group has a single mic
    static juce::String roomsLinkId (int master);
    static juce::String sendId (int master, int sharedChannel);   // a drum's level on one OH / room mic
    /** The channel whose envelope parameters this channel uses now (itself, or its linked master). */
    int envSourceChannel (int channel) const;

    /** RTA: choose which channel (or masterFxIndex, or -1 for none) feeds the analyzer,
        and read the samples collected since the last call (message thread). */
    void setAnalyzerTarget (int target);
    int readAnalyzer (float* dest, int maxSamples);

    /** Current EQ / compressor settings of a channel or the master (safe from any thread). */
    sad::FxSettings getFxSettings (int ch) const;
    double getCurrentSampleRate() const { return hostSampleRate; }

    /** Window scale (1 = 1440x900). Saved with the session and as the default for new instances. */
    std::atomic<float> uiScale { 0.7f };

    static juce::File defaultSamplesFolder();
    static juce::StringArray outputChoices();
    /** Like outputChoices(), but kick/snare close mics call their first option "Kick Bus" / "Snare Bus". */
    static juce::StringArray outputChoicesFor (int channel);

private:
    //==============================================================================
    struct Voice
    {
        const sad::Hit* hit = nullptr;
        double position = 0.0;
        float gain = 1.0f;
        int articulation = -1;
        int note = -1;
        double releaseAt = -1.0;   // seconds since the hit when the note-off arrived (ADSR release)
        double pitch = 1.0;
        std::array<double, sad::NumChannels> chRatio {};   // tune of each channel when it was hit
        int owner = -1;             // the drum's main close mic: OH and rooms follow its tune (and envelope when linked)
        double endPos = 0.0;        // tune of the drum when it was hit
        juce::uint32 startedAt = 0;
        bool releasing = false;
        float fade = 1.0f;
        float fadeStep = 0.0f;

        bool isActive() const { return hit != nullptr; }
        void stop() { hit = nullptr; }
    };

    static BusesProperties makeBuses();
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void timerCallback() override;
    void startLoading (const juce::File& folder);
    std::atomic<bool> originalSet { false };
    void installPendingLibrary();

    void handleMidi (const juce::MidiMessage&);
    void trigger (int articulation, int velocity, int note);
    void renderVoices (int start, int num);
    void renderVoice (Voice&, int start, int num);
    void mixToOutputs (juce::AudioBuffer<float>&, int numSamples);

    //==============================================================================
    // Libraries: the loader thread hands a finished library to the audio thread
    // through pendingLibrary; the timer frees ones that are no longer used.
    juce::CriticalSection ownedLock;
    std::vector<std::unique_ptr<sad::Library>> ownedLibraries;
    std::atomic<sad::Library*> pendingLibrary { nullptr };
    std::atomic<sad::Library*> libraryInUse   { nullptr };
    juce::SpinLock swapLock;
    sad::Library* currentLibrary = nullptr;          // audio thread only

    class LoaderThread;
    std::unique_ptr<LoaderThread> loader;
    std::atomic<bool> loading { false };

    mutable juce::CriticalSection statusLock;
    juce::String status { "No samples loaded" };
    std::array<std::vector<int>, sad::NumArticulations> libraryGrid;   // under statusLock
    std::map<std::array<int, 4>, juce::File> libraryFiles;              // under statusLock
    std::atomic<int> samplesRevision { 0 };
    static juce::String sampleOverridesKey (const juce::ValueTree& state);
    static void writeCell (juce::ValueTree samplesTree, int ch, int art, int layer, int rr, const juce::File&, bool empty);
    juce::File samplesFolder;

    //==============================================================================
    static constexpr int maxVoices = 96;
    static constexpr int maxVoicesPerArticulation = 8;
    std::array<Voice, maxVoices> voices;
    juce::uint32 voiceClock = 0;
    juce::Random random;
    std::array<std::array<int, 32>, sad::NumArticulations> lastRoundRobin {};

    double hostSampleRate = 48000.0;
    std::array<juce::AudioBuffer<float>, sad::NumChannels> channelBuffers;
    std::array<float, sad::NumChannels> lastGainL {}, lastGainR {};
    float lastMasterGain = 1.0f;

    // Parameters (cached pointers)
    struct ChannelParams
    {
        std::atomic<float>* volume = nullptr;
        std::atomic<float>* pan = nullptr;
        std::atomic<float>* mute = nullptr;
        std::atomic<float>* solo = nullptr;
        std::atomic<float>* phase = nullptr;
        std::atomic<float>* output = nullptr;

        std::atomic<float>* eqOn = nullptr;
        struct Band { std::atomic<float>* type = nullptr; std::atomic<float>* freq = nullptr;
                      std::atomic<float>* gain = nullptr; std::atomic<float>* q = nullptr; };
        std::array<Band, sad::numEqBands> bands;
        std::atomic<float>* compOn = nullptr;
        std::atomic<float>* threshold = nullptr;
        std::atomic<float>* ratio = nullptr;
        std::atomic<float>* attack = nullptr;
        std::atomic<float>* release = nullptr;
        std::atomic<float>* makeup = nullptr;
        std::atomic<float>* compType = nullptr;
        std::atomic<float>* trOn = nullptr;
        std::atomic<float>* trAttack = nullptr;
        std::atomic<float>* trSustain = nullptr;
        std::atomic<float>* satOn = nullptr;
        std::atomic<float>* satType = nullptr;
        std::atomic<float>* satDrive = nullptr;
        std::atomic<float>* satMix = nullptr;
        std::atomic<float>* satOut = nullptr;

        std::atomic<float>* envOn = nullptr;
        std::atomic<float>* envAttack = nullptr;
        std::atomic<float>* envDecay = nullptr;
        std::atomic<float>* envSustain = nullptr;
        std::atomic<float>* envRelease = nullptr;
    };
    std::array<ChannelParams, sad::NumGroupBuses> busParams;
    std::array<sad::ChannelFx, sad::NumGroupBuses> busFx;
    std::array<juce::AudioBuffer<float>, sad::NumGroupBuses> busBuffers;
    std::array<float, sad::NumGroupBuses> lastBusGainL {}, lastBusGainR {};
    std::array<std::atomic<float>, sad::NumGroupBuses> busMeters {};
    std::array<sad::EnvSettings, sad::NumChannels> envCache;   // audio thread, refreshed each block (already resolved through the mic links)
    std::array<bool, sad::NumChannels> roomsLinked {};          // by master channel, refreshed each block
    std::array<std::atomic<float>*, sad::NumChannels> micsLinkParams {}, roomsLinkParams {};
    std::array<std::array<std::atomic<float>*, sad::NumChannels>, sad::NumChannels> sendParams {};   // [master][shared]
    std::array<std::array<float, sad::NumChannels>, sad::NumChannels> sendGains {};                  // audio thread

    void routeTo (juce::AudioBuffer<float>& out, int outputIndex, const juce::AudioBuffer<float>& src, int numSamples);
    void applyStripGain (juce::AudioBuffer<float>& b, int numSamples, const ChannelParams& p, bool audible, float& lastL, float& lastR);
    void bindFx (ChannelParams&, const juce::String& id);
    void pushAnalyzer (const juce::AudioBuffer<float>&, int numSamples);

    ChannelParams masterFxParams;
    std::array<sad::ChannelFx, sad::NumChannels> channelFx;
    sad::ChannelFx masterFx;
    std::array<std::atomic<float>, numFxTargets> gainReduction {};

    std::atomic<int> analyzerTarget { -1 };
    juce::AbstractFifo analyzerFifo { 16384 };
    std::vector<float> analyzerBuffer;
    std::array<ChannelParams, sad::NumChannels> params;
    std::atomic<float>* masterVolume = nullptr;
    std::array<std::atomic<float>*, 4> selectorParams {};
    std::array<std::atomic<float>*, sad::NumArticulations> tuneParams {};
    std::array<std::atomic<float>*, sad::NumChannels> chTuneParams {};

    // Master limiter
    sad::Limiter limiter;
    std::atomic<float>* limOn = nullptr;
    std::atomic<float>* limGain = nullptr;
    std::atomic<float>* limCeil = nullptr;
    std::atomic<float>* limRelease = nullptr;
    std::atomic<float> limiterGr { 0.0f };
    void updateLatency();

    // Trigger inputs
    struct TriggerParams
    {
        std::atomic<float>* on = nullptr;
        std::atomic<float>* target = nullptr;
        std::atomic<float>* thr = nullptr;
        std::atomic<float>* retrig = nullptr;
        std::atomic<float>* dyn = nullptr;
        std::atomic<float>* close = nullptr;
        std::atomic<float>* thru = nullptr;
    };
    struct TriggerState { bool armed = true; int cooldown = 0, collecting = 0; float peak = 0.0f; };
    struct PendingOff { int note, samplesLeft; };
    std::array<TriggerParams, sad::numTriggerInputs> trigParams;
    std::array<TriggerState, sad::numTriggerInputs> trigState;
    std::array<juce::AudioBuffer<float>, sad::numTriggerInputs> trigInputs;
    std::array<bool, sad::numTriggerInputs> trigActive {}, trigThru {};
    std::array<std::atomic<float>, sad::numTriggerInputs> trigMeters {};
    std::array<std::atomic<int>, sad::numTriggerInputs> trigHits {};
    juce::AudioBuffer<float> thruBuffer;
    bool anyTrigger = false;   // audio thread: a trigger input is active this block
    std::vector<PendingOff> pendingOffs;
    bool readTriggerInputs (juce::AudioBuffer<float>&, int numSamples);
    void detectTriggers (juce::MidiBuffer&, int numSamples);
    void flushPendingNoteOffs (juce::MidiBuffer&, int numSamples);

    // UI -> audio pad hits
    juce::AbstractFifo padFifo { 64 };
    std::array<std::pair<int, int>, 64> padEvents;

    // audio -> UI
    std::array<std::atomic<float>, sad::NumChannels> channelMeters {};
    std::atomic<float> masterMeter { 0.0f };
    std::array<std::atomic<int>, sad::NumArticulations> hitCounters {};

    std::unique_ptr<juce::PropertiesFile> globalSettings;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GCODrumsProcessor)
};

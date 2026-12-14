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

    /** ADSR of a mic channel (for drawing). */
    sad::EnvSettings getEnvSettings (int ch) const;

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
    std::array<sad::EnvSettings, sad::NumChannels> envCache;   // audio thread, refreshed each block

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

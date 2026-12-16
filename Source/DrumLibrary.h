#pragma once

#include <map>

#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include "Kit.h"

namespace sad
{
//==============================================================================
// Group buses: the close mics of a drum are summed into its bus before the main mix.
enum GroupBus { KickBus, SnareBus, AmbBus, NumGroupBuses };

inline const char* groupBusId (int b)   { static const char* ids[]   = { "kickbus", "snarebus", "ambbus" };   return ids[b]; }
inline const char* groupBusName (int b) { static const char* names[] = { "Kick Bus", "Snare Bus", "OH/Room Bus" }; return names[b]; }

/** The group bus a channel feeds when its output is set to its bus, or -1. */
inline int groupBusForChannel (int c)
{
    if (channelFeedsKickBus (c))  return KickBus;
    if (channelFeedsSnareBus (c)) return SnareBus;
    if (c >= numCloseChannels)    return AmbBus;   // overheads and rooms
    return -1;
}

/** Maps the mic token of a sample file name (e.g. "SN_TOP") to a mixer channel, or -1. */
int channelForMic (const juce::String& micToken);

/** One cell of the SAMPLES page: the file that replaces the library sample of one channel,
    for one drum, velocity layer and round robin (all 0-based, as in the file names minus one). */
struct SampleOverride
{
    int articulation = 0, channel = 0, layer = 0, roundRobin = 0;
    juce::File file;
    bool empty = false;   // the slot plays nothing on this channel
};

//==============================================================================
/** One recorded hit: the same stroke captured by every mic, all starting on the same sample. */
struct Hit
{
    std::array<std::unique_ptr<juce::AudioBuffer<float>>, NumChannels> mics;
    int length = 0;
    double sampleRate = 48000.0;
};

/** A velocity layer holds its round robins. */
struct Layer
{
    std::vector<Hit> roundRobins;
};

struct ArticulationData
{
    std::vector<Layer> layers;   // quietest first
};

//==============================================================================
class Library
{
public:
    std::array<ArticulationData, NumArticulations> articulations;
    int numFiles = 0;
    juce::int64 numBytes = 0;
    juce::StringArray warnings;

    /** Round robins of each velocity layer found in the library files (before the overrides). */
    std::array<std::vector<int>, NumArticulations> grid;
    /** The library file of each cell: { articulation, channel, layer, round robin } -> file. */
    std::map<std::array<int, 4>, juce::File> sourceFiles;

    juce::String summary() const;

    /** Scans a folder (recursively) for files named PREFIX_MIC_V<n>_RR<m>.wav
        and loads them into memory, then puts the overrides in their cells (resampled to the
        library's sample rate). Safe to call on a background thread. */
    static std::unique_ptr<Library> load (const juce::File& root, const std::vector<SampleOverride>& overrides,
                                          const std::atomic<bool>& shouldCancel);
};

//==============================================================================
/** Upper velocity bound (inclusive) of a layer, quietest first. Allocation free. */
int layerUpperLimit (int layer, int numLayers);

/** Which layer a MIDI velocity (1..127) plays. Allocation free. */
int layerForVelocity (int velocity, int numLayers);

} // namespace sad

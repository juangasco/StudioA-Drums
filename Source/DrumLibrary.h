#pragma once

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

/** Folders with other samples for some channels (empty File = the library's). Read by Library::load. */
void setChannelSampleFolders (const std::array<juce::File, NumChannels>& folders);
std::array<juce::File, NumChannels> getChannelSampleFolders();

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

    juce::String summary() const;

    /** Scans a folder (recursively) for files named PREFIX_MIC_V<n>_RR<m>.wav
        and loads them into memory. Safe to call on a background thread. */
    static std::unique_ptr<Library> load (const juce::File& root, const std::atomic<bool>& shouldCancel);
};

//==============================================================================
/** Upper velocity bound (inclusive) of a layer, quietest first. Allocation free. */
int layerUpperLimit (int layer, int numLayers);

/** Which layer a MIDI velocity (1..127) plays. Allocation free. */
int layerForVelocity (int velocity, int numLayers);

} // namespace sad

#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace sad
{
//==============================================================================
// Mixer channels. The first six are close mics (one per mic). OH, Room and
// Room Far are shared: every drum that was recorded with them feeds the same
// channel.
enum Channel
{
    KickIn, KickOut, KickPort,
    SnareTop, SnareBottom, SnareSide,
    Overheads, Room, RoomFar,
    NumChannels
};

constexpr int numCloseChannels = 6;

inline const char* channelId (int c)
{
    static const char* ids[] = { "kickin", "kickout", "kickport", "sntop", "snbot", "snside", "oh", "room", "roomfar" };
    return ids[c];
}

inline const char* channelName (int c)
{
    static const char* names[] = { "Kick In", "Kick Out", "Kick Port", "Snare Top", "Snare Bot", "Snare Side", "OH", "Room", "Room Far" };
    return names[c];
}

/** Maps the mic token of a sample file name (e.g. "SN_TOP") to a mixer channel, or -1. */
int channelForMic (const juce::String& micToken);

//==============================================================================
// Articulations ("pieces"). Notes follow the General MIDI percussion map.
enum Articulation
{
    Kick, Snare, SideStick,
    NumArticulations
};

inline const char* articulationName (int a)
{
    static const char* names[] = { "KICK", "SNARE", "SIDE STICK" };
    return names[a];
}

/** File-name prefix used by each articulation (KIK_..., SNR_..., XSTK_...). */
inline const char* articulationPrefix (int a)
{
    static const char* prefixes[] = { "KIK", "SNR", "XSTK" };
    return prefixes[a];
}

/** The main GM note for each articulation (used by the pads in the UI). */
inline int articulationNote (int a)
{
    static const int notes[] = { 36, 38, 37 };
    return notes[a];
}

/** GM percussion map: 35/36 kick, 37 side stick, 38/40 snare. Returns -1 if unmapped. */
inline int articulationForNote (int note)
{
    switch (note)
    {
        case 35: case 36: return Kick;
        case 37:          return SideStick;
        case 38: case 40: return Snare;
        default:          return -1;
    }
}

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

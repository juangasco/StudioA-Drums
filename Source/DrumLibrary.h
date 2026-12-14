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
    Tom1, Tom2, Tom3, Tom4,
    Overheads, Room, RoomFar,
    NumChannels
};

constexpr int numCloseChannels = 10;

inline const char* channelId (int c)
{
    static const char* ids[] = { "kickin", "kickout", "kickport", "sntop", "snbot", "snside", "tom1", "tom2", "tom3", "tom4", "oh", "room", "roomfar" };
    return ids[c];
}

inline const char* channelName (int c)
{
    static const char* names[] = { "Kick In", "Kick Out", "Kick Port", "Snare Top", "Snare Bot", "Snare Side", "Tom 1", "Tom 2", "Tom 3", "Tom 4", "OH", "Room", "Room Far" };
    return names[c];
}

//==============================================================================
// Group buses: the close mics of a drum are summed into its bus before the main mix.
enum GroupBus { KickBus, SnareBus, NumGroupBuses };

inline const char* groupBusId (int b)   { static const char* ids[]   = { "kickbus", "snarebus" };   return ids[b]; }
inline const char* groupBusName (int b) { static const char* names[] = { "Kick Bus", "Snare Bus" }; return names[b]; }

/** The group bus a channel feeds when its output is set to its bus, or -1. */
inline int groupBusForChannel (int c)
{
    if (c >= KickIn && c <= KickPort)      return KickBus;
    if (c >= SnareTop && c <= SnareSide)   return SnareBus;
    return -1;
}

/** Maps the mic token of a sample file name (e.g. "SN_TOP") to a mixer channel, or -1. */
int channelForMic (const juce::String& micToken);

//==============================================================================
// Articulations ("pieces"). Notes follow the General MIDI percussion map.
enum Articulation
{
    Kick, Snare, SideStick, Tom1Hit, Tom2Hit, Tom3Hit, Tom4Hit,
    NumArticulations
};

inline const char* articulationName (int a)
{
    static const char* names[] = { "KICK", "SNARE", "SIDE STICK", "TOM 1", "TOM 2", "TOM 3", "TOM 4" };
    return names[a];
}

/** File-name prefix used by each articulation (KIK_..., SNR_..., XSTK_..., TOM1_...). */
inline const char* articulationPrefix (int a)
{
    static const char* prefixes[] = { "KIK", "SNR", "XSTK", "TOM1", "TOM2", "TOM3", "TOM4" };
    return prefixes[a];
}

/** The main GM note for each articulation (used by the pads in the UI). */
inline int articulationNote (int a)
{
    static const int notes[] = { 36, 38, 37, 48, 45, 43, 41 };
    return notes[a];
}

/** GM percussion map: 35/36 kick, 37 side stick, 38/40 snare,
    50/48 tom 1, 47/45 tom 2, 43 tom 3 (high floor), 41 tom 4 (low floor). Returns -1 if unmapped. */
inline int articulationForNote (int note)
{
    switch (note)
    {
        case 35: case 36: return Kick;
        case 37:          return SideStick;
        case 38: case 40: return Snare;
        case 50: case 48: return Tom1Hit;
        case 47: case 45: return Tom2Hit;
        case 43:          return Tom3Hit;
        case 41:          return Tom4Hit;
        default:          return -1;
    }
}

/** The kit currently shipped. Later versions can offer several sample sets per drum. */
inline const char* kitName() { return "SONOR Delite - Studio A"; }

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

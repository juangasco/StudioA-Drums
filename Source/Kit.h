#pragma once

// Everything that differs between the GCO Drums kits lives here.
// The build selects one kit: SAD_KIT_MIRIFICO=1 for Mirifico, otherwise Studio A.

namespace sad
{

struct MicToken { const char* token; int channel; };

#if SAD_KIT_MIRIFICO
//==============================================================================
//  GCO Drums - Mirifico
//==============================================================================
inline const char* productName()   { return "GCO Drums - Mirifico"; }
inline const char* titleText()     { return "GCO DRUMS - MIRIFICO"; }
inline const char* kitName()       { return "Mirifico"; }
inline const char* settingsName()  { return "GCO Drums Mirifico"; }   // settings file + default ~/Music folder
constexpr float photoOffset = 0.50f;                                   // how far up the kit photo is shifted

enum Channel
{
    KickIn, KickOut, KickSub,
    SnareTop, SnareBottom,
    Tom1, Tom2, Tom3,
    OverheadsMono, Overheads, RoomMono, RoomFar, Corridor,
    NumChannels
};
constexpr int numCloseChannels = 8;

inline const char* channelId (int c)
{
    static const char* ids[] = { "kickin", "kickout", "kicksub", "sntop", "snbot", "tom1", "tom2", "tom3",
                                 "ohmono", "oh", "roommono", "roomfar", "corridor" };
    return ids[c];
}

inline const char* channelName (int c)
{
    static const char* names[] = { "Kick In", "Kick Out", "Kick Sub", "Snare Top", "Snare Bot", "Tom 1", "Tom 2", "Tom 3",
                                   "OH Mono", "OH", "Room Mono", "Room Far", "Corridor" };
    return names[c];
}

inline const MicToken* micTokens (int& count)
{
    static const MicToken t[] = {
        { "KICK_IN", KickIn }, { "KICK_OUT", KickOut }, { "KICK_SUB", KickSub },
        { "SN_TOP", SnareTop }, { "SN_BOT", SnareBottom },
        { "TOM_1", Tom1 }, { "TOM_2", Tom2 }, { "TOM_3", Tom3 },
        { "OH_MONO", OverheadsMono }, { "OH", Overheads }, { "ROOM_MONO", RoomMono },
        { "ROOM_FAR", RoomFar }, { "CORRIDOR", Corridor },
    };
    count = (int) (sizeof (t) / sizeof (t[0]));
    return t;
}

inline bool channelFeedsKickBus (int c)  { return c >= KickIn && c <= KickSub; }
inline bool channelFeedsSnareBus (int c) { return c >= SnareTop && c <= SnareBottom; }

enum Articulation
{
    Kick, SnareBrass, SnareSupraphonic, SnareBrassOff, SnareSupraphonicOff, Tom1Hit, Tom2Hit, Tom3Hit,
    NumArticulations
};

inline const char* articulationName (int a)
{
    static const char* names[] = { "KICK", "SNARE BRASS", "SNARE SUPRAPHONIC", "SNARE BRASS OFF", "SNARE SUPRAPHONIC OFF",
                                   "TOM 1", "TOM 2", "TOM 3" };
    return names[a];
}

inline const char* articulationPrefix (int a)
{
    static const char* prefixes[] = { "KIK", "SNRB", "SNRS", "SNRBO", "SNRSO", "TOM1", "TOM2", "TOM3" };
    return prefixes[a];
}

inline int articulationNote (int a)
{
    static const int notes[] = { 36, 38, 38, 37, 37, 48, 45, 43 };
    return notes[a];
}

/** GM: 35/36 kick, 38/40 snare (snares on), 37 snare with the snares off
    (both play the snare chosen in the selector), 50/48 tom 1, 47/45 tom 2, 43/41 tom 3 (floor). */
inline int articulationForNote (int note)
{
    switch (note)
    {
        case 35: case 36: return Kick;
        case 38: case 40: return SnareBrass;
        case 37:          return SnareBrassOff;
        case 50: case 48: return Tom1Hit;
        case 47: case 45: return Tom2Hit;
        case 43: case 41: return Tom3Hit;
        default:          return -1;
    }
}

/** Whether a drum is recorded on a channel (close mics of that drum; shared mics take every drum). */
inline bool drumUsesChannel (int a, int c)
{
    if (c >= numCloseChannels) return true;
    if (a == Kick) return c >= KickIn && c <= KickSub;
    if (a == Tom1Hit) return c == Tom1;
    if (a == Tom2Hit) return c == Tom2;
    if (a == Tom3Hit) return c == Tom3;
    return c == SnareTop || c == SnareBottom;   // the snares, with the snares on or off
}

// Selectors: several recorded drums for one slot of the kit (one is played at a time).
// A selector can have several rows (articulations of the same drum); the choice applies to all rows.
inline int padPartner (int) { return -1; }

constexpr int numSelectors = 1;
inline const char* selectorId (int)    { return "snare_select"; }
inline const char* selectorName (int)  { return "Snare"; }
inline int selectorNumOptions (int)    { return 2; }
inline int selectorNumRows (int)       { return 2; }
inline const char* selectorRowName (int, int row) { return row == 0 ? "SNARE" : "SNARE OFF"; }
inline int selectorOption (int, int i, int row)
{
    if (row == 0) return i == 0 ? SnareBrass : SnareSupraphonic;
    return i == 0 ? SnareBrassOff : SnareSupraphonicOff;
}
inline const char* selectorOptionName (int, int i) { return i == 0 ? "Brass" : "Supraphonic"; }

// Trigger inputs (audio in -> drum hits): name and the drum each input plays by default.
constexpr int numTriggerInputs = 5;
inline const char* triggerInputName (int i) { static const char* n[] = { "Kick", "Snare", "Tom 1", "Tom 2", "Floor Tom" }; return n[i]; }
inline int triggerDefaultTarget (int i)     { static const int t[] = { Kick, SnareBrass, Tom1Hit, Tom2Hit, Tom3Hit }; return t[i]; }

#else
//==============================================================================
//  GCO Drums - Studio A
//==============================================================================
inline const char* productName()   { return "GCO Drums - Studio A"; }
inline const char* titleText()     { return "GCO DRUMS - STUDIO A"; }
inline const char* kitName()       { return "SONOR Delite - Studio A"; }
inline const char* settingsName()  { return "GCO Drums"; }
constexpr float photoOffset = 0.40f;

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

inline const MicToken* micTokens (int& count)
{
    static const MicToken t[] = {
        { "KICK_IN", KickIn }, { "KICK_OUT", KickOut }, { "KICK_PORT", KickPort },
        { "SN_TOP", SnareTop }, { "SN_BOT", SnareBottom }, { "SN_SIDE", SnareSide },
        { "TOM_1", Tom1 }, { "TOM_2", Tom2 }, { "TOM_3", Tom3 }, { "TOM_4", Tom4 },
        { "OH", Overheads }, { "ROOM_CLOSE", Room }, { "ROOM", Room }, { "ROOM_FAR", RoomFar },
    };
    count = (int) (sizeof (t) / sizeof (t[0]));
    return t;
}

inline bool channelFeedsKickBus (int c)  { return c >= KickIn && c <= KickPort; }
inline bool channelFeedsSnareBus (int c) { return c >= SnareTop && c <= SnareSide; }

enum Articulation
{
    Kick, Snare, SideStick, Tom1Hit, Tom2Hit, Tom3Hit, Tom4Hit,
    Rimshot,   // last, so the saved trigger targets of older sessions keep their drum
    NumArticulations
};

inline const char* articulationName (int a)
{
    static const char* names[] = { "KICK", "SNARE", "SIDE STICK", "TOM 1", "TOM 2", "TOM 3", "TOM 4", "RIMSHOT" };
    return names[a];
}

inline const char* articulationPrefix (int a)
{
    static const char* prefixes[] = { "KIK", "SNR", "XSTK", "TOM1", "TOM2", "TOM3", "TOM4", "RIM" };
    return prefixes[a];
}

inline int articulationNote (int a)
{
    static const int notes[] = { 36, 38, 37, 48, 45, 43, 41, 40 };
    return notes[a];
}

/** GM: 35/36 kick, 37 side stick, 38 snare, 40 rimshot, 50/48 tom 1, 47/45 tom 2, 43 tom 3, 41 tom 4. */
inline int articulationForNote (int note)
{
    switch (note)
    {
        case 35: case 36: return Kick;
        case 37:          return SideStick;
        case 38:          return Snare;
        case 40:          return Rimshot;
        case 50: case 48: return Tom1Hit;
        case 47: case 45: return Tom2Hit;
        case 43:          return Tom3Hit;
        case 41:          return Tom4Hit;
        default:          return -1;
    }
}

/** Whether a drum is recorded on a channel (close mics of that drum; shared mics take every drum). */
inline bool drumUsesChannel (int a, int c)
{
    if (c >= numCloseChannels) return true;
    if (a == Kick) return c >= KickIn && c <= KickPort;
    if (a == Tom1Hit) return c == Tom1;
    if (a == Tom2Hit) return c == Tom2;
    if (a == Tom3Hit) return c == Tom3;
    if (a == Tom4Hit) return c == Tom4;
    return c >= SnareTop && c <= SnareSide;   // snare, side stick and rimshot
}

/** Two drums that share one pad slot, as two half pads (side stick over rimshot). -1: a pad of its own. */
inline int padPartner (int a)
{
    if (a == SideStick) return Rimshot;
    if (a == Rimshot)   return SideStick;
    return -1;
}

constexpr int numSelectors = 0;
inline const char* selectorId (int)    { return ""; }
inline const char* selectorName (int)  { return ""; }
inline int selectorNumOptions (int)    { return 0; }
inline int selectorNumRows (int)       { return 0; }
inline const char* selectorRowName (int, int) { return ""; }
inline int selectorOption (int, int, int) { return -1; }
inline const char* selectorOptionName (int, int) { return ""; }

constexpr int numTriggerInputs = 6;
inline const char* triggerInputName (int i) { static const char* n[] = { "Kick", "Snare", "Tom 1", "Tom 2", "Tom 3", "Tom 4" }; return n[i]; }
inline int triggerDefaultTarget (int i)     { static const int t[] = { Kick, Snare, Tom1Hit, Tom2Hit, Tom3Hit, Tom4Hit }; return t[i]; }
#endif

//==============================================================================
/** The selector an articulation belongs to (and its row), or -1. */
inline int selectorOf (int articulation, int& row)
{
    for (int s = 0; s < numSelectors; ++s)
        for (int r = 0; r < selectorNumRows (s); ++r)
            for (int i = 0; i < selectorNumOptions (s); ++i)
                if (selectorOption (s, i, r) == articulation)
                {
                    row = r;
                    return s;
                }
    row = 0;
    return -1;
}

/** Drums that get their own pad, tune knob and trigger target: every drum, except that the drums
    of a selector row share one slot (the first option stands for the row). */
inline bool isSlotLeader (int articulation)
{
    int row = 0;
    const int s = selectorOf (articulation, row);
    return s < 0 || selectorOption (s, 0, row) == articulation;
}

/** The slot (leader articulation) an articulation belongs to. */
inline int slotOf (int articulation)
{
    int row = 0;
    const int s = selectorOf (articulation, row);
    return s < 0 ? articulation : selectorOption (s, 0, row);
}

/** Display name of a slot ("KICK", "SNARE", "SNARE OFF", "TOM 1"...). */
inline const char* slotName (int leader)
{
    int row = 0;
    const int s = selectorOf (leader, row);
    return s < 0 ? articulationName (leader) : selectorRowName (s, row);
}

} // namespace sad

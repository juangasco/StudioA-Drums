# Studio A Drums

A multi-mic drum sampler (VST3, AU, CLAP and Standalone) built from my own kit, recorded at Metropolis Studio A.

## What it does

- **GM note map**: 35/36 kick, 37 side stick, 38/40 snare. Any MIDI channel is accepted.
- **Velocity layers and round robins**: every hit is chosen at random from the takes of its layer, never repeating the previous one. Within a layer the level is shaded slightly so the steps between layers are smooth.
- **Mixer**: one channel per close mic (Kick In, Kick Out, Kick Port, Snare Top, Snare Bot, Snare Side) plus three **shared** channels (OH, Room, Room Far) that every drum feeds. Each channel has volume, pan, mute, solo and polarity.
- **Separate outputs**: the main stereo out plus one stereo output per mixer channel. Set a channel's output selector to its "Out N" to take it out of the main mix and mix it in your DAW. Enable the extra outputs in the host (for example, the multi-output version in Logic, or the output buses in Reaper/Cubase/Ableton). If an output is not enabled, that channel falls back to Main.
- **MIDI in and out**: incoming MIDI passes through to the MIDI output, and clicks on the pads are sent out as MIDI on channel 10 (click higher on a pad for a harder hit).

All mics of a hit start on the same sample, so the phase between close mics, overheads and rooms is the same as in the recording.

## Samples

The samples are not in this repository. Put the sample folders anywhere and point the plugin at them with **Samples folder...**. The default location is:

- macOS: `~/Music/Studio A Drums/Samples`
- Windows: `C:\Users\<you>\Music\Studio A Drums\Samples`

The plugin scans the folder and its subfolders for files named `PREFIX_MIC_V<layer>_RR<n>.wav`:

| Prefix | Drum |
|---|---|
| `KIK` | Kick |
| `SNR` | Snare |
| `XSTK` | Side stick |

Mic tokens: `KICK_IN`, `KICK_OUT`, `KICK_PORT`, `SN_TOP`, `SN_BOT`, `SN_SIDE`, `OH`, `ROOM_CLOSE`, `ROOM_FAR`. New takes or layers are picked up automatically as long as they follow this naming.

## Building

Every push builds the plugin for macOS (VST3, AU, CLAP, Standalone; universal binary) and Windows (VST3, CLAP, Standalone) with GitHub Actions. Download the builds from the run's **Artifacts**. Publishing a GitHub release also attaches `StudioADrums-Mac.zip` and `StudioADrums-Windows.zip` to it.

To build locally you need CMake 3.22+ and Xcode (macOS) or Visual Studio 2022 (Windows):

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

JUCE 8.0.9 and clap-juce-extensions are downloaded automatically. Add `-DSAD_COPY_AFTER_BUILD=ON` to copy the plugins to the system plugin folders after building.

## Installing (macOS)

Copy `Studio A Drums.vst3` to `~/Library/Audio/Plug-Ins/VST3`, `Studio A Drums.component` to `~/Library/Audio/Plug-Ins/Components` and `Studio A Drums.clap` to `~/Library/Audio/Plug-Ins/CLAP`. The builds are not signed or notarized, so macOS may block them the first time. To allow them:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Studio A Drums.vst3"
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Studio A Drums.component"
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/CLAP/"Studio A Drums.clap"
```

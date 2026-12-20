# GCO Drums - Studio A v1.4.1

A multi-mic drum sampler (VST3, AU, CLAP and Standalone) by GCO Studios, with my SONOR Delite kit recorded at Metropolis Studios, Studio A.

Download it from the [Releases](../../releases) page: see [Installing](#installing).

## New in 1.4.1
- **Sends**: a SEND button on each close mic sets how loud that drum plays on the OH, Room and Room Far mics (-inf to +6 dB).
- **New channel strip layout**: name, EDIT, FX, SEND, pan, solo / mute / polarity, fader, and the output selector under the fader.

## The kit and the mics

Recorded at Metropolis Studios, Studio A.

**Drums**

| Drum | Model | In the plugin |
|---|---|---|
| Kick | Sonor Delite 22" | Kick (GM 35/36) |
| Snare | Sonor Protean 14" x 5.5" | Snare (GM 38), Rimshot (GM 40), Side Stick (GM 37) |
| Tom | Sonor Delite 10" | Tom 1 (GM 48/50) |
| Tom | Sonor Delite 12" | Tom 2 (GM 45/47) |
| Tom | Sonor Delite 14" | Tom 3 (GM 43) |
| Floor tom | Gretsch Catalina 16" | Tom 4 (GM 41) |

**Microphones**

| Channel | Microphone |
|---|---|
| Kick In | Shure Beta 91A |
| Kick Out | Neumann U 47 fet |
| Kick Port | AKG D112 |
| Snare Top | Shure SM57 |
| Snare Bot | Shure SM57 |
| Snare Side | Shure SM57 |
| Tom 1-4 | Sennheiser MD 421 |
| OH | Neumann TLM 170 |
| Room | OPA Alice (cardioid) |
| Room Far | Austrian Audio OC818 (figure-of-eight) |

## Everything in this version

**Kit and playing**
- Kick, Snare, Rimshot, Side Stick and 4 toms, with velocity layers and random round robins (never the same take twice in a row). The level is shaded slightly within each layer, so the steps between layers are smooth.
- GM note map: 35/36 kick, 37 side stick, 38 snare, 40 rimshot, 50/48 tom 1, 47/45 tom 2, 43 tom 3, 41 tom 4. Any MIDI channel.
- Pads to play the kit with the mouse (click higher for a harder hit). Incoming MIDI and pad clicks are sent to the MIDI output.
- Two sample sets: Normalized (louder, same balance) and Original (the recorded levels), chosen with the **Normalized / Original** menu next to **Samples folder...**.
- All mics of a hit start on the same sample, so the phase between close mics, overheads and rooms is the same as in the recording.

**Mixer**
- 13 channels: Kick In, Kick Out, Kick Port, Snare Top, Snare Bot, Snare Side, Tom 1-4, plus the shared OH, Room and Room Far.
- Each channel has volume, pan, solo, mute, polarity and an output selector.
- Kick Bus and Snare Bus, each with its own fader, pan, mute, solo, polarity, EQ / compressor and output.
- 34 outputs (17 stereo pairs): Main 1-2, then one pair per channel in mixer order (Kick In 3-4, Kick Out 5-6, ...) and the buses last. By default every channel goes to Main (or its bus); choose a channel's "Out" pair to mix it in your DAW.

**FX (on every channel, the buses and the master)**
- 4-band EQ (high pass, low shelf, bell, high shelf, low pass) with an interactive curve and a real-time analyzer.
- Compressor: Clean, 1176, LA-2A, dbx 160 and GCO Bus (a model of my Gyraf G-Comp), with a gain-reduction meter.
- Transient designer (attack / sustain) and Drive (Tape, Tube, Transistor, Hard Clip, Fuzz, Lo-Fi; 2x oversampling).
- Master limiter with input gain, ceiling and release (1.5 ms lookahead).

**EDIT (each mic channel)**
- Samples: replace any sample of the channel. A grid of velocity layers x RR1-RR3 per drum; click or drop a file on a slot, X or right-click empties it, Cmd/Ctrl-click or drag copies a slot to another. Clear all empties every slot, Reset all puts the plugin's samples back. Empty slots are skipped, so no hit goes silent. Saved with the session and in presets.
- Pitch: +/-12 semitones per channel. The OH and rooms follow the tune of each drum's main close mic.
- Envelope (ADSR) per mic, with Link kick mics / Link snare mics and Link OH & rooms (so the room tails are cut too).

**SEND (each close mic)**
- One knob per OH / room mic: how loud that drum plays on it. Kick mics share one set, snare mics share one set (snare, side stick and rimshot), each tom has its own.

**Trigger**
- 6 audio trigger inputs (kick, snare, 4 toms) to play the kit from your drum tracks: drum choice, gate open / close, retrigger time, dynamics, and Thru to hear the input itself. Route your drum tracks to the plugin's side-chain / extra inputs. Triggered hits are sent to the MIDI output. In Logic, instruments only get one side-chain input, so only input 1 is available there.

**Other**
- Presets (save and load your whole mix), resizable window, version shown under the plugin name.
- With the normalized samples the plugin is loud: start with the master fader around -12 dB.

## Installing

Download from the [Releases](../../releases) page. There are two ways:

### With the installer (recommended)

| System | File |
|---|---|
| macOS | `GCO-Drums-Studio-A-Installer-Mac.pkg` |
| Windows | `GCO-Drums-Studio-A-Installer-Windows.exe` |
| Linux | `GCO-Drums-Studio-A-Installer-Linux.run` |

The installer puts the plugin formats in the standard folders and the samples (both sets) in `Music/GCO Drums/Samples`, where the plugin finds them. Choose which set plays with the **Normalized / Original** menu next to **Samples folder...** in the plugin.

The installers are not signed, so the system warns you the first time:

- **macOS**: if it says the installer can't be opened, go to **System Settings > Privacy & Security** and click **Open Anyway** (on older macOS, right-click the .pkg and choose **Open**). To install only some of the parts, use **Customize**.
- **Windows**: if SmartScreen says "Windows protected your PC", click **More info > Run anyway**.
- **Linux**: run it from a terminal: `chmod +x GCO-Drums-Studio-A-Installer-Linux.run && ./GCO-Drums-Studio-A-Installer-Linux.run`. It installs for your user (`~/.vst3`, `~/.clap`, `~/.local/bin`, and the samples in your Music folder).

Then restart your DAW and rescan plugins.

### Manual install (zip)

Download the plugin zip for your system (`GCO-Drums-Studio-A-Mac.zip`, `-Windows.zip` or `-Linux.zip`) and one samples zip (see [Samples](#samples)).

**macOS**: unzip it and copy the plugins to the system plugin folders:

```
sudo mkdir -p /Library/Audio/Plug-Ins/VST3 /Library/Audio/Plug-Ins/Components /Library/Audio/Plug-Ins/CLAP
sudo cp -R "VST3/GCO Drums - Studio A.vst3" /Library/Audio/Plug-Ins/VST3/
sudo cp -R "AU/GCO Drums - Studio A.component" /Library/Audio/Plug-Ins/Components/
sudo cp -R "CLAP/GCO Drums - Studio A.clap" /Library/Audio/Plug-Ins/CLAP/
```

The builds are not signed or notarized, so macOS may block them the first time. To allow them:

```
sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/GCO Drums - Studio A.vst3"
sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/Components/GCO Drums - Studio A.component"
sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/CLAP/GCO Drums - Studio A.clap"
```

**Windows**: copy `GCO Drums - Studio A.vst3` to `C:\Program Files\Common Files\VST3` and `GCO Drums - Studio A.clap` to `C:\Program Files\Common Files\CLAP`.

**Linux**: unzip it and run `./install.sh` (it installs the plugins for your user), or copy them yourself:

```
mkdir -p ~/.vst3 ~/.clap
cp -R "VST3/GCO Drums - Studio A.vst3" ~/.vst3/
cp -R "CLAP/GCO Drums - Studio A.clap" ~/.clap/
```

The standalone app is `Standalone/GCO Drums - Studio A` (make it executable with `chmod +x` if needed).

With the normalized samples the plugin is loud: start with the master fader around -12 dB.

## Samples

The samples are not in this repository. The installers include them; for a manual install, get the samples zips from the [v.1.4.0 release](../../releases/tag/v.1.4.0) (newer releases build their installers from these). They are 24-bit / 48 kHz WAV files, in two sample sets with the same files:

- **Normalized** (`GCO-Drums-Studio-A-Samples-Normalized.zip`): one gain per microphone for the whole library, so the loudest hit of each mic is at -1 dBFS. Velocity layers and the balance of each drum in the overheads and rooms are kept. The plugin is louder with this set: start with the master fader around -12 dB.
- **Original** (`GCO-Drums-Studio-A-Samples-Original.zip`): the levels as they were recorded.

Unzip one or both sets to the default location, where the plugin finds them on its own. When both sets are there, choose which one plays with the **Normalized / Original** menu next to **Samples folder...**. You can also choose any folder with **Samples folder...**.

- macOS: `~/Music/GCO Drums/Samples`
- Windows: `C:\Users\<you>\Music\GCO Drums\Samples`
- Linux: `~/Music/GCO Drums/Samples`

The plugin scans the folder and its subfolders for files named `PREFIX_MIC_V<layer>_RR<n>.wav`:

| Prefix | Drum |
|---|---|
| `KIK` | Kick |
| `SNR` | Snare |
| `XSTK` | Side stick |
| `RIM` | Rimshot |
| `TOM1`...`TOM4` | Toms, high to low |

Mic tokens: `KICK_IN`, `KICK_OUT`, `KICK_PORT`, `SN_TOP`, `SN_BOT`, `SN_SIDE`, `TOM_1`...`TOM_4`, `OH`, `ROOM_CLOSE`, `ROOM_FAR`. New takes or layers are picked up automatically as long as they follow this naming.

## Version history

- **1.4.1**: **SEND** on each close mic (the drum's level on the OH, Room and Room Far mics). New channel strip layout: name, EDIT, FX, SEND, pan, solo / mute / polarity, fader, output.
- **1.4.0**: the rimshot is its own drum (GM 40, 3 round robins), with a half pad under the side stick; the snare now has 5 velocity layers. Empty sample slots are skipped, so no hit goes silent. New samples zips (in the v.1.4.0 release).
- **1.3.1**: the OH and rooms follow each drum's tune. Envelope links: Link kick mics, Link snare mics and Link OH & rooms.
- **1.3.0**: the **EDIT** window per mic channel (samples, pitch and envelope together): replace any sample per velocity layer and round robin, empty slots, Clear all / Reset all, copy slots. Trigger **Thru** back, with gate open and close. 34 separate outputs on by default. Version shown under the plugin name.

## Samples license

The samples are free to use in your music and productions, including commercial ones. The only condition: whenever possible, mention that they were used, for example *"Drums: GCO Drums - Studio A by GCO Studios"*. See [LICENSE-SAMPLES.md](LICENSE-SAMPLES.md).

## Building

Every push builds the plugin for macOS (VST3, AU, CLAP, Standalone; universal binary), Windows (VST3, CLAP, Standalone) and Linux (VST3, CLAP, Standalone; x86-64) with GitHub Actions, together with the installers and the zips. Download them from the run's **Artifacts**. Publishing a GitHub release builds the installers too, with the samples zips of the release named by `SAMPLES_TAG` in `installer/config.env` inside them (upload both samples zips to that release first), and attaches everything to the release. The installer settings are in [`installer/config.env`](installer/config.env).

To build locally you need CMake 3.22+ and Xcode (macOS), Visual Studio 2022 (Windows) or GCC/Clang (Linux). On Linux, install the development packages first (Debian/Ubuntu):

```
sudo apt-get install build-essential cmake git libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev libxext-dev libfreetype6-dev libfontconfig1-dev
```

Then:

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

JUCE 8.0.9 and clap-juce-extensions are downloaded automatically. Add `-DSAD_COPY_AFTER_BUILD=ON` to copy the plugins to the system plugin folders after building.

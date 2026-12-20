# GCO Drums - Studio A

A multi-mic drum sampler (VST3, AU, CLAP and Standalone) by GCO Studios.

Current kit: **SONOR Delite - Studio A**, my own kit recorded at Metropolis Studio A.

**Current version: 1.4.1** (see [Version history](#version-history)). Download it from the [Releases](../../releases) page.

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

## What it does

- **GM note map**: 35/36 kick, 37 side stick, 38 snare, 40 rimshot, 50/48 tom 1, 47/45 tom 2, 43 tom 3, 41 tom 4. Any MIDI channel is accepted.
- **Velocity layers and round robins**: every hit is chosen at random from the takes of its layer, never repeating the previous one. Within a layer the level is shaded slightly so the steps between layers are smooth.
- **Mixer**: one channel per close mic (Kick In, Kick Out, Kick Port, Snare Top, Snare Bot, Snare Side, Tom 1-4) plus three **shared** channels (OH, Room, Room Far) that every drum feeds. Each channel has volume, pan, mute, solo and polarity. From top to bottom a strip has: name, **EDIT**, **FX**, **SEND**, pan, solo / mute / polarity, fader and the output selector.
- **Sends** (**SEND** on a close mic): one knob per overhead / room mic sets how loud that drum plays on it (from -inf to +6 dB). The kick mics share one set of sends, and so do the snare mics (snare, side stick and rimshot); each tom has its own.
- **EQ and compressor on every channel**: press **FX** on a channel to open its panel over the kit photo. The EQ has 4 bands, each one switchable between high pass, low shelf, bell, high shelf and low pass, with a response curve. The compressor has threshold, ratio, attack, release, makeup and a gain-reduction meter. Both are inserts before the channel fader, so they also affect the separate outputs. The master has its own EQ / COMP too.
- **Interactive EQ curve with RTA**: drag a band's point to set frequency and gain, use the mouse wheel over it for Q, double-click to reset its gain. A real-time analyzer shows the channel's spectrum (after the EQ) behind the curve.
- **Resizable window**: drag the bottom-right corner; the UI keeps its proportions and remembers its size.
- **Kick and Snare buses**: Kick In/Out/Port feed the Kick Bus and Snare Top/Bot/Side feed the Snare Bus (output set to "Bus"). Each bus has its own fader, pan, mute, solo, polarity, EQ / compressor and output. Set a close mic to a direct output to take it out of its bus.
- **Envelope (ADSR) per mic**: press **EDIT** on a mic channel. Attack fades the hit in, decay falls to the sustain level, and the release starts at the MIDI note-off. Use it to shorten room tails or soften transients. **Link kick mics** / **Link snare mics** make all the kick (or snare) mics use the first mic's envelope, and **Link OH & rooms** (kick, snare and toms) also applies the drum's envelope to its hits on the overheads and rooms, so their tails are cut too.
- **Separate outputs**: 34 outputs (17 stereo pairs), all on by default: Main 1-2, then one pair per mixer channel in mixer order (Kick In 3-4, Kick Out 5-6, ...) and the buses last. Set a channel's output selector to its "Out" pair to take it out of the main mix and mix it in your DAW; by default every channel goes to Main (or its bus). If the host turns an output off, that channel falls back to Main.
- **MIDI in and out**: incoming MIDI passes through to the MIDI output, and clicks on the pads are sent out as MIDI on channel 10 (click higher on a pad for a harder hit).
- **Pitch** (**EDIT** on a mic channel): tunes that channel up to 12 semitones up or down. A drum's hits on the overheads and rooms follow the tune of its main close mic (Kick In, Snare Top or the tom), on top of the OH/room channel's own tune. Tuning the mics of one drum differently changes how they sum (phase).
- **Compressor types**: Clean, 1176, LA-2A, dbx 160 and GCO Bus (a model of my Gyraf G-Comp bus compressor). Knobs that a type doesn't use are dimmed.
- **Transient designer** after the compressor: more or less attack, more or less sustain.
- **Drive** on every channel: Tape, Tube, Transistor, Hard Clip, Fuzz and Lo-Fi, with drive, mix and output (2x oversampling).
- **Master limiter**: input gain, ceiling and release, with 1.5 ms lookahead (the latency is reported to the host only while the limiter is on).
- **Samples** (**EDIT** on a mic channel; the same window has the channel's pitch and envelope): replace any sample of that channel. Choose the drum, then each slot of the grid (velocity layers in rows, round robins RR1-RR3 in columns) takes any audio file: click it or drag and drop a file onto it. Press a slot's **X** or right-click it to empty it: that hit (velocity layer and round robin) is then left out of the round robin on every mic, so no hit plays with a missing mic or goes silent; a layer left with no hits plays its nearest layer. **Clear all** empties every slot of the channel and **Reset all** puts all the plugin's samples back. To copy a slot to another, Cmd-click it (Ctrl on Windows) and then Cmd-click the other one, or Cmd-drag from one to the other. Files at another sample rate are converted when they load. The slots are saved with the session and in presets.
- **Trigger** (the **TRIGGER** tab next to the plugin name): plays the kit from audio, like a drum replacer. The plugin has 6 trigger inputs (input 1 kick, 2 snare, 3-6 toms); each one has its own drum, gate open (threshold, over a level meter) and gate close levels, retrigger time, dynamics and a **Thru** level that mixes the input itself into the main output, before the master (-inf = off). Route your drum tracks to the plugin's side-chain / extra inputs and turn the input on. Triggered hits are also sent to the MIDI output. In Logic, instruments only get one side-chain input, so only input 1 is available there.
- **Presets**: save and load the whole mix (mixer, FX, sends, envelopes, tune and your own samples) from the menu next to the tabs.
- **Sample sets**: when both sets are installed, the **Normalized / Original** menu next to **Samples folder...** chooses which one plays.

All mics of a hit start on the same sample, so the phase between close mics, overheads and rooms is the same as in the recording.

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

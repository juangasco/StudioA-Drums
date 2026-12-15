#include <mutex>
#include "DrumLibrary.h"
#include <map>
#include <regex>

namespace sad
{

static std::mutex channelFoldersLock;
static std::array<juce::File, NumChannels> channelFolders;

void setChannelSampleFolders (const std::array<juce::File, NumChannels>& folders)
{
    const std::lock_guard<std::mutex> l (channelFoldersLock);
    channelFolders = folders;
}

std::array<juce::File, NumChannels> getChannelSampleFolders()
{
    const std::lock_guard<std::mutex> l (channelFoldersLock);
    return channelFolders;
}

int channelForMic (const juce::String& mic)
{
    int count = 0;
    const auto* tokens = micTokens (count);
    const auto upper = mic.toUpperCase();
    for (int i = 0; i < count; ++i)
        if (upper == tokens[i].token)
            return tokens[i].channel;
    return -1;
}

int layerUpperLimit (int layer, int numLayers)
{
    // Hand-tuned splits for the layer counts this library uses; even split otherwise.
    static constexpr int six[]  = { 30, 55, 75, 95, 112, 127 };
    static constexpr int four[] = { 40, 75, 105, 127 };

    layer = juce::jlimit (0, juce::jmax (0, numLayers - 1), layer);
    if (numLayers == 6) return six[layer];
    if (numLayers == 4) return four[layer];
    return (int) std::ceil (127.0 * (layer + 1) / juce::jmax (1, numLayers));
}

int layerForVelocity (int velocity, int numLayers)
{
    for (int l = 0; l < numLayers; ++l)
        if (velocity <= layerUpperLimit (l, numLayers))
            return l;
    return juce::jmax (0, numLayers - 1);
}

juce::String Library::summary() const
{
    int drums = 0;
    for (const auto& art : articulations)
        drums += art.layers.empty() ? 0 : 1;

    return juce::String (numFiles) + " samples, " + juce::String (drums) + " drums";
}

std::unique_ptr<Library> Library::load (const juce::File& root, const std::atomic<bool>& shouldCancel)
{
    auto lib = std::make_unique<Library>();

    if (! root.isDirectory())
    {
        lib->warnings.add ("Folder not found: " + root.getFullPathName());
        return lib;
    }

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    // PREFIX _ MIC (may contain underscores) _ V<n> _ RR<m>
    std::string prefixes;
    for (int a = 0; a < NumArticulations; ++a)
        prefixes += (a > 0 ? "|" : "") + std::string (articulationPrefix (a));
    const std::regex pattern ("^(" + prefixes + ")_(.+)_V([0-9]+)_RR([0-9]+)$", std::regex::icase);

    const auto channelOverride = getChannelSampleFolders();
    struct Entry { int art, ch, layer, rr; juce::File file; };
    std::vector<Entry> entries;

    for (const auto& f : juce::RangedDirectoryIterator (root, true, "*.wav;*.aif;*.aiff;*.flac", juce::File::findFiles))
    {
        if (shouldCancel.load())
            return nullptr;

        const auto file = f.getFile();
        const auto name = file.getFileNameWithoutExtension().toStdString();
        std::smatch m;
        if (! std::regex_match (name, m, pattern))
            continue;

        const juce::String prefix = juce::String (m[1].str()).toUpperCase();
        int art = -1;
        for (int a = 0; a < NumArticulations; ++a)
            if (prefix == articulationPrefix (a))
                art = a;

        const int ch = channelForMic (juce::String (m[2].str()));
        if (art < 0 || ch < 0)
        {
            lib->warnings.add ("Unknown mic in " + file.getFileName());
            continue;
        }
        if (channelOverride[(size_t) ch].isDirectory())
            continue;   // this channel uses other samples (below)

        entries.push_back ({ art, ch, std::stoi (m[3].str()) - 1, std::stoi (m[4].str()) - 1, file });
    }

    // Other samples for a channel (right-click on the channel): same naming, any mic token
    for (int oc = 0; oc < NumChannels; ++oc)
    {
        if (! channelOverride[(size_t) oc].isDirectory())
            continue;
        for (const auto& f : juce::RangedDirectoryIterator (channelOverride[(size_t) oc], true, "*.wav;*.aif;*.aiff;*.flac", juce::File::findFiles))
        {
            if (shouldCancel.load())
                return nullptr;
            const auto file = f.getFile();
            const auto name = file.getFileNameWithoutExtension().toStdString();
            std::smatch m;
            if (! std::regex_match (name, m, pattern))
                continue;
            const juce::String prefix = juce::String (m[1].str()).toUpperCase();
            for (int a = 0; a < NumArticulations; ++a)
                if (prefix == articulationPrefix (a))
                    entries.push_back ({ a, oc, std::stoi (m[3].str()) - 1, std::stoi (m[4].str()) - 1, file });
        }
    }

    // The same sample found twice usually means a folder holding both sample sets was chosen.
    const juce::String duplicateWarning ("Some samples are duplicated: choose only one sample set folder "
                                         "(for example \"normalized samples\" or \"original samples\")");

    // Build the layer / round-robin grid.
    for (const auto& e : entries)
    {
        if (e.layer < 0 || e.rr < 0)
            continue;

        auto& layers = lib->articulations[(size_t) e.art].layers;
        if ((int) layers.size() <= e.layer) layers.resize ((size_t) e.layer + 1);
        auto& rrs = layers[(size_t) e.layer].roundRobins;
        if ((int) rrs.size() <= e.rr) rrs.resize ((size_t) e.rr + 1);
    }

    for (const auto& e : entries)
    {
        if (shouldCancel.load())
            return nullptr;

        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (e.file));
        if (reader == nullptr)
        {
            lib->warnings.add ("Could not read " + e.file.getFileName());
            continue;
        }

        const int numCh = juce::jlimit (1, 2, (int) reader->numChannels);
        const int len = (int) reader->lengthInSamples;
        auto buffer = std::make_unique<juce::AudioBuffer<float>> (numCh, len);
        reader->read (buffer.get(), 0, len, 0, true, numCh > 1);

        auto& hit = lib->articulations[(size_t) e.art].layers[(size_t) e.layer].roundRobins[(size_t) e.rr];
        if (hit.mics[(size_t) e.ch] != nullptr && ! lib->warnings.contains (duplicateWarning))
            lib->warnings.insert (0, duplicateWarning);
        hit.length = juce::jmax (hit.length, len);
        hit.sampleRate = reader->sampleRate;
        hit.mics[(size_t) e.ch] = std::move (buffer);

        lib->numFiles++;
        lib->numBytes += (juce::int64) numCh * len * (juce::int64) sizeof (float);
    }

    // Drop holes (missing layers / round robins) so playback never hits an empty slot.
    for (auto& art : lib->articulations)
    {
        for (auto& layer : art.layers)
            layer.roundRobins.erase (std::remove_if (layer.roundRobins.begin(), layer.roundRobins.end(),
                                                     [] (const Hit& h) { return h.length == 0; }),
                                     layer.roundRobins.end());

        art.layers.erase (std::remove_if (art.layers.begin(), art.layers.end(),
                                          [] (const Layer& l) { return l.roundRobins.empty(); }),
                          art.layers.end());
    }

    if (lib->numFiles == 0)
        lib->warnings.add ("No samples found in " + root.getFullPathName());

    return lib;
}

} // namespace sad

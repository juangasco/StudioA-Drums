#include "DrumLibrary.h"
#include <map>
#include <regex>

namespace sad
{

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

/** Linear-phase-ish resampling (Lagrange) of a whole buffer, used for override files only. */
static std::unique_ptr<juce::AudioBuffer<float>> resampled (const juce::AudioBuffer<float>& in, double fromRate, double toRate)
{
    const double ratio = fromRate / toRate;
    const int outLen = juce::jmax (1, (int) std::ceil (in.getNumSamples() / ratio));
    auto out = std::make_unique<juce::AudioBuffer<float>> (in.getNumChannels(), outLen);
    for (int ch = 0; ch < in.getNumChannels(); ++ch)
    {
        juce::LagrangeInterpolator interp;
        interp.process (ratio, in.getReadPointer (ch), out->getWritePointer (ch), outLen, in.getNumSamples(), 0);
    }
    return out;
}

std::unique_ptr<Library> Library::load (const juce::File& root, const std::vector<SampleOverride>& overrides,
                                        const std::atomic<bool>& shouldCancel)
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

    struct Entry { int art, ch, layer, rr; juce::File file; bool isOverride = false; };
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
        entries.push_back ({ art, ch, std::stoi (m[3].str()) - 1, std::stoi (m[4].str()) - 1, file });
    }

    // The library's grid, before the overrides (shown on the SAMPLES page)
    for (const auto& e : entries)
    {
        if (e.layer < 0 || e.rr < 0)
            continue;
        lib->sourceFiles[{ e.art, e.ch, e.layer, e.rr }] = e.file;
        auto& g = lib->grid[(size_t) e.art];
        if ((int) g.size() <= e.layer) g.resize ((size_t) e.layer + 1, 0);
        g[(size_t) e.layer] = juce::jmax (g[(size_t) e.layer], e.rr + 1);
    }

    // Overrides (SAMPLES page): any file, in place of the library sample of that cell
    std::vector<std::array<int, 3>> emptied;   // slots set to Empty: those hits are not played at all
    for (const auto& o : overrides)
    {
        if (o.articulation < 0 || o.articulation >= NumArticulations || o.channel < 0 || o.channel >= NumChannels
            || o.layer < 0 || o.roundRobin < 0)
            continue;
        if (! o.empty && ! o.file.existsAsFile())
        {
            lib->warnings.add ("Sample not found: " + o.file.getFullPathName());
            continue;
        }
        entries.erase (std::remove_if (entries.begin(), entries.end(), [&] (const Entry& e)
                       { return ! e.isOverride && e.art == o.articulation && e.ch == o.channel && e.layer == o.layer && e.rr == o.roundRobin; }),
                       entries.end());
        if (! o.empty)
            entries.push_back ({ o.articulation, o.channel, o.layer, o.roundRobin, o.file, true });
        else
            emptied.push_back ({ o.articulation, o.layer, o.roundRobin });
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
        if (e.isOverride)
        {
            // all the mics of a hit play at one rate: an override takes the rate of the library's mics
            if (hit.length > 0 && std::abs (reader->sampleRate - hit.sampleRate) > 0.5)
                buffer = resampled (*buffer, reader->sampleRate, hit.sampleRate);
            else if (hit.length == 0)
                hit.sampleRate = reader->sampleRate;
        }
        else
        {
            if (hit.mics[(size_t) e.ch] != nullptr && ! lib->warnings.contains (duplicateWarning))
                lib->warnings.insert (0, duplicateWarning);
            hit.sampleRate = reader->sampleRate;
        }
        hit.length = juce::jmax (hit.length, buffer->getNumSamples());
        const int bufLen = buffer->getNumSamples();
        hit.mics[(size_t) e.ch] = std::move (buffer);

        lib->numFiles++;
        lib->numBytes += (juce::int64) numCh * bufLen * (juce::int64) sizeof (float);
    }

    // A slot set to Empty (on any mic) takes that hit out of the round robin, so no hit plays
    // with a missing mic and no hit goes silent.
    for (const auto& e : emptied)
    {
        auto& layers = lib->articulations[(size_t) e[0]].layers;
        if (e[1] < (int) layers.size() && e[2] < (int) layers[(size_t) e[1]].roundRobins.size())
        {
            auto& hit = layers[(size_t) e[1]].roundRobins[(size_t) e[2]];
            for (auto& m : hit.mics) m.reset();
            hit.length = 0;
        }
    }

    // Drop holes (missing round robins) so playback never hits an empty slot. Layers stay in place
    // (the velocity ranges don't move); a layer left with nothing plays its nearest layer instead.
    for (auto& art : lib->articulations)
    {
        for (auto& layer : art.layers)
            layer.roundRobins.erase (std::remove_if (layer.roundRobins.begin(), layer.roundRobins.end(),
                                                     [] (const Hit& h) { return h.length == 0; }),
                                     layer.roundRobins.end());

        bool any = false;
        for (const auto& l : art.layers) any = any || ! l.roundRobins.empty();
        if (! any)
            art.layers.clear();
    }

    if (lib->numFiles == 0)
        lib->warnings.add ("No samples found in " + root.getFullPathName());

    return lib;
}

} // namespace sad

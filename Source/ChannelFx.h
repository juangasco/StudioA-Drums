#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <complex>

namespace sad
{
//==============================================================================
// Biquads (RBJ cookbook). Coefficients are computed by hand so nothing is
// allocated on the audio thread.
struct BiquadCoeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    bool isIdentity = true;

    static BiquadCoeffs normalise (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0, false };
    }

    static double w0 (double f, double sr) { return juce::MathConstants<double>::twoPi * juce::jmin (f, 0.45 * sr) / sr; }

    static BiquadCoeffs highPass (double f, double sr, double q = 0.7071)
    {
        const double w = w0 (f, sr), c = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        return normalise ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + alpha, -2 * c, 1 - alpha);
    }

    static BiquadCoeffs peak (double f, double sr, double gainDb, double q)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = w0 (f, sr), c = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        return normalise (1 + alpha * A, -2 * c, 1 - alpha * A, 1 + alpha / A, -2 * c, 1 - alpha / A);
    }

    static BiquadCoeffs lowPass (double f, double sr, double q = 0.7071)
    {
        const double w = w0 (f, sr), c = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        return normalise ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + alpha, -2 * c, 1 - alpha);
    }

    static BiquadCoeffs lowShelf (double f, double sr, double gainDb, double q = 0.7071)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = w0 (f, sr), c = std::cos (w);
        const double beta = 2.0 * std::sqrt (A) * std::sin (w) / (2.0 * q);
        return normalise (A * ((A + 1) - (A - 1) * c + beta), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - beta),
                          (A + 1) + (A - 1) * c + beta, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - beta);
    }

    static BiquadCoeffs highShelf (double f, double sr, double gainDb, double q = 0.7071)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = w0 (f, sr), c = std::cos (w);
        const double beta = 2.0 * std::sqrt (A) * std::sin (w) / (2.0 * q);
        return normalise (A * ((A + 1) + (A - 1) * c + beta), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - beta),
                          (A + 1) - (A - 1) * c + beta, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - beta);
    }

    /** Magnitude response (linear) at frequency f. */
    double magnitude (double f, double sr) const
    {
        const auto z1 = std::polar (1.0, -juce::MathConstants<double>::twoPi * f / sr);
        const auto z2 = z1 * z1;
        return std::abs ((b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2));
    }
};

//==============================================================================
/** EQ band types, in the order shown in the UI. */
enum BandType { HighPass, LowShelf, Bell, HighShelf, LowPass, NumBandTypes };

inline const char* bandTypeName (int t)
{
    static const char* names[] = { "High Pass", "Low Shelf", "Bell", "High Shelf", "Low Pass" };
    return names[t];
}

inline bool bandUsesGain (int t) { return t == LowShelf || t == Bell || t == HighShelf; }

constexpr int numEqBands = 4;

struct EqBand
{
    int type = Bell;
    float freq = 1000.0f, gain = 0.0f, q = 1.0f;

    BiquadCoeffs coeffs (double sr) const
    {
        switch (type)
        {
            case HighPass:  return BiquadCoeffs::highPass (freq, sr, q);
            case LowPass:   return BiquadCoeffs::lowPass (freq, sr, q);
            case LowShelf:  return std::abs (gain) > 0.01f ? BiquadCoeffs::lowShelf (freq, sr, gain, q)  : BiquadCoeffs {};
            case HighShelf: return std::abs (gain) > 0.01f ? BiquadCoeffs::highShelf (freq, sr, gain, q) : BiquadCoeffs {};
            case Bell:
            default:        return std::abs (gain) > 0.01f ? BiquadCoeffs::peak (freq, sr, gain, q)      : BiquadCoeffs {};
        }
    }
};

/** Settings of one channel's EQ and compressor (plain values). */
struct FxSettings
{
    bool eqOn = false;
    std::array<EqBand, numEqBands> bands {};

    bool  compOn = false;
    float threshold = -18.0f, ratio = 4.0f, attackMs = 10.0f, releaseMs = 120.0f, makeup = 0.0f;

    void makeBands (double sr, BiquadCoeffs (&out)[numEqBands]) const
    {
        for (int i = 0; i < numEqBands; ++i)
            out[i] = bands[(size_t) i].coeffs (sr);
    }

    /** Total EQ response in dB at frequency f (for the curve in the UI). */
    double responseDb (double f, double sr) const
    {
        BiquadCoeffs coeffs[numEqBands];
        makeBands (sr, coeffs);
        double mag = 1.0;
        for (auto& b : coeffs)
            if (! b.isIdentity)
                mag *= b.magnitude (f, sr);
        return juce::Decibels::gainToDecibels (mag, -60.0);
    }
};

//==============================================================================
/** Amplitude envelope applied to one mic channel of every hit.
    Attack ramps in, decay falls to the sustain level, release starts at the MIDI note-off. */
struct EnvSettings
{
    bool  on = false;
    float attackMs = 0.0f, decayMs = 500.0f, sustain = 1.0f /* 0..1 */, releaseMs = 3000.0f;

    float levelBeforeRelease (double t) const
    {
        const double a = attackMs * 0.001, d = juce::jmax (0.001, decayMs * 0.001);
        if (t < a)
            return (float) (t / a);
        return (float) (sustain + (1.0 - sustain) * std::exp (-5.0 * (t - a) / d));
    }

    /** Gain at time t (seconds since the hit). releaseAt < 0 means no note-off yet. */
    float at (double t, double releaseAt) const
    {
        if (releaseAt < 0.0 || t < releaseAt)
            return levelBeforeRelease (t);

        const double r = juce::jmax (0.001, releaseMs * 0.001), x = t - releaseAt;
        if (x >= r)
            return 0.0f;
        return levelBeforeRelease (releaseAt) * (float) (std::exp (-4.0 * x / r) * (1.0 - x / r));
    }
};

//==============================================================================
/** Stereo 4-band EQ (each band: high pass, low shelf, bell, high shelf or low pass) followed by a feed-forward compressor. */
class ChannelFx
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        reset();
    }

    void reset()
    {
        for (auto& b : state)
            for (auto& s : b)
                s = {};
        envDb = 0.0f;
    }

    /** Processes both channels of buffer in place. Returns the largest gain reduction (dB, >= 0). */
    float process (juce::AudioBuffer<float>& buf, int numSamples, const FxSettings& s)
    {
        if (s.eqOn != eqWasOn || s.compOn != compWasOn)
        {
            if (s.eqOn && ! eqWasOn)
                for (auto& b : state) for (auto& st : b) st = {};
            if (s.compOn && ! compWasOn)
                envDb = 0.0f;
            eqWasOn = s.eqOn;
            compWasOn = s.compOn;
        }

        float* L = buf.getWritePointer (0);
        float* R = buf.getWritePointer (1);

        if (s.eqOn)
        {
            BiquadCoeffs bands[numEqBands];
            s.makeBands (sampleRate, bands);

            for (int b = 0; b < numEqBands; ++b)
            {
                const auto& c = bands[b];
                if (c.isIdentity)
                    continue;
                runBiquad (c, state[(size_t) b][0], L, numSamples);
                runBiquad (c, state[(size_t) b][1], R, numSamples);
            }
        }

        float maxGr = 0.0f;
        if (s.compOn)
        {
            const float attack  = std::exp (-1.0f / (0.001f * juce::jmax (0.05f, s.attackMs)  * (float) sampleRate));
            const float release = std::exp (-1.0f / (0.001f * juce::jmax (1.0f,  s.releaseMs) * (float) sampleRate));
            const float slope = 1.0f - 1.0f / juce::jmax (1.0f, s.ratio);
            const float knee = 6.0f, thr = s.threshold;
            const float makeup = juce::Decibels::decibelsToGain (s.makeup);

            for (int i = 0; i < numSamples; ++i)
            {
                const float peak = juce::jmax (std::abs (L[i]), std::abs (R[i]));
                const float inDb = juce::Decibels::gainToDecibels (peak, -120.0f);

                // Soft-knee gain computer: target gain reduction in dB.
                const float over = inDb - thr;
                float target = 0.0f;
                if (over > knee * 0.5f)        target = slope * over;
                else if (over > -knee * 0.5f)  target = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);

                const float coeff = target > envDb ? attack : release;
                envDb = target + coeff * (envDb - target);
                maxGr = juce::jmax (maxGr, envDb);

                const float g = juce::Decibels::decibelsToGain (-envDb) * makeup;
                L[i] *= g;
                R[i] *= g;
            }
        }

        return maxGr;
    }

private:
    struct State { double z1 = 0, z2 = 0; };

    static void runBiquad (const BiquadCoeffs& c, State& st, float* x, int n)
    {
        double z1 = st.z1, z2 = st.z2;
        for (int i = 0; i < n; ++i)
        {
            const double in = x[i];
            const double out = c.b0 * in + z1;
            z1 = c.b1 * in - c.a1 * out + z2;
            z2 = c.b2 * in - c.a2 * out;
            x[i] = (float) out;
        }
        st.z1 = z1;
        st.z2 = z2;
    }

    double sampleRate = 48000.0;
    std::array<std::array<State, 2>, numEqBands> state {};
    float envDb = 0.0f;
    bool eqWasOn = false, compWasOn = false;
};

} // namespace sad

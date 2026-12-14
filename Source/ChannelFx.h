#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wfloat-equal", "-Wshadow", "-Wconversion", "-Wsign-conversion", "-Wimplicit-float-conversion")
#include "GyrafModel.h"
JUCE_END_IGNORE_WARNINGS_GCC_LIKE
JUCE_BEGIN_IGNORE_WARNINGS_MSVC (4244 4456 4458)
JUCE_END_IGNORE_WARNINGS_MSVC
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

//==============================================================================
// Compressor types
enum CompType { CompClean, Comp1176, CompLA2A, CompDbx160, CompGcoBus, NumCompTypes };

inline const char* compTypeName (int t)
{
    static const char* names[] = { "Clean", "1176", "LA-2A", "dbx 160", "GCO Bus" };
    return names[t];
}

/** Which of threshold / ratio / attack / release each type uses (the others are fixed by the model). */
inline bool compTypeUsesRatio (int t)   { return t != CompLA2A; }
inline bool compTypeUsesAttack (int t)  { return t == CompClean || t == Comp1176 || t == CompGcoBus; }
inline bool compTypeUsesRelease (int t) { return t == CompClean || t == Comp1176 || t == CompGcoBus; }

// Saturation types
enum SatType { SatTape, SatTube, SatTransistor, SatHardClip, SatFuzz, SatLoFi, NumSatTypes };

inline const char* satTypeName (int t)
{
    static const char* names[] = { "Tape", "Tube", "Transistor", "Hard Clip", "Fuzz", "Lo-Fi" };
    return names[t];
}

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
    int   compType = 0;   // see compTypeName()
    float threshold = -18.0f, ratio = 4.0f, attackMs = 10.0f, releaseMs = 120.0f, makeup = 0.0f;

    // Transient designer (after the compressor): -100..+100 %
    bool  trOn = false;
    float trAttack = 0.0f, trSustain = 0.0f;

    // Saturation / distortion (last in the chain)
    bool  satOn = false;
    int   satType = 0;    // see satTypeName()
    float satDrive = 6.0f /* dB */, satMix = 100.0f /* % */, satOut = 0.0f /* dB */;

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
/** One channel's insert chain: 4-band EQ -> compressor (5 types) -> transient designer -> saturation. Stereo. */
class ChannelFx
{
public:
    void prepare (double sr, int maxBlock)
    {
        sampleRate = sr;
        blockSize = juce::jmax (32, maxBlock);
        oversampler.initProcessing ((size_t) blockSize);
        gyraf.prepare (sr);
        gyraf.setNoiseEnabled (false);
        gyraf.setColour (1.0f);
        reset();
    }

    void reset()
    {
        for (auto& b : state)
            for (auto& s : b)
                s = {};
        envDb = 0.0f;
        rmsPower = 0.0f;
        timeInGr = 0.0f;
        trFastA = trSlowA = trFastS = trSlowS = trGainDb = 0.0f;
        for (auto& d : dcX) d = 0.0f;
        for (auto& d : dcY) d = 0.0f;
        for (auto& d : lpState) d = 0.0f;
        for (auto& d : crushHold) d = 0.0f;
        crushCount = 0;
        oversampler.reset();
        gyraf.reset();
    }

    /** Processes both channels of buf in place. Returns the largest gain reduction (dB, >= 0). */
    float process (juce::AudioBuffer<float>& buf, int numSamples, const FxSettings& s)
    {
        if (s.eqOn && ! eqWasOn)
            for (auto& b : state) for (auto& st : b) st = {};
        if (s.compOn && (! compWasOn || s.compType != lastCompType))
        {
            envDb = 0.0f; rmsPower = 0.0f; timeInGr = 0.0f;
            gyraf.reset();
        }
        if (s.trOn && ! trWasOn)
            trFastA = trSlowA = trFastS = trSlowS = trGainDb = 0.0f;
        eqWasOn = s.eqOn; compWasOn = s.compOn; trWasOn = s.trOn; lastCompType = s.compType;

        float* L = buf.getWritePointer (0);
        float* R = buf.getWritePointer (1);

        if (s.eqOn)
        {
            BiquadCoeffs bands[numEqBands];
            s.makeBands (sampleRate, bands);
            for (int b = 0; b < numEqBands; ++b)
            {
                if (bands[b].isIdentity)
                    continue;
                runBiquad (bands[b], state[(size_t) b][0], L, numSamples);
                runBiquad (bands[b], state[(size_t) b][1], R, numSamples);
            }
        }

        float gr = 0.0f;
        if (s.compOn)
            gr = s.compType == CompGcoBus ? compressGcoBus (buf, numSamples, s) : compress (L, R, numSamples, s);

        if (s.trOn && (std::abs (s.trAttack) > 0.5f || std::abs (s.trSustain) > 0.5f))
            transient (L, R, numSamples, s);

        if (s.satOn)
            saturate (buf, numSamples, s);

        return gr;
    }

private:
    //==========================================================================
    // Compressor: one gain computer, with the detector, knee, timing and colour of each type.
    float compress (float* L, float* R, int n, const FxSettings& s)
    {
        const float sr = (float) sampleRate;
        auto coef = [sr] (float ms) { return std::exp (-1.0f / (0.001f * juce::jmax (0.01f, ms) * sr)); };

        float ratio = juce::jmax (1.0f, s.ratio), knee = 6.0f, attackMs = s.attackMs, releaseMs = s.releaseMs;
        bool rmsDetector = false;
        float rmsMs = 0.0f, colour = 0.0f;

        switch (s.compType)
        {
            case Comp1176:
            {
                // FET: very fast peak detector, ratio buttons 4/8/12/20, the knobs cover the 1176 ranges.
                const float steps[] = { 4.0f, 8.0f, 12.0f, 20.0f };
                float best = steps[0];
                for (float v : steps) if (std::abs (std::log (v / ratio)) < std::abs (std::log (best / ratio))) best = v;
                ratio = best;
                knee = ratio <= 4.0f ? 4.0f : 2.0f;
                attackMs  = 0.02f + 0.78f * juce::jlimit (0.0f, 1.0f, s.attackMs / 100.0f);    // 20 us .. 800 us
                releaseMs = 50.0f + 1050.0f * juce::jlimit (0.0f, 1.0f, s.releaseMs / 1000.0f); // 50 ms .. 1.1 s
                colour = 0.06f;
                break;
            }
            case CompLA2A:
                // Opto: RMS-ish detector, ~3:1 with a very soft knee, fixed 10 ms attack,
                // two-stage release (fast at first, slower the longer it has been compressing).
                ratio = 3.0f; knee = 14.0f; rmsDetector = true; rmsMs = 8.0f;
                attackMs = 10.0f;
                releaseMs = 60.0f + juce::jmin (1.0f, timeInGr / 2.0f) * 1400.0f;
                colour = 0.03f;
                break;
            case CompDbx160:
                // VCA: true-RMS detector, hard knee, program-dependent timing (~120 dB/s release).
                knee = 0.5f; rmsDetector = true; rmsMs = 5.0f;
                attackMs = 15.0f;
                releaseMs = -1.0f;   // linear in dB, see below
                break;
            default: break;
        }

        const float aAtt = coef (attackMs), aRel = releaseMs > 0.0f ? coef (releaseMs) : 0.0f;
        const float aRms = rmsDetector ? coef (rmsMs) : 0.0f;
        const float slope = 1.0f - 1.0f / ratio, thr = s.threshold;
        const float makeup = juce::Decibels::decibelsToGain (s.makeup);
        const float dbxRelPerSample = 120.0f / sr;
        float maxGr = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            const float peak = juce::jmax (std::abs (L[i]), std::abs (R[i]));
            float inDb;
            if (rmsDetector)
            {
                const float p = 0.5f * (L[i] * L[i] + R[i] * R[i]);
                rmsPower = p + aRms * (rmsPower - p);
                inDb = 10.0f * std::log10 (rmsPower + 1.0e-12f);
            }
            else
                inDb = juce::Decibels::gainToDecibels (peak, -120.0f);

            const float over = inDb - thr;
            float target = 0.0f;
            if (over > knee * 0.5f)        target = slope * over;
            else if (over > -knee * 0.5f)  target = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);

            if (s.compType == CompDbx160)
            {
                if (target > envDb)
                {
                    // faster for bigger jumps (program dependent attack)
                    const float a = coef (juce::jlimit (1.0f, 30.0f, 15.0f * 10.0f / juce::jmax (1.0f, target - envDb)));
                    envDb = target + a * (envDb - target);
                }
                else
                    envDb = juce::jmax (target, envDb - dbxRelPerSample);
            }
            else
            {
                const float a = target > envDb ? aAtt : aRel;
                envDb = target + a * (envDb - target);
            }

            maxGr = juce::jmax (maxGr, envDb);
            float g = juce::Decibels::decibelsToGain (-envDb) * makeup;
            float l = L[i] * g, r = R[i] * g;

            if (colour > 0.0f && envDb > 0.1f)
            {
                // a little harmonic colour that grows with the gain reduction
                const float k = colour * juce::jmin (1.0f, envDb / 12.0f);
                l = l + k * (l * std::abs (l) - l * l * l);
                r = r + k * (r * std::abs (r) - r * r * r);
            }
            L[i] = l; R[i] = r;
        }

        if (s.compType == CompLA2A)
            timeInGr = maxGr > 1.0f ? timeInGr + (float) n / sr : juce::jmax (0.0f, timeInGr - 2.0f * (float) n / sr);
        return maxGr;
    }

    // GCO Bus: the measured model from GCO BusComp (SSL-style bus compressor).
    float compressGcoBus (juce::AudioBuffer<float>& buf, int n, const FxSettings& s)
    {
        using namespace Gyraf;
        const float ratios[] = { 2.0f, 4.0f, 10.0f };
        int r = 0;
        for (int i = 1; i < 3; ++i) if (std::abs (std::log (ratios[i] / s.ratio)) < std::abs (std::log (ratios[r] / s.ratio))) r = i;
        gyraf.setRatio (r);

        // threshold knob (dB) -> model position (the row of measured thresholds for this ratio)
        float pos = 0.0f;
        for (int i = 0; i < kNumThreshold - 1; ++i)
        {
            const float a = kT[r][i], b = kT[r][i + 1];
            if (s.threshold <= a && s.threshold >= b) { pos = (float) i + (a - s.threshold) / (a - b); break; }
            if (s.threshold < b) pos = (float) (i + 1);
        }
        gyraf.setThreshold (pos);

        int att = 0;
        for (int i = 1; i < kNumAttack; ++i)
            if (std::abs (std::log (kAttackSec[r][i] * 1000.0f / s.attackMs)) < std::abs (std::log (kAttackSec[r][att] * 1000.0f / s.attackMs))) att = i;
        gyraf.setAttack (att);

        int rel = 4;   // Auto above 800 ms
        if (s.releaseMs < 800.0f)
        {
            rel = 0;
            for (int i = 1; i < 4; ++i)
                if (std::abs (std::log (kReleaseSec[i] * 1000.0f / s.releaseMs)) < std::abs (std::log (kReleaseSec[rel] * 1000.0f / s.releaseMs))) rel = i;
        }
        gyraf.setRelease (rel);
        gyraf.setMakeupDb (s.makeup);

        float maxGr = 0.0f;
        for (int start = 0; start < n; start += 64)
        {
            const int len = juce::jmin (64, n - start);
            float* ptrs[2] = { buf.getWritePointer (0, start), buf.getWritePointer (1, start) };
            gyraf.process (ptrs, 2, len);
            maxGr = juce::jmax (maxGr, gyraf.getGainReductionDb());
        }
        return maxGr;
    }

    //==========================================================================
    // Transient designer: compares fast and slow envelopes (SPL style).
    void transient (float* L, float* R, int n, const FxSettings& s)
    {
        const float sr = (float) sampleRate;
        auto coef = [sr] (float ms) { return std::exp (-1.0f / (0.001f * ms * sr)); };
        const float fA = coef (0.5f), sA = coef (25.0f), relA = coef (120.0f);        // attack detector
        const float fS = coef (20.0f), sS = coef (350.0f), atkS = coef (1.0f);       // sustain detector
        const float smooth = coef (2.0f);
        const float amtA = s.trAttack / 100.0f, amtS = s.trSustain / 100.0f;

        for (int i = 0; i < n; ++i)
        {
            const float x = juce::jmax (std::abs (L[i]), std::abs (R[i])) + 1.0e-9f;

            trFastA = x > trFastA ? x + fA * (trFastA - x) : x + relA * (trFastA - x);
            trSlowA = x > trSlowA ? x + sA * (trSlowA - x) : x + relA * (trSlowA - x);
            trFastS = x > trFastS ? x + atkS * (trFastS - x) : x + fS * (trFastS - x);
            trSlowS = x > trSlowS ? x + atkS * (trSlowS - x) : x + sS * (trSlowS - x);

            const float attackDb  = juce::jmax (0.0f, juce::Decibels::gainToDecibels (trFastA / trSlowA, -60.0f));
            const float sustainDb = juce::jmax (0.0f, juce::Decibels::gainToDecibels (trSlowS / trFastS, -60.0f));
            const float target = juce::jlimit (-15.0f, 15.0f, amtA * attackDb * 0.6f + amtS * sustainDb * 0.8f);
            trGainDb = target + smooth * (trGainDb - target);

            const float g = juce::Decibels::decibelsToGain (trGainDb);
            L[i] *= g; R[i] *= g;
        }
    }

    //==========================================================================
    // Saturation: 2x oversampled waveshapers (Lo-Fi runs at the base rate on purpose).
    static float shape (int type, float x)
    {
        switch (type)
        {
            case SatTape:       return std::tanh (x);
            case SatTube:       return x >= 0.0f ? std::tanh (x) : std::tanh (0.7f * x) / 0.7f * 0.85f + 0.15f * x * 0.7f;
            case SatTransistor: { const float c = juce::jlimit (-1.5f, 1.5f, x); return c - c * c * c / 6.75f; }
            case SatHardClip:   return juce::jlimit (-1.0f, 1.0f, x);
            case SatFuzz:       return (x >= 0.0f ? 1.0f : -1.0f) * (1.0f - std::exp (-3.0f * std::abs (x)));
            default:            return x;
        }
    }

    void saturate (juce::AudioBuffer<float>& buf, int n, const FxSettings& s)
    {
        const float drive = juce::Decibels::decibelsToGain (s.satDrive);
        const float out = juce::Decibels::decibelsToGain (s.satOut);
        const float wet = juce::jlimit (0.0f, 1.0f, s.satMix / 100.0f);
        // keep the level roughly constant while driving: divide by the shaper's gain at -12 dBFS
        const float ref = 0.25f;
        const float comp = s.satType == SatLoFi ? 1.0f : ref / juce::jmax (1.0e-3f, std::abs (shape (s.satType, ref * drive)));

        for (int start = 0; start < n; start += blockSize)
        {
            const int len = juce::jmin (blockSize, n - start);
            dry.setSize (2, len, false, false, true);
            dry.copyFrom (0, 0, buf, 0, start, len);
            dry.copyFrom (1, 0, buf, 1, start, len);

            if (s.satType == SatLoFi)
            {
                // bits and sample rate fall as the drive goes up
                const float bits = juce::jmax (3.0f, 16.0f - s.satDrive * 0.5f);
                const float q = std::pow (2.0f, bits - 1.0f);
                const int hold = 1 + (int) (s.satDrive / 3.0f);
                for (int i = 0; i < len; ++i)
                {
                    if (crushCount++ % hold == 0)
                        for (int c = 0; c < 2; ++c)
                            crushHold[c] = std::round (buf.getSample (c, start + i) * q) / q;
                    for (int c = 0; c < 2; ++c)
                        buf.setSample (c, start + i, crushHold[c]);
                }
            }
            else
            {
                juce::dsp::AudioBlock<float> block (buf.getArrayOfWritePointers(), 2, (size_t) start, (size_t) len);
                auto up = oversampler.processSamplesUp (block);
                for (size_t c = 0; c < up.getNumChannels(); ++c)
                {
                    float* d = up.getChannelPointer (c);
                    for (size_t i = 0; i < up.getNumSamples(); ++i)
                        d[i] = shape (s.satType, d[i] * drive) * comp;
                }
                oversampler.processSamplesDown (block);

                if (s.satType == SatTube || s.satType == SatTape)
                {
                    // block DC from the asymmetric curve; tape also loses a little top end
                    const float lp = std::exp (-juce::MathConstants<float>::twoPi * 14000.0f / (float) sampleRate);
                    for (int c = 0; c < 2; ++c)
                    {
                        float* d = buf.getWritePointer (c, start);
                        for (int i = 0; i < len; ++i)
                        {
                            float y = d[i];
                            const float hp = y - dcX[c] + 0.9995f * dcY[c];
                            dcX[c] = y; dcY[c] = hp; y = hp;
                            if (s.satType == SatTape)
                            {
                                lpState[c] = y + lp * (lpState[c] - y);
                                y = lpState[c];
                            }
                            d[i] = y;
                        }
                    }
                }
            }

            for (int c = 0; c < 2; ++c)
            {
                float* d = buf.getWritePointer (c, start);
                const float* x = dry.getReadPointer (c);
                for (int i = 0; i < len; ++i)
                    d[i] = (x[i] + wet * (d[i] - x[i])) * out;
            }
        }
    }

    //==========================================================================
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
    int blockSize = 512;
    std::array<std::array<State, 2>, numEqBands> state {};
    float envDb = 0.0f, rmsPower = 0.0f, timeInGr = 0.0f;
    float trFastA = 0, trSlowA = 0, trFastS = 0, trSlowS = 0, trGainDb = 0;
    float dcX[2] {}, dcY[2] {}, lpState[2] {}, crushHold[2] {};
    int crushCount = 0;
    bool eqWasOn = false, compWasOn = false, trWasOn = false;
    int lastCompType = -1;
    juce::dsp::Oversampling<float> oversampler { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true };
    juce::AudioBuffer<float> dry { 2, 512 };
    Gyraf::Model gyraf;
};

//==============================================================================
/** Lookahead peak limiter for the master (stereo). */
class Limiter
{
public:
    static constexpr double lookaheadSeconds = 0.0015;

    void prepare (double sr)
    {
        sampleRate = sr;
        lookahead = juce::jmax (1, (int) std::round (lookaheadSeconds * sr));
        delay.setSize (2, lookahead + 1);
        delay.clear();
        gains.assign ((size_t) lookahead + 1, 1.0f);
        pos = 0; gain = 1.0f;
    }

    int getLatency() const { return lookahead; }

    /** Returns the largest gain reduction in dB. */
    float process (juce::AudioBuffer<float>& buf, int n, float inputGainDb, float ceilingDb, float releaseMs)
    {
        const float in = juce::Decibels::decibelsToGain (inputGainDb);
        const float ceil = juce::Decibels::decibelsToGain (ceilingDb);
        const float rel = std::exp (-1.0f / (0.001f * juce::jmax (1.0f, releaseMs) * (float) sampleRate));
        const float att = std::exp (-4.0f / (float) lookahead);
        const int size = lookahead + 1;
        float minGain = 1.0f;

        float* L = buf.getWritePointer (0);
        float* R = buf.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            const float l = L[i] * in, r = R[i] * in;
            const float peak = juce::jmax (std::abs (l), std::abs (r));
            gains[(size_t) pos] = peak > ceil ? ceil / peak : 1.0f;
            delay.setSample (0, pos, l);
            delay.setSample (1, pos, r);

            float target = 1.0f;   // the lowest gain needed in the lookahead window
            for (float g : gains) target = juce::jmin (target, g);

            gain = target < gain ? target + att * (gain - target) : target + rel * (gain - target);
            gain = juce::jmin (gain, 1.0f);
            minGain = juce::jmin (minGain, gain);

            const int readPos = (pos + 1) % size;
            L[i] = juce::jlimit (-ceil, ceil, delay.getSample (0, readPos) * gain);
            R[i] = juce::jlimit (-ceil, ceil, delay.getSample (1, readPos) * gain);
            pos = readPos;
        }
        return -juce::Decibels::gainToDecibels (minGain, -60.0f);
    }

private:
    double sampleRate = 48000.0;
    int lookahead = 72, pos = 0;
    float gain = 1.0f;
    juce::AudioBuffer<float> delay;
    std::vector<float> gains;
};

} // namespace sad

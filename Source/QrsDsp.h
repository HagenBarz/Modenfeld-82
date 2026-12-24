/*
  ==============================================================================

    QrsDsp.h
    Core DSP engine for Modenfeld '82 (Quantec Room Simulator inspired reverb).

    Architecture:
      - Input Level & Analog Headroom Saturation + Peak Metering
      - Independent Early Reflections Engine (16-tap stereo physical room cluster)
        with dedicated First Reflection Delay & Level
      - Independent Pre-Delay feeding a 16-Channel Orthogonal Modal FDN
        (fast 16x16 Walsh-Hadamard mixing with incommensurate prime room-mode
        ratios scaled by Room Size^(1/3), 1 m^3 .. 100,000 m^3)
      - Exact Per-Line 3-Band Decay Contour (cascaded monotonic 1st-order
        Jot/Schlecht low & high shelving absorption filters)
      - Lossless Unity-Energy FREEZE / HOLD mode with click-free crossfade
      - Switchable Vintage '82 Converter Stage (~32.768 kHz band-limited
        4th-order anti-aliasing/reconstruction filters + gain-ranged 12-bit
        companded quantization with TPDF dither) vs. Full-Bandwidth Modern Mode
      - Optional micro-modulation (0% default for authentic unmodulated QRS)

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace QrsDsp
{

inline constexpr float kPi    = 3.14159265358979323846f;
inline constexpr float kTwoPi = 6.28318530717958647692f;

//==============================================================================
// Simple lock-free fast PRNG for TPDF dither
struct FastRng
{
    uint32_t state = 0x1982CAFEu;

    inline float nextUniform() noexcept
    {
        state = state * 1664525u + 1013904223u;
        return static_cast<float> ((state >> 8) & 0x00FFFFFFu) * (1.0f / 16777216.0f);
    }

    // Triangular PDF in [-1.0, +1.0]
    inline float nextTpdf() noexcept
    {
        return (nextUniform() - nextUniform());
    }
};

//==============================================================================
// Circular delay line with linear & cubic interpolation
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        int size = 1;
        while (size < maxDelaySamples + 8)
            size <<= 1;

        buffer.assign (static_cast<size_t> (size), 0.0f);
        mask = size - 1;
        writePos = 0;
    }

    void reset()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
    }

    inline void push (float x) noexcept
    {
        buffer[static_cast<size_t> (writePos)] = x;
        writePos = (writePos + 1) & mask;
    }

    inline float readInt (int delaySamples) const noexcept
    {
        const int d = juce::jlimit (1, mask - 1, delaySamples);
        return buffer[static_cast<size_t> ((writePos - d) & mask)];
    }

    inline float readLinear (float delaySamples) const noexcept
    {
        const float maxD = static_cast<float> (mask - 2);
        const float d = juce::jlimit (1.0f, maxD, delaySamples);
        const float readIdx = static_cast<float> (writePos) - d;
        const int i0 = static_cast<int> (std::floor (readIdx));
        const float frac = readIdx - static_cast<float> (i0);

        const float s0 = buffer[static_cast<size_t> (i0 & mask)];
        const float s1 = buffer[static_cast<size_t> ((i0 + 1) & mask)];
        return s0 + frac * (s1 - s0);
    }

    inline float readHermite (float delaySamples) const noexcept
    {
        const float maxD = static_cast<float> (mask - 4);
        const float d = juce::jlimit (2.0f, maxD, delaySamples);
        const float readIdx = static_cast<float> (writePos) - d;
        const int i1 = static_cast<int> (std::floor (readIdx));
        const float f = readIdx - static_cast<float> (i1);

        const float y0 = buffer[static_cast<size_t> ((i1 - 1) & mask)];
        const float y1 = buffer[static_cast<size_t> ( i1      & mask)];
        const float y2 = buffer[static_cast<size_t> ((i1 + 1) & mask)];
        const float y3 = buffer[static_cast<size_t> ((i1 + 2) & mask)];

        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);

        return ((c3 * f + c2) * f + c1) * f + c0;
    }

private:
    std::vector<float> buffer;
    int mask = 0;
    int writePos = 0;
};

//==============================================================================
// Short Schroeder allpass diffuser (smooth, uncolored transient diffusion)
class AllpassDiffuser
{
public:
    void prepare (int maxDelaySamples)
    {
        delay.prepare (maxDelaySamples);
    }

    void reset()
    {
        delay.reset();
    }

    inline float process (float x, float delaySamples, float g) noexcept
    {
        const float delayed = delay.readLinear (delaySamples);
        const float v = x - g * delayed;
        delay.push (v);
        return delayed + g * v;
    }

    // Exact integer-sample Schroeder allpass: strictly unitary |H(w)| == 1.000
    // at all frequencies (ideal inside FDN feedback loops & lossless FREEZE).
    inline float processInt (float x, int delaySamples, float g) noexcept
    {
        const float delayed = delay.readInt (delaySamples);
        const float v = x - g * delayed;
        delay.push (v);
        return delayed + g * v;
    }

private:
    DelayLine delay;
};

//==============================================================================
// Monotonic 1st-order proportional low/high shelving filter (Jot/Schlecht)
// Guaranteed strictly inside unit circle and bounded between 1 and G at all freq.
class FirstOrderShelf
{
public:
    void reset() noexcept { z1 = 0.0f; }

    void setLowShelf (float gainDc, float cutoffHz, float sampleRate) noexcept
    {
        const float g = juce::jlimit (0.0005f, 20.0f, gainDc);
        const float fc = juce::jlimit (20.0f, sampleRate * 0.45f, cutoffHz);
        const float k = std::tan (kPi * fc / sampleRate);
        const float s = std::sqrt (g);

        const float a0 = k + s;
        const float invA0 = 1.0f / a0;
        b0 = (k * g + s) * invA0;
        b1 = (k * g - s) * invA0;
        a1 = (k - s) * invA0;
    }

    void setHighShelf (float gainNyquist, float cutoffHz, float sampleRate) noexcept
    {
        const float g = juce::jlimit (0.0005f, 20.0f, gainNyquist);
        const float fc = juce::jlimit (20.0f, sampleRate * 0.45f, cutoffHz);
        const float k = std::tan (kPi * fc / sampleRate);
        const float s = std::sqrt (g);
        const float invS = 1.0f / s;

        const float a0 = k + invS;
        const float invA0 = 1.0f / a0;
        b0 = (k + s) * invA0;
        b1 = (k - s) * invA0;
        a1 = (k - invS) * invA0;
    }

    inline float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y;
        return y;
    }

private:
    float b0 = 1.0f, b1 = 0.0f, a1 = 0.0f;
    float z1 = 0.0f;
};

//==============================================================================
// Simple 1st-order DC blocker (~15 Hz high-pass)
class DcBlocker
{
public:
    void prepare (float sampleRate) noexcept
    {
        const float fc = 15.0f;
        r = std::exp (-kTwoPi * fc / std::max (8000.0f, sampleRate));
        reset();
    }

    void reset() noexcept
    {
        x1 = 0.0f;
        y1 = 0.0f;
    }

    inline float process (float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = y;
        return y;
    }

private:
    float r = 0.998f;
    float x1 = 0.0f, y1 = 0.0f;
};

//==============================================================================
// 4th-order Butterworth LPF (two cascaded biquads) for vintage ADC/DAC filters
class Butterworth4thLPF
{
public:
    void prepare (float cutoffHz, float sampleRate) noexcept
    {
        const float fc = juce::jlimit (1000.0f, sampleRate * 0.44f, cutoffHz);
        // Butterworth 4th-order stage Q values: 0.5411961 and 1.3065630
        setBiquad (s1, fc, 0.5411961f, sampleRate);
        setBiquad (s2, fc, 1.3065630f, sampleRate);
        reset();
    }

    void reset() noexcept
    {
        s1.z1 = s1.z2 = 0.0f;
        s2.z1 = s2.z2 = 0.0f;
    }

    inline float process (float x) noexcept
    {
        return processBiquad (s2, processBiquad (s1, x));
    }

private:
    struct Biquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;
    };

    static void setBiquad (Biquad& b, float fc, float q, float fs) noexcept
    {
        const float w0 = kTwoPi * fc / fs;
        const float cosW = std::cos (w0);
        const float sinW = std::sin (w0);
        const float alpha = sinW / (2.0f * q);

        const float a0 = 1.0f + alpha;
        const float invA0 = 1.0f / a0;

        b.b0 = ((1.0f - cosW) * 0.5f) * invA0;
        b.b1 = (1.0f - cosW) * invA0;
        b.b2 = b.b0;
        b.a1 = (-2.0f * cosW) * invA0;
        b.a2 = (1.0f - alpha) * invA0;
    }

    static inline float processBiquad (Biquad& b, float x) noexcept
    {
        const float y = b.b0 * x + b.z1;
        b.z1 = b.b1 * x - b.a1 * y + b.z2;
        b.z2 = b.b2 * x - b.a2 * y;
        return y;
    }

    Biquad s1, s2;
};

//==============================================================================
// Authentic 1982 Quantec QRS Converter & Analog Stage
// Models:
//   - Warm analog input headroom / soft saturation
//   - Pre-ADC 4th-order anti-aliasing LPF (~13.2 kHz)
//   - 32.768 kHz fractional sample-rate converter texture
//   - Gain-ranged (companded) 12-bit quantization with TPDF dither
//   - Post-DAC 4th-order reconstruction LPF (~13.6 kHz)
class VintageConverterStage
{
public:
    void prepare (float sampleRate)
    {
        fs = std::max (8000.0f, sampleRate);
        const float vintageRate = 32768.0f;
        phaseInc = std::min (1.0f, vintageRate / fs);

        for (size_t ch = 0; ch < 2; ++ch)
        {
            preAdcLpf[ch].prepare (11800.0f, fs);
            postDacLpf[ch].prepare (12400.0f, fs);
            rng[ch].state = 0x19820001u + static_cast<uint32_t> (ch * 7919);
        }
        envAttack = std::exp (-1.0f / (0.002f * fs));
        envRelease = std::exp (-1.0f / (0.060f * fs));
        reset();
    }

    void reset()
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            preAdcLpf[ch].reset();
            postDacLpf[ch].reset();
            heldSample[ch] = 0.0f;
            prevHeld[ch] = 0.0f;
            env[ch] = 0.02f;
        }
        phase = 0.0f;
    }

    // Soft analog saturation (transparent below -6 dBFS, warm musical limiting above 0 dBFS)
    static inline float analogSoftClip (float x) noexcept
    {
        constexpr float drive = 0.85f;
        const float scaled = x * drive;
        return std::tanh (scaled) * (1.0f / drive);
    }

    inline void processInputAdc (float& left, float& right, float vintageBlend) noexcept
    {
        if (vintageBlend <= 0.0001f)
            return;

        float in[2] = { left, right };
        float out[2];

        phase += phaseInc;
        const bool sampleTick = (phase >= 1.0f);
        if (sampleTick)
            phase -= 1.0f;

        for (size_t ch = 0; ch < 2; ++ch)
        {
            // Analog saturation + anti-aliasing LPF
            float v = preAdcLpf[ch].process (analogSoftClip (in[ch]));

            // Gain-ranged (companded) 12-bit quantization with TPDF dither
            const float absV = std::abs (v);
            if (absV > env[ch])
                env[ch] = envAttack * env[ch] + (1.0f - envAttack) * absV;
            else
                env[ch] = envRelease * env[ch] + (1.0f - envRelease) * absV;

            const float range = std::max (env[ch], 0.015f);
            constexpr float levels = 2048.0f; // 12-bit signed (-2048..+2047)
            const float norm = juce::jlimit (-1.0f, 1.0f, v / range);
            const float dithered = norm * levels + rng[ch].nextTpdf() * 0.5f;
            const float quant = std::round (dithered) * (1.0f / levels) * range;

            if (sampleTick)
            {
                prevHeld[ch] = heldSample[ch];
                heldSample[ch] = quant;
            }

            // Smooth blend between ZOH and linear interpolation for authentic 32.8 kHz sheen
            const float resampled = 0.72f * heldSample[ch] + 0.28f * (prevHeld[ch] + phase * (heldSample[ch] - prevHeld[ch]));
            out[ch] = resampled;
        }

        left  = left  + vintageBlend * (out[0] - left);
        right = right + vintageBlend * (out[1] - right);
    }

    inline void processOutputDac (float& left, float& right, float vintageBlend) noexcept
    {
        if (vintageBlend <= 0.0001f)
            return;

        const float dacL = postDacLpf[0].process (analogSoftClip (left));
        const float dacR = postDacLpf[1].process (analogSoftClip (right));

        left  = left  + vintageBlend * (dacL - left);
        right = right + vintageBlend * (dacR - right);
    }

private:
    float fs = 48000.0f;
    float phase = 0.0f;
    float phaseInc = 0.682667f;
    float envAttack = 0.99f;
    float envRelease = 0.999f;

    std::array<Butterworth4thLPF, 2> preAdcLpf;
    std::array<Butterworth4thLPF, 2> postDacLpf;
    std::array<FastRng, 2> rng;
    std::array<float, 2> heldSample { 0.0f, 0.0f };
    std::array<float, 2> prevHeld   { 0.0f, 0.0f };
    std::array<float, 2> env        { 0.02f, 0.02f };
};

//==============================================================================
// Early Reflections Engine — 16-tap stereo physical room reflection cluster
// Scaled by Room Size^(1/3) and offset by First Reflection Delay.
// Configurable wall absorption & reflection density per depth plane (Near/Mid/Far).
class EarlyReflectionsEngine
{
public:
    void prepare (float sampleRate, float wallCutoffHz = 6500.0f, float clusterSpread = 1.0f)
    {
        fs = std::max (8000.0f, sampleRate);
        const int maxSamples = static_cast<int> (std::ceil (0.55f * fs));
        delayL.prepare (maxSamples);
        delayR.prepare (maxSamples);

        wallCoeff = std::exp (-kTwoPi * juce::jlimit (1500.0f, fs * 0.42f, wallCutoffHz) / fs);
        spreadScale = clusterSpread;
        reset();
    }

    void reset()
    {
        delayL.reset();
        delayR.reset();
        lpL = lpR = 0.0f;
    }

    inline void process (float inL, float inR,
                         float firstReflDelayMs,
                         float roomCubeRoot,
                         float decaySec,
                         float vintageBlend,
                         float& outL, float& outR) noexcept
    {
        // Classic QRS sums mono excitation in Vintage mode, stereo in Modern mode
        const float mono = 0.5f * (inL + inR);
        const float feedL = inL + vintageBlend * (mono - inL);
        const float feedR = inR + vintageBlend * (mono - inR);

        delayL.push (feedL);
        delayR.push (feedR);

        // Acoustic tap offsets in ms at reference roomCubeRoot = 10 (1000 m^3)
        // Centered floor/ceiling first reflection (0.00 ms on L & R -> zero Haas pull)
        // followed by symmetrically interleaved sidewall bounces with identical L/R energy.
        static constexpr std::array<float, 8> tapMsL {{
             0.00f,  5.63f,  9.73f, 17.89f, 22.63f, 34.81f, 41.83f, 57.91f
        }};
        static constexpr std::array<float, 8> tapMsR {{
             0.00f,  4.47f, 11.29f, 15.31f, 25.73f, 31.67f, 45.97f, 54.37f
        }};
        static constexpr std::array<float, 8> tapGainsL {{
             0.66f, -0.59f,  0.51f, -0.43f,  0.36f, -0.30f,  0.24f, -0.19f
        }};
        static constexpr std::array<float, 8> tapGainsR {{
             0.66f, -0.59f, -0.51f,  0.43f,  0.36f, -0.30f, -0.24f,  0.19f
        }};

        // Scale reflection spread smoothly by cube root of room volume, capped cleanly
        // so discrete early taps never poke out past a very short decay tail
        const float maxScaleForDecay = juce::jlimit (0.20f, 2.4f, (decaySec * 320.0f) / 58.67f);
        const float scale = juce::jlimit (0.14f, maxScaleForDecay, roomCubeRoot * 0.085f) * spreadScale;
        const float baseSamples = firstReflDelayMs * 0.001f * fs;
        const float msToSamples = 0.001f * fs * scale;

        float sumL = 0.0f;
        float sumR = 0.0f;

        for (size_t i = 0; i < 8; ++i)
        {
            const float dL = std::max (2.0f, baseSamples + tapMsL[i] * msToSamples);
            const float dR = std::max (2.0f, baseSamples + tapMsR[i] * msToSamples);

            // Alternate slight cross-channel reflection bounce for natural spatial envelopment
            const bool cross = (i & 1u) != 0u;
            const float sL = cross ? delayR.readHermite (dL) : delayL.readHermite (dL);
            const float sR = cross ? delayL.readHermite (dR) : delayR.readHermite (dR);

            sumL += tapGainsL[i] * sL;
            sumR += tapGainsR[i] * sR;
        }

        // Normalize cluster RMS
        sumL *= 0.44f;
        sumR *= 0.44f;

        // Subtle acoustic wall high-frequency absorption
        lpL = (1.0f - wallCoeff) * sumL + wallCoeff * lpL;
        lpR = (1.0f - wallCoeff) * sumR + wallCoeff * lpR;

        outL = 0.50f * sumL + 0.50f * lpL;
        outR = 0.50f * sumR + 0.50f * lpR;
    }

private:
    float fs = 48000.0f;
    float wallCoeff = 0.5f;
    float spreadScale = 1.0f;
    float lpL = 0.0f, lpR = 0.0f;
    DelayLine delayL, delayR;
};

//==============================================================================
// 16-Channel Orthogonal Modal Feedback Delay Network ("Modenfeld")
// Faithful to the 1982 Quantec QRS time-invariant room-simulation architecture.
class QrsModalFdn
{
public:
    static constexpr int kNumLines = 16;

    void prepare (float sampleRate)
    {
        fs = std::max (8000.0f, sampleRate);

        // Max delay per line: allocate 280 ms per line for full safety at any sample rate
        const int maxLineSamples = static_cast<int> (std::ceil (0.28f * fs));
        for (int i = 0; i < kNumLines; ++i)
            lines[static_cast<size_t> (i)].prepare (maxLineSamples);

        // 4-stage stereo input diffusion (8 allpasses: 4 L + 4 R)
        const int maxInDiffSamples = static_cast<int> (std::ceil (0.030f * fs));
        for (int i = 0; i < 8; ++i)
            inDiffusers[static_cast<size_t> (i)].prepare (maxInDiffSamples);

        // 16 mutually-prime lossless in-loop allpass diffusers (exact integer lengths)
        const int maxLoopDiffSamples = static_cast<int> (std::ceil (0.012f * fs));
        for (int i = 0; i < kNumLines; ++i)
        {
            const size_t idx = static_cast<size_t> (i);
            loopDiffusers[idx].prepare (maxLoopDiffSamples);
            loopDiffSamples[idx] = std::max (7, static_cast<int> (std::round (kLoopDiffMs[idx] * 0.001f * fs)));
        }

        dcL.prepare (fs);
        dcR.prepare (fs);

        reset();
    }

    void reset()
    {
        for (int i = 0; i < kNumLines; ++i)
        {
            const size_t idx = static_cast<size_t> (i);
            lines[idx].reset();
            loopDiffusers[idx].reset();
            lowShelves[idx].reset();
            highShelves[idx].reset();
            feedbackState[idx] = 0.0f;
        }
        for (int i = 0; i < 8; ++i)
            inDiffusers[static_cast<size_t> (i)].reset();

        dcL.reset();
        dcR.reset();
        coeffUpdateCounter = 0;
        delayInit = false;
    }

    // Mutually prime incommensurate delay ratios (geometric mean ~ 1.0,
    // carefully verified free of 2:1 / 3:2 low-order resonances)
    static constexpr std::array<float, kNumLines> kLineRatios {{
        0.563f, 0.607f, 0.653f, 0.701f,
        0.757f, 0.811f, 0.877f, 0.941f,
        1.009f, 1.087f, 1.163f, 1.249f,
        1.327f, 1.423f, 1.493f, 1.597f
    }};

    // Mutually prime in-loop allpass dispersion times (ms) to scatter comb eigenvalues
    static constexpr std::array<float, kNumLines> kLoopDiffMs {{
        1.27f, 1.49f, 1.73f, 1.97f,
        2.19f, 2.43f, 2.69f, 2.93f,
        3.17f, 3.41f, 3.67f, 3.91f,
        4.19f, 4.43f, 4.67f, 4.91f
    }};

    // Intermediate multi-tap fractions (prime/golden offsets) for smooth early-to-late density
    static constexpr std::array<float, kNumLines> kMidTapFrac {{
        0.37f, 0.61f, 0.43f, 0.67f,
        0.31f, 0.59f, 0.47f, 0.71f,
        0.41f, 0.63f, 0.35f, 0.69f,
        0.49f, 0.57f, 0.39f, 0.65f
    }};

    // Orthogonal polarity signs applied after Hadamard mixing to eliminate DC row symmetry
    static constexpr std::array<float, kNumLines> kPolarity {{
         1.0f, -1.0f,  1.0f,  1.0f,
        -1.0f,  1.0f, -1.0f,  1.0f,
         1.0f, -1.0f, -1.0f,  1.0f,
        -1.0f,  1.0f,  1.0f, -1.0f
    }};

    // Full-cycle ergodic permutation (i -> (5*i + 3) % 16): breaks Hadamard H^2 = I
    // self-return standing waves while preserving exact orthogonality (M^T M = I)
    static constexpr std::array<int, kNumLines> kPerm {{
         3,  8, 13,  2,  7, 12,  1,  6,
        11,  0,  5, 10, 15,  4,  9, 14
    }};

    // Thue-Morse L/R channel assignment (0 = Left, 1 = Right):
    // L R R L  R L L R  R L L R  L R R L
    // Guarantees identical mean delay, identical RMS energy, and zero Haas tilt between L & R.
    static constexpr std::array<int, kNumLines> kLineSide {{
        0, 1, 1, 0,
        1, 0, 0, 1,
        1, 0, 0, 1,
        0, 1, 1, 0
    }};

    // Decorrelated stereo output tap weights (Thue-Morse balanced, exact 4+ / 4- per side)
    static constexpr std::array<float, kNumLines> kOutTapL {{
         0.27f,  0.00f,  0.00f, -0.27f,
         0.00f,  0.27f, -0.27f,  0.00f,
         0.00f, -0.27f,  0.27f,  0.00f,
         0.27f,  0.00f,  0.00f, -0.27f
    }};
    static constexpr std::array<float, kNumLines> kOutTapR {{
         0.00f,  0.27f, -0.27f,  0.00f,
        -0.27f,  0.00f,  0.00f,  0.27f,
         0.27f,  0.00f,  0.00f, -0.27f,
         0.00f, -0.27f,  0.27f,  0.00f
    }};
    static constexpr std::array<float, kNumLines> kMidTapL {{
         0.00f, -0.22f,  0.22f,  0.00f,
         0.22f,  0.00f,  0.00f, -0.22f,
        -0.22f,  0.00f,  0.00f,  0.22f,
         0.00f,  0.22f, -0.22f,  0.00f
    }};
    static constexpr std::array<float, kNumLines> kMidTapR {{
        -0.22f,  0.00f,  0.00f,  0.22f,
         0.00f,  0.22f, -0.22f,  0.00f,
         0.00f,  0.22f, -0.22f,  0.00f,
         0.22f,  0.00f,  0.00f, -0.22f
    }};

    // Physically coherent effective mean loop delay:
    // Honors Room Size directly in all natural rooms, while smoothly preventing
    // high-Q metallic comb ringing (tiny room + long decay) and sparse slaps
    // (huge room + very short decay).
    static inline float computeEffectiveMeanTau (float roomCubeRoot, float decaySec) noexcept
    {
        const float tauRaw = 0.0042f + 0.00175f * roomCubeRoot;
        const float t = std::max (0.10f, decaySec);

        // Smooth modal-density floor for Small Room + Long Decay
        const float minTau = juce::jlimit (0.0055f, 0.038f, 0.0145f * std::pow (t, 0.46f));
        const float dMin = tauRaw - minTau;
        float tau = 0.5f * (tauRaw + minTau + std::sqrt (dMin * dMin + 1.6e-5f));

        // Smooth echo-density ceiling for Huge Room + Very Short Decay
        const float maxTau = juce::jlimit (0.018f, 0.095f, t * 0.068f + 0.014f);
        const float dMax = tau - maxTau;
        tau = 0.5f * (tau + maxTau - std::sqrt (dMax * dMax + 1.6e-5f));

        return juce::jlimit (0.0045f, 0.095f, tau);
    }

    // Fast normalized 16x16 Walsh-Hadamard transform (exact orthogonal matrix)
    static inline void hadamard16 (std::array<float, kNumLines>& v) noexcept
    {
        for (int len = 1; len < kNumLines; len <<= 1)
        {
            const int step = len << 1;
            for (int i = 0; i < kNumLines; i += step)
            {
                for (int j = 0; j < len; ++j)
                {
                    const float a = v[static_cast<size_t> (i + j)];
                    const float b = v[static_cast<size_t> (i + j + len)];
                    v[static_cast<size_t> (i + j)]       = a + b;
                    v[static_cast<size_t> (i + j + len)] = a - b;
                }
            }
        }
        constexpr float invSqrt16 = 0.25f;
        for (int i = 0; i < kNumLines; ++i)
            v[static_cast<size_t> (i)] *= invSqrt16;
    }

    void updateDecayFilters (float roomCubeRoot,
                             float decaySec,
                             float lowMult,
                             float lowFreqHz,
                             float highMult,
                             float highFreqHz,
                             float freezeBlend) noexcept
    {
        const float meanTauSec = computeEffectiveMeanTau (roomCubeRoot, decaySec);
        const float tMid  = std::max (0.05f, decaySec);
        const float tLow  = std::max (0.05f, decaySec * lowMult);
        const float tHigh = std::max (0.04f, decaySec * highMult);

        const float fLow  = juce::jlimit (40.0f, 1000.0f, lowFreqHz);
        const float fHigh = juce::jlimit (std::max (fLow, 1000.0f), fs * 0.44f, highFreqHz);

        // Adaptive in-loop allpass dispersion increases gently when decay/room ratio is high
        const float tauRaw = 0.0042f + 0.00175f * roomCubeRoot;
        const float smallLongStress = juce::jlimit (0.0f, 1.0f, (tMid / std::max (0.005f, tauRaw) - 30.0f) / 150.0f);
        const float hugeShortStress = juce::jlimit (0.0f, 1.0f, (tauRaw / std::max (0.10f, tMid) - 0.045f) / 0.12f);
        loopDiffGain = 0.40f + 0.18f * std::max (smallLongStress, hugeShortStress * 0.75f);
        inDiffGain   = 0.54f + 0.12f * std::max (smallLongStress, hugeShortStress);

        for (int i = 0; i < kNumLines; ++i)
        {
            const size_t idx = static_cast<size_t> (i);
            // Include the in-loop allpass group delay in round-trip tau for exact RT60
            const float apTau = static_cast<float> (loopDiffSamples[idx]) / fs;
            const float tau = meanTauSec * kLineRatios[idx] + apTau;

            // Exact RT60 amplitude decay per round trip: g = 10^(-3 * tau / RT60)
            float gMid  = std::pow (10.0f, -3.0f * tau / tMid);
            float gLow  = std::pow (10.0f, -3.0f * tau / tLow);
            float gHigh = std::pow (10.0f, -3.0f * tau / tHigh);

            gMid  = juce::jlimit (0.002f, 0.9996f, gMid);
            gLow  = juce::jlimit (0.002f, 0.9996f, gLow);
            gHigh = juce::jlimit (0.002f, 0.9996f, gHigh);

            // Smoothly morph to lossless unity (1.0) during FREEZE
            const float effMid  = gMid  + freezeBlend * (1.0f - gMid);
            const float effLow  = gLow  + freezeBlend * (1.0f - gLow);
            const float effHigh = gHigh + freezeBlend * (1.0f - gHigh);

            midGain[idx] = effMid;

            const float shelfLowG  = effLow  / std::max (1.0e-5f, effMid);
            const float shelfHighG = effHigh / std::max (1.0e-5f, effMid);

            lowShelves[idx].setLowShelf (shelfLowG, fLow, fs);
            highShelves[idx].setHighShelf (shelfHighG, fHigh, fs);
        }

        // Gentle level normalization so tiny dry rooms and huge 40s halls sit at a
        // consistent musical loudness without blowing out on long decays
        const float energyRatio = juce::jlimit (0.35f, 80.0f, tMid / std::max (0.005f, meanTauSec));
        inputNorm = juce::jlimit (0.16f, 0.74f, 0.96f / std::pow (energyRatio, 0.24f));
    }

    inline void processSample (float inL, float inR,
                               float roomCubeRoot,
                               float decaySec,
                               float lowMult,
                               float lowFreqHz,
                               float highMult,
                               float highFreqHz,
                               float vintageBlend,
                               float freezeBlend,
                               float& outL, float& outR) noexcept
    {
        // Update filter coefficients every 16 samples (fast & smooth, minimal CPU)
        if ((coeffUpdateCounter++ & 15) == 0)
        {
            updateDecayFilters (roomCubeRoot, decaySec, lowMult, lowFreqHz,
                                highMult, highFreqHz, freezeBlend);
        }

        // Input excitation: Vintage '82 uses classic mono injection into decorrelated
        // 16-ch field; Modern preserves stereo input localization into the modal tank.
        const float mono = 0.5f * (inL + inR);
        const float feedL = (inL + vintageBlend * (mono - inL)) * (1.0f - freezeBlend);
        const float feedR = (inR + vintageBlend * (mono - inR)) * (1.0f - freezeBlend);

        // 4-stage prime-spaced integer Schroeder input diffusion:
        // exact |H(w)| == 1.000 from DC to Nyquist on both L & R (zero HF tilt)
        const float diffScale = juce::jlimit (0.55f, 1.15f, 0.45f + roomCubeRoot * 0.032f);
        const float msToSmp = 0.001f * fs * diffScale;
        const float g1 = inDiffGain;
        const float g2 = inDiffGain * 0.90f;

        float dL = inDiffusers[0].processInt (feedL, std::max (2, static_cast<int> (std::round ( 3.47f * msToSmp))), g1);
        dL       = inDiffusers[1].processInt (dL,    std::max (2, static_cast<int> (std::round ( 6.19f * msToSmp))), g1);
        dL       = inDiffusers[2].processInt (dL,    std::max (2, static_cast<int> (std::round ( 8.87f * msToSmp))), g2);
        dL       = inDiffusers[3].processInt (dL,    std::max (2, static_cast<int> (std::round (14.09f * msToSmp))), g2);

        float dR = inDiffusers[4].processInt (feedR, std::max (2, static_cast<int> (std::round ( 3.83f * msToSmp))), g1);
        dR       = inDiffusers[5].processInt (dR,    std::max (2, static_cast<int> (std::round ( 5.71f * msToSmp))), g1);
        dR       = inDiffusers[6].processInt (dR,    std::max (2, static_cast<int> (std::round ( 9.41f * msToSmp))), g2);
        dR       = inDiffusers[7].processInt (dR,    std::max (2, static_cast<int> (std::round (13.21f * msToSmp))), g2);

        const float injGain = inputNorm * 0.36f;

        // Read all 16 delay lines (pure time-invariant QRS: exact integer lock when
        // stationary for zero HF loss and 100% lossless FREEZE; smooth Hermite slew
        // only during Room Size/Decay parameter changes)
        const float meanDelaySamples = computeEffectiveMeanTau (roomCubeRoot, decaySec) * fs;
        const float slewCoeff = 1.0f - std::exp (-1.0f / (0.055f * fs));

        std::array<float, kNumLines> tapOut;
        float sumL = 0.0f;
        float sumR = 0.0f;

        for (int i = 0; i < kNumLines; ++i)
        {
            const size_t idx = static_cast<size_t> (i);
            const float targetIntDelay = std::max (8.0f, std::round (meanDelaySamples * kLineRatios[idx]));

            if (! delayInit)
                currentDelaySmp[idx] = targetIntDelay;
            else
            {
                const float diff = targetIntDelay - currentDelaySmp[idx];
                if (std::abs (diff) < 0.002f)
                    currentDelaySmp[idx] = targetIntDelay; // exact integer lock!
                else
                    currentDelaySmp[idx] += diff * slewCoeff;
            }

            const float delaySmp = currentDelaySmp[idx];
            const float endTap = lines[idx].readHermite (delaySmp);
            const float midTap = lines[idx].readHermite (std::max (2.0f, delaySmp * kMidTapFrac[idx]));

            tapOut[idx] = endTap;

            // 32-tap decorrelated stereo readout (primary + intermediate taps)
            sumL += kOutTapL[idx] * endTap + kMidTapL[idx] * midTap;
            sumR += kOutTapR[idx] * endTap + kMidTapR[idx] * midTap;
        }
        delayInit = true;

        // Apply per-line lossless in-loop allpass dispersion + 3-band decay shelving
        std::array<float, kNumLines> mixed;
        for (int i = 0; i < kNumLines; ++i)
        {
            const size_t idx = static_cast<size_t> (i);
            float y = loopDiffusers[idx].processInt (tapOut[idx], loopDiffSamples[idx], loopDiffGain);
            y *= midGain[idx];
            y = lowShelves[idx].process (y);
            y = highShelves[idx].process (y);
            mixed[idx] = y;
        }

        // Orthogonal 16x16 Walsh-Hadamard mixing + ergodic permutation & polarity matrix
        hadamard16 (mixed);

        // Inject diffused stereo input with Thue-Morse L/R balance & alternating signs
        for (int i = 0; i < kNumLines; ++i)
        {
            const size_t idx = static_cast<size_t> (i);
            const size_t src = static_cast<size_t> (kPerm[idx]);
            const float sign = ((i & 2) == 0) ? 1.0f : -1.0f;
            const float inj = (kLineSide[idx] == 0) ? (dL * sign * injGain) : (dR * sign * injGain);

            float nextVal = kPolarity[idx] * mixed[src] + inj;
            // Subtle safety limiter only far above normal headroom (never engages in normal use,
            // prevents extreme automation spikes from ever latching during Freeze)
            if (std::abs (nextVal) > 4.0f)
                nextVal = 4.0f * std::tanh (nextVal * 0.25f);

            lines[idx].push (nextVal);
        }

        // Post-tank DC blocker keeps output clean without bleeding frozen tank energy
        outL = dcL.process (sumL);
        outR = dcR.process (sumR);
    }

private:
    float fs = 48000.0f;
    float inputNorm = 0.45f;
    float loopDiffGain = 0.42f;
    float inDiffGain = 0.56f;
    int coeffUpdateCounter = 0;
    bool delayInit = false;

    std::array<DelayLine, kNumLines> lines;
    std::array<AllpassDiffuser, kNumLines> loopDiffusers;
    std::array<int, kNumLines> loopDiffSamples {};
    std::array<FirstOrderShelf, kNumLines> lowShelves;
    std::array<FirstOrderShelf, kNumLines> highShelves;
    std::array<float, kNumLines> midGain {};
    std::array<float, kNumLines> feedbackState {};
    std::array<float, kNumLines> currentDelaySmp {};
    std::array<AllpassDiffuser, 8> inDiffusers;

    DcBlocker dcL, dcR;
};

//==============================================================================
// Complete Modenfeld '82 Reverb Engine
// 4-Plane Orchestral Stage Depth: Front (1/2) · Mid-1 (3/4) · Mid-2 (5/6) · Far (7/8)
struct ParametersSnapshot
{
    float roomSize       = 12000.0f;
    float decayTime      = 2.30f;
    float preDelayMs     = 22.0f;
    float firstReflMs    = 14.0f;
    float firstReflLevel = 0.56f;  // linear gain (0.0 .. 1.0, converted from dB)
    float reverbLevel    = 1.00f;  // linear gain (0.0 .. 1.0, converted from dB)
    float lowMult        = 1.35f;
    float lowFreqHz      = 250.0f;
    float highMult       = 0.55f;
    float highFreqHz     = 4200.0f;
    bool  vintageMode    = true;
    bool  freeze         = false;
    float inputGainDb    = 0.0f;
    float stereoWidth01  = 1.0f;
    float depthSpread01  = 0.75f;  // 0.0 = flat, 0.5 = subtle, 1.0 = full orchestral depth
    float mix01          = 0.35f;
    float outputGainDb   = 0.0f;
};

class QrsReverbEngine
{
public:
    static constexpr int kNumDepthPlanes = 4; // 0=Front(1/2), 1=Mid-1(3/4), 2=Mid-2(5/6), 3=Far(7/8)

    void prepare (double sampleRate, int /*samplesPerBlock*/)
    {
        fs = static_cast<float> (std::max (8000.0, sampleRate));

        const int maxPreDelaySamples = static_cast<int> (std::ceil (0.30f * fs));
        const int maxTransitSamples  = static_cast<int> (std::ceil (0.030f * fs));

        // 4 Orchestral Stage Depth physical profiles:
        // Plane 0 (Front 1/2): Soloists / Lead Strings — open sidewalls (7.2 kHz), full presence
        // Plane 1 (Mid-1 3/4): Woodwinds / Inner Strings — wall LPF 5.0 kHz, 2-stage air LPF 6.2 kHz
        // Plane 2 (Mid-2 5/6): Brass — wall LPF 3.5 kHz, 2-stage air LPF 3.8 kHz
        // Plane 3 (Far   7/8): Percussion / Choir / Back Wall — wall LPF 2.4 kHz, 2-stage air LPF 2.5 kHz
        static constexpr std::array<float, kNumDepthPlanes> kWallCutoffHz {{ 7200.0f, 5000.0f, 3500.0f, 2400.0f }};
        static constexpr std::array<float, kNumDepthPlanes> kErSpread     {{ 1.00f,   0.86f,   0.72f,   0.58f   }};
        static constexpr std::array<float, kNumDepthPlanes> kAirCutoffHz  {{ 20000.0f, 6200.0f, 3800.0f, 2500.0f }};

        for (int pl = 0; pl < kNumDepthPlanes; ++pl)
        {
            const size_t idx = static_cast<size_t> (pl);
            auto& d = planes[idx];
            d.preDelayL.prepare (maxPreDelaySamples);
            d.preDelayR.prepare (maxPreDelaySamples);
            d.transitL.prepare (maxTransitSamples);
            d.transitR.prepare (maxTransitSamples);
            d.earlyReflections.prepare (fs, kWallCutoffHz[idx], kErSpread[idx]);
            d.airCoeff = std::exp (-kTwoPi * juce::jlimit (1200.0f, fs * 0.44f, kAirCutoffHz[idx]) / fs);
        }

        silentThresholdSamples = static_cast<int> (std::ceil (0.65f * fs));

        converter.prepare (fs);
        modalFdn.prepare (fs);

        // Parameter smoothers for click-free automation
        roomCubeRootSmooth.reset (fs, 0.065);
        decaySmooth.reset        (fs, 0.040);
        preDelaySmooth.reset     (fs, 0.040);
        firstReflDlySmooth.reset (fs, 0.040);
        firstReflLvlSmooth.reset (fs, 0.020);
        reverbLvlSmooth.reset    (fs, 0.020);
        lowMultSmooth.reset      (fs, 0.030);
        lowFreqSmooth.reset      (fs, 0.030);
        highMultSmooth.reset     (fs, 0.030);
        highFreqSmooth.reset     (fs, 0.030);
        vintageSmooth.reset      (fs, 0.025);
        freezeSmooth.reset       (fs, 0.020);
        inputGainSmooth.reset    (fs, 0.015);
        widthSmooth.reset        (fs, 0.020);
        depthSpreadSmooth.reset  (fs, 0.025);
        mixSmooth.reset          (fs, 0.015);
        outputGainSmooth.reset   (fs, 0.015);

        initialized = false;
        reset();
    }

    void reset()
    {
        for (int pl = 0; pl < kNumDepthPlanes; ++pl)
        {
            auto& d = planes[static_cast<size_t> (pl)];
            d.preDelayL.reset();
            d.preDelayR.reset();
            d.transitL.reset();
            d.transitR.reset();
            d.earlyReflections.reset();
            d.airLp1L = d.airLp1R = 0.0f;
            d.airLp2L = d.airLp2R = 0.0f;
            d.silentSamples = (pl == 0) ? 0 : silentThresholdSamples + 1;
            planePeakLinear[static_cast<size_t> (pl)].store (0.0f, std::memory_order_relaxed);
        }

        converter.reset();
        modalFdn.reset();
        initialized = false;
        inputPeakLinear.store (0.0f, std::memory_order_relaxed);
        outputPeakLinear.store (0.0f, std::memory_order_relaxed);
    }

    // Convenience single-stereo-buffer entry point (maps buffer -> Front plane 1/2)
    void processBlock (juce::AudioBuffer<float>& buffer, const ParametersSnapshot& p)
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh = buffer.getNumChannels();
        if (numSamples <= 0 || numCh <= 0)
            return;

        std::array<const float*, kNumDepthPlanes> inL { buffer.getReadPointer (0), nullptr, nullptr, nullptr };
        std::array<const float*, kNumDepthPlanes> inR { (numCh > 1) ? buffer.getReadPointer (1) : inL[0], nullptr, nullptr, nullptr };
        processBlock4Plane (buffer, inL, inR, numSamples, p);
    }

    // Full 4-plane orchestral depth processing:
    //   Plane 0: Front (1/2) · Plane 1: Mid-1 (3/4) · Plane 2: Mid-2 (5/6) · Plane 3: Far (7/8)
    //   -> unified 16-channel Quantec QRS modal field -> Stereo Output (outBuf Ch 0/1)
    void processBlock4Plane (juce::AudioBuffer<float>& outBuf,
                             const std::array<const float*, kNumDepthPlanes>& planeInL,
                             const std::array<const float*, kNumDepthPlanes>& planeInR,
                             int numSamples,
                             const ParametersSnapshot& p)
    {
        const int outChannels = outBuf.getNumChannels();
        if (numSamples <= 0 || outChannels <= 0 || planeInL[0] == nullptr)
            return;

        const float targetCubeRoot = std::cbrt (juce::jlimit (1.0f, 100000.0f, p.roomSize));
        const float targetInGain   = juce::Decibels::decibelsToGain (p.inputGainDb);
        const float targetOutGain  = juce::Decibels::decibelsToGain (p.outputGainDb);
        const float targetVintage  = p.vintageMode ? 1.0f : 0.0f;
        const float targetFreeze   = p.freeze ? 1.0f : 0.0f;

        if (! initialized)
        {
            roomCubeRootSmooth.setCurrentAndTargetValue (targetCubeRoot);
            decaySmooth.setCurrentAndTargetValue        (p.decayTime);
            preDelaySmooth.setCurrentAndTargetValue     (p.preDelayMs);
            firstReflDlySmooth.setCurrentAndTargetValue (p.firstReflMs);
            firstReflLvlSmooth.setCurrentAndTargetValue (p.firstReflLevel);
            reverbLvlSmooth.setCurrentAndTargetValue    (p.reverbLevel);
            lowMultSmooth.setCurrentAndTargetValue      (p.lowMult);
            lowFreqSmooth.setCurrentAndTargetValue      (p.lowFreqHz);
            highMultSmooth.setCurrentAndTargetValue     (p.highMult);
            highFreqSmooth.setCurrentAndTargetValue     (p.highFreqHz);
            vintageSmooth.setCurrentAndTargetValue      (targetVintage);
            freezeSmooth.setCurrentAndTargetValue       (targetFreeze);
            inputGainSmooth.setCurrentAndTargetValue    (targetInGain);
            widthSmooth.setCurrentAndTargetValue        (p.stereoWidth01);
            depthSpreadSmooth.setCurrentAndTargetValue  (p.depthSpread01);
            mixSmooth.setCurrentAndTargetValue          (p.mix01);
            outputGainSmooth.setCurrentAndTargetValue   (targetOutGain);
            initialized = true;
        }
        else
        {
            roomCubeRootSmooth.setTargetValue (targetCubeRoot);
            decaySmooth.setTargetValue        (p.decayTime);
            preDelaySmooth.setTargetValue     (p.preDelayMs);
            firstReflDlySmooth.setTargetValue (p.firstReflMs);
            firstReflLvlSmooth.setTargetValue (p.firstReflLevel);
            reverbLvlSmooth.setTargetValue    (p.reverbLevel);
            lowMultSmooth.setTargetValue      (p.lowMult);
            lowFreqSmooth.setTargetValue      (p.lowFreqHz);
            highMultSmooth.setTargetValue     (p.highMult);
            highFreqSmooth.setTargetValue     (p.highFreqHz);
            vintageSmooth.setTargetValue      (targetVintage);
            freezeSmooth.setTargetValue       (targetFreeze);
            inputGainSmooth.setTargetValue    (targetInGain);
            widthSmooth.setTargetValue        (p.stereoWidth01);
            depthSpreadSmooth.setTargetValue  (p.depthSpread01);
            mixSmooth.setTargetValue          (p.mix01);
            outputGainSmooth.setTargetValue   (targetOutGain);
        }

        // Fast block peak scan for Aux planes (1..3) so unused buses consume zero CPU
        auto scanPeak = [numSamples] (const float* l, const float* r) -> float
        {
            if (l == nullptr)
                return 0.0f;
            float pk = 0.0f;
            if (r != nullptr)
            {
                for (int i = 0; i < numSamples; ++i)
                    pk = std::max (pk, std::max (std::abs (l[i]), std::abs (r[i])));
            }
            else
            {
                for (int i = 0; i < numSamples; ++i)
                    pk = std::max (pk, std::abs (l[i]));
            }
            return pk;
        };

        std::array<bool, kNumDepthPlanes> planeActive { true, false, false, false };
        for (int pl = 1; pl < kNumDepthPlanes; ++pl)
        {
            const size_t idx = static_cast<size_t> (pl);
            if (planeInL[idx] == nullptr)
                continue;

            const float pk = scanPeak (planeInL[idx], planeInR[idx]);
            auto& d = planes[idx];
            if (pk > 1.0e-6f)
            {
                d.silentSamples = 0;
                planeActive[idx] = true;
            }
            else if (d.silentSamples <= silentThresholdSamples)
            {
                d.silentSamples += numSamples;
                planeActive[idx] = true;
            }
        }

        float* outL = outBuf.getWritePointer (0);
        float* outR = (outChannels > 1) ? outBuf.getWritePointer (1) : nullptr;

        float blockInPeak = 0.0f;
        float blockOutPeak = 0.0f;
        std::array<float, kNumDepthPlanes> blockPlanePeaks { 0.0f, 0.0f, 0.0f, 0.0f };

        // Sculptural 4-plane depth tables (at DEPTH = 100%; linearly scaled from flat at 0%)
        // 0=Front(1/2), 1=Mid-1(3/4), 2=Mid-2(5/6), 3=Far(7/8)
        static constexpr std::array<float, kNumDepthPlanes> kPreDrop     {{ 0.00f, 0.36f, 0.66f, 0.90f }};
        static constexpr std::array<float, kNumDepthPlanes> kErDlyDrop   {{ 0.00f, 0.28f, 0.54f, 0.80f }};
        static constexpr std::array<float, kNumDepthPlanes> kErLvlDrop   {{ 0.00f, 0.20f, 0.44f, 0.64f }};
        static constexpr std::array<float, kNumDepthPlanes> kFdnBoost    {{ 0.00f, 0.32f, 0.74f, 1.24f }}; // 0, +2.4, +4.8, +7.0 dB
        static constexpr std::array<float, kNumDepthPlanes> kAirMixMax   {{ 0.00f, 0.55f, 0.82f, 0.96f }};
        static constexpr std::array<float, kNumDepthPlanes> kWidthDrop   {{ 0.00f, 0.20f, 0.40f, 0.60f }};
        static constexpr std::array<float, kNumDepthPlanes> kDryDrop     {{ 0.00f, 0.20f, 0.38f, 0.55f }};
        static constexpr std::array<float, kNumDepthPlanes> kTransitMsMax{{ 0.00f, 2.20f, 5.50f, 10.0f }};

        for (int n = 0; n < numSamples; ++n)
        {
            const float roomCbrt   = roomCubeRootSmooth.getNextValue();
            const float decay      = decaySmooth.getNextValue();
            const float preDlyMs   = preDelaySmooth.getNextValue();
            const float firstDlyMs = firstReflDlySmooth.getNextValue();
            const float firstLvl   = firstReflLvlSmooth.getNextValue();
            const float revLvl     = reverbLvlSmooth.getNextValue();
            const float loMult     = lowMultSmooth.getNextValue();
            const float loFreq     = lowFreqSmooth.getNextValue();
            const float hiMult     = highMultSmooth.getNextValue();
            const float hiFreq     = highFreqSmooth.getNextValue();
            const float vintBlend  = vintageSmooth.getNextValue();
            const float frzBlend   = freezeSmooth.getNextValue();
            const float inGain     = inputGainSmooth.getNextValue();
            const float width      = widthSmooth.getNextValue();
            const float depth      = depthSpreadSmooth.getNextValue();
            const float mixVal     = mixSmooth.getNextValue();
            const float outGain    = outputGainSmooth.getNextValue();

            float drySumL = 0.0f, drySumR = 0.0f;
            float erSumL  = 0.0f, erSumR  = 0.0f;
            float fdnSendL = 0.0f, fdnSendR = 0.0f;

            auto processPlane = [&] (int pl, float inL, float inR)
            {
                const size_t idx = static_cast<size_t> (pl);
                auto& d = planes[idx];

                const float scaledL = inL * inGain;
                const float scaledR = inR * inGain;
                const float pk = std::max (std::abs (scaledL), std::abs (scaledR));
                blockPlanePeaks[idx] = std::max (blockPlanePeaks[idx], pk);

                const float preScale   = 1.0f - kPreDrop[idx]   * depth;
                const float erDlyScale = 1.0f - kErDlyDrop[idx] * depth;
                const float erLvlScale = 1.0f - kErLvlDrop[idx] * depth;
                const float fdnGain    = 1.0f + kFdnBoost[idx]  * depth;
                const float airMix     = kAirMixMax[idx]        * depth;
                const float inWidth    = 1.0f - kWidthDrop[idx] * depth;
                const float dryAtten   = 1.0f - kDryDrop[idx]   * depth;
                const float transitMs  = kTransitMsMax[idx]     * depth;

                // Silky 2-stage cascaded air-absorption LPF (12 dB/oct gentle presence softening)
                float procL = scaledL;
                float procR = scaledR;
                if (airMix > 0.001f)
                {
                    const float c = d.airCoeff;
                    const float oneMinusC = 1.0f - c;
                    d.airLp1L = oneMinusC * procL   + c * d.airLp1L;
                    d.airLp2L = oneMinusC * d.airLp1L + c * d.airLp2L;
                    d.airLp1R = oneMinusC * procR   + c * d.airLp1R;
                    d.airLp2R = oneMinusC * d.airLp1R + c * d.airLp2R;
                    procL = procL + airMix * (d.airLp2L - procL);
                    procR = procR + airMix * (d.airLp2R - procR);
                }

                // Distance-narrowed stereo imaging for deeper planes
                if (inWidth < 0.999f)
                {
                    const float m = 0.5f * (procL + procR);
                    const float s = 0.5f * (procL - procR) * inWidth;
                    procL = m + s;
                    procR = m - s;
                }

                // Direct (dry) path contribution (used on Insert / Group Bus when Mix < 100%)
                if (pl == 0)
                {
                    drySumL += inL;
                    drySumR += inR;
                }
                else
                {
                    float dDryL = inL;
                    float dDryR = inR;
                    if (airMix > 0.001f)
                    {
                        const float invIn = (inGain > 1.0e-5f) ? (1.0f / inGain) : 1.0f;
                        dDryL = procL * invIn;
                        dDryR = procR * invIn;
                    }
                    d.transitL.push (dDryL);
                    d.transitR.push (dDryR);
                    const float tSmp = std::max (1.0f, transitMs * 0.001f * fs);
                    const float tdL = (transitMs < 0.05f) ? dDryL : d.transitL.readLinear (tSmp);
                    const float tdR = (transitMs < 0.05f) ? dDryR : d.transitR.readLinear (tSmp);
                    drySumL += tdL * dryAtten;
                    drySumR += tdR * dryAtten;
                }

                // Early reflections for this plane
                float erL = 0.0f, erR = 0.0f;
                d.earlyReflections.process (procL * (1.0f - frzBlend),
                                            procR * (1.0f - frzBlend),
                                            firstDlyMs * erDlyScale,
                                            roomCbrt, decay, vintBlend,
                                            erL, erR);
                erSumL += erL * erLvlScale;
                erSumR += erR * erLvlScale;

                // Plane-specific Pre-Delay (ITDG) feeding the shared 16-ch Modal FDN
                d.preDelayL.push (procL);
                d.preDelayR.push (procR);

                const float effPreMs = preDlyMs * preScale;
                const float preSmp = std::max (1.0f, effPreMs * 0.001f * fs);
                const float preL = (effPreMs < 0.05f) ? procL : d.preDelayL.readLinear (preSmp);
                const float preR = (effPreMs < 0.05f) ? procR : d.preDelayR.readLinear (preSmp);

                // Couple plane into shared modal field (preserving acoustic ER->Late continuity)
                fdnSendL += (preL + 0.14f * erL * erLvlScale) * fdnGain;
                fdnSendR += (preR + 0.14f * erR * erLvlScale) * fdnGain;
            };

            // Process active planes (Front always active; Mid-1, Mid-2, Far zero-CPU when silent)
            for (int pl = 0; pl < kNumDepthPlanes; ++pl)
            {
                const size_t idx = static_cast<size_t> (pl);
                if (planeActive[idx])
                {
                    const float sL = planeInL[idx][n];
                    const float sR = (planeInR[idx] != nullptr) ? planeInR[idx][n] : sL;
                    processPlane (pl, sL, sR);
                }
            }

            // Combined input peak for front-panel IN meter
            for (int pl = 0; pl < kNumDepthPlanes; ++pl)
                blockInPeak = std::max (blockInPeak, blockPlanePeaks[static_cast<size_t> (pl)]);

            // Vintage '82 Input ADC stage on combined FDN excitation
            converter.processInputAdc (fdnSendL, fdnSendR, vintBlend);

            // Shared 16-Channel Orthogonal Modal FDN
            float lateL = 0.0f, lateR = 0.0f;
            modalFdn.processSample (fdnSendL, fdnSendR,
                                    roomCbrt, decay,
                                    loMult, loFreq,
                                    hiMult, hiFreq,
                                    vintBlend, frzBlend,
                                    lateL, lateR);

            // Independent 1st Reflection Level (dB) + Reverb Level (dB) — authentic 1982 QRS!
            float wetL = revLvl * lateL + firstLvl * 0.85f * erSumL;
            float wetR = revLvl * lateR + firstLvl * 0.85f * erSumR;

            // Vintage '82 Output DAC reconstruction filter
            converter.processOutputDac (wetL, wetR, vintBlend);

            // Stereo Width (Mid / Side)
            const float mid  = 0.5f * (wetL + wetR);
            const float side = 0.5f * (wetL - wetR) * width;
            wetL = mid + side;
            wetR = mid - side;

            // Equal-power-leaning smooth Dry/Wet mix
            const float wetGain = std::sin (mixVal * (kPi * 0.5f));
            const float dryGain = std::cos (mixVal * (kPi * 0.5f));

            const float finalL = (drySumL * dryGain + wetL * wetGain) * outGain;
            const float finalR = (drySumR * dryGain + wetR * wetGain) * outGain;

            blockOutPeak = std::max (blockOutPeak, std::max (std::abs (finalL), std::abs (finalR)));

            outL[n] = finalL;
            if (outR != nullptr)
                outR[n] = finalR;
        }

        // Update atomic peak meters (UI reads & decays smoothly)
        auto updatePeak = [] (std::atomic<float>& dest, float peak)
        {
            float prev = dest.load (std::memory_order_relaxed);
            if (peak > prev)
                dest.store (peak, std::memory_order_relaxed);
        };
        updatePeak (inputPeakLinear, blockInPeak);
        updatePeak (outputPeakLinear, blockOutPeak);
        for (int pl = 0; pl < kNumDepthPlanes; ++pl)
            updatePeak (planePeakLinear[static_cast<size_t> (pl)], blockPlanePeaks[static_cast<size_t> (pl)]);
    }

    float consumeInputPeak() noexcept  { return inputPeakLinear.exchange (0.0f, std::memory_order_relaxed); }
    float consumeOutputPeak() noexcept { return outputPeakLinear.exchange (0.0f, std::memory_order_relaxed); }
    float consumePlanePeak (int planeIndex) noexcept
    {
        const int idx = juce::jlimit (0, kNumDepthPlanes - 1, planeIndex);
        return planePeakLinear[static_cast<size_t> (idx)].exchange (0.0f, std::memory_order_relaxed);
    }

private:
    struct DepthPlaneState
    {
        DelayLine preDelayL, preDelayR;
        DelayLine transitL, transitR;
        EarlyReflectionsEngine earlyReflections;
        float airCoeff = 0.0f;
        float airLp1L = 0.0f, airLp1R = 0.0f;
        float airLp2L = 0.0f, airLp2R = 0.0f;
        int silentSamples = 0;
    };

    float fs = 48000.0f;
    bool initialized = false;
    int silentThresholdSamples = 32000;

    std::array<DepthPlaneState, kNumDepthPlanes> planes;
    VintageConverterStage converter;
    QrsModalFdn modalFdn;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> roomCubeRootSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> decaySmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> preDelaySmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> firstReflDlySmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> firstReflLvlSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> reverbLvlSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> lowMultSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> lowFreqSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> highMultSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> highFreqSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> vintageSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> freezeSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> inputGainSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> widthSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> depthSpreadSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> mixSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputGainSmooth;

    std::atomic<float> inputPeakLinear  { 0.0f };
    std::atomic<float> outputPeakLinear { 0.0f };
    std::array<std::atomic<float>, kNumDepthPlanes> planePeakLinear {};
};

} // namespace QrsDsp

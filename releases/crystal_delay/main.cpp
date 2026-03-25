#include "ComputerCard.h"
#include <cmath>

/// Crystal Delay
/// Self-modulating dual-tap resonant delay with sine oscillator exciter.
/// See SPECIFICATION.md for full design details.

// 257-entry sine table (computed at startup), range -2047 to 2047
// Extra entry for interpolation wraparound
static int16_t sine_table[257];

static void __not_in_flash_func(init_sine_table)()
{
    for (int i = 0; i <= 256; i++)
    {
        float angle = (float)i * 6.283185307f / 256.0f;
        sine_table[i] = (int16_t)(sinf(angle) * 2047.0f);
    }
}

// Wavefold: folds signal back at ±2047 instead of hard clipping.
// Adds harmonics progressively as signal gets hotter.
static inline int32_t __not_in_flash_func(wavefold)(int32_t x)
{
    // Bounded fold — max 4 iterations prevents runaway in real-time
    for (int i = 0; i < 4; i++)
    {
        if (x > 2047)
            x = 4094 - x;
        else if (x < -2047)
            x = -4094 - x;
        else
            break;
    }
    // Safety clamp after folding
    if (x > 2047) x = 2047;
    if (x < -2047) x = -2047;
    return x;
}

class CrystalDelay : public ComputerCard
{
private:
    // --- Delay buffer ---
    // 64000 samples × 2 bytes = 128KB, ~1.33 seconds at 48kHz
    static constexpr uint32_t BUF_SIZE = 64000;
    int16_t buffer[BUF_SIZE];
    uint32_t writePos;

    // --- Oscillator ---
    uint32_t oscPhase; // 32-bit phase accumulator

    // --- Smoothed parameters (fixed-point, 8-bit fraction) ---
    int32_t smoothDelayTime;

    // --- Envelope follower ---
    int32_t envelope;

    // --- DC blocker in feedback path ---
    int32_t dcState;

    // --- One-pole lowpass in feedback path (gentle damping) ---
    int32_t fbFilterState;

public:
    CrystalDelay()
        : writePos(0), oscPhase(0), smoothDelayTime(0),
          envelope(0), dcState(0), fbFilterState(0)
    {
        for (uint32_t i = 0; i < BUF_SIZE; i++)
            buffer[i] = 0;

        init_sine_table();
    }

    void ProcessSample() override
    {
        // =====================================================
        // READ CONTROLS
        // =====================================================
        int32_t mainKnob = KnobVal(Knob::Main); // 0-4095: delay time
        int32_t xKnob = KnobVal(Knob::X);       // 0-4095: osc frequency
        int32_t yKnob = KnobVal(Knob::Y);        // 0-4095: feedback
        int32_t cv1 = CVIn1();                    // -2048..2047: delay time mod
        int32_t cv2 = CVIn2();                    // -2048..2047: osc freq mod
        Switch sw = SwitchVal();

        // =====================================================
        // DELAY TIME (Main knob + CV1 + envelope follower)
        // =====================================================
        // Combine knob and CV. CV adds directly to the knob range.
        int32_t delayParam = mainKnob + cv1;
        if (delayParam < 0) delayParam = 0;
        if (delayParam > 4095) delayParam = 4095;

        // Quadratic mapping: gives exponential feel, more resolution at short delays.
        // Range: 0 → ~64000 samples. At low values you're in audio-rate territory.
        // 4095² / 262 ≈ 64000
        int32_t targetDelay = ((int32_t)((int64_t)delayParam * delayParam / 262));

        // Envelope follower → delay time (subtle, fixed amount)
        // Max envelope is ~2047, so max modulation is ~2047*100/4096 ≈ 50 samples
        targetDelay += (envelope * 100) >> 12;

        // Clamp to valid range
        if (targetDelay < 2) targetDelay = 2;
        if (targetDelay > (int32_t)(BUF_SIZE - 2)) targetDelay = (int32_t)(BUF_SIZE - 2);

        // Smooth delay time to avoid the worst clicks, but stay fast for pitch warping.
        // Coefficient 32/256 = 0.125 → ~1kHz bandwidth at 48kHz. Fast enough for
        // audio-rate CV modulation, smooth enough to avoid discontinuity clicks.
        int32_t targetDelayFP = targetDelay << 8;
        if (smoothDelayTime == 0) smoothDelayTime = targetDelayFP; // Init on first sample
        smoothDelayTime += ((targetDelayFP - smoothDelayTime) * 32) >> 8;

        int32_t tap1Delay = smoothDelayTime >> 8;       // Integer part (samples)
        int32_t tap1Frac = smoothDelayTime & 0xFF;      // Fractional part (0-255)

        // =====================================================
        // TAP 2 RATIO (Switch + CV1 bleed)
        // =====================================================
        // Switch sets the centre harmonic ratio (tap2 = tap1 * num/den).
        // Shorter tap2 delay = higher pitch.
        int32_t ratioNum, ratioDen;
        switch (sw)
        {
        case Switch::Up:
            ratioNum = 2; ratioDen = 3; // Fifth (tap2 is a fifth above tap1)
            break;
        case Switch::Down:
            ratioNum = 4; ratioDen = 5; // Major third
            break;
        default:
            ratioNum = 1; ratioDen = 2; // Octave
            break;
        }

        // CV1 bleed: large CV1 swings destabilise the ratio.
        // Add a fraction of CV1 to the denominator, proportional to |CV1|.
        // This means big modulation pushes the taps out of their harmonic lock.
        int32_t cv1abs = cv1 < 0 ? -cv1 : cv1;
        // Scale: at max CV (2047), bleed shifts denominator by ±(ratioDen * 2047 / 8192)
        // which is about ±25% of the denominator
        int32_t ratioBleed = (cv1abs * ratioDen) >> 13;
        int32_t effectiveDen = ratioDen + (cv1 > 0 ? ratioBleed : -ratioBleed);
        if (effectiveDen < 1) effectiveDen = 1;

        // Compute tap 2 delay with fixed-point precision
        int32_t tap2DelayFP = (int32_t)(((int64_t)smoothDelayTime * ratioNum) / effectiveDen);
        int32_t tap2Delay = tap2DelayFP >> 8;
        int32_t tap2Frac = tap2DelayFP & 0xFF;

        // Clamp tap 2
        if (tap2Delay < 2) tap2Delay = 2;
        if (tap2Delay > (int32_t)(BUF_SIZE - 2)) tap2Delay = (int32_t)(BUF_SIZE - 2);

        // =====================================================
        // READ DELAY TAPS (linear interpolation)
        // =====================================================
        // Tap 1
        int32_t rp1a = (int32_t)writePos - tap1Delay;
        if (rp1a < 0) rp1a += BUF_SIZE;
        int32_t rp1b = rp1a - 1;
        if (rp1b < 0) rp1b += BUF_SIZE;
        int32_t tap1 = ((int32_t)buffer[rp1a] * (256 - tap1Frac)
                       + (int32_t)buffer[rp1b] * tap1Frac) >> 8;

        // Tap 2
        int32_t rp2a = (int32_t)writePos - tap2Delay;
        if (rp2a < 0) rp2a += BUF_SIZE;
        int32_t rp2b = rp2a - 1;
        if (rp2b < 0) rp2b += BUF_SIZE;
        int32_t tap2 = ((int32_t)buffer[rp2a] * (256 - tap2Frac)
                       + (int32_t)buffer[rp2b] * tap2Frac) >> 8;

        // =====================================================
        // OSCILLATOR (sine, frequency from X + CV2 + delay coupling)
        // =====================================================
        // Base frequency parameter from knob + CV2
        int32_t oscParam = xKnob + cv2;
        if (oscParam < 0) oscParam = 0;
        if (oscParam > 4095) oscParam = 4095;

        // Delay output → oscillator pitch coupling.
        // Strength scales with Y (feedback). At Y=0, no coupling.
        // At Y=4095 with full-scale tap1 (±2047): shift ≈ ±512 (~12% of range).
        int32_t couplingAmount = ((int32_t)tap1 * yKnob) >> 14;
        oscParam += couplingAmount;
        if (oscParam < 0) oscParam = 0;
        if (oscParam > 4095) oscParam = 4095;

        // Quadratic frequency mapping: ~20Hz to ~10kHz
        // phaseInc = oscParam² × 53 + base_offset_for_20Hz
        // At 48kHz: phaseInc_per_Hz = 2³² / 48000 ≈ 89478
        // 20Hz → phaseInc = 1,789,570
        // 10kHz → phaseInc ≈ 894,784,853
        uint32_t phaseInc = (uint32_t)((uint32_t)oscParam * (uint32_t)oscParam) * 53u + 1789570u;

        // Generate sine via interpolated table lookup
        uint32_t tableIdx = oscPhase >> 24;                 // Top 8 bits = index (0-255)
        uint32_t tableFrac = (oscPhase >> 16) & 0xFF;       // Next 8 bits = fraction
        int32_t s1 = sine_table[tableIdx];
        int32_t s2 = sine_table[tableIdx + 1];              // 257th entry handles wraparound
        int32_t oscSample = s1 + (((s2 - s1) * (int32_t)tableFrac) >> 8);

        oscPhase += phaseInc;

        // =====================================================
        // INPUT SELECT
        // =====================================================
        // External audio replaces oscillator when patched.
        int32_t input;
        if (Connected(Input::Audio1))
        {
            input = AudioIn1();
        }
        else
        {
            input = oscSample;
        }

        // =====================================================
        // FEEDBACK (both taps → wavefold → write back)
        // =====================================================
        // Y knob maps 0-4095 to feedback gain 0.0 to ~1.3×
        // fbGain = yKnob * 5 / 4, giving max of 5119 (1.25× unity at 4096)
        // Unity feedback at Y ≈ 3277 (80% of knob travel)
        int32_t fbGain = yKnob + (yKnob >> 2);

        // Sum both taps for the feedback signal
        int32_t feedbackSum = (tap1 + tap2) >> 1;

        // Apply gain
        int32_t feedback = (feedbackSum * fbGain) >> 12;

        // One-pole lowpass in feedback path — gentle damping.
        // Coefficient ~48000 / 65536 ≈ 0.73, cutoff around 10kHz.
        // Prevents harsh high-frequency buildup in the feedback loop.
        fbFilterState += (((feedback - fbFilterState) * 48000) >> 16);
        feedback = fbFilterState;

        // Wavefold: folds the signal instead of clipping.
        // Adds harmonics as feedback builds — musical rather than destructive.
        feedback = wavefold(feedback);

        // DC blocker: prevent DC accumulation in the feedback loop.
        // One-pole highpass: output = input - lowpassed(input)
        dcState += (feedback - dcState) >> 8;
        feedback -= dcState;

        // =====================================================
        // WRITE TO BUFFER
        // =====================================================
        int32_t bufWrite = input + feedback;
        // Hard clamp as final safety net (wavefolding should already keep it in range)
        if (bufWrite > 2047) bufWrite = 2047;
        if (bufWrite < -2047) bufWrite = -2047;

        buffer[writePos] = (int16_t)bufWrite;

        writePos++;
        if (writePos >= BUF_SIZE) writePos = 0;

        // =====================================================
        // ENVELOPE FOLLOWER → delay time modulation
        // =====================================================
        // Tracks output amplitude with asymmetric response:
        // fast attack (captures transients), slow release (smooth modulation).
        int32_t absOut = tap1 < 0 ? -tap1 : tap1;
        if (absOut > envelope)
            envelope += (absOut - envelope) >> 6;  // Fast attack (~750Hz)
        else
            envelope += (absOut - envelope) >> 12; // Slow release (~12Hz)

        // =====================================================
        // OUTPUT
        // =====================================================
        int32_t out1 = tap1;
        int32_t out2 = tap2;
        if (out1 > 2047) out1 = 2047;
        if (out1 < -2047) out1 = -2047;
        if (out2 > 2047) out2 = 2047;
        if (out2 < -2047) out2 = -2047;
        AudioOut1((int16_t)out1);
        AudioOut2((int16_t)out2);

        // =====================================================
        // LEDs
        // =====================================================
        // 0 (top-left):  Tap 1 output level
        // 1 (top-right): Tap 2 output level
        // 2 (mid-left):  Envelope follower activity
        // 3 (mid-right): Feedback indicator (bright past unity)
        // 4 (bot-left):  Switch up (fifth)
        // 5 (bot-right): Switch down (major third)
        int32_t absTap1 = tap1 < 0 ? -tap1 : tap1;
        int32_t absTap2 = tap2 < 0 ? -tap2 : tap2;
        LedBrightness(0, (uint16_t)(absTap1 << 1));
        LedBrightness(1, (uint16_t)(absTap2 << 1));
        LedBrightness(2, (uint16_t)envelope);
        LedBrightness(3, (uint16_t)(yKnob > 3277 ? (yKnob - 3277) * 5 : 0));
        LedOn(4, sw == Switch::Up);
        LedOn(5, sw == Switch::Down);
    }
};

int main()
{
    static CrystalDelay cd;
    cd.EnableNormalisationProbe();
    cd.Run();
    return 0;
}

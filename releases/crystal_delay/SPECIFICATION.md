# Crystal Delay

## Overview

A self-modulating dual-tap resonant delay with sine oscillator exciter for the Music Thing Modular Workshop Computer.

Clean signal path — sonic interest comes from timing relationships, harmonic ratios between delay taps, and internal cross-modulation. Functions as a standalone chaotic sound source with no external input required. Enhanced further by external chaotic CV modulation.

Inspired by the Nonlinear Circuits Delay No More philosophy of using delay circuits as chaotic sound sources rather than conventional echo effects.

## Hardware Platform

- **Module:** Music Thing Modular Workshop Computer (8HP Eurorack)
- **Processor:** Raspberry Pi Pico (RP2040, dual-core ARM Cortex-M0+, 264KB RAM)
- **Framework:** C++ using ComputerCard library (header-only, by Chris Johnson)
- **Sample Rate:** 48kHz
- **Build System:** Pico SDK + CMake, output is .uf2 file

## Control Mapping

### Knobs

| Control | Parameter | Notes |
|---------|-----------|-------|
| Main | Delay time | Full range: audio-rate (~1ms) through to long echoes (~1.3s). Sets the fundamental resonant pitch of the delay. |
| X | Oscillator frequency | Frequency of the built-in sine exciter oscillator. |
| Y | Feedback amount | 0 through to past unity — self-oscillation territory. Also controls the strength of the delay-to-oscillator pitch coupling. |

### CV Inputs

| Input | Destination | Notes |
|-------|-------------|-------|
| CV1 | Delay time modulation | Directly modulates delay time. Also bleeds into the tap ratio — larger CV swings destabilise the harmonic interval between taps. |
| CV2 | Oscillator frequency modulation | Modulates the exciter oscillator frequency. |

### Switch (Latch Up / Centre Default / Momentary Down)

| Position | Tap Ratio | Interval |
|----------|-----------|----------|
| Up (latch) | Tap 2 = Tap 1 time x 2/3 | Fifth |
| Middle (default) | Tap 2 = Tap 1 time x 1/2 | Octave |
| Down (momentary) | Tap 2 = Tap 1 time x 4/5 | Major third |

The switch selects the *centre* ratio. The actual ratio drifts with CV1 modulation (see Internal Self-Modulation below).

### Audio

| Jack | Function |
|------|----------|
| Audio In 1 | External audio input. When patched, replaces the internal oscillator as the excitation source. |
| Audio In 2 | Reserved for future use. |
| Audio Out 1 | Delay tap 1 output. |
| Audio Out 2 | Delay tap 2 output. |

### Pulse / CV Outputs / LEDs

Reserved for future versions. See Roadmap below.

## Signal Flow

```
                    ┌─────────────────────────────┐
                    │                             │
                    │  Envelope Follower           │
                    │  (output level → delay time) │
                    │                             │
                    └──────────┬──────────────────┘
                               │ (subtle, fixed)
                               ▼
Sine Osc ──────►  Mix  ──►  Delay   ──► Tap 1 ──► Audio Out 1
(freq=X+CV2)       ▲        Buffer       │
    ▲               │         │          │
    │               │        Tap 2 ──────┼──► Audio Out 2
    │           Audio In 1    │          │
    │          (if patched)   │          │
    │                         │          │
    │    ┌────────────────────┘          │
    │    │ Feedback (Y)                  │
    │    │ with wavefolding              │
    │    ▼                               │
    │   Sum of both taps ────────────────┘
    │    │
    │    └──► back into delay buffer
    │
    └──── Delay output modulates osc pitch
           (amount scales with Y/feedback)
```

## Internal Self-Modulation

These behaviours are baked in with no user controls. They give the module its own internal life.

### 1. Delay Output to Oscillator Pitch Coupling

The delay's own output modulates the exciter oscillator frequency. The coupling strength scales with the Y knob (feedback amount). At low feedback the oscillator runs freely. As feedback increases, the delay output pulls the oscillator pitch — the system starts talking to itself.

### 2. Envelope Follower to Delay Time

An envelope follower tracks the output amplitude. The envelope subtly modulates the delay time. Louder output shifts the delay time, which changes the pitch, which changes the amplitude — a second-order feedback loop. Fixed at a subtle amount, tuned by ear during development.

### 3. Wavefolding in the Feedback Path

The feedback signal passes through a wavefolder rather than a hard clipper. As feedback builds, the signal folds back on itself, progressively adding harmonics. This keeps the sound complex and musical at high feedback rather than squashing into a flat clip.

### 4. CV1 Bleed into Tap Ratio

The tap ratio (set by the switch) is not rigidly locked. CV1 modulation bleeds into the ratio proportional to the CV1 magnitude. Small CV swings preserve the harmonic interval. Large CV swings push the two taps apart, creating dissonance. The switch sets the centre point that the ratio returns to.

## Behaviour Summary

### Standalone (nothing patched)

Oscillator feeds the delay. Feedback sustains it. The delay output wiggles the oscillator pitch. The envelope follower breathes the delay time. Two taps ring in a harmonic ratio that drifts. It lives on its own — a self-modulating, evolving sound source.

### With External CV (chaos network patched to CV1 and CV2)

All standalone behaviour plus external modulation battering delay time and oscillator frequency simultaneously. Internal self-modulation and external modulation interact. Ratio bleed means the harmonic structure breaks and reforms. More chaos in produces more chaos out, but the module has its own opinion — it doesn't just pass CV through.

### With External Audio (patched to Audio In 1)

The internal oscillator is replaced by the external signal. The delay processes it with all the same feedback, self-modulation, and ratio behaviour. Functions as a delay effect with character.

## Technical Constraints

- **RAM:** 64000-sample int16_t delay buffer = 128KB (~1.3s at 48kHz). Practical maximum for a single buffer.
- **CPU:** ProcessSample must complete within ~20us. Use integer arithmetic. Float is slow on M0+.
- **Second core:** Available if needed for envelope follower or other background processing.
- **Interpolation:** Delay read heads must use linear interpolation to avoid zipper noise on time changes.

## Roadmap (Future Versions)

- **Pulse In 1/2:** Clock sync, trigger freeze, feedback surge, reset.
- **Pulse Out 1/2:** Clock output, envelope trigger, tap-related pulses.
- **CV Out 1/2:** Envelope follower output, oscillator pitch output.
- **LED mapping:** Visual feedback for tap levels, feedback activity, self-oscillation state.
- **Audio In 2:** Third CV input, sidechain, or ratio modulation.
- **Switch variations:** Additional modes (freeze, reverse, granular).
- **Exciter waveform:** Square wave option for harder excitation.
- **Half-rate processing:** Double effective buffer time to ~2.6s.

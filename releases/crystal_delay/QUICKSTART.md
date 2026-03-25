# Crystal Delay — Quick Start Guide

## What Is It?

A dual-tap delay that doubles as a chaotic sound source. Two delay taps tuned to harmonic intervals, a built-in oscillator, and internal feedback loops that make the module modulate itself. Plug in CV chaos and it goes feral.

## Patching

### Standalone Sound Source (no cables needed)

1. Patch **Audio Out 1** and/or **Audio Out 2** to your mixer
2. Turn **Y** (feedback) past noon — the module starts making sound on its own
3. Turn **Main** knob to change pitch
4. Turn **X** knob to change the exciter oscillator frequency
5. Listen for the interaction between the oscillator and the delay

### As a Delay Effect

1. Patch audio into **Audio In 1**
2. Patch **Audio Out 1** (tap 1) and **Audio Out 2** (tap 2) to your mixer
3. Set **Main** for delay time, **X** for oscillator frequency, **Y** for feedback

### With External CV Modulation

1. Patch CV into **CV1** to modulate delay time
2. Patch CV into **CV2** to modulate oscillator frequency
3. Both inputs accept full range — the wilder the better

## Controls

### Main Knob (big one)

Delay time. Fully counter-clockwise = very short (audio-rate, creates pitched resonance). Fully clockwise = long echoes (~1.3 seconds).

### X Knob

Oscillator frequency. This is the built-in exciter that feeds the delay. When it lines up with the delay time you get reinforcement. When it doesn't you get beating and dissonance.

### Y Knob

Feedback. Low = echoes die away. Noon = long sustain. Past noon = self-oscillation. The further you go, the more the module starts modulating itself — the delay output pulls the oscillator pitch and things get unpredictable.

### Switch

Selects the harmonic interval between the two delay taps.

- **Up** (stays on): Fifth
- **Middle** (default): Octave
- **Down** (hold): Major third

## Sweet Spots

- **Drone:** Y past noon, Main and X both low (short delay = pitched resonance). Slowly turn Main.
- **Metallic percussion:** Y around noon, Main very low, tap the switch down briefly.
- **Echo effect:** Patch audio into Audio In 1. Main past noon for audible echoes. Y below noon for repeats that decay.
- **Full chaos:** Patch chaotic CV into both CV1 and CV2. Y past noon. Everything moves.

## What's Happening Inside

You don't need to know this to use it, but it explains why the module sounds alive:

- The delay's own output subtly pulls the oscillator pitch — more feedback = more pull
- An envelope follower tracks how loud the output is and nudges the delay time
- The feedback path wavefolds instead of clipping — harmonics build up as it gets louder
- Big CV swings on CV1 push the two taps slightly out of their harmonic ratio

All of this means the module has its own behaviour. It doesn't just do what you tell it.

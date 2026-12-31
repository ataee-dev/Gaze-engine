"""Render the original eight-second stereo cue for the Solis Fjord demo (NumPy)."""
import wave
import sys
import numpy as np

rate = 48000
t = np.arange(8 * rate) / rate
mix = np.zeros((len(t), 2))
rng = np.random.default_rng(42)
for ch in range(2):
    # Wind, band-limited in the frequency domain.
    hz = np.fft.rfftfreq(len(t), 1 / rate)
    air = np.fft.irfft(np.fft.rfft(rng.normal(size=len(t))) *
                       np.exp(-hz / 1300) * (1 - np.exp(-hz / 180)))
    mix[:, ch] += air * (.05 + .018 * np.sin(t * 2.4 + ch))
    for start, notes in [(0, [38, 45, 54, 59]), (2.65, [35, 42, 50, 57]), (5.3, [31, 38, 47, 54, 57])]:
        x = np.maximum(0, t - start)
        env = (1 - np.exp(-x * 2.4)) * np.exp(-.6 * np.maximum(0, x - 1.6))
        for key in notes:
            f = 440 * 2 ** ((key - 69) / 12)
            phase = 2 * np.pi * f * x * (1 + ch * .0009)
            mix[:, ch] += env * (.065 * np.sin(phase) + .014 * np.sin(2 * phase + .6))
    for start, note in [(.37, 69), (1.07, 76), (1.64, 78), (2.76, 74),
                        (3.74, 69), (4.11, 71), (5.35, 78), (5.57, 81), (6.49, 74)]:
        x = np.maximum(0, t - start - .007 * ch)
        f = 440 * 2 ** ((note - 69) / 12)
        for partial, amp in [(1, .105), (2.004, .029), (3.012, .012)]:
            mix[:, ch] += amp * (1 - np.exp(-x * 95)) * np.exp(-x * partial * 1.65) * np.sin(2 * np.pi * f * partial * x)
    for delay, gain in [(.26, .21), (.42, .16), (.68, .09)]:
        n = int(rate * (delay + .017 * ch))
        mix[n:, ch] += gain * mix[:-n, ch]
mix *= (np.clip(t * 4, 0, 1) * np.clip((8 - t) / 1.2, 0, 1))[:, None]
with wave.open(sys.argv[1], 'wb') as audio:
    audio.setparams((2, 2, rate, 0, "NONE", "NONE"))
    audio.writeframes((mix / np.max(np.abs(mix)) * 24000).astype('<i2').tobytes())

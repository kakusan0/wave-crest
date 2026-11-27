"""Synthesize the ship's sounds as 16-bit mono WAV files (no external assets).

usage: python synth_audio.py <out_dir>
Writes S_ShipHorn.wav, S_EngineLoop.wav, S_SeaAmbience.wav.
"""
import math
import random
import struct
import sys
import wave

RATE = 44100


def write(path, samples):
    peak = max(1e-6, max(abs(s) for s in samples))
    gain = 0.89 / peak
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1, min(1, s * gain)) * 32767)) for s in samples))


def horn(seconds=4.0):
    """Two-tone ship's whistle (a low A1/E2-ish chord) with breath noise and slow attack/release."""
    rnd = random.Random(1)
    n = int(seconds * RATE)
    out = []
    lp = 0.0
    for i in range(n):
        t = i / RATE
        env = min(1.0, t / 0.35) * min(1.0, (seconds - t) / 0.6)
        vib = 1.0 + 0.004 * math.sin(2 * math.pi * 5.0 * t)
        s = 0.0
        for f0, amp in ((110.0, 1.0), (164.8, 0.7)):
            for h, ha in ((1, 1.0), (2, 0.55), (3, 0.35), (4, 0.22), (5, 0.12), (6, 0.08)):
                s += amp * ha * math.sin(2 * math.pi * f0 * h * vib * t)
        lp += 0.05 * (rnd.uniform(-1, 1) - lp)
        out.append(env * (s * 0.25 + lp * 0.6))
    return out


def loop_fade(samples, fade):
    """Crossfade the tail into the head so the clip loops seamlessly."""
    n = len(samples) - fade
    res = samples[:n]
    for i in range(fade):
        a = i / fade
        res[i] = samples[i] * a + samples[n + i] * (1 - a)
    return res


def engine(seconds=4.0):
    """Low diesel rumble: firing frequency with harmonics, amplitude pulsing, plus brown noise."""
    rnd = random.Random(2)
    n = int((seconds + 0.5) * RATE)
    out = []
    brown = 0.0
    for i in range(n):
        t = i / RATE
        f = 32.0
        s = 0.0
        for h, ha in ((1, 1.0), (2, 0.6), (3, 0.45), (4, 0.25), (6, 0.15), (8, 0.08)):
            s += ha * math.sin(2 * math.pi * f * h * t + h * 0.7)
        s *= 0.75 + 0.25 * math.sin(2 * math.pi * 4.0 * t)
        brown = 0.995 * brown + 0.02 * rnd.uniform(-1, 1)
        out.append(s * 0.5 + brown * 2.0)
    return loop_fade(out, int(0.5 * RATE))


def sea(seconds=10.0):
    """Wash of waves: filtered noise with slow overlapping swells."""
    rnd = random.Random(3)
    n = int((seconds + 1.0) * RATE)
    out = []
    lp1 = lp2 = 0.0
    for i in range(n):
        t = i / RATE
        x = rnd.uniform(-1, 1)
        lp1 += 0.08 * (x - lp1)
        lp2 += 0.01 * (x - lp2)
        swell = 0.55 + 0.3 * math.sin(2 * math.pi * t / 5.5) + 0.15 * math.sin(2 * math.pi * t / 2.3 + 1.0)
        out.append((lp1 * 0.6 + lp2 * 2.5) * max(0.1, swell))
    return loop_fade(out, int(1.0 * RATE))


if __name__ == "__main__":
    d = sys.argv[1]
    write(d + "/S_ShipHorn.wav", horn())
    write(d + "/S_EngineLoop.wav", engine())
    write(d + "/S_SeaAmbience.wav", sea())
    print("ok")

"""Phase 20k: what the sonar hears, synthesised from scratch (numpy only, no recorded or bought audio).

    py SourceArt/Tools/phase20/p20_sonar_sounds.py    -> SourceArt/Audio/Submarine/SW_Sonar_*.wav (48 kHz, 16-bit, mono)

A ship's radiated noise (Urick, "Principles of Underwater Sound"; Ross, "Mechanics of Underwater Noise"): broadband
cavitation noise from the propeller, amplitude-modulated at the blade rate (shaft rate x blades: what a DEMON
analysis shows a sonar operator), with tonal lines from the machinery on top (a slow two-stroke diesel's firing rate,
generators at 50 / 60 Hz, gas-turbine whine and reduction gears on a warship). A sonar operator classifies a contact
from these: the number of shafts and blades, the turn count, the machinery lines. The sea has its own sounds:
humpback whale song, snapping shrimp in warm shallow water, rain on the surface. The boat hears itself: the flow
over the hull and its own pumps.

Every file is a seamless loop (all rates are whole cycles of the loop):

  SW_Sonar_Tanker     slow single screw, 90 rpm x 5 blades (7.5 Hz beat), heavy low rumble, diesel at 10.5 Hz  6 s
  SW_Sonar_Container  fast single screw, 110 rpm x 6 blades (11 Hz), louder and brighter cavitation hiss        6 s
  SW_Sonar_Passenger  twin screws (8 and 8.33 Hz beat against each other), diesel-electric 60 / 120 / 180 Hz     6 s
  SW_Sonar_Warship    gas turbine whine (about 2 and 4 kHz), reduction gear 300 Hz, 150 rpm x 5 (12.5 Hz)        6 s
  SW_Sonar_SmallCraft high-speed diesel (75 Hz firing and harmonics), small fast screw 20 Hz                     6 s
  SW_Sonar_Whale      humpback song: rising and falling moans with long gaps                                      12 s
  SW_Sonar_Shrimp     snapping shrimp: dense sharp clicks, 2-10 kHz                                               4 s
  SW_Sonar_Rain       rain on the surface: a hiss with its peak near 14 kHz (the bubbles of small drops)         4 s
  SW_Sonar_OwnFlow    the flow over our own hull and array: a low rush (louder as the boat goes faster)          4 s
  SW_Sonar_OwnPlant   our own reactor coolant pumps and turbines: a faint 60 Hz hum and its harmonics            4 s

The game plays them in 2D through "the headphones" (L): the chosen contact louder as its signal excess rises, the
sea and our own noise under it.
"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
import p20_sub_sounds as S  # noqa: E402  (same helpers and output folder)

SR = S.SR
rng = np.random.default_rng(2011)


def whole(f, sec):
    """A rate rounded to whole cycles of the loop, so the loop is seamless."""
    return round(f * sec) / sec


def blade_mod(t, rate, depth, sharp=4):
    """The blade-rate beat of cavitation noise: 1 - depth .. 1, peaky as each blade passes."""
    p = (0.5 + 0.5 * np.cos(2 * np.pi * rate * t)) ** sharp
    return 1.0 - depth + depth * p / max(p.max(), 1e-9)


def tones(t, freqs, amps, sec):
    out = np.zeros_like(t)
    for f, a in zip(freqs, amps):
        out += a * np.sin(2 * np.pi * whole(f, sec) * t + rng.uniform(0, 6.28))
    return out


def ship(sec, lo, hi, tilt, blade_rates, depth, sharp, tone_f, tone_a, tone_gain, hum_lo=None):
    t = S.t_of(sec)
    mod = np.zeros_like(t)
    for r in blade_rates:
        mod += blade_mod(t, whole(r, sec), depth, sharp)
    mod /= len(blade_rates)
    cav = S.periodic_noise(sec, lo, hi, tilt) * mod
    x = cav + tone_gain * tones(t, tone_f, tone_a, sec)
    if hum_lo:
        x += 0.5 * S.periodic_noise(sec, hum_lo[0], hum_lo[1], 1.4)   # the low rumble of the hull and the wake
    return S.loop_norm(x, 0.7)


def tanker():
    return ship(6.0, 20, 1500, 0.9, [7.5], 0.65, 4, [1.5, 3.0, 10.5, 21.0, 50.0, 100.0], [0.5, 0.3, 0.6, 0.3, 0.25, 0.15], 0.35, (8, 80))


def container():
    return ship(6.0, 30, 4000, 0.6, [11.0], 0.5, 3, [11.0 / 6.0, 13.0, 26.0, 50.0], [0.4, 0.5, 0.3, 0.2], 0.25, (10, 120))


def passenger():
    return ship(6.0, 30, 3000, 0.75, [8.0, 25.0 / 3.0], 0.35, 2, [60.0, 120.0, 180.0, 240.0, 400.0], [0.5, 0.35, 0.25, 0.12, 0.08], 0.3, (10, 100))


def warship():
    sec = 6.0
    t = S.t_of(sec)
    x = ship(sec, 80, 6000, 0.4, [12.5], 0.35, 3, [2.5, 300.0, 600.0], [0.3, 0.4, 0.2], 0.25)
    # the gas turbines' whine wavers a little with the load
    wob = 1.0 + 0.002 * np.sin(2 * np.pi * whole(0.5, sec) * t)
    whine = 0.12 * np.sin(2 * np.pi * np.cumsum(whole(1980.0, sec) * wob) / SR) + 0.07 * np.sin(2 * np.pi * np.cumsum(whole(3960.0, sec) * wob) / SR)
    return S.loop_norm(x + whine, 0.7)


def small_craft():
    sec = 6.0
    t = S.t_of(sec)
    fire = blade_mod(t, whole(75.0, sec), 0.7, 6)                       # the diesel's firing strokes
    eng = S.periodic_noise(sec, 60, 2500, 0.5) * fire * 0.6
    x = ship(sec, 100, 5000, 0.5, [20.0], 0.5, 3, [75.0, 150.0, 225.0, 300.0], [0.5, 0.35, 0.2, 0.1], 0.3)
    return S.loop_norm(x + eng, 0.7)


def whale():
    sec = 12.0
    n = int(sec * SR)
    out = np.zeros(n)
    # a few song units: each a moan whose pitch rises then falls, with a soft attack and release, with harmonics
    for start, dur, f0, f1, f2 in [(0.5, 2.2, 180, 520, 260), (3.6, 1.4, 900, 1400, 700), (6.0, 3.0, 120, 160, 90), (10.0, 1.2, 400, 300, 380)]:
        m = int(dur * SR)
        tt = np.arange(m) / SR
        f = np.interp(tt, [0, dur * 0.5, dur], [f0, f1, f2])
        ph = 2 * np.pi * np.cumsum(f) / SR
        e = np.sin(np.pi * tt / dur) ** 1.5
        s = (np.sin(ph) + 0.35 * np.sin(2 * ph) + 0.15 * np.sin(3 * ph)) * e
        i = int(start * SR)
        idx = (np.arange(i, i + m)) % n
        out[idx] += s
    # the sea's echo smears it a little
    ir = np.exp(-np.arange(int(0.4 * SR)) / (0.12 * SR)) * rng.standard_normal(int(0.4 * SR)) * 0.02
    ir[0] = 1.0
    wet = np.real(np.fft.ifft(np.fft.fft(out) * np.fft.fft(ir, n)))         # circular: stays seamless
    return S.loop_norm(wet + 0.03 * S.periodic_noise(sec, 20, 400, 1.0), 0.6)


def shrimp():
    sec = 4.0
    x = S.crackle(sec, 900, 1.0, loop=True)
    x = S.band(x, 2000, 10000)
    return S.loop_norm(x, 0.5)


def rain():
    sec = 4.0
    x = S.periodic_noise(sec, 2000, 22000, 0.0)
    x = S.band(x, 9000, 20000, 0.25) + 0.3 * S.periodic_noise(sec, 300, 4000, 0.6)
    return S.loop_norm(x, 0.5)


def own_flow():
    sec = 4.0
    t = S.t_of(sec)
    gust = 1.0 + 0.25 * np.sin(2 * np.pi * whole(0.75, sec) * t) + 0.1 * np.sin(2 * np.pi * whole(2.25, sec) * t + 1)
    return S.loop_norm(S.periodic_noise(sec, 15, 900, 1.2) * gust, 0.6)


def own_plant():
    sec = 4.0
    t = S.t_of(sec)
    x = tones(t, [60.0, 120.0, 180.0, 360.0, 420.0], [0.5, 0.3, 0.2, 0.08, 0.05], sec) + 0.15 * S.periodic_noise(sec, 40, 600, 1.0)
    return S.loop_norm(x, 0.5)


if __name__ == "__main__":
    S.save("SW_Sonar_Tanker", tanker())
    S.save("SW_Sonar_Container", container())
    S.save("SW_Sonar_Passenger", passenger())
    S.save("SW_Sonar_Warship", warship())
    S.save("SW_Sonar_SmallCraft", small_craft())
    S.save("SW_Sonar_Whale", whale())
    S.save("SW_Sonar_Shrimp", shrimp())
    S.save("SW_Sonar_Rain", rain())
    S.save("SW_Sonar_OwnFlow", own_flow())
    S.save("SW_Sonar_OwnPlant", own_plant())

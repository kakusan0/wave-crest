"""Phase 20: torpedo-tube sounds for the submarine, synthesised from scratch (numpy only, no recorded or bought audio).

    py SourceArt/Tools/phase20/p20_sub_sounds.py      -> SourceArt/Audio/Submarine/*.wav (48 kHz, 16-bit, mono)

The firing drill of a torpedo tube (Wikipedia "Torpedo tube"; US patent 5,208,422): the tube is flooded from the
water-round-torpedo tank while a vent lets the air out, its pressure is equalised with the sea, the muzzle (outer) door
is opened, and a slug of water pushed by compressed air throws the weapon out; the door is shut and the tube drained
and reloaded. Each step gets a sound:

  SW_Sub_TubeFlood     water rushing into the tube, gurgling bubbles, the vent hissing        ~2.6 s
  SW_Sub_TubeEqualize  a valve clacks over, a short hiss of the last pressure                  ~0.9 s
  SW_Sub_MuzzleDoor    hydraulic motor whine, the shutter grinding, a heavy clunk at the stop  ~2.3 s
  SW_Sub_TubeFire      the air impulse (deep thump), water blasting out, the torpedo motor
                       spinning up and running away                                          ~4.5 s
  SW_Sub_TubeDrain     the door shuts (clunk), the tube drains (gurgle, air)                   ~2.5 s
  SW_Sub_TubeReload    the next weapon rolls in on the rack, the breech door latches            ~3.0 s
  SW_Sub_TorpedoRun    the running torpedo's pump-jet (a 2 s seamless loop)

Missiles and hits (cold launch: a gas generator throws the missile out of the cell, the booster lights in the air; a
solid booster roars and crackles, then a small turbofan cruises; an underwater blast is a deep thud and the roar of
the water column falling back; a blast in the air is a sharp crack and a rolling rumble):

  SW_Sub_VlsEject      the hatch thuds open, the gas generator's blast of steam and spray      ~3.0 s
  SW_Sub_MissileIgnite the booster lights: a crack and the roar building                       ~3.0 s
  SW_Sub_MissileBoost  the booster's roar and crackle (3 s seamless loop)
  SW_Sub_MissileCruise the turbofan's whine and rush (2 s seamless loop)
  SW_Sub_ExplosionWater a torpedo or mine under the keel: thud, column, the water raining back  ~9.0 s
  SW_Sub_ExplosionAir  a missile hit: crack, boom, rolling rumble, debris splashing            ~7.0 s
  SW_Sub_ShipBreak     the hull breaking and going down: groans, snaps, rushing water          ~8.0 s
  SW_Sub_FireLoop      a burning ship: roar and crackle (3 s seamless loop)

Sonar and decoy (an active sonar sends a short tone pulse; the sea rings with reverberation, and an echo comes back
from each target after the round trip at 1500 m/s; an acoustic decoy is thrown out by a small charge of air and plays
the noise of a submarine: broadband hiss beating at the blade rate, low machinery tones, bubbles):

  SW_Sub_SonarPing     the outgoing pulse (1.8 kHz, 0.6 s) and the sea's reverberation          ~5.0 s
  SW_Sub_SonarEcho     the echo from a target: a shorter, smeared, duller copy of the pulse     ~2.5 s
  SW_Sub_DecoyLaunch   the launcher's air thump and a burst of bubbles                          ~1.8 s
  SW_Sub_DecoyLoop     the decoy's noise (3 s seamless loop)

All are mono: the game plays them at the tube door in 3D and muffles them when the listener is above the water.
"""
import os
import wave

import numpy as np

SR = 48000
OUT = os.path.join(os.path.dirname(__file__), "..", "..", "Audio", "Submarine")
rng = np.random.default_rng(20)


def t_of(sec):
    return np.arange(int(sec * SR)) / SR


def noise(sec):
    return rng.standard_normal(int(sec * SR))


def band(x, lo, hi, soft=0.15):
    """Band-pass by shaping the spectrum (smooth edges, no ringing filter needed)."""
    n = len(x)
    f = np.fft.rfftfreq(n, 1.0 / SR)
    X = np.fft.rfft(x)
    lo_w = 1.0 / (1.0 + np.exp(-(np.log(np.maximum(f, 1.0)) - np.log(max(lo, 1.0))) / soft)) if lo > 0 else 1.0
    hi_w = 1.0 / (1.0 + np.exp((np.log(np.maximum(f, 1.0)) - np.log(hi)) / soft))
    return np.fft.irfft(X * lo_w * hi_w, n)


def env(n, pts):
    """Piecewise-linear envelope through (time s, gain) points."""
    tt = np.arange(n) / SR
    ts, gs = zip(*pts)
    return np.interp(tt, ts, gs)


def smooth_noise(sec, rate_hz):
    """Slowly varying random gain (0..1) for wobble and turbulence."""
    k = max(2, int(sec * rate_hz) + 2)
    pts = rng.random(k)
    return np.interp(np.arange(int(sec * SR)) / SR, np.linspace(0, sec, k), pts)


def bubbles(sec, rate_fn, f_lo, f_hi, gain=1.0):
    """Minnaert bubbles: short damped sines whose pitch rises as they shrink at the surface."""
    n = int(sec * SR)
    out = np.zeros(n)
    t = 0.0
    while t < sec:
        rate = max(rate_fn(t), 0.5)
        t += rng.exponential(1.0 / rate)
        if t >= sec:
            break
        f0 = np.exp(rng.uniform(np.log(f_lo), np.log(f_hi)))
        dur = rng.uniform(0.012, 0.05)
        m = int(dur * SR)
        tt = np.arange(m) / SR
        f = f0 * (1.0 + 0.6 * tt / dur)
        s = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-tt / (dur * 0.35)) * rng.uniform(0.3, 1.0)
        i = int(t * SR)
        out[i:i + m] += s[:n - i]
    return out * gain


def thump(sec, f0, f1, decay, at=0.0):
    """A deep damped thud (pitch falls from f0 to f1)."""
    n = int(sec * SR)
    tt = np.arange(n) / SR - at
    tt = np.maximum(tt, 0)
    f = f1 + (f0 - f1) * np.exp(-tt / 0.08)
    ph = 2 * np.pi * np.cumsum(f) / SR
    s = np.sin(ph) * np.exp(-tt / decay)
    s[np.arange(n) / SR < at] = 0
    return s


def clank(sec, at, freqs, decay, gain=1.0):
    """Metal on metal: a hit exciting a few inharmonic modes."""
    n = int(sec * SR)
    out = np.zeros(n)
    i = int(at * SR)
    tt = np.arange(n - i) / SR
    for k, f in enumerate(freqs):
        out[i:] += np.sin(2 * np.pi * f * tt + rng.uniform(0, 6.28)) * np.exp(-tt / (decay / (1 + 0.4 * k))) / (1 + k * 0.5)
    hit = band(noise(sec), 800, 6000) * 0.0
    hit[i:i + int(0.006 * SR)] = rng.standard_normal(int(0.006 * SR)) * 2.0
    return (out + band(hit, 500, 7000)) * gain


def norm(x, peak=0.89):
    x = x - np.mean(x)
    fade = int(0.01 * SR)
    x[:fade] *= np.linspace(0, 1, fade)
    x[-fade:] *= np.linspace(1, 0, fade)
    return x / (np.max(np.abs(x)) + 1e-9) * peak


def save(name, x):
    os.makedirs(OUT, exist_ok=True)
    p = os.path.join(OUT, name + ".wav")
    d = (np.clip(x, -1, 1) * 32767).astype(np.int16)
    with wave.open(p, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(d.tobytes())
    print("wrote", p, "%.2f s" % (len(x) / SR))


# ------------------------------------------------------------------------------------------------ flood
def flood():
    S = 2.6
    n = int(S * SR)
    rush = band(noise(S), 70, 700) * env(n, [(0, 0), (0.25, 1.0), (1.6, 0.85), (2.3, 0.35), (S, 0)])
    rush *= 0.6 + 0.4 * smooth_noise(S, 12)
    body = band(noise(S), 30, 120) * env(n, [(0, 0), (0.3, 0.8), (2.0, 0.5), (S, 0)]) * 1.2      # the tube resonating
    bub = bubbles(S, lambda t: 70 * np.exp(-t / 1.4) + 8, 180, 900, 0.5)
    vent = band(noise(S), 2500, 9000) * env(n, [(0, 0), (0.1, 0.1), (1.5, 0.05), (2.2, 0.01), (S, 0)])
    return norm(rush + body + bub + vent, 0.8)


# ------------------------------------------------------------------------------------------------ equalize
def equalize():
    S = 0.9
    n = int(S * SR)
    c = clank(S, 0.02, [1180, 2630, 3900], 0.05, 0.6)
    hiss = band(noise(S), 1200, 6000) * env(n, [(0, 0), (0.05, 0.3), (0.45, 0.1), (S, 0)])
    knock = thump(S, 140, 90, 0.05, 0.02) * 0.5
    return norm(c + hiss + knock, 0.6)


# ------------------------------------------------------------------------------------------------ muzzle door
def muzzle_door():
    S = 2.3
    n = int(S * SR)
    t = t_of(S)
    run = env(n, [(0, 0), (0.15, 1), (1.85, 1), (1.95, 0), (S, 0)])
    wob = 1 + 0.02 * np.sin(2 * np.pi * 3.3 * t)
    f = 118 * wob * (1 + 0.05 * t)                                            # the hydraulic motor, loaded as it pushes
    ph = 2 * np.pi * np.cumsum(f) / SR
    motor = (np.sin(ph) + 0.5 * np.sin(2 * ph) + 0.3 * np.sin(3 * ph + 1) + 0.15 * np.sin(5 * ph)) * run * 0.35
    grind = band(noise(S), 180, 520, 0.08) * run * (0.4 + 0.6 * smooth_noise(S, 25)) * 0.8   # the shutter in its slides
    groan = np.sin(2 * np.pi * np.cumsum(260 + 60 * smooth_noise(S, 3)) / SR) * run * 0.12
    stop = clank(S, 1.92, [62, 410, 980, 1730], 0.35, 1.2) + thump(S, 75, 45, 0.25, 1.92) * 1.4
    return norm(motor + grind + groan + stop, 0.85)


# ------------------------------------------------------------------------------------------------ fire
def fire():
    S = 4.5
    n = int(S * SR)
    t = t_of(S)
    boom = thump(S, 60, 32, 0.45, 0.0) * 1.6 + band(noise(S), 20, 160) * env(n, [(0, 0), (0.01, 1.6), (0.4, 0.3), (1.0, 0)])
    whoosh = band(noise(S), 150, 2200) * env(n, [(0, 0), (0.03, 1.0), (0.5, 0.55), (1.5, 0.12), (2.2, 0)])
    rush = band(noise(S), 60, 500) * env(n, [(0, 0), (0.08, 0.9), (1.2, 0.4), (2.4, 0)]) * (0.6 + 0.4 * smooth_noise(S, 15))
    bub = bubbles(S, lambda x: 120 * np.exp(-x / 0.8) + 3, 150, 1200, 0.45)
    # the torpedo's motor spins up and the weapon swims away (pitch rises, then falls a little as it recedes)
    tm = np.clip((t - 0.35) / 1.0, 0, 1)
    fm = 380 + 700 * (1 - np.exp(-3 * tm)) - 60 * np.clip(t - 2.0, 0, None) / 2.5
    ph = 2 * np.pi * np.cumsum(fm) / SR
    blade = 1 + 0.35 * np.sin(ph / 7.0)                                     # blade-rate beat of the pump-jet
    whine = (np.sin(ph) + 0.4 * np.sin(2 * ph + 0.5) + 0.2 * np.sin(3 * ph)) * blade
    whine *= env(n, [(0, 0), (0.35, 0), (0.8, 0.5), (1.6, 0.45), (S, 0)]) * 0.45
    hum = band(noise(S), 300, 3000) * env(n, [(0, 0), (0.5, 0), (1.0, 0.18), (S, 0)])
    return norm(boom + whoosh + rush + bub + whine + hum, 0.95)


# ------------------------------------------------------------------------------------------------ drain
def drain():
    S = 2.5
    n = int(S * SR)
    shut = clank(S, 0.05, [70, 380, 900, 1600], 0.3, 1.0) + thump(S, 80, 48, 0.22, 0.05) * 1.2
    gurgle = band(noise(S), 90, 600) * env(n, [(0, 0), (0.4, 0), (0.7, 0.6), (2.0, 0.35), (S, 0)]) * (0.5 + 0.5 * smooth_noise(S, 18))
    bub = bubbles(S, lambda x: 0 if x < 0.5 else 40 * np.exp(-(x - 0.5) / 1.2) + 4, 200, 800, 0.4)
    air = band(noise(S), 1800, 7000) * env(n, [(0, 0), (0.6, 0), (0.8, 0.2), (2.2, 0.05), (S, 0)])
    return norm(shut + gurgle + bub + air, 0.75)


# ------------------------------------------------------------------------------------------------ reload
def reload():
    S = 3.0
    n = int(S * SR)
    roll = band(noise(S), 50, 400) * env(n, [(0, 0), (0.2, 0.7), (1.9, 0.7), (2.1, 0), (S, 0)])
    roll *= 0.7 + 0.3 * np.sin(2 * np.pi * 9 * t_of(S)) ** 2                 # rollers ticking past
    chain = sum(clank(S, a, [1900, 3100], 0.02, 0.25) for a in np.arange(0.3, 1.9, 0.27))
    seat = clank(S, 2.05, [90, 520, 1300], 0.3, 1.0) + thump(S, 100, 60, 0.15, 2.05)
    latch = clank(S, 2.55, [1400, 2900, 4200], 0.06, 0.6)
    return norm(roll + chain + seat + latch, 0.7)


# ------------------------------------------------------------------------------------------------ running torpedo (loop)
def torpedo_run():
    S = 2.0
    n = int(S * SR)
    t = t_of(S)
    f = 1050.0                                                               # whole cycles over the loop (seamless)
    ph = 2 * np.pi * f * t
    blade = 1 + 0.3 * np.sin(2 * np.pi * 150.0 * t)
    whine = (np.sin(ph) + 0.35 * np.sin(2 * ph) + 0.15 * np.sin(3 * ph)) * blade * 0.3
    # turbulence: noise made periodic by building it in the spectrum of the loop length
    X = np.zeros(n // 2 + 1, complex)
    fr = np.fft.rfftfreq(n, 1 / SR)
    sel = (fr > 200) & (fr < 4000)
    X[sel] = (rng.standard_normal(sel.sum()) + 1j * rng.standard_normal(sel.sum())) / np.sqrt(fr[sel] / 200)
    hiss = np.fft.irfft(X, n)
    hiss = hiss / np.max(np.abs(hiss)) * 0.35
    x = whine + hiss
    x = x - x.mean()
    return x / np.max(np.abs(x)) * 0.7                                       # no fades: it loops


# ------------------------------------------------------------------------------------------------ missiles and hits
def periodic_noise(sec, lo, hi, tilt=0.5):
    """Noise that loops seamlessly (built in the spectrum of the loop length), falling off as f^-tilt."""
    n = int(sec * SR)
    fr = np.fft.rfftfreq(n, 1 / SR)
    X = np.zeros(n // 2 + 1, complex)
    sel = (fr > lo) & (fr < hi)
    X[sel] = (rng.standard_normal(sel.sum()) + 1j * rng.standard_normal(sel.sum())) / (fr[sel] / lo) ** tilt
    x = np.fft.irfft(X, n)
    return x / np.max(np.abs(x))


def crackle(sec, rate, gain=1.0, loop=False):
    """Sharp random clicks (burning propellant, wood and paint in a fire)."""
    n = int(sec * SR)
    out = np.zeros(n)
    k = rng.poisson(rate * sec)
    for i in rng.integers(0, n, k):
        m = int(rng.uniform(0.0005, 0.003) * SR)
        c = rng.standard_normal(m) * np.exp(-np.arange(m) / (m * 0.3)) * rng.uniform(0.2, 1.0)
        j = np.arange(i, i + m) % n if loop else np.arange(i, min(i + m, n))
        out[j] += c[:len(j)]
    return out * gain


def loop_norm(x, peak=0.7):
    x = x - x.mean()
    return x / (np.max(np.abs(x)) + 1e-9) * peak


def vls_eject():
    S = 3.0
    n = int(S * SR)
    hatch = clank(S, 0.0, [55, 300, 720, 1500], 0.3, 0.8) + thump(S, 90, 50, 0.2, 0.0)
    blast = band(noise(S), 80, 5000) * env(n, [(0, 0), (0.55, 0), (0.6, 1.3), (1.0, 0.8), (1.8, 0.25), (S, 0)])   # gas generator
    thud = thump(S, 70, 35, 0.35, 0.58) * 1.6
    hiss = band(noise(S), 2000, 10000) * env(n, [(0, 0), (0.6, 0), (0.7, 0.4), (2.6, 0.05), (S, 0)])               # steam
    splash = band(noise(S), 300, 4000) * env(n, [(0, 0), (1.0, 0), (1.3, 0.35), (2.5, 0.08), (S, 0)]) * (0.5 + 0.5 * smooth_noise(S, 30))
    return norm(hatch + blast + thud + hiss + splash, 0.9)


def missile_ignite():
    S = 3.0
    n = int(S * SR)
    crack = np.zeros(n)
    crack[:int(0.004 * SR)] = rng.standard_normal(int(0.004 * SR)) * 3
    crack = band(crack, 200, 12000) + thump(S, 120, 50, 0.15, 0.0)
    roar = band(noise(S), 30, 3500) * env(n, [(0, 0), (0.05, 0.8), (0.6, 1.0), (S, 1.0)])
    roar += band(noise(S), 20, 200) * env(n, [(0, 0), (0.1, 1.2), (S, 1.0)]) * 1.5
    cr = crackle(S, 220, 0.8) * env(n, [(0, 0), (0.2, 1), (S, 1)])
    x = crack + roar + cr
    fade = int(0.3 * SR)
    x[-fade:] *= np.linspace(1, 0.6, fade)   # hands over to the boost loop
    return norm(x, 0.95)


def missile_boost():
    S = 3.0
    x = periodic_noise(S, 25, 8000, 0.75) * 1.0 + periodic_noise(S, 20, 180, 0.2) * 0.8
    x += crackle(S, 260, 0.9, loop=True)
    return loop_norm(x, 0.75)


def missile_cruise():
    S = 2.0
    t = t_of(S)
    ph = 2 * np.pi * 2350.0 * t                                              # whole cycles over the loop
    whine = (np.sin(ph) + 0.3 * np.sin(2 * ph)) * 0.15
    x = periodic_noise(S, 80, 9000, 0.35) * 0.8 + whine
    return loop_norm(x, 0.6)


def explosion_water():
    S = 9.0
    n = int(S * SR)
    thud = thump(S, 45, 22, 0.9, 0.0) * 2.0 + band(noise(S), 15, 120) * env(n, [(0, 0), (0.02, 1.8), (0.8, 0.4), (2.5, 0)])
    slap = band(noise(S), 200, 3000) * env(n, [(0, 0), (0.08, 0), (0.1, 0.7), (0.5, 0.2), (1.0, 0)])      # the dome breaking
    rise = band(noise(S), 60, 2500) * env(n, [(0, 0), (0.3, 0.2), (1.5, 0.8), (3.0, 0.6), (4.0, 0.2), (S, 0)])
    fall = band(noise(S), 400, 9000) * env(n, [(0, 0), (2.5, 0), (3.5, 0.7), (5.5, 0.5), (8.0, 0.1), (S, 0)])   # water raining back
    fall *= 0.6 + 0.4 * smooth_noise(S, 20)
    drops = bubbles(S, lambda x: 0 if x < 3.0 else 160 * np.exp(-(x - 3.0) / 2.0), 400, 2500, 0.25)
    return norm(thud + slap + rise + fall + drops, 0.95)


def explosion_air():
    S = 7.0
    n = int(S * SR)
    crack = np.zeros(n)
    crack[:int(0.003 * SR)] = rng.standard_normal(int(0.003 * SR)) * 4
    crack = band(crack, 100, 14000)
    boom = thump(S, 70, 28, 0.7, 0.0) * 2.2 + band(noise(S), 20, 400) * env(n, [(0, 0), (0.01, 2.0), (0.4, 0.8), (1.5, 0.2), (S, 0)])
    rumble = band(noise(S), 20, 150) * env(n, [(0, 0), (0.3, 0.9), (2.0, 0.6), (5.0, 0.2), (S, 0)]) * (0.6 + 0.4 * smooth_noise(S, 4)) * 1.6
    fireball = band(noise(S), 100, 3000) * env(n, [(0, 0), (0.05, 0.6), (1.2, 0.3), (3.0, 0.05), (S, 0)])
    debris = sum(band(noise(S), 300, 5000) * env(n, [(0, 0), (a, 0), (a + 0.01, g), (a + 0.25, 0), (S, 0)])
                 for a, g in zip(rng.uniform(1.0, 4.5, 14), rng.uniform(0.05, 0.25, 14)))
    return norm(crack + boom + rumble + fireball + debris, 0.95)


def ship_break():
    S = 8.0
    n = int(S * SR)
    t = t_of(S)
    groan = np.zeros(n)
    for f0, a, b in [(55, 0.2, 3.5), (82, 1.5, 5.5), (40, 3.5, 7.5)]:      # steel groaning: slow, wobbling low tones
        f = f0 * (1 + 0.25 * smooth_noise(S, 1.5)) * (1 + 0.1 * np.sin(2 * np.pi * 0.7 * t))
        ph = 2 * np.pi * np.cumsum(f) / SR
        groan += (np.sin(ph) + 0.6 * np.sin(2 * ph + 1) + 0.4 * np.sin(3.1 * ph)) * env(n, [(0, 0), (a, 0), (a + 0.6, 0.6), (b - 0.5, 0.5), (b, 0), (S, 0)])
    groan = band(groan, 30, 900) * (0.5 + 0.5 * smooth_noise(S, 6))
    snaps = sum(clank(S, a, [130, 470, 1100], 0.25, g) for a, g in zip([1.1, 2.4, 2.6, 4.2, 5.9], [1.0, 0.6, 0.8, 1.0, 0.5]))
    rush = band(noise(S), 50, 1500) * env(n, [(0, 0), (1.0, 0.1), (3.0, 0.7), (6.5, 0.6), (S, 0)]) * (0.6 + 0.4 * smooth_noise(S, 10))
    bub = bubbles(S, lambda x: 25 + 60 * (x > 3), 80, 500, 0.6)
    return norm(groan * 1.2 + snaps + rush + bub, 0.9)


def fire_loop():
    S = 3.0
    x = periodic_noise(S, 30, 4000, 0.7) * 1.0
    x += crackle(S, 90, 2.0, loop=True) + crackle(S, 400, 0.5, loop=True)
    return loop_norm(x, 0.7)


# ------------------------------------------------------------------------------------------------ sonar and decoy
def convolve(x, ir):
    n = len(x) + len(ir) - 1
    m = 1 << (n - 1).bit_length()
    return np.fft.irfft(np.fft.rfft(x, m) * np.fft.rfft(ir, m), m)[:len(x)]


def pulse(sec, f, length, at=0.0):
    n = int(sec * SR)
    t = t_of(sec) - at
    e = np.clip(t / 0.02, 0, 1) * np.clip((length - t) / 0.06, 0, 1)
    e[t < 0] = 0
    return np.sin(2 * np.pi * f * t) * e


def sonar_ping():
    S = 5.0
    n = int(S * SR)
    dry = pulse(S, 1800.0, 0.6)
    tir = t_of(3.5)
    ir = rng.standard_normal(len(tir)) * np.exp(-tir / 0.55) * (0.6 + 0.4 * np.interp(tir, np.linspace(0, 3.5, 30), rng.random(30)))
    ir[0] = 0
    wet = convolve(dry, band(ir, 600, 6000))
    wet = wet / (np.max(np.abs(wet)) + 1e-9)
    hull = band(noise(S), 40, 300) * env(n, [(0, 0), (0.01, 0.15), (0.3, 0), (S, 0)])   # the transducer's knock in the hull
    return norm(dry * 1.0 + wet * 0.45 + hull, 0.85)


def sonar_echo():
    S = 2.5
    n = int(S * SR)
    dry = pulse(S, 1830.0, 0.35, 0.02)                                       # a little higher: closing Doppler
    tir = t_of(0.25)
    smear = rng.standard_normal(len(tir)) * np.exp(-tir / 0.05)            # many reflections off the hull
    x = band(convolve(dry, smear), 900, 3500)
    tail = band(noise(S), 1200, 2600) * env(n, [(0, 0), (0.1, 0.05), (0.6, 0.02), (2.0, 0), (S, 0)])
    return norm(x / (np.max(np.abs(x)) + 1e-9) + tail, 0.7)


def decoy_launch():
    S = 1.8
    n = int(S * SR)
    thunk = thump(S, 110, 55, 0.12, 0.0) * 1.3 + clank(S, 0.0, [240, 700, 1650], 0.08, 0.5)
    air = band(noise(S), 200, 3000) * env(n, [(0, 0), (0.01, 0.9), (0.25, 0.3), (0.7, 0), (S, 0)])
    bub = bubbles(S, lambda x: 220 * np.exp(-x / 0.5) + 5, 150, 1500, 0.5)
    return norm(thunk + air + bub, 0.85)


def decoy_loop():
    S = 3.0
    t = t_of(S)
    blade = 1 + 0.5 * np.sin(2 * np.pi * 8.0 * t)                          # blade rate: 24 whole beats in the loop
    hiss = periodic_noise(S, 60, 6000, 0.55) * blade
    tones = 0.25 * np.sin(2 * np.pi * 60.0 * t) + 0.15 * np.sin(2 * np.pi * 120.0 * t + 1) + 0.08 * np.sin(2 * np.pi * 300.0 * t)
    bub = crackle(S, 60, 0.6, loop=True)
    return loop_norm(hiss + tones + bub, 0.6)


if __name__ == "__main__":
    save("SW_Sub_TubeFlood", flood())
    save("SW_Sub_TubeEqualize", equalize())
    save("SW_Sub_MuzzleDoor", muzzle_door())
    save("SW_Sub_TubeFire", fire())
    save("SW_Sub_TubeDrain", drain())
    save("SW_Sub_TubeReload", reload())
    save("SW_Sub_TorpedoRun", torpedo_run())
    save("SW_Sub_VlsEject", vls_eject())
    save("SW_Sub_MissileIgnite", missile_ignite())
    save("SW_Sub_MissileBoost", missile_boost())
    save("SW_Sub_MissileCruise", missile_cruise())
    save("SW_Sub_ExplosionWater", explosion_water())
    save("SW_Sub_ExplosionAir", explosion_air())
    save("SW_Sub_ShipBreak", ship_break())
    save("SW_Sub_FireLoop", fire_loop())
    save("SW_Sub_SonarPing", sonar_ping())
    save("SW_Sub_SonarEcho", sonar_echo())
    save("SW_Sub_DecoyLaunch", decoy_launch())
    save("SW_Sub_DecoyLoop", decoy_loop())

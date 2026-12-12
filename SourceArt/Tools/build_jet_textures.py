"""Phase 22a': PBR textures for the F-35B, its cockpit and the assault ship, made in Blender with numpy.

Airframe atlas (4096^2, the layout of build_f35b.py: u = (7.8 - x)/16; top view v 0..0.40, bottom view 0.40..0.80 by
y in [-5.5, 5.5]; side view 0.80..1.00 by z in [-2.0, 2.6]):
  Jet/T_F35B_Skin_BC.png   grey on grey: every panel a slightly different grey, lighter seam sealant, darker edge
                           treatment on the leading edges, sawtooth door edges, salt / rain streaks, exhaust soot under
                           the tail, the lift-fan exit and the roll posts, heat tint round the nozzle. Text: "F-35B" and a
                           fictional number only (no logo, unit badge or national marking).
  Jet/T_F35B_Skin_N.png    panel grooves, fastener dimples, panel pillowing, paint orange peel (DirectX green).
  Jet/T_F35B_Skin_ORM.png  R = ambient occlusion (seams), G = roughness, B = metallic (worn edges show metal).
Tileable (box-mapped parts):
  Jet/T_Grain_N.png, T_Weave_N.png, T_Grain_M.png (R scuffs, G grime, B random)   cockpit plastic / seat fabric
  Jet/T_NonSkid_N.png      non-skid deck coating, 1 tile = 2 m
  Jet/T_ShipPlate_BC/N/ORM hull plates (1 tile = 8 m): welded plate seams, rust runs, salt
Deck atlas (4096 x 512 = 257 m x 32 m, u = (128.5 - x)/257, v = (16 - y)/32):
  Jet/T_Deck_BC.png, T_Deck_ORM.png   non-skid grey, landing lane, six spots with numbers, foul line, tyre marks, scorch
                                      under the landing spots (vertical landings), oil stains.
usage: blender -b --factory-startup --python build_jet_textures.py
"""
import os, json
import bpy
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Textures", "Jet")
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(3522)


def save(name, rgba, color=True):
    h, w, _ = rgba.shape
    img = bpy.data.images.new(name, w, h, alpha=True)
    img.colorspace_settings.name = "sRGB" if color else "Non-Color"
    img.pixels.foreach_set(np.ascontiguousarray(np.flipud(np.clip(rgba, 0, 1)).astype(np.float32)).ravel())
    img.filepath_raw = os.path.join(OUT, name + ".png")
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)
    print("saved", name, w, h)


def fbm(h, w, scale, octaves=4, aniso=(1.0, 1.0)):
    acc = np.zeros((h, w), np.float32)
    fy = np.fft.fftfreq(h)[:, None] * aniso[1]
    fx = np.fft.fftfreq(w)[None, :] * aniso[0]
    f = np.sqrt(fx * fx + fy * fy)
    amp, tot = 1.0, 0.0
    for o in range(octaves):
        cut = scale * (2 ** o) / max(h, w)
        n = np.real(np.fft.ifft2(np.fft.fft2(rng.standard_normal((h, w))) * np.exp(-(f / max(cut, 1e-6)) ** 2)))
        acc += amp * (n - n.mean()) / (n.std() + 1e-6)
        tot += amp
        amp *= 0.5
    return np.clip(acc / tot * 0.25 + 0.5, 0, 1).astype(np.float32)


def normal_from_height(hgt, k):
    gx = (np.roll(hgt, -1, 1) - np.roll(hgt, 1, 1)) * k
    gy = (np.roll(hgt, -1, 0) - np.roll(hgt, 1, 0)) * k
    n = np.dstack([-gx, gy, np.ones_like(hgt)])   # DirectX: green flipped
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return np.dstack([n * 0.5 + 0.5, np.ones_like(hgt)])


# ------------------------------------------------------------------ 5x7 stencil font (only the glyphs needed)
FONT = {
    "F": ["11111", "10000", "10000", "11110", "10000", "10000", "10000"],
    "B": ["11110", "10001", "10001", "11110", "10001", "10001", "11110"],
    "-": ["00000", "00000", "00000", "11111", "00000", "00000", "00000"],
    "0": ["01110", "10001", "10011", "10101", "11001", "10001", "01110"],
    "1": ["00100", "01100", "00100", "00100", "00100", "00100", "01110"],
    "2": ["01110", "10001", "00001", "00010", "00100", "01000", "11111"],
    "3": ["11110", "00001", "00001", "01110", "00001", "00001", "11110"],
    "4": ["00010", "00110", "01010", "10010", "11111", "00010", "00010"],
    "5": ["11111", "10000", "11110", "00001", "00001", "10001", "01110"],
    "6": ["00110", "01000", "10000", "11110", "10001", "10001", "01110"],
    " ": ["00000"] * 7,
}


def text_mask(h, w, s, r0, c0, ch, cw, gap=0.25):
    """paints text into an (h, w) mask: top-left (r0, c0), glyph cell ch x cw pixels"""
    m = np.zeros((h, w), np.float32)
    c = c0
    for g in s:
        rows = FONT[g]
        for i, row in enumerate(rows):
            for j, bit in enumerate(row):
                if bit == "1":
                    ra, rb = int(r0 + i * ch / 7), int(r0 + (i + 1) * ch / 7)
                    ca, cb = int(c + j * cw / 5), int(c + (j + 1) * cw / 5)
                    if rb > 0 and cb > 0 and ra < h and ca < w:
                        m[max(ra, 0):min(rb, h), max(ca, 0):min(cb, w)] = 1.0
        c += cw * (1 + gap)
    return m


# ------------------------------------------------------------------ airframe atlas
N = 4096
H_TOP, H_BOT = int(0.40 * N), int(0.80 * N)
col = np.arange(N, dtype=np.float32)
X = 7.8 - 16.0 * (col + 0.5) / N                         # metres along the aircraft, per column
seam = np.zeros((N, N), np.float32)                      # 1 on a panel line
saw = np.zeros((N, N), np.float32)                       # sawtooth door edges
fast = np.zeros((N, N), np.float32)                      # fastener dimples
panel_id = np.zeros((N, N), np.float32)                  # random value per panel


def region_rows(region):
    if region == "top":
        return 0, H_TOP, lambda r: (r + 0.5) / H_TOP * 11.0 - 5.5
    if region == "bot":
        return H_TOP, H_BOT, lambda r: (r - H_TOP + 0.5) / (H_BOT - H_TOP) * 11.0 - 5.5
    return H_BOT, N, lambda r: 2.6 - (r - H_BOT + 0.5) / (N - H_BOT) * 4.6


def to_px(region, x, q):
    r0, r1, f = region_rows(region)
    c = (7.8 - x) / 16.0 * N
    if region == "side":
        r = H_BOT + (2.6 - q) / 4.6 * (N - H_BOT)
    else:
        r = r0 + (q + 5.5) / 11.0 * (r1 - r0)
    return r, c


def line(region, x0, q0, x1, q1, width_px=1.6, target=None, rivets=True, sawtooth=0.0):
    """a panel line (distance field) between two points in region coordinates; optional rivet row and sawtooth"""
    target = seam if target is None else target
    ra, ca = to_px(region, x0, q0)
    rb, cb = to_px(region, x1, q1)
    pad = 12
    R0, R1 = int(max(min(ra, rb) - pad, 0)), int(min(max(ra, rb) + pad, N))
    C0, C1 = int(max(min(ca, cb) - pad, 0)), int(min(max(ca, cb) + pad, N))
    if R1 <= R0 or C1 <= C0:
        return
    rr, cc = np.mgrid[R0:R1, C0:C1].astype(np.float32)
    dr, dc = rb - ra, cb - ca
    L2 = dr * dr + dc * dc + 1e-6
    t = np.clip(((rr - ra) * dr + (cc - ca) * dc) / L2, 0, 1)
    d = np.sqrt((rr - (ra + t * dr)) ** 2 + (cc - (ca + t * dc)) ** 2)
    if sawtooth > 0:
        L = np.sqrt(L2)
        ph = (t * L / sawtooth) % 1.0
        off = (np.abs(ph - 0.5) - 0.25) * sawtooth * 0.8
        nr, nc = -dc / L, dr / L
        sd = (rr - (ra + t * dr)) * nr + (cc - (ca + t * dc)) * nc
        d = np.abs(sd - off)
        saw[R0:R1, C0:C1] = np.maximum(saw[R0:R1, C0:C1], np.clip(1 - d / (width_px * 1.4), 0, 1))
    target[R0:R1, C0:C1] = np.maximum(target[R0:R1, C0:C1], np.clip(1 - d / width_px, 0, 1))
    if rivets:
        L = np.sqrt(L2)
        step = 9.0
        ph = (t * L / step) % 1.0
        along = np.abs(ph - 0.5) * step
        off_line = np.abs(d - 5.0)
        dot = np.clip(1 - np.sqrt(along ** 2 + off_line ** 2) / 1.6, 0, 1)
        fast[R0:R1, C0:C1] = np.maximum(fast[R0:R1, C0:C1], dot)


def rect(region, x0, x1, q0, q1, **kw):
    line(region, x0, q0, x1, q0, **kw)
    line(region, x1, q0, x1, q1, **kw)
    line(region, x1, q1, x0, q1, **kw)
    line(region, x0, q1, x0, q0, **kw)


# stations of the big skin panels (lateral lines) and longitudinal splits, both views; side view: horizontal splits
stations = [6.9, 5.8, 4.4, 3.9, 2.7, 1.5, 0.75, -1.05, -2.2, -3.4, -4.6, -5.8, -6.6]
for region in ("top", "bot"):
    for k, xs in enumerate(stations):
        line(region, xs, -5.4, xs, 5.4)
        if k + 1 < len(stations):
            xa, xb = xs, stations[k + 1]
            for q in sorted(rng.uniform(0.35, 1.6, 2)):
                for s in (1, -1):
                    line(region, xa, s * q, xb, s * q)
            if rng.random() < 0.5:
                xm = (xa + xb) / 2
                line(region, xm, -1.8, xm, 1.8)
    # wing panels: a spar line and two ribs each side
    for s in (1, -1):
        line(region, 1.4, s * 1.9, -1.4, s * 5.2)
        line(region, -0.6, s * 1.9, -2.6, s * 5.1)
        for y in (2.7, 3.8, 4.7):
            line(region, 1.9 - (y - 1.2) * 0.675, s * y, -3.6 + (y - 1.2) * 0.25, s * y)
for k, xs in enumerate(stations):
    line("side", xs, -1.0, xs, 0.9)
for z in (0.45, -0.1, -0.6):
    line("side", 7.0, z, -6.9, z)
# vertical tails: spar and two ribs (side view, z 0.5..2.5)
for z in (1.1, 1.8):
    line("side", -4.3 - (z - 0.5) * 0.84, z, -7.2 - (z - 0.5) * 0.3, z)
line("side", -4.9, 0.6, -6.3, 2.4)
# doors with sawtooth edges: lift fan door, aux doors (top); weapon bays, lift fan exit, gear doors (bottom); roll posts
rect("top", 0.75, -1.05, -0.62, 0.62, sawtooth=7.0, width_px=1.8)
for s in (1, -1):
    rect("top", -1.25, -1.85, s * 0.16, s * 0.48, sawtooth=6.0)
    rect("bot", 1.0, -2.8, s * 0.5, s * 1.13, sawtooth=8.0, width_px=1.8)
    rect("bot", -0.9, -1.9, s * 1.3, s * 1.8, sawtooth=6.0)
    rect("bot", -1.4, -1.8, s * 3.4, s * 3.7, sawtooth=5.0)
    rect("top", 3.8, 3.2, s * 0.65, s * 0.95, rivets=False)          # small access panels by the canopy
rect("bot", 0.6, -0.8, -0.53, 0.53, sawtooth=7.0, width_px=1.8)
rect("bot", 5.0, 4.0, -0.25, 0.25, sawtooth=5.0)                     # nose gear doors
# panel ids: flood the cells between seams with a random grey offset (coarse: random value per 0.5 m block jittered)
blocks = rng.uniform(-1, 1, (64, 64)).astype(np.float32)
bi = (np.arange(N)[:, None] * 64 // N)
bj = (np.arange(N)[None, :] * 64 // N)
panel_id = blocks[bi, bj]
# smooth the block edges to the nearest seams with a blur (looks like paint batches)
pv = fbm(N, N, 18.0, 3)
paint = panel_id * 0.6 + (pv - 0.5) * 1.6

# regions: leading edges (wings, tails, intake lips) get the darker edge treatment; dielectric radome
rows = np.arange(N, dtype=np.float32)[:, None]
lead = np.zeros((N, N), np.float32)
Q_top = (rows + 0.5) / H_TOP * 11 - 5.5
Q_bot = (rows - H_TOP + 0.5) / (H_BOT - H_TOP) * 11 - 5.5
Xg = X[None, :]
for (q, r0, r1) in ((Q_top, 0, H_TOP), (Q_bot, H_TOP, H_BOT)):
    qa = np.abs(q[r0:r1])
    le_wing = 1.9 - (qa - 1.2) * np.tan(np.radians(34))
    band = np.clip(1 - np.abs(Xg - le_wing + 0.12) / 0.14, 0, 1) * ((qa > 1.6) & (qa < 5.35))
    le_stab = -5.35 - (qa - 1.35) * np.tan(np.radians(42))
    band2 = np.clip(1 - np.abs(Xg - le_stab + 0.08) / 0.1, 0, 1) * ((qa > 1.4) & (qa < 3.4))
    lead[r0:r1] = np.maximum(band, band2)
radome = np.clip((X[None, :] - 5.9) / 0.3, 0, 1) * np.ones((N, 1), np.float32)

# grime: rain / salt streaks running down the sides, soot aft and below, heat tint by the nozzle, wear on edges
streak = fbm(N, N, 6.0, 4, aniso=(4.0, 0.25))
blot = fbm(N, N, 8.0, 4)
speck = fbm(N, N, 220.0, 2)
side_rows = np.zeros((N, 1), np.float32)
side_rows[H_BOT:] = 1
bot_rows = np.zeros((N, 1), np.float32)
bot_rows[H_TOP:H_BOT] = 1
soot = np.zeros((N, N), np.float32)
qb = np.abs(Q_bot[H_TOP:H_BOT])
for (cx, cy, rx, ry, k) in ((-7.4, 0.0, 1.6, 1.0, 1.0), (-0.1, 0.0, 1.2, 0.8, 0.7), (-1.6, 3.55, 0.6, 0.35, 0.8)):
    d = ((Xg - cx) / rx) ** 2 + ((qb - cy) / ry) ** 2
    soot[H_TOP:H_BOT] = np.maximum(soot[H_TOP:H_BOT], np.exp(-d * 2.5) * k)
soot = soot * (0.6 + 0.8 * blot)
Zs = 2.6 - (rows - H_BOT + 0.5) / (N - H_BOT) * 4.6
heat = np.clip((-6.5 - Xg) / 0.6, 0, 1) * side_rows * (np.abs(Zs) < 0.7)
heat = np.maximum(heat, np.clip((-6.6 - Xg) / 0.5, 0, 1) * bot_rows * (np.abs(Q_bot) < 0.8))
rain = np.clip((streak - 0.55) * 3.0, 0, 1) * side_rows * np.clip((0.4 - np.abs(Zs - 0.3)) * 2 + 0.5, 0, 1)
wear = np.clip((speck - 0.62) * 5, 0, 1) * np.clip(lead + saw, 0, 1)

# text: "F-35B" by the nose (side view, x 5.6..4.4, z 0.0..-0.25) and a fictional number on each tail
txt = text_mask(N, N, "F-35B", int(to_px("side", 5.6, 0.05)[0]), int(to_px("side", 5.6, 0.0)[1]), 26, 22)
txt = np.maximum(txt, text_mask(N, N, "01", int(to_px("side", -5.4, 1.75)[0]), int(to_px("side", -5.4, 0)[1]), 60, 48))
txt = np.maximum(txt, text_mask(N, N, "022", int(to_px("bot", 2.8, 2.0)[0]), int(to_px("bot", 2.8, 0)[1]), 40, 32))
warn = text_mask(N, N, "-- -- --", int(to_px("side", 3.2, 0.25)[0]), int(to_px("side", 3.2, 0)[1]), 8, 7)

base = 0.115 + paint * 0.006                                  # linear-ish grey before sRGB encode
base = base + seam * 0.03 - lead * 0.03 + radome * 0.004 + saw * 0.02
base = base * (1 - 0.35 * np.clip(soot, 0, 1)) - rain * 0.012 + txt * -0.04 + warn * -0.03
rgb = np.dstack([base * 0.97, base * 1.0, base * 1.04])
tint = np.array([0.20, 0.14, 0.10], np.float32)
blue = np.array([0.08, 0.10, 0.16], np.float32)
hb = np.clip(heat * (0.7 + 0.6 * blot), 0, 1)[..., None]
rgb = rgb * (1 - hb * 0.35) + hb * 0.35 * (tint * (1 - np.clip(heat, 0, 1)[..., None]) + blue * np.clip(heat, 0, 1)[..., None])
salt = np.clip((streak - 0.6) * 4, 0, 1) * bot_rows * 0.3 + rain * 0.25
rgb = rgb + salt[..., None] * np.array([0.05, 0.05, 0.048], np.float32)
rgb = rgb + wear[..., None] * np.array([0.12, 0.12, 0.13], np.float32)
srgb = np.where(rgb <= 0.0031308, rgb * 12.92, 1.055 * np.power(np.clip(rgb, 0, 1), 1 / 2.4) - 0.055)
save("T_F35B_Skin_BC", np.dstack([srgb, np.ones((N, N), np.float32)]))

hgt = -seam * 1.0 - saw * 0.8 - fast * 0.8 + (fbm(N, N, 30, 2) - 0.5) * 0.6 + (speck - 0.5) * 0.15 - txt * 0.05
save("T_F35B_Skin_N", normal_from_height(hgt, 1.6), color=False)
ao = 1 - seam * 0.45 - saw * 0.35 - fast * 0.3
rough = 0.52 + (blot - 0.5) * 0.12 + seam * 0.06 + soot * 0.12 + rain * 0.08 - wear * 0.25 + lead * 0.06 - txt * 0.05
metal = 0.04 + wear * 0.55
save("T_F35B_Skin_ORM", np.dstack([ao, rough, metal, np.ones((N, N), np.float32)]), color=False)
del seam, saw, fast, panel_id, paint, lead, soot, heat, rain, wear, txt, rgb, srgb, hgt

# ------------------------------------------------------------------ tileables
T = 1024
g = fbm(T, T, 400.0, 2)
save("T_Grain_N", normal_from_height((g - 0.5), 3.0), color=False)
yy, xx = np.mgrid[0:T, 0:T].astype(np.float32)
weave = (np.sin(xx / T * 2 * np.pi * 96) * np.sign(np.sin(yy / T * 2 * np.pi * 48)) + np.sin(yy / T * 2 * np.pi * 96) * np.sign(np.sin(xx / T * 2 * np.pi * 48))) * 0.25
save("T_Weave_N", normal_from_height(weave + (g - 0.5) * 0.3, 1.5), color=False)
save("T_Grain_M", np.dstack([np.clip((fbm(T, T, 60.0, 3) - 0.6) * 4, 0, 1), fbm(T, T, 8.0, 4), fbm(T, T, 120.0, 1), np.ones((T, T), np.float32)]), color=False)
ns = fbm(T, T, 300.0, 2) + (rng.random((T, T)).astype(np.float32) - 0.5) * 0.35
save("T_NonSkid_N", normal_from_height(ns - 0.5, 2.2), color=False)
# hull plates: 2 m x 1.3 m welded plates, rust runs from seams, salt
pl = np.zeros((T, T), np.float32)
for k in range(4):
    c = int(k * T / 4)
    pl[:, max(c - 2, 0):c + 2] = 1
for k in range(6):
    r = int(k * T / 6)
    pl[max(r - 2, 0):r + 2, :] = 1
runs = fbm(T, T, 10.0, 4, aniso=(5.0, 0.2))
rust = np.clip((runs - 0.62) * 5, 0, 1) * np.clip(np.roll(pl, 30, 0) + fbm(T, T, 6, 3) - 0.3, 0, 1)
hull = 0.16 + (fbm(T, T, 6, 4) - 0.5) * 0.03 - pl * 0.02
rgbh = np.dstack([hull, hull * 1.02, hull * 1.06]) * (1 - rust[..., None] * 0.6) + rust[..., None] * np.array([0.18, 0.07, 0.02], np.float32)
rgbh += np.clip((runs - 0.66) * 3, 0, 1)[..., None] * 0.04
srgbh = np.where(rgbh <= 0.0031308, rgbh * 12.92, 1.055 * np.power(np.clip(rgbh, 0, 1), 1 / 2.4) - 0.055)
save("T_ShipPlate_BC", np.dstack([srgbh, np.ones((T, T), np.float32)]))
save("T_ShipPlate_N", normal_from_height(-pl * 0.8 + (fbm(T, T, 4, 3) - 0.5) * 2.0, 1.2), color=False)
save("T_ShipPlate_ORM", np.dstack([1 - pl * 0.4, 0.6 + rust * 0.25 + (runs - 0.5) * 0.1, 0.1 + 0 * pl, np.ones((T, T), np.float32)]), color=False)

# ------------------------------------------------------------------ deck atlas (257 m x 32 m)
DW, DH = 4096, 512
with open(os.path.join(ROOT, "Jet", "AssaultShip_deck.json")) as f:
    deck = json.load(f)
lane_y = -deck["LaneY_cm"] / 100.0        # back to Blender +y = port
dx = 128.5 - (np.arange(DW, dtype=np.float32) + 0.5) / DW * 257.0
dy = 16.0 - (np.arange(DH, dtype=np.float32) + 0.5) / DH * 32.0
DX, DY = np.meshgrid(dx, dy)
nonskid = 0.075 + (fbm(DH, DW, 40.0, 4) - 0.5) * 0.03
paintm = np.zeros((DH, DW, 3), np.float32)
cov = np.zeros((DH, DW), np.float32)


def paint_mask(mask, color):
    global paintm, cov
    m = np.clip(mask, 0, 1)
    paintm = paintm * (1 - m[..., None]) + m[..., None] * np.array(color, np.float32)
    cov = np.maximum(cov, m)


WHITE, YEL, RED = (0.55, 0.55, 0.52), (0.55, 0.42, 0.06), (0.45, 0.08, 0.05)
# lane centreline (white dashed), lane edge lines, deck edge stripe, foul line (red/white dashes along the island side)
paint_mask((np.abs(DY - lane_y) < 0.15) * ((DX % 6.0) < 3.5), WHITE)
for e in (lane_y - 7.5, lane_y + 7.5):
    paint_mask((np.abs(DY - e) < 0.1), WHITE)
paint_mask((np.abs(DY + 8.2) < 0.15) * ((DX % 4.0) < 2.0), RED)
paint_mask((np.abs(DY + 8.2) < 0.15) * ((DX % 4.0) >= 2.0), WHITE)
# landing spots: a yellow circle (r 7.5 m), a lineup line and the spot number
spot_rows = []
for i, sx in enumerate(deck["SpotsX_cm"]):
    x = sx / 100.0
    r = np.sqrt((DX - x) ** 2 + (DY - lane_y) ** 2)
    paint_mask(np.abs(r - 7.0) < 0.22, YEL)
    paint_mask((np.abs(DX - x) < 0.12) * (np.abs(DY - lane_y) < 7.0), YEL)
    paint_mask((np.abs(DY - lane_y) < 0.12) * (np.abs(DX - x) < 7.0), YEL)
    c = int((128.5 - (x + 4.5)) / 257 * DW)
    rr = int((16 - (lane_y + 11.5)) / 32 * DH)
    paint_mask(text_mask(DH, DW, str(i + 1), rr, c, 56, 40), WHITE)
# the fictional hull number on the bow and the stern ("01"); the take-off start line aft
paint_mask(text_mask(DH, DW, "01", int(DH * 0.35), int(DW * 0.03), 130, 90), WHITE)
paint_mask((np.abs(DX + 110.0) < 0.2) * (np.abs(DY - lane_y) < 7.5), WHITE)
# tyre marks along the lane, scorch under the spots (vertical landings), oil stains
tyre = np.clip((fbm(DH, DW, 30, 3, aniso=(0.05, 3.0)) - 0.62) * 3, 0, 1) * (np.abs(DY - lane_y) < 6)
scorch = np.zeros((DH, DW), np.float32)
for sx in deck["SpotsX_cm"]:
    r = np.sqrt((DX - sx / 100) ** 2 + (DY - lane_y) ** 2)
    scorch = np.maximum(scorch, np.exp(-(r / 4.5) ** 2))
blot = fbm(DH, DW, 25, 4)
scorch *= 0.6 + blot * 0.8
oil = np.clip((fbm(DH, DW, 60, 3) - 0.68) * 6, 0, 1)
base = nonskid[..., None] * np.ones(3, np.float32)
base = base * (1 - cov[..., None]) + paintm * cov[..., None] * (0.75 + 0.25 * blot[..., None])
base *= (1 - 0.15 * tyre[..., None]) * (1 - 0.45 * np.clip(scorch, 0, 1)[..., None]) * (1 - 0.15 * oil[..., None])
base += np.clip(scorch - 0.6, 0, 1)[..., None] * np.array([0.03, 0.015, 0.0], np.float32)
sd = np.where(base <= 0.0031308, base * 12.92, 1.055 * np.power(np.clip(base, 0, 1), 1 / 2.4) - 0.055)
save("T_Deck_BC", np.dstack([sd, np.ones((DH, DW), np.float32)]))
save("T_Deck_ORM", np.dstack([np.ones((DH, DW), np.float32) - tyre * 0.1, 0.88 - cov * 0.2 - oil * 0.45 - tyre * 0.1, np.zeros((DH, DW), np.float32), np.ones((DH, DW), np.float32)]), color=False)
print("jet textures done")

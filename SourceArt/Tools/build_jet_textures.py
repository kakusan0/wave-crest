"""Phase 22a': PBR textures for the F-35B, its cockpit and the assault ship, made in Blender with numpy.

Airframe atlas (4096^2, the layout of build_f35b.py: u = (7.8 - x)/16; top view v 0..0.40, bottom view 0.40..0.80 by
y in [-5.5, 5.5]; side view 0.80..1.00 by z in [-2.0, 2.6]). Joints are drawn in metres (rows and columns differ):
  Jet/T_F35B_Skin_BC.png   Have Glass V grey: every panel (flood-filled between the joints) a slightly different grey,
                           re-coated panels, RAM tape / caulk bands (2..5 cm) a little lighter over every joint, sawtooth
                           door edges, filled fasteners, walkway scuffs, salt / rain streaks, exhaust soot, heat tint.
                           Text: "F-35B" and the fictional "01" only (no logo, unit badge or national marking).
  Jet/T_F35B_Skin_N.png    heights in mm at the real pixel size (x2.5): the tape stands 0.4 mm proud, the gap shows in it,
                           fastener dimples, panel pillowing, orange peel (DirectX green).
  Jet/T_F35B_Skin_ORM.png  R = ambient occlusion, G = roughness (tape matte, panels vary), B = metallic (0.1..0.2 sheen).
  Jet/T_F35B_Skin_Mask.png linear. R = tape / joint lines, G = one random value 0..1 per panel, B = worn edges +
                           fasteners, A = 1 (the UE material reads these by name and meaning).
Tileable (box-mapped cockpit parts):
  Jet/T_Grain_N.png, T_Weave_N.png, T_Grain_M.png (R scuffs, G grime, B random)   cockpit plastic / seat fabric
Assault ship (another unit's look; only rebuilt with --only ship):
  Jet/T_NonSkid_N.png      non-skid deck coating, 1 tile = 2 m
  Jet/T_ShipPlate_BC/N/ORM hull plates (1 tile = 8 m): welded plate seams, rust runs, salt
  Jet/T_Deck_BC.png, T_Deck_ORM.png   deck atlas (4096 x 512 = 257 m x 32 m, u = (128.5 - x)/257, v = (16 - y)/32)
Each section has its own random seed (skin 3522, tile 3523, ship 3524).
usage: blender -b --factory-startup --python build_jet_textures.py [-- --only skin|tile|ship|all  (comma list, default skin)]
"""
import os, sys, json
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
CW = 16.0 / N                                            # metres per column (all views)
RS_TB = 11.0 / H_TOP                                     # metres per row, top / bottom view
RS_SIDE = 4.6 / (N - H_BOT)                              # metres per row, side view
col = np.arange(N, dtype=np.float32)
X = 7.8 - 16.0 * (col + 0.5) / N                         # metres along the aircraft, per column
# per-row metres per pixel (for the normal map: real slopes in mm / mm)
ROW_M = np.full((N, 1), RS_TB, np.float32)
ROW_M[H_BOT:] = RS_SIDE


def region_rows(region):
    if region == "top":
        return 0, H_TOP
    if region == "bot":
        return H_TOP, H_BOT
    return H_BOT, N


def to_px(region, x, q):
    c = (7.8 - x) / 16.0 * N
    if region == "side":
        r = H_BOT + (2.6 - q) / 4.6 * (N - H_BOT)
    else:
        r0, r1 = region_rows(region)
        r = r0 + (q + 5.5) / 11.0 * (r1 - r0)
    return r, c


class Skin:
    """the line fields of the airframe atlas (all N x N float32, 0..1)"""

    def __init__(self):
        self.groove = np.zeros((N, N), np.float32)       # the panel gap itself (about 4 mm)
        self.tape = np.zeros((N, N), np.float32)         # RAM tape / caulk band over the gap (2..5 cm, a raised plateau)
        self.saw = np.zeros((N, N), np.float32)          # tape that follows a sawtooth door edge
        self.fast = np.zeros((N, N), np.float32)         # filled fastener heads beside the tape
        self.cut = np.zeros((N, N), np.float32)          # invisible cuts that only close the panels for the flood fill

    def line(self, region, x0, q0, x1, q1, tape=0.04, rivets=1, sawtooth=0.0, pitch=0.035, cut_only=False):
        """a taped panel joint between two points (metres, region frame). tape = band width (m); rivets = rows of
        fasteners (0, 1 = on one side, 2 = both sides); sawtooth = tooth length (m) for the door edges;
        cut_only = draw nothing, only separate the panels (off the aircraft, where a joint line ends)."""
        rs = RS_SIDE if region == "side" else RS_TB
        ra, ca = to_px(region, x0, q0)
        rb, cb = to_px(region, x1, q1)
        reach = tape / 2 + 0.035 + (sawtooth * 0.3 if sawtooth else 0.0)
        pr, pc = int(reach / rs) + 3, int(reach / CW) + 3
        g0, g1 = region_rows(region)
        R0, R1 = int(max(min(ra, rb) - pr, g0)), int(min(max(ra, rb) + pr, g1))
        C0, C1 = int(max(min(ca, cb) - pc, 0)), int(min(max(ca, cb) + pc, N))
        if R1 <= R0 or C1 <= C0:
            return
        rr, cc = np.mgrid[R0:R1, C0:C1].astype(np.float32)
        # work in metres (rows and columns have different sizes)
        py, px = (rr + 0.5) * rs, (cc + 0.5) * CW
        ay, ax, by, bx = (ra) * rs, (ca) * CW, (rb) * rs, (cb) * CW
        dy, dx = by - ay, bx - ax
        L2 = dy * dy + dx * dx + 1e-9
        L = np.sqrt(L2)
        t = np.clip(((py - ay) * dy + (px - ax) * dx) / L2, 0, 1)
        ny, nx = -dx / L, dy / L
        sd = (py - (ay + t * dy)) * ny + (px - (ax + t * dx)) * nx      # signed distance across the joint
        along = np.sqrt(np.maximum((py - (ay + t * dy)) ** 2 + (px - (ax + t * dx)) ** 2 - sd * sd, 0.0))  # beyond the ends
        if sawtooth > 0:
            ph = (t * L / sawtooth) % 1.0
            sd = sd - (np.abs(ph - 0.5) - 0.25) * sawtooth * 0.9
        d = np.sqrt(sd * sd + along * along)
        sl = (slice(R0, R1), slice(C0, C1))
        if cut_only:
            self.cut[sl] = np.maximum(self.cut[sl], np.clip(1 - d / 0.0055, 0, 1))
            return
        soft = 0.6 * max(rs, CW)                                       # about one pixel of shoulder
        band = np.clip((tape / 2 - d) / soft + 0.5, 0, 1)
        band = band * band * (3 - 2 * band)
        self.tape[sl] = np.maximum(self.tape[sl], band)
        if sawtooth > 0:
            self.saw[sl] = np.maximum(self.saw[sl], band)
        self.groove[sl] = np.maximum(self.groove[sl], np.clip(1 - d / 0.0055, 0, 1))
        if rivets:
            ph = (t * L / pitch) % 1.0
            a = np.abs(ph - 0.5) * pitch
            off = tape / 2 + 0.011
            for s in ((1, -1) if rivets == 2 else (1,)):
                o = np.abs(sd - s * off)
                dot = np.clip(1 - np.sqrt(a * a + o * o + along * along) / 0.0045, 0, 1)
                self.fast[sl] = np.maximum(self.fast[sl], dot)

    def rect(self, region, x0, x1, q0, q1, **kw):
        self.line(region, x0, q0, x1, q0, **kw)
        self.line(region, x1, q0, x1, q1, **kw)
        self.line(region, x1, q1, x0, q1, **kw)
        self.line(region, x0, q1, x0, q0, **kw)


def blur(img, sigma_px):
    h, w = img.shape
    fy = np.fft.fftfreq(h)[:, None]
    fx = np.fft.fftfreq(w)[None, :]
    k = np.exp(-2 * (np.pi * sigma_px) ** 2 * (fx * fx + fy * fy))
    return np.real(np.fft.ifft2(np.fft.fft2(img) * k)).astype(np.float32)


def panel_labels(groove, cut, M=1024):
    """connected panels between the joints (at M x M): returns the panel index per pixel at N x N"""
    f = N // M
    bar = np.maximum(groove, cut).reshape(M, f, M, f).max(axis=(1, 3)) > 0.15
    bar[H_TOP // f, :] = True
    bar[H_BOT // f, :] = True
    BIG = np.int32(M * M)
    own = np.arange(M * M, dtype=np.int32).reshape(M, M)
    lab = np.where(bar, BIG, own)
    for it in range(4000):
        prev = lab
        m = lab.copy()
        m[1:] = np.minimum(m[1:], lab[:-1])
        m[:-1] = np.minimum(m[:-1], lab[1:])
        m[:, 1:] = np.minimum(m[:, 1:], lab[:, :-1])
        m[:, :-1] = np.minimum(m[:, :-1], lab[:, 1:])
        m = np.where(bar, BIG, m)
        flat = m.ravel()
        ok = flat < BIG
        flat[ok] = flat[flat[ok]]                 # pointer jumping: a label is the index of a pixel of the same panel
        lab = flat.reshape(M, M)
        if it % 16 == 15 and np.array_equal(lab, prev):
            break
    # joints take the panel of a neighbour (they lie under the tape)
    for _ in range(3):
        m = lab.copy()
        for sh in ((1, 0), (-1, 0), (1, 1), (-1, 1)):
            m = np.minimum(m, np.roll(lab, sh[0], axis=sh[1]))
        lab = np.where(lab == BIG, m, lab)
    lab = np.where(lab == BIG, own, lab)
    print("panels:", len(np.unique(lab)), "after", it + 1, "passes")
    return np.repeat(np.repeat(lab, f, axis=0), f, axis=1)


def build_skin():
    global rng
    rng = np.random.default_rng(3522)
    sk = Skin()
    # stations of the big skin panels (lateral joints) and longitudinal splits, top and bottom; side view: horizontal splits
    stations = [6.9, 5.8, 4.4, 3.9, 2.7, 1.5, 0.75, -1.05, -2.2, -3.4, -4.6, -5.8, -6.6]
    for region in ("top", "bot"):
        for k, xs in enumerate(stations):
            sk.line(region, xs, -5.4, xs, 5.4, tape=0.05, rivets=2)
            sk.line(region, xs, -5.5, xs, 5.5, cut_only=True)
            if k + 1 < len(stations):
                xa, xb = xs, stations[k + 1]
                for q in sorted(rng.uniform(0.35, 1.6, 2)):
                    for s in (1, -1):
                        sk.line(region, xa, s * q, xb, s * q, tape=0.04)
                if rng.random() < 0.5:
                    xm = (xa + xb) / 2
                    sk.line(region, xm, -1.8, xm, 1.8, tape=0.035)
        # wing panels: a spar line and three ribs each side
        for s in (1, -1):
            sk.line(region, 1.4, s * 1.9, -1.4, s * 5.2, tape=0.045, rivets=2)
            sk.line(region, -0.6, s * 1.9, -2.6, s * 5.1, tape=0.045, rivets=2)
            for y in (2.7, 3.8, 4.7):
                sk.line(region, 1.9 - (y - 1.2) * 0.675, s * y, -3.6 + (y - 1.2) * 0.25, s * y, tape=0.035)
    for xs in stations:
        sk.line("side", xs, -1.0, xs, 0.9, tape=0.05, rivets=2)
        sk.line("side", xs, -2.0, xs, 2.6, cut_only=True)
    for z in (0.45, -0.1, -0.6):
        sk.line("side", 7.0, z, -6.9, z, tape=0.04)
    # vertical tails: spar and two ribs (side view, z 0.5..2.5)
    for z in (1.1, 1.8):
        sk.line("side", -4.3 - (z - 0.5) * 0.84, z, -7.2 - (z - 0.5) * 0.3, z, tape=0.035)
    sk.line("side", -4.9, 0.6, -6.3, 2.4, tape=0.045, rivets=2)
    # doors with sawtooth (caulked) edges: lift fan door, aux doors (top); weapon bays, lift fan exit, gear doors (bottom)
    sk.rect("top", 0.75, -1.05, -0.62, 0.62, sawtooth=0.14, tape=0.03)
    for s in (1, -1):
        sk.rect("top", -1.25, -1.85, s * 0.16, s * 0.48, sawtooth=0.10, tape=0.025)
        sk.rect("bot", 1.0, -2.8, s * 0.5, s * 1.13, sawtooth=0.16, tape=0.03)
        sk.rect("bot", -0.9, -1.9, s * 1.3, s * 1.8, sawtooth=0.10, tape=0.025)
        sk.rect("bot", -1.4, -1.8, s * 3.4, s * 3.7, sawtooth=0.08, tape=0.025)
        sk.rect("top", 3.8, 3.2, s * 0.65, s * 0.95, tape=0.02, rivets=2, pitch=0.03)   # small access panels by the canopy
        sk.rect("side", 2.2, 1.6, -0.45, -0.85, tape=0.02, rivets=2, pitch=0.03)      # access panels on the sides
        sk.rect("bot", 3.4, 2.9, s * 0.7, s * 1.0, tape=0.02, rivets=2, pitch=0.03)
    sk.rect("bot", 0.6, -0.8, -0.53, 0.53, sawtooth=0.14, tape=0.03)
    sk.rect("bot", 5.0, 4.0, -0.25, 0.25, sawtooth=0.08, tape=0.025)                   # nose gear doors
    sk.rect("side", -2.6, -3.4, 0.6, 0.3, tape=0.02, rivets=2, pitch=0.03)
    groove, tape, saw, fast = sk.groove, sk.tape, sk.saw, sk.fast

    # ---- one random value (and a second, independent one) per panel
    lab = panel_labels(groove, sk.cut)
    sk.cut = None
    pr1 = rng.random(lab.max() + 1).astype(np.float32)
    pr2 = rng.random(lab.max() + 1).astype(np.float32)
    pnl = pr1[lab]                                      # 0..1, the G channel of the mask
    pnl2 = pr2[lab]
    del lab
    repair = (pnl2 < 0.09).astype(np.float32)           # re-coated panels (a touch darker / smoother / less metallic)
    grime_p = np.clip((pnl2 - 0.55) * 2.2, 0, 1)        # some panels just dirtier

    # ---- regions: leading edges, radome, walkways
    rows = np.arange(N, dtype=np.float32)[:, None]
    Xg = X[None, :]
    lead = np.zeros((N, N), np.float32)
    Q_top = (rows + 0.5) / H_TOP * 11 - 5.5
    Q_bot = (rows - H_TOP + 0.5) / (H_BOT - H_TOP) * 11 - 5.5
    for (q, r0, r1) in ((Q_top, 0, H_TOP), (Q_bot, H_TOP, H_BOT)):
        qa = np.abs(q[r0:r1])
        le_wing = 1.9 - (qa - 1.2) * np.tan(np.radians(34))
        band = np.clip(1 - np.abs(Xg - le_wing + 0.12) / 0.14, 0, 1) * ((qa > 1.6) & (qa < 5.35))
        le_stab = -5.35 - (qa - 1.35) * np.tan(np.radians(42))
        band2 = np.clip(1 - np.abs(Xg - le_stab + 0.08) / 0.1, 0, 1) * ((qa > 1.4) & (qa < 3.4))
        lead[r0:r1] = np.maximum(band, band2)
    radome = np.clip((X[None, :] - 5.9) / 0.3, 0, 1) * np.ones((N, 1), np.float32)
    top_rows = np.zeros((N, 1), np.float32)
    top_rows[:H_TOP] = 1
    side_rows = np.zeros((N, 1), np.float32)
    side_rows[H_BOT:] = 1
    bot_rows = np.zeros((N, 1), np.float32)
    bot_rows[H_TOP:H_BOT] = 1
    qt = np.abs(Q_top)
    # crew walkways: the spine behind the canopy and the wing roots (top view)
    walk = (np.clip(1 - np.abs(Xg - 0.6) / 1.6, 0, 1) * np.clip((1.0 - qt) / 0.3, 0, 1) +
            np.clip(1 - np.abs(Xg - 0.2) / 1.0, 0, 1) * np.clip(1 - np.abs(qt - 1.9) / 0.5, 0, 1)) * top_rows
    walk = np.clip(walk, 0, 1)

    # ---- grime: rain / salt streaks, soot aft and below, heat tint by the nozzle, wear
    streak = fbm(N, N, 6.0, 4, aniso=(4.0, 0.25))
    blot = fbm(N, N, 8.0, 4)
    speck = fbm(N, N, 220.0, 2)
    scuffn = fbm(N, N, 90.0, 3, aniso=(1.0, 3.0))
    soot = np.zeros((N, N), np.float32)
    qb = np.abs(Q_bot[H_TOP:H_BOT])
    for (cx, cy, rx, ry, k) in ((-7.4, 0.0, 1.6, 1.0, 1.0), (-0.1, 0.0, 1.2, 0.8, 0.7), (-1.6, 3.55, 0.6, 0.35, 0.8)):
        dd = ((Xg - cx) / rx) ** 2 + ((qb - cy) / ry) ** 2
        soot[H_TOP:H_BOT] = np.maximum(soot[H_TOP:H_BOT], np.exp(-dd * 2.5) * k)
    soot = np.clip(soot * (0.6 + 0.8 * blot), 0, 1)
    Zs = 2.6 - (rows - H_BOT + 0.5) / (N - H_BOT) * 4.6
    heat = np.clip((-6.5 - Xg) / 0.6, 0, 1) * side_rows * (np.abs(Zs) < 0.7)
    heat = np.maximum(heat, np.clip((-6.6 - Xg) / 0.5, 0, 1) * bot_rows * (np.abs(Q_bot) < 0.8))
    rain = np.clip((streak - 0.55) * 3.0, 0, 1) * side_rows * np.clip((0.4 - np.abs(Zs - 0.3)) * 2 + 0.5, 0, 1)
    scuff = walk * np.clip((scuffn - 0.45) * 3.0, 0, 1)
    tape_edge = np.clip(tape * (1 - tape) * 4, 0, 1)                  # the shoulders of the tape
    chip = np.clip((speck - 0.70) * 6, 0, 1)
    wear = np.clip(chip * np.clip(lead * 0.8 + saw * 0.6 + tape_edge * 0.3, 0, 1), 0, 1)
    grime = np.clip(grime_p * blot * 0.6 + tape_edge * 0.35 * blot + soot * 0.3, 0, 1)

    # ---- text: "F-35B" by the nose and the fictional number "01" on the tails (no logo / badge / national marking)
    txt = text_mask(N, N, "F-35B", int(to_px("side", 5.6, 0.05)[0]), int(to_px("side", 5.6, 0.0)[1]), 26, 22)
    txt = np.maximum(txt, text_mask(N, N, "01", int(to_px("side", -5.4, 1.75)[0]), int(to_px("side", -5.4, 0)[1]), 60, 48))
    warn = text_mask(N, N, "-- -- --", int(to_px("side", 3.2, 0.25)[0]), int(to_px("side", 3.2, 0)[1]), 8, 7)

    # ---- base colour (linear). Have Glass V: a dark gunmetal grey, every panel a touch different, the tape lighter
    base = 0.108 + (pnl - 0.5) * 0.010 + (blot - 0.5) * 0.008
    base = base * (1 - repair * 0.08) + radome * 0.004 - lead * 0.022
    tape_col = 0.118 + (blot - 0.5) * 0.004
    base = base * (1 - tape) + tape_col * tape
    base = base - tape_edge * 0.006 - groove * 0.01 + fast * (pnl2 - 0.5) * 0.02
    base = base * (1 - 0.35 * soot) * (1 - 0.18 * grime) - rain * 0.012 - txt * 0.04 - warn * 0.03 + scuff * 0.012
    rgb = np.dstack([base * 0.97, base * 1.0, base * 1.04])
    rgb[..., 2] += repair * 0.003                                       # fresh coating: a hint bluer
    tint = np.array([0.20, 0.14, 0.10], np.float32)
    blue = np.array([0.08, 0.10, 0.16], np.float32)
    hb = np.clip(heat * (0.7 + 0.6 * blot), 0, 1)[..., None]
    rgb = rgb * (1 - hb * 0.35) + hb * 0.35 * (tint * (1 - np.clip(heat, 0, 1)[..., None]) + blue * np.clip(heat, 0, 1)[..., None])
    salt = np.clip((streak - 0.6) * 4, 0, 1) * bot_rows * 0.3 + rain * 0.25
    rgb = rgb + salt[..., None] * np.array([0.05, 0.05, 0.048], np.float32)
    rgb = rgb + wear[..., None] * np.array([0.06, 0.06, 0.065], np.float32)
    srgb = np.where(rgb <= 0.0031308, rgb * 12.92, 1.055 * np.power(np.clip(rgb, 0, 1), 1 / 2.4) - 0.055)
    save("T_F35B_Skin_BC", np.dstack([srgb, np.ones((N, N), np.float32)]))
    del rgb, srgb

    # ---- normal: heights in mm, real pixel sizes, x2.5 so a 0.4 mm tape step still reads at game distances
    pillow = blur(1 - np.clip(tape * 1.5, 0, 1), 18.0)                  # panels bulge a little between the joints
    hgt = (tape * 0.40 + saw * 0.05 - groove * tape * 0.15 - groove * (1 - tape) * 0.5 - fast * 0.12
           + (pillow - pillow.mean()) * 0.35 + (fbm(N, N, 900, 2) - 0.5) * 0.04 + (speck - 0.5) * 0.03
           - chip * wear * 0.05 - scuff * 0.02)
    del pillow
    gx = (np.roll(hgt, -1, 1) - np.roll(hgt, 1, 1)) / (2 * CW * 1000.0) * 2.5
    gy = (np.roll(hgt, -1, 0) - np.roll(hgt, 1, 0)) / (2 * ROW_M * 1000.0) * 2.5
    nrm = np.dstack([-gx, gy, np.ones_like(hgt)])                       # DirectX: green flipped
    nrm /= np.linalg.norm(nrm, axis=2, keepdims=True)
    save("T_F35B_Skin_N", np.dstack([nrm * 0.5 + 0.5, np.ones_like(hgt)]), color=False)
    del nrm, gx, gy, hgt

    # ---- ORM: R ambient occlusion, G roughness, B metallic
    ao = 1 - groove * 0.4 - fast * 0.2 - tape_edge * 0.06
    rough = (0.42 + (pnl - 0.5) * 0.08 + (blot - 0.5) * 0.06 + tape * 0.13 - repair * 0.05 + soot * 0.14 + rain * 0.06
             + scuff * 0.14 + grime * 0.06 - wear * 0.12 + lead * 0.05 - txt * 0.04)
    metal = 0.15 + (pnl - 0.5) * 0.05 - tape * 0.09 - repair * 0.04 - soot * 0.08 + wear * 0.25 + scuff * 0.03
    save("T_F35B_Skin_ORM", np.dstack([ao, np.clip(rough, 0.05, 1), np.clip(metal, 0, 1), np.ones((N, N), np.float32)]), color=False)

    # ---- mask (linear): R tape / joints, G one random value per panel, B worn edges + fasteners, A 1
    lines = np.maximum(tape, groove)
    edges = np.maximum(wear, fast)
    save("T_F35B_Skin_Mask", np.dstack([lines, pnl, edges, np.ones((N, N), np.float32)]), color=False)


# ------------------------------------------------------------------ tileables (cockpit plastic / fabric)
def build_tiles():
    global rng
    rng = np.random.default_rng(3523)
    T = 1024
    g = fbm(T, T, 400.0, 2)
    save("T_Grain_N", normal_from_height((g - 0.5), 3.0), color=False)
    yy, xx = np.mgrid[0:T, 0:T].astype(np.float32)
    weave = (np.sin(xx / T * 2 * np.pi * 96) * np.sign(np.sin(yy / T * 2 * np.pi * 48)) + np.sin(yy / T * 2 * np.pi * 96) * np.sign(np.sin(xx / T * 2 * np.pi * 48))) * 0.25
    save("T_Weave_N", normal_from_height(weave + (g - 0.5) * 0.3, 1.5), color=False)
    save("T_Grain_M", np.dstack([np.clip((fbm(T, T, 60.0, 3) - 0.6) * 4, 0, 1), fbm(T, T, 8.0, 4), fbm(T, T, 120.0, 1), np.ones((T, T), np.float32)]), color=False)


# ------------------------------------------------------------------ assault ship: non-skid, hull plates, deck atlas
def build_ship():
    global rng
    rng = np.random.default_rng(3524)
    T = 1024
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
        nonlocal paintm, cov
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


# ------------------------------------------------------------------ main
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
ONLY = set((ARGS[ARGS.index("--only") + 1] if "--only" in ARGS else "skin").split(","))
if "all" in ONLY:
    ONLY = {"skin", "tile", "ship"}
if "skin" in ONLY:
    build_skin()
if "tile" in ONLY:
    build_tiles()
if "ship" in ONLY:
    build_ship()
print("jet textures done:", sorted(ONLY))

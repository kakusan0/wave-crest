"""Phase 20 (look for film shots): textures for the submarine hull and its weapon effects, made in Blender with numpy.

  Textures/Sub/T_SubTile_N.png     1024^2 tangent-space normal (DirectX / Unreal green). One UV unit of the hull
                                   (= 4 m, build_submarine.py projects 0.25 UV per metre). Staggered anechoic tiles
                                   ~0.5 x 0.4 m, each a slightly bulged pillow with its own small tilt; 1.5 cm seams;
                                   about 4 % of the tiles are missing (a recess down to the steel).
  Textures/Sub/T_SubTile_M.png     same layout, linear masks: R = seam / cavity, G = missing tile, B = per-tile random.
  Textures/Sub/T_SubGrime.png      1024^2 tileable, linear masks for the large scale (sampled at UV x 0.25 = 16 m):
                                   R = vertical salt / lime streaks running down, G = blotchy paint fade, B = fine speckle.
  Textures/VFX/T_SmokeFlipbook.png 1024^2 RGBA, 4x4 frames of 256 px: billowing smoke puffs. RGB = baked light from
                                   above (lit side brighter), A = coverage.
  Textures/VFX/T_FireFlipbook.png  1024^2 RGBA, 4x4 frames: flame tongues / fireball puffs. RGB = colour by temperature
                                   (white-yellow core, orange, dark red edge), A = coverage.
usage: blender -b --factory-startup --python build_sub_textures.py
"""
import os
import bpy
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_SUB = os.path.join(ROOT, "Textures", "Sub")
OUT_VFX = os.path.join(ROOT, "Textures", "VFX")
os.makedirs(OUT_SUB, exist_ok=True)
os.makedirs(OUT_VFX, exist_ok=True)
rng = np.random.default_rng(2012)


def save(path, rgba, color=True):
    """rgba: (H, W, 4) floats, row 0 = top of the image (as Unreal reads it)."""
    h, w, _ = rgba.shape
    name = os.path.splitext(os.path.basename(path))[0]
    img = bpy.data.images.new(name, w, h, alpha=True)
    img.colorspace_settings.name = "sRGB" if color else "Non-Color"
    img.pixels[:] = np.flipud(np.clip(rgba, 0, 1)).astype(np.float32).ravel().tolist()
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def fbm(size, scale, octaves=4, aniso=(1.0, 1.0)):
    """tileable fBm in 0..1 (FFT low-pass of white noise); aniso stretches the features (x, y)"""
    acc = np.zeros((size, size), np.float32)
    amp, tot = 1.0, 0.0
    fy = np.fft.fftfreq(size)[:, None] * aniso[1]
    fx = np.fft.fftfreq(size)[None, :] * aniso[0]
    f = np.sqrt(fx * fx + fy * fy)
    for o in range(octaves):
        cut = scale * (2 ** o) / size
        spec = np.fft.fft2(rng.standard_normal((size, size))) * np.exp(-(f / max(cut, 1e-6)) ** 2)
        n = np.real(np.fft.ifft2(spec))
        n = (n - n.mean()) / (n.std() + 1e-6)
        acc += amp * n
        tot += amp
        amp *= 0.5
    acc /= tot
    return np.clip(acc * 0.25 + 0.5, 0, 1).astype(np.float32)


def normal_from_height(h, k):
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5
    nx, ny, nz = -dx * k, -dy * k, np.ones_like(h)   # row 0 = top: +y down the image -> Unreal (DirectX) green
    ln = np.sqrt(nx * nx + ny * ny + nz * nz)
    return nx / ln * 0.5 + 0.5, ny / ln * 0.5 + 0.5, nz / ln * 0.5 + 0.5


# ---------------------------------------------------------------- hull tiles
def build_tiles():
    S = 1024
    px_m = 4.0 / S                       # one UV unit = 4 m
    rows, cols = 10, 8                   # 0.40 m x 0.50 m tiles
    th, tw = S / rows, S / cols
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    row = np.minimum((yy // th).astype(int), rows - 1)
    xo = xx + (row % 2) * (tw / 2)       # staggered rows (like brickwork)
    col = (xo // tw).astype(int) % cols
    u = (xo % tw) / tw                   # 0..1 inside the tile
    v = (yy % th) / th
    tid = row * cols + col
    rnd = rng.random(rows * cols).astype(np.float32)
    tilt = rng.normal(0, 1, (rows * cols, 2)).astype(np.float32)
    missing = np.zeros(rows * cols, bool)
    missing[rng.choice(rows * cols, 3, replace=False)] = True     # 3 of 80 tiles gone
    seam_w = 0.0075 / 0.5                # 1.5 cm seam over a 0.5 m tile, as a fraction (each side half)
    du = np.minimum(u, 1 - u) * tw * px_m     # distance to the tile edge (m)
    dv = np.minimum(v, 1 - v) * th * px_m
    d = np.minimum(du, dv)
    seam = np.clip(1.0 - d / 0.0075, 0, 1)                         # 1 in the groove
    pillow = np.sin(np.pi * u) * np.sin(np.pi * v)                 # bulged face
    h = pillow * 0.004 + (u - 0.5) * tilt[tid, 0] * 0.0015 + (v - 0.5) * tilt[tid, 1] * 0.0015   # metres
    h += (fbm(S, 40, 3) - 0.5) * 0.0012                            # rubber surface
    h -= seam ** 0.6 * 0.008                                       # groove 8 mm deep
    miss = missing[tid].astype(np.float32) * np.clip((d - 0.004) / 0.004, 0, 1)
    h -= miss * 0.04                                               # tile gone: 4 cm down to the steel
    h /= px_m                                                      # height in pixels for the slope
    nr, ng, nb = normal_from_height(h.astype(np.float32), 1.0)
    out = np.zeros((S, S, 4), np.float32)
    out[..., 0], out[..., 1], out[..., 2], out[..., 3] = nr, ng, nb, 1.0
    save(os.path.join(OUT_SUB, "T_SubTile_N.png"), out, color=False)
    m = np.zeros((S, S, 4), np.float32)
    m[..., 0] = np.clip(seam * 0.9 + miss * 0.3, 0, 1)
    m[..., 1] = miss
    m[..., 2] = rnd[tid]
    m[..., 3] = 1.0
    save(os.path.join(OUT_SUB, "T_SubTile_M.png"), m, color=False)
    return int(missing.sum())


def build_grime():
    S = 1024
    # salt / lime streaks: thin vertical runs (stretched noise), strongest just under the deck edge -> left to the material
    streak = fbm(S, 14, 2, aniso=(0.08, 1.0))     # features long in y (down the hull side): high x frequencies kept
    streak = np.clip((streak - 0.6) * 5.0, 0, 1)
    breaks = fbm(S, 6, 3)
    streak *= np.clip((breaks - 0.35) * 3.0, 0, 1)
    fade = fbm(S, 4, 4)
    fade = np.clip((fade - 0.5) * 2.2 + 0.5, 0, 1)
    speck = np.clip((fbm(S, 160, 2) - 0.6) * 5.0, 0, 1)
    out = np.zeros((S, S, 4), np.float32)
    out[..., 0], out[..., 1], out[..., 2], out[..., 3] = streak, fade, speck, 1.0
    save(os.path.join(OUT_SUB, "T_SubGrime.png"), out, color=False)
    return float(streak.mean())


# ---------------------------------------------------------------- smoke and fire flipbooks
F, N = 256, 4
fy, fx = np.mgrid[0:F, 0:F].astype(np.float32)
cx = cy = (F - 1) / 2.0
edge = np.clip(np.minimum(np.minimum(fx, F - 1 - fx), np.minimum(fy, F - 1 - fy)) / 10.0, 0, 1)


def puff_density():
    """a cauliflower puff: a cluster of soft balls eroded by noise"""
    d = np.zeros((F, F), np.float32)
    for _ in range(rng.integers(7, 13)):
        a = rng.uniform(0, 2 * np.pi)
        r = rng.uniform(0, 0.22) * F
        x, y = cx + np.cos(a) * r, cy + np.sin(a) * r * 0.85
        rad = rng.uniform(0.14, 0.24) * F
        d += np.exp(-(((fx - x) ** 2 + (fy - y) ** 2) / (rad * rad)))
    d /= d.max() + 1e-6
    n = fbm(F, 10, 5)
    fine = fbm(F, 28, 3)
    # soft, lumpy edge: the noise eats the thin outer part, the core stays dense but not a flat disc
    cov = np.clip(d * 1.7 - (1.0 - n) * 0.55 - (1.0 - fine) * 0.15, 0, 1)
    return (cov ** 1.4) * edge


def build_smoke():
    sheet = np.zeros((F * N, F * N, 4), np.float32)
    for i in range(N * N):
        d = puff_density()
        # light from above and a little from the left: lit where the density falls off toward the light
        g = np.roll(d, 6, 0) - d * 0.0                 # density 6 px above (towards the light)
        occl = np.clip(np.roll(d, 10, 0) * 0.6 + np.roll(np.roll(d, 6, 0), 6, 1) * 0.4, 0, 1)
        shade = np.clip(1.0 - occl * 0.55 + (1 - g) * 0.05, 0.35, 1.0)
        shade *= 0.85 + 0.15 * fbm(F, 20, 2)
        r, c = divmod(i, N)
        t = sheet[r * F:(r + 1) * F, c * F:(c + 1) * F]
        t[..., 0], t[..., 1], t[..., 2] = shade, shade, shade * 1.02
        t[..., 3] = d
    save(os.path.join(OUT_VFX, "T_SmokeFlipbook.png"), sheet, color=True)
    return float(sheet[..., 3].mean())


def ramp(tmp):
    """temperature 0..1 -> colour (dark red .. orange .. yellow .. white)"""
    pts = np.array([0.0, 0.3, 0.55, 0.8, 1.0], np.float32)
    cols = np.array([[0.25, 0.02, 0.0], [0.8, 0.15, 0.02], [1.0, 0.45, 0.08], [1.0, 0.8, 0.35], [1.0, 0.97, 0.85]], np.float32)
    out = np.zeros(tmp.shape + (3,), np.float32)
    for k in range(3):
        out[..., k] = np.interp(tmp, pts, cols[:, k])
    return out


def build_fire():
    sheet = np.zeros((F * N, F * N, 4), np.float32)
    for i in range(N * N):
        if i < 10:
            # flame tongues: rising, narrowing upward, torn by stretched noise
            n = fbm(F, 10, 4, aniso=(0.3, 1.0))
            warp = (fbm(F, 3, 3, aniso=(4.0, 1.0)) - 0.5) * F * 0.5     # sways the flame sideways, more at the top
            yb = fy / F                                   # 0 top .. 1 bottom
            width = 0.08 + 0.26 * yb ** 1.5
            prof = np.exp(-((fx - cx - warp * (1.0 - yb)) / (F * width)) ** 2)
            body = prof * np.clip(yb * 1.6, 0, 1) * np.clip((1 - yb) * 6.0, 0, 1)
            # split into tongues: the stretched noise cuts deep notches into the upper part
            tmp = np.clip(body * (n * 2.0 - 0.35) * (0.6 + 0.6 * yb), 0, 1)
        else:
            # fireball puffs: a hot core with a turbulent rim
            d = puff_density()
            core = np.exp(-(((fx - cx) ** 2 + (fy - cy) ** 2) / (F * 0.18) ** 2))
            tmp = np.clip(d * (0.45 + 0.6 * core) * (0.6 + 0.6 * fbm(F, 12, 3)), 0, 1)
        cov = np.clip(tmp * 2.2, 0, 1) * edge
        col = ramp(tmp)
        r, c = divmod(i, N)
        t = sheet[r * F:(r + 1) * F, c * F:(c + 1) * F]
        t[..., 0:3] = col
        t[..., 3] = cov
    save(os.path.join(OUT_VFX, "T_FireFlipbook.png"), sheet, color=True)
    return float(sheet[..., 3].mean())


print("missing tiles", build_tiles())
print("salt streak mean", build_grime())
print("smoke coverage", build_smoke())
print("fire coverage", build_fire())

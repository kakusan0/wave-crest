"""VFX textures for Phase 15 (spray and rain), made in Blender with numpy.

  Textures/VFX/T_SprayFlipbook.png   1024^2 RGBA, 4x4 frames of 256 px. RGB = shading (dense centres a little greyer),
                                    A = coverage. Frames 0-7: spume puffs with torn, streaky edges; 8-15: bursts of droplets
                                    and short streaks. The material picks one frame per particle at random.
  Textures/VFX/T_RainRipple_N.png    1024^2 tangent-space normal flipbook (DirectX / Unreal green), 4x4 frames = 1 s loop.
                                    One frame tile = 2 m of water; ~90 rain rings per tile with random start times,
                                    wrapped so the tile repeats without seams.
usage: blender -b --python build_vfx_textures.py
"""
import os
import bpy
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Textures", "VFX")
os.makedirs(OUT, exist_ok=True)
F = 256        # frame size (px)
N = 4          # frames per row
rng = np.random.default_rng(1507)


def save(name, rgba, color=True):
    """rgba: (H, W, 4) floats, row 0 = top of the image (as Unreal reads it)."""
    h, w, _ = rgba.shape
    img = bpy.data.images.new(name, w, h, alpha=True)
    img.colorspace_settings.name = "sRGB" if color else "Non-Color"
    img.pixels[:] = np.flipud(rgba).astype(np.float32).ravel().tolist()   # Blender rows start at the bottom
    img.filepath_raw = os.path.join(OUT, name + ".png")
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def smooth_noise(size, scale, octaves=4):
    """tileable fBm in 0..1 from filtered white noise (FFT low-pass)"""
    acc = np.zeros((size, size), np.float32)
    amp, tot = 1.0, 0.0
    fy = np.fft.fftfreq(size)[:, None]
    fx = np.fft.fftfreq(size)[None, :]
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
    return np.clip(acc * 0.25 + 0.5, 0, 1)


yy, xx = np.mgrid[0:F, 0:F].astype(np.float32)
cx = cy = (F - 1) / 2.0


def blob(img, x, y, rx, ry, a):
    """add a soft elliptical gaussian (in place)"""
    img += a * np.exp(-(((xx - x) / rx) ** 2 + ((yy - y) / ry) ** 2))


def spume_frame():
    r = np.sqrt(((xx - cx) / (F * 0.42)) ** 2 + ((yy - cy) / (F * 0.36)) ** 2)
    n = smooth_noise(F, 6, 5)
    streak = smooth_noise(F, 3, 3)
    # stretch the second noise vertically for wind-torn streaks
    streak = np.repeat(streak[::4, :], 4, axis=0)[:F]
    cov = np.clip((1.0 - r) * 1.7 - (1.0 - n) * 1.1 + (streak - 0.5) * 0.6, 0, 1)
    for _ in range(rng.integers(20, 45)):   # loose droplets around the edge
        a = rng.uniform(0, 2 * np.pi)
        d = rng.uniform(0.35, 0.5) * F
        blob(cov, cx + np.cos(a) * d, cy + np.sin(a) * d * 0.9, rng.uniform(1.2, 3.0), rng.uniform(1.2, 3.0), rng.uniform(0.5, 1.0))
    return np.clip(cov, 0, 1)


def droplet_frame():
    cov = np.zeros((F, F), np.float32)
    for _ in range(rng.integers(60, 120)):
        d = abs(rng.normal(0, 0.22)) * F
        a = rng.uniform(0, 2 * np.pi)
        x, y = cx + np.cos(a) * d, cy + np.sin(a) * d
        if rng.random() < 0.35:   # short streak (the sprite is velocity-aligned: long axis = motion)
            blob(cov, x, y, rng.uniform(1.0, 2.0), rng.uniform(5.0, 14.0), rng.uniform(0.5, 0.9))
        else:
            rad = rng.uniform(1.2, 4.0)
            blob(cov, x, y, rad, rad, rng.uniform(0.6, 1.0))
    core = np.exp(-(((xx - cx) / (F * 0.16)) ** 2 + ((yy - cy) / (F * 0.16)) ** 2)) * 0.35 * smooth_noise(F, 8, 3)
    return np.clip(cov + core, 0, 1)


def build_spray():
    sheet = np.zeros((F * N, F * N, 4), np.float32)
    edge = np.clip(np.minimum(np.minimum(xx, F - 1 - xx), np.minimum(yy, F - 1 - yy)) / 12.0, 0, 1)   # nothing bleeds into neighbours
    for i in range(N * N):
        cov = (spume_frame() if i < 8 else droplet_frame()) * edge
        shade = 1.0 - 0.12 * np.clip(cov - 0.6, 0, 1) / 0.4      # thick centres slightly darker (self-shadowing)
        r, c = divmod(i, N)
        tile = sheet[r * F:(r + 1) * F, c * F:(c + 1) * F]
        tile[:, :, 0] = shade
        tile[:, :, 1] = shade
        tile[:, :, 2] = shade * 1.01
        tile[:, :, 3] = cov
    save("T_SprayFlipbook", np.clip(sheet, 0, 1), color=True)
    return float(sheet[:, :, 3].mean())


def build_ripples():
    """one 2 m tile per frame; rings drawn on a torus so it tiles"""
    S = F
    px_m = 2.0 / S                       # metres per pixel
    drops = [(rng.uniform(0, S), rng.uniform(0, S), rng.uniform(0, 1), rng.uniform(0.7, 1.3)) for _ in range(90)]
    sheet = np.zeros((F * N, F * N, 4), np.float32)
    for i in range(N * N):
        t = i / float(N * N)
        h = np.zeros((S, S), np.float32)
        for (x, y, ph, sz) in drops:
            age = (t + ph) % 1.0             # 0..1 s since this drop hit
            dx = (xx - x + S / 2) % S - S / 2
            dy = (yy - y + S / 2) % S - S / 2
            d = np.sqrt(dx * dx + dy * dy) * px_m           # m
            rad = 0.02 + age * 0.23 * sz                    # ring grows to ~25 cm
            width = 0.012 + age * 0.01
            env = np.exp(-((d - rad) / width) ** 2) * (1.0 - age) ** 2
            h += np.sin((d - rad) / width * 2.4) * env * sz
        dxh = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5
        dyh = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5
        k = 6.0
        nx, ny, nz = -dxh * k, -dyh * k, np.ones_like(h)   # row 0 = top: +y down the image -> Unreal (DirectX) green
        ln = np.sqrt(nx * nx + ny * ny + nz * nz)
        r, c = divmod(i, N)
        tile = sheet[r * F:(r + 1) * F, c * F:(c + 1) * F]
        tile[:, :, 0] = nx / ln * 0.5 + 0.5
        tile[:, :, 1] = ny / ln * 0.5 + 0.5
        tile[:, :, 2] = nz / ln * 0.5 + 0.5
        tile[:, :, 3] = 1.0
    save("T_RainRipple_N", sheet, color=False)
    return float(np.abs(sheet[:, :, 0] - 0.5).mean())


import sys as _s
if "--stars" not in _s.argv:
    print("spray coverage mean", build_spray())
    print("ripple slope mean", build_ripples())


def build_stars():
    """Textures/VFX/T_NightStars.png: 4096x2048 equirectangular star field (u = azimuth, v = 0 at the zenith).
    ~9000 stars with a magnitude-like distribution and slight colour, plus a faint milky band. RGB in sRGB."""
    W, H = 4096, 2048
    img = np.zeros((H, W, 3), np.float32)
    n = 9000
    # uniform on the sphere: z = cos(theta) uniform
    z = rng.uniform(-1, 1, n)
    phi = rng.uniform(0, 2 * np.pi, n)
    u = (phi / (2 * np.pi) * W).astype(int) % W
    v = (np.arccos(z) / np.pi * H).astype(int).clip(0, H - 1)
    mag = rng.exponential(1.0, n)
    bright = np.clip(np.exp(-mag * 1.6) * 1.6, 0.03, 1.0)
    temp = rng.uniform(0, 1, n)
    col = np.stack([0.85 + 0.15 * temp, 0.88 + 0.06 * temp, 1.0 - 0.25 * temp], axis=1)
    # equirect stretches near the poles: widen the dot horizontally there
    for i in range(n):
        s = bright[i]
        wx = max(1, int(round(1.0 / max(np.sin(np.arccos(z[i])), 0.05))))
        for dx in range(-wx // 2, wx // 2 + 1):
            img[v[i], (u[i] + dx) % W] += col[i] * s
        if s > 0.5:   # bright stars a little bigger
            for (dy, dx) in ((1, 0), (-1, 0), (0, wx), (0, -wx)):
                img[(v[i] + dy) % H, (u[i] + dx) % W] += col[i] * s * 0.35
    # milky band: a great circle tilted ~60 degrees, soft noise
    vv, uu = np.mgrid[0:H, 0:W].astype(np.float32)
    th = vv / H * np.pi
    ph = uu / W * 2 * np.pi
    d = np.stack([np.sin(th) * np.cos(ph), np.sin(th) * np.sin(ph), np.cos(th)], axis=-1)
    nrm = np.array([0.0, np.sin(np.radians(60)), np.cos(np.radians(60))], np.float32)
    band = np.exp(-(d @ nrm / 0.18) ** 2)
    cloud = np.kron(smooth_noise(512, 10, 5), np.ones((4, 8)))[:H, :W] if True else 1.0
    img += (band * (0.04 + 0.08 * cloud))[:, :, None] * np.array([0.85, 0.9, 1.0])
    rgba = np.concatenate([np.clip(img, 0, 1), np.ones((H, W, 1), np.float32)], axis=-1)
    save("T_NightStars", rgba, color=True)
    return float(img.mean())


if __name__ == "__main__" or True:
    import sys
    if "--stars" in sys.argv:
        print("stars mean", build_stars())

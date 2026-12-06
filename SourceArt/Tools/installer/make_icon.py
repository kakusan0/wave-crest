# Installer I-0 (2026-12-06): the WaveCrest.exe icon, drawn procedurally (numpy only, no outside art).
# A breaking wave crest under a low sun on a night-blue tile. Writes Build/Windows/Application.ico (UE uses it for the exe)
# and SourceArt/Previews/app_icon.png (256 px) to look at.
#   py SourceArt/Tools/installer/make_icon.py
import os, struct, zlib
import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
SIZES = [256, 128, 64, 48, 32, 24, 16]
SS = 4  # supersampling


def hexc(h):
    return np.array([int(h[i:i + 2], 16) / 255.0 for i in (1, 3, 5)])


def render(n):
    m = n * SS
    v, u = np.mgrid[0:m, 0:m].astype(np.float64)
    u = (u + 0.5) / m
    v = (v + 0.5) / m
    rgb = np.zeros((m, m, 3))
    # night-blue tile, lighter toward the horizon
    t = np.clip(v, 0, 1)[..., None]
    rgb[:] = hexc("#0a1f3a") * (1 - t) + hexc("#17507e") * t
    # low sun
    d = np.hypot(u - 0.70, v - 0.34)
    rgb[d < 0.14] = hexc("#f4b04a")
    glow = np.clip(1 - (d - 0.14) / 0.12, 0, 1)[..., None] * (d >= 0.14)[..., None] * 0.35
    rgb = rgb * (1 - glow) + hexc("#f4b04a") * glow
    # back swell
    back = v > 0.60 + 0.045 * np.sin(2 * np.pi * (u * 1.4 + 0.15))
    rgb[back] = hexc("#1c6fa6")
    # front wave body: rises to the left into a curling crest
    top = 0.74 - 0.30 * np.exp(-((u - 0.30) / 0.22) ** 2) + 0.03 * np.sin(2 * np.pi * u * 2.0)
    body = v > top
    # the curl: a ring over the crest, open toward the lower right
    c1 = np.hypot(u - 0.33, v - 0.47)
    curl = (c1 < 0.17) & (c1 > 0.09) & ((v < 0.47) | (u < 0.33))
    hollow = (c1 <= 0.09) & ((v >= 0.40) & (u >= 0.25))
    rgb[body | curl] = hexc("#2fa3d6")
    rgb[hollow & body] = hexc("#145a8c")
    # white foam on the lip of the curl and along the wave's top edge
    foam = ((c1 < 0.17) & (c1 > 0.13) & ((v < 0.47) | (u < 0.30))) | (body & (v < top + 0.035) & (u > 0.42))
    rgb[foam] = hexc("#eef7fb")
    # rounded tile mask
    r = 0.19
    qx = np.maximum(np.abs(u - 0.5) - (0.5 - r), 0)
    qy = np.maximum(np.abs(v - 0.5) - (0.5 - r), 0)
    a = (np.hypot(qx, qy) <= r).astype(np.float64)
    # downsample
    rgb = rgb.reshape(n, SS, n, SS, 3).mean(axis=(1, 3))
    a = a.reshape(n, SS, n, SS).mean(axis=(1, 3))
    rgba = np.dstack([rgb, a])
    return (np.clip(rgba, 0, 1) * 255 + 0.5).astype(np.uint8)


def png(img):
    h, w, _ = img.shape
    raw = b"".join(b"\x00" + img[y].tobytes() for y in range(h))

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main():
    imgs = [png(render(n)) for n in SIZES]
    head = struct.pack("<HHH", 0, 1, len(SIZES))
    off = 6 + 16 * len(SIZES)
    dirs = b""
    for n, data in zip(SIZES, imgs):
        dirs += struct.pack("<BBBBHHII", n % 256, n % 256, 0, 0, 1, 32, len(data), off)
        off += len(data)
    ico = os.path.join(ROOT, "Build", "Windows", "Application.ico")
    os.makedirs(os.path.dirname(ico), exist_ok=True)
    with open(ico, "wb") as f:
        f.write(head + dirs + b"".join(imgs))
    prev = os.path.join(ROOT, "SourceArt", "Previews", "app_icon.png")
    with open(prev, "wb") as f:
        f.write(imgs[0])
    print("wrote", ico, prev)


if __name__ == "__main__":
    main()

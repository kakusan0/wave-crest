"""
World map land as vector shapes (v0.26): the Natural Earth 1:50m land polygons (public domain, already in
SourceArt/Data/World/raw/land) triangulated so the map can draw them sharp at any zoom (UWorldMapWidget).

Run in Blender (for mathutils.geometry.tessellate_polygon):
  blender -b --factory-startup --python SourceArt/Tools/phase16/build_land_vec.py

Writes SourceArt/Data/World/land_50m.bin and Content/CruiseShip/World/Data/land_50m.bin (staged as UFS):
  'LND1', int32 polygons; per polygon: float32 minLon minLat maxLon maxLat, int32 verts, int32 tris, int32 rings,
  int32 ring sizes[rings], float32 lon/lat pairs[verts] (the rings one after another = the coastline),
  int32 triangle indices[tris*3]
"""
import os, struct
import numpy as np
from mathutils import geometry, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
SHP = os.path.join(REPO, "SourceArt", "Data", "World", "raw", "land", "ne_50m_land.shp")
OUTS = [os.path.join(REPO, "SourceArt", "Data", "World", "land_50m.bin"),
        os.path.join(REPO, "Content", "CruiseShip", "World", "Data", "land_50m.bin")]


def read_shp(path):
    d = open(path, "rb").read()
    o, out = 100, []
    while o < len(d):
        ln = struct.unpack(">I", d[o + 4:o + 8])[0] * 2
        rec = d[o + 8:o + 8 + ln]
        t = struct.unpack("<i", rec[:4])[0]
        if t == 5:
            np_, npt = struct.unpack("<ii", rec[36:44])
            parts = list(struct.unpack("<%di" % np_, rec[44:44 + 4 * np_])) + [npt]
            base = 44 + 4 * np_
            xy = np.frombuffer(rec[base:base + 16 * npt], dtype="<f8").reshape(-1, 2)
            out.append([xy[parts[i]:parts[i + 1]] for i in range(np_)])
        o += 8 + ln
    return out


def clean(ring):
    pts = [tuple(p) for p in ring]
    if len(pts) > 1 and pts[0] == pts[-1]:
        pts = pts[:-1]
    out = []
    for p in pts:
        if not out or abs(p[0] - out[-1][0]) > 1e-9 or abs(p[1] - out[-1][1]) > 1e-9:
            out.append(p)
    return out


def main():
    polys = read_shp(SHP)
    blob = bytearray(b"LND1")
    blob += struct.pack("<i", 0)
    n_ok, n_v, n_t = 0, 0, 0
    for rings in polys:
        rr = [clean(r) for r in rings]
        rr = [r for r in rr if len(r) >= 3]
        if not rr:
            continue
        tris = geometry.tessellate_polygon([[Vector((x, y, 0.0)) for x, y in r] for r in rr])
        if not tris:
            continue
        verts = [p for r in rr for p in r]
        a = np.array(verts, dtype=np.float32)
        blob += struct.pack("<4f", float(a[:, 0].min()), float(a[:, 1].min()), float(a[:, 0].max()), float(a[:, 1].max()))
        blob += struct.pack("<3i", len(verts), len(tris), len(rr))
        blob += struct.pack("<%di" % len(rr), *[len(r) for r in rr])
        blob += a.tobytes()
        blob += np.array(tris, dtype=np.int32).tobytes()
        n_ok += 1
        n_v += len(verts)
        n_t += len(tris)
    struct.pack_into("<i", blob, 4, n_ok)
    for p in OUTS:
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "wb").write(blob)
    print("land_50m.bin: %d polygons, %d vertices, %d triangles, %.1f MB" % (n_ok, n_v, n_t, len(blob) / 1e6))


main()

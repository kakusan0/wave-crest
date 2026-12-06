"""Phase 20h: naval ports where submarines can berth, added to the world voyage's port list.

    py SourceArt/Tools/phase20/p20_naval_ports.py

Appends the bases below to Content/CruiseShip/World/Data/ports.csv with an 8th column kind = "naval" (rows written by
phase16/build_world.py have no kind = civilian; a civilian port of the same name becomes kind = "both"). Each is snapped to the nearest node of the main sea-lane network, as
build_world.py does for the civilian ports. Re-run after build_world.py (it rewrites ports.csv); running it twice
replaces the naval rows instead of adding them again.

Only the place is used: real locations of harbours where submarines are based or call, with their place names. No
units, navies, flags or insignia (the game's submarine is fictional and carries none).
"""
import csv
import math
import os
from collections import defaultdict, deque

ROOT = os.path.join(os.path.dirname(__file__), "..", "..", "..", "Content", "CruiseShip", "World", "Data")
R_KM = 6371.0

# name, lon, lat (deg). The point is in the water off the piers, so the last straight run from the sea lanes ends at sea.
NAVAL = [
    ("Yokosuka", 139.665, 35.295),
    ("Kure", 132.545, 34.230),
    ("Sasebo", 129.712, 33.155),
    ("Maizuru", 135.375, 35.490),
    ("Jinhae", 128.665, 35.135),
    ("Apra Harbor", 144.655, 13.445),
    ("Pearl Harbor", -157.955, 21.350),
    ("Point Loma", -117.235, 32.700),
    ("Esquimalt", -123.435, 48.430),
    ("Sewells Point", -76.330, 36.955),
    ("Groton", -72.085, 41.385),
    ("Kings Bay", -81.515, 30.795),
    ("Faslane", -4.820, 56.060),
    ("Devonport", -4.185, 50.375),
    ("Ile Longue", -4.505, 48.310),
    ("Toulon", 5.915, 43.105),
    ("Rota", -6.330, 36.620),
    ("La Spezia", 9.850, 44.095),
    ("Taranto", 17.225, 40.470),
    ("Souda Bay", 24.150, 35.490),
    ("Eckernforde", 9.855, 54.470),
    ("Haakonsvern", 5.230, 60.330),
    ("Severomorsk", 33.420, 69.070),
    ("Vilyuchinsk", 158.400, 52.930),
    ("Yulin", 109.550, 18.220),
    ("Visakhapatnam", 83.290, 17.690),
    ("Changi", 104.000, 1.320),
    ("Diego Garcia", 72.410, -7.310),
    ("Garden Island", 115.680, -32.230),
    ("Itaguai", -43.850, -22.930),
    ("Talcahuano", -73.110, -36.720),
]
SNAP_MAX_KM = 120.0


def hav(lon1, lat1, lon2, lat2):
    l1, p1, l2, p2 = map(math.radians, (lon1, lat1, lon2, lat2))
    a = math.sin((p2 - p1) / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin((l2 - l1) / 2) ** 2
    return 2 * R_KM * math.asin(math.sqrt(min(a, 1.0)))


def main():
    nodes = {}
    with open(os.path.join(ROOT, "sea_nodes.csv"), encoding="utf-8") as f:
        for r in csv.DictReader(f):
            nodes[int(r["id"])] = (float(r["lon"]), float(r["lat"]))
    adj = defaultdict(list)
    with open(os.path.join(ROOT, "sea_edges.csv"), encoding="utf-8") as f:
        for r in csv.DictReader(f):
            a, b = int(r["a"]), int(r["b"])
            adj[a].append(b)
            adj[b].append(a)
    path = os.path.join(ROOT, "ports.csv")
    with open(path, encoding="utf-8", newline="") as f:
        rows = list(csv.reader(f))
    header, body = rows[0][:7], [r[:7] for r in rows[1:] if not (len(r) > 7 and r[7] == "naval")]
    # main component: the one the civilian ports are on
    seen = {int(body[0][5])}
    q = deque(seen)
    while q:
        n = q.popleft()
        for m in adj[n]:
            if m not in seen:
                seen.add(m)
                q.append(m)
    main_nodes = [(i, nodes[i]) for i in seen]
    names = {r[1] for r in body}
    out = [r[:7] for r in body]
    for name, lon, lat in NAVAL:
        if name in names:
            for r in out:
                if r[1] == name:
                    r.append("both")
            print("%-14s civilian port, also naval" % name)
            continue
        k, d = min(((i, hav(lon, lat, x, y)) for i, (x, y) in main_nodes), key=lambda t: t[1])
        if d > SNAP_MAX_KM:
            print("skip (%.0f km from the sea lanes): %s" % (d, name))
            continue
        out.append([str(len(out)), name, "%.4f" % lon, "%.4f" % lat, "6", str(k), "%.1f" % d, "naval"])
        print("%-14s node %6d  %5.1f km" % (name, k, d))
    with open(path, "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(header + ["kind"])
        w.writerows(out)
    print("ports.csv: %d ports (%d naval)" % (len(out), sum(1 for r in out if len(r) > 7 and r[7] == "naval")))


if __name__ == "__main__":
    main()

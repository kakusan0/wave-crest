"""Phase 16a: world data for real voyages (run in Blender for its bundled numpy):
    blender -b --python build_world.py

Inputs (SourceArt/Data/World/raw, downloaded with the user's OK on 2026-11-27):
  marnet_plus_20km.gpkg  Eurostat SeaRoute maritime network (EUPL-1.2, searoute_LICENSE.txt)
  ports/ne_10m_ports.*   Natural Earth ports (public domain)
  land/ne_50m_land.*     Natural Earth land polygons (public domain)

Outputs (SourceArt/Data/World):
  sea_nodes.csv    id,lon,lat                         graph nodes (line end points, snapped to 1e-4 deg)
  sea_edges.csv    a,b,km,pass,points                 one row per network line; points = "lon lat|lon lat|..." (a -> b)
  ports.csv        id,name,lon,lat,rank,node,snap_km  ports of scalerank <= 5 that lie within 80 km of the network
  routes_sample.json  shortest routes between a few port pairs (for checking only; the game runs A* itself)
  T_WorldMap.png   4096x2048 equirectangular map (sea, land, the network faintly, ports)
  T_WorldMap_check.png  the same with the sample routes drawn (for review)
Coordinates: lon -180..180, lat -90..90 (WGS84). Distances: great circle, km.
"""
import csv, heapq, json, math, os, sqlite3, struct, zlib
import numpy as np

ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Data", "World")
RAW = os.path.join(ROOT, "raw")
R_KM = 6371.0
MAX_RANK = 5
SNAP_MAX_KM = 80.0
# smaller ranks in Natural Earth that cruise ships commonly use
ALSO_KEEP = {"Piraeus", "Keelung", "Phuket", "Bombay", "Hakodate", "Kagoshima", "Laem Chabang"}
# well-known ports missing from Natural Earth's ports layer (public facts: name and position of the harbour)
EXTRA_PORTS = [("Busan", 129.04, 35.10), ("Incheon", 126.60, 37.45), ("Naha", 127.67, 26.22), ("Fukuoka", 130.40, 33.61),
               ("Jeju", 126.54, 33.52), ("Venice", 12.33, 45.43), ("Genoa", 8.92, 44.41), ("Naples", 14.27, 40.84),
               ("Lisbon", -9.13, 38.70), ("Copenhagen", 12.60, 55.69)]
# left out of routing: Arctic passages (ice) and canals too narrow or too low for a large cruise ship
SKIP_PASSES = {"northwest", "northeast", "bering", "corinth", "kiel"}


def hav(lon1, lat1, lon2, lat2):
    p1, p2 = math.radians(lat1), math.radians(lat2)
    dp, dl = p2 - p1, math.radians(lon2 - lon1)
    a = math.sin(dp / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin(dl / 2) ** 2
    return 2 * R_KM * math.asin(min(1.0, math.sqrt(a)))


# ---------------------------------------------------------------- network
def gpkg_wkb(blob):
    """strip the GeoPackage header, return the WKB"""
    flags = blob[3]
    env = (flags >> 1) & 7
    return blob[8 + {0: 0, 1: 32, 2: 48, 3: 48, 4: 64}[env]:]


def wkb_lines(w):
    """LineString / MultiLineString (2D or Z) -> list of [(lon, lat), ...]"""
    out = []

    def rd(o):
        le = w[o] == 1
        e = "<" if le else ">"
        t = struct.unpack(e + "I", w[o + 1:o + 5])[0]
        dims = 3 if (t > 1000 and t < 2000) or (t & 0x80000000) else 2
        t = t % 1000 if t < 0x80000000 else t & 0xFFFF
        o += 5
        if t == 2:
            n = struct.unpack(e + "I", w[o:o + 4])[0]; o += 4
            pts = []
            for i in range(n):
                v = struct.unpack(e + "d" * dims, w[o:o + 8 * dims]); o += 8 * dims
                pts.append((v[0], v[1]))
            out.append(pts)
        elif t == 5:
            n = struct.unpack(e + "I", w[o:o + 4])[0]; o += 4
            for i in range(n):
                o = rd(o)
        else:
            raise ValueError("geometry type %d" % t)
        return o
    rd(0)
    return out


def load_network():
    con = sqlite3.connect(os.path.join(RAW, "marnet_plus_20km.gpkg"))
    nodes, node_id, edges = [], {}, []

    def nid(p):
        x = round(p[0], 4)
        if x >= 180.0:      # the date line: +180 and -180 are the same meridian
            x = -180.0
        k = (x, round(p[1], 4))
        if k not in node_id:
            node_id[k] = len(nodes)
            nodes.append(k)
        return node_id[k]
    for blob, pas in con.execute("select geometry, pass from type"):
        for pts in wkb_lines(gpkg_wkb(blob)):
            if len(pts) < 2:
                continue
            a, b = nid(pts[0]), nid(pts[-1])
            if a == b:
                continue
            km = sum(hav(pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1]) for i in range(len(pts) - 1))
            edges.append((a, b, km, pas or "", pts))
    return nodes, edges


# ---------------------------------------------------------------- shapefiles / dbf
def read_dbf(path):
    d = open(path, "rb").read()
    n, hl, rl = struct.unpack("<IHH", d[4:12])
    fields, o = [], 32
    while d[o] != 0x0D:
        fields.append((d[o:o + 11].split(b"\0")[0].decode(), d[o + 16])); o += 32
    rows = []
    for i in range(n):
        r = d[hl + i * rl: hl + (i + 1) * rl]
        p, row = 1, {}
        for name, ln in fields:
            row[name] = r[p:p + ln].decode("utf-8", "replace").strip(); p += ln
        rows.append(row)
    return rows


def read_shp(path):
    """points -> [(x, y)], polygons -> [[ring, ...], ...]"""
    d = open(path, "rb").read()
    o, out = 100, []
    while o < len(d):
        ln = struct.unpack(">I", d[o + 4:o + 8])[0] * 2
        rec = d[o + 8:o + 8 + ln]
        t = struct.unpack("<i", rec[:4])[0]
        if t == 1:
            out.append(struct.unpack("<dd", rec[4:20]))
        elif t == 5:
            np_, npt = struct.unpack("<ii", rec[36:44])
            parts = list(struct.unpack("<%di" % np_, rec[44:44 + 4 * np_])) + [npt]
            base = 44 + 4 * np_
            xy = np.frombuffer(rec[base:base + 16 * npt], dtype="<f8").reshape(-1, 2)
            out.append([xy[parts[i]:parts[i + 1]] for i in range(np_)])
        o += 8 + ln
    return out


# ---------------------------------------------------------------- routing
def build_adj(nodes, edges):
    adj = [[] for _ in nodes]
    for i, (a, b, km, pas, _) in enumerate(edges):
        if pas in SKIP_PASSES:
            continue
        adj[a].append((b, km, i, False))
        adj[b].append((a, km, i, True))
    return adj


def astar(nodes, adj, s, t):
    tl = nodes[t]
    h = lambda n: hav(nodes[n][0], nodes[n][1], tl[0], tl[1])
    g = {s: 0.0}
    prev = {}
    q = [(h(s), s)]
    while q:
        f, n = heapq.heappop(q)
        if n == t:
            break
        if f - h(n) > g[n] + 1e-6:
            continue
        for m, km, ei, rev in adj[n]:
            ng = g[n] + km
            if ng < g.get(m, 1e18):
                g[m] = ng
                prev[m] = (n, ei, rev)
                heapq.heappush(q, (ng + h(m), m))
    if t not in g:
        return None, None
    path, n = [], t
    while n != s:
        p, ei, rev = prev[n]
        path.append((ei, rev))
        n = p
    return list(reversed(path)), g[t]


# ---------------------------------------------------------------- map image
W, H = 4096, 2048


def to_px(lon, lat):
    return (lon + 180.0) / 360.0 * W, (90.0 - lat) / 180.0 * H


def raster_polygons(polys):
    """even-odd scanline fill of all rings -> bool mask (H, W)"""
    mask = np.zeros((H, W), bool)
    for rings in polys:
        edges = []
        for ring in rings:
            px = (ring[:, 0] + 180.0) / 360.0 * W
            py = (90.0 - ring[:, 1]) / 180.0 * H
            edges.append(np.stack([px[:-1], py[:-1], px[1:], py[1:]], axis=1))
        e = np.concatenate(edges)
        y0, y1 = int(max(0, np.floor(e[:, [1, 3]].min()))), int(min(H - 1, np.ceil(e[:, [1, 3]].max())))
        for y in range(y0, y1 + 1):
            yc = y + 0.5
            sel = ((e[:, 1] <= yc) & (e[:, 3] > yc)) | ((e[:, 3] <= yc) & (e[:, 1] > yc))
            if not sel.any():
                continue
            s = e[sel]
            xs = np.sort(s[:, 0] + (yc - s[:, 1]) * (s[:, 2] - s[:, 0]) / (s[:, 3] - s[:, 1]))
            for i in range(0, len(xs) - 1, 2):
                a, b = int(np.ceil(xs[i] - 0.5)), int(np.floor(xs[i + 1] - 0.5))
                if b >= a:
                    mask[y, max(a, 0):min(b, W - 1) + 1] ^= True
    return mask


def draw_line(img, pts, color, width=1):
    for i in range(len(pts) - 1):
        x0, y0 = to_px(*pts[i])
        x1, y1 = to_px(*pts[i + 1])
        if abs(x1 - x0) > W / 2:   # crosses the date line: skip the wrap segment
            continue
        n = int(max(abs(x1 - x0), abs(y1 - y0)) * 2) + 1
        xs = np.linspace(x0, x1, n).astype(int)
        ys = np.linspace(y0, y1, n).astype(int)
        for dx in range(-(width // 2), width // 2 + 1):
            for dy in range(-(width // 2), width // 2 + 1):
                img[np.clip(ys + dy, 0, H - 1), np.clip(xs + dx, 0, W - 1)] = color


def dot(img, lon, lat, color, r=2):
    x, y = to_px(lon, lat)
    x, y = int(x), int(y)
    img[max(y - r, 0):y + r + 1, max(x - r, 0):x + r + 1] = color


def write_png(path, img):
    h, w, _ = img.shape
    raw = b"".join(b"\0" + img[y].astype(np.uint8).tobytes() for y in range(h))
    def chunk(t, data):
        c = struct.pack(">I", len(data)) + t + data
        return c + struct.pack(">I", zlib.crc32(t + data) & 0xFFFFFFFF)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


# ---------------------------------------------------------------- main
def main():
    nodes, edges = load_network()
    adj = build_adj(nodes, edges)
    # largest connected component only (drops stray lakes and broken bits)
    comp = [-1] * len(nodes)
    sizes = []
    for s in range(len(nodes)):
        if comp[s] >= 0:
            continue
        st, comp[s], c = [s], len(sizes), 0
        while st:
            n = st.pop(); c += 1
            for m, _, _, _ in adj[n]:
                if comp[m] < 0:
                    comp[m] = comp[s]; st.append(m)
        sizes.append(c)
    main_c = int(np.argmax(sizes))
    print("nodes %d edges %d components %d main %d" % (len(nodes), len(edges), len(sizes), sizes[main_c]))

    with open(os.path.join(ROOT, "sea_nodes.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f); w.writerow(["id", "lon", "lat"])
        for i, (x, y) in enumerate(nodes):
            w.writerow([i, "%.4f" % x, "%.4f" % y])
    with open(os.path.join(ROOT, "sea_edges.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f); w.writerow(["a", "b", "km", "pass", "points"])
        for a, b, km, pas, pts in edges:
            w.writerow([a, b, "%.2f" % km, pas, "|".join("%.4f %.4f" % p for p in pts)])

    # ports: snap to the nearest node of the main component
    main_nodes = np.array([i for i in range(len(nodes)) if comp[i] == main_c])
    nxy = np.radians(np.array([nodes[i] for i in main_nodes]))
    ports, seen = [], set()
    src = [((x, y), row["name"], int(float(row.get("scalerank") or 9))) for (x, y), row in
           zip(read_shp(os.path.join(RAW, "ports", "ne_10m_ports.shp")), read_dbf(os.path.join(RAW, "ports", "ne_10m_ports.dbf")))]
    src += [((x, y), n, 5) for n, x, y in EXTRA_PORTS]
    for (x, y), name, rank in src:
        if (rank > MAX_RANK and name not in ALSO_KEEP) or name in seen:
            continue
        seen.add(name)
        row = {"name": name}
        lo, la = math.radians(x), math.radians(y)
        a = np.sin((nxy[:, 1] - la) / 2) ** 2 + np.cos(la) * np.cos(nxy[:, 1]) * np.sin((nxy[:, 0] - lo) / 2) ** 2
        d = 2 * R_KM * np.arcsin(np.sqrt(np.minimum(a, 1)))
        k = int(np.argmin(d))
        if d[k] > SNAP_MAX_KM:
            continue
        ports.append({"id": len(ports), "name": row["name"], "lon": x, "lat": y, "rank": rank, "node": int(main_nodes[k]), "snap_km": float(d[k])})
    with open(os.path.join(ROOT, "ports.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f); w.writerow(["id", "name", "lon", "lat", "rank", "node", "snap_km"])
        for p in ports:
            w.writerow([p["id"], p["name"], "%.4f" % p["lon"], "%.4f" % p["lat"], p["rank"], p["node"], "%.1f" % p["snap_km"]])
    print("ports kept", len(ports))

    # sample routes
    byname = {p["name"]: p for p in ports}
    pairs = [("Yokohama", "Busan"), ("Kobe", "Naha"), ("Busan", "Fukuoka"), ("Piraeus", "Venice"), ("Yokohama", "Honolulu"), ("Osaka", "Taipei"), ("Sydney", "Auckland"),
             ("Southampton", "New York"), ("Barcelona", "Istanbul"), ("Singapore", "Dubai"), ("Miami", "Los Angeles"),
             ("Rotterdam", "Shanghai"), ("Cape Town", "Rio de Janeiro"), ("Vancouver", "Yokohama"), ("Sydney", "Singapore")]
    routes = []
    for a, b in pairs:
        if a not in byname or b not in byname:
            print("missing port", a if a not in byname else b)
            continue
        path, km = astar(nodes, adj, byname[a]["node"], byname[b]["node"])
        if path is None:
            print("no route", a, b); continue
        pts = [(byname[a]["lon"], byname[a]["lat"])]
        for ei, rev in path:
            e = edges[ei][4]
            pts += list(reversed(e)) if rev else e
        pts.append((byname[b]["lon"], byname[b]["lat"]))
        km += byname[a]["snap_km"] + byname[b]["snap_km"]
        passes = sorted({edges[ei][3] for ei, _ in path if edges[ei][3]})
        routes.append({"from": a, "to": b, "km": round(km, 1), "nm": round(km / 1.852, 1), "hours_at_20kn": round(km / 1.852 / 20, 1),
                       "passes": passes, "points": [[round(x, 4), round(y, 4)] for x, y in pts]})
        print("%-12s -> %-14s %8.0f km %6.0f nm %5.1f h @20kn %s" % (a, b, km, km / 1.852, km / 1.852 / 20, ",".join(passes)))
    json.dump(routes, open(os.path.join(ROOT, "routes_sample.json"), "w", encoding="utf-8"), ensure_ascii=False)

    # map
    land = raster_polygons(read_shp(os.path.join(RAW, "land", "ne_50m_land.shp")))
    img = np.zeros((H, W, 3), np.uint8)
    yy = np.linspace(1, 0, H)[:, None]
    img[...] = (np.array([18, 52, 86]) * (0.75 + 0.25 * yy)[..., None]).astype(np.uint8)   # sea
    img[land] = (196, 186, 160)
    for a, b, km, pas, pts in edges:
        if comp[a] == main_c:
            draw_line(img, pts, (40, 82, 120))
    for p in ports:
        dot(img, p["lon"], p["lat"], (255, 214, 120), 2)
    write_png(os.path.join(ROOT, "T_WorldMap.png"), img)
    chk = img.copy()
    for r in routes:
        draw_line(chk, r["points"], (255, 80, 60), 3)
    write_png(os.path.join(ROOT, "T_WorldMap_check.png"), chk)
    print("maps written")


main()

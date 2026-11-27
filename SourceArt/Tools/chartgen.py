"""Phase 10: sea-chart data for WAVE CREST.

One depth function drives everything:
  - SourceArt/Data/DepthGrid.json   depth grid (50 m cells) loaded into BP_Route
  - SourceArt/Data/Chart.png        the electronic-chart picture shown in WBP_Chart
  - SourceArt/Data/Routes.json      auto-suggested routes (A* on the grid)
  - the Blender seabed (build_seabed.py imports depth() from here)

Coordinates are Unreal world metres: X = north, Y = east.
usage: uv run --with pillow --with numpy python chartgen.py
"""
import heapq, json, math, os
import numpy as np


HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(HERE, "..", "Data")
X0, X1 = -1000.0, 4000.0      # north-south extent (m)
Y0, Y1 = -1500.0, 3000.0      # west-east extent (m)
CELL = 50.0
NX = int((Y1 - Y0) / CELL)    # columns (east)
NY = int((X1 - X0) / CELL)    # rows (north)
PX = 1080, 1200               # chart picture size (w, h)
MPP = (Y1 - Y0) / PX[0]       # metres per pixel (same both axes)

LANDS = [(-660, 660, -721, -46), (2340, 3660, 1546, 2221)]          # (xmin, xmax, ymin, ymax)
QUAYS = [(-200, 200, -46, -19.9), (2800, 3200, 1519.9, 1546)]
BREAKWATER = (3200, 3400, 1190, 1210)
LIGHTS = [(520, -90), (3415, 1200)]
GATES = [(800, 0), (1700, 400), (2400, 1100)]
BUOYS = [((800, -150), "G"), ((800, 150), "R"), ((1761, 263), "G"), ((1639, 537), "R"), ((2506, 994), "G"), ((2294, 1206), "R"),
         ((3170, 1485), "R"), ((2830, 1485), "R")]
START = (0.0, 0.0)
BERTH = (3000.0, 1500.0)
SHOALS = [((1250, 820), 380, 3.0, "中ノ瀬"), ((1950, -170), 300, 5.0, "西ノ浅瀬")]
DREDGED = [(-400, 900, -46, 400), (2650, 3300, 1050, 1546)]
FORBID = (1000, 1500, 1150, 1650)                                     # 工事区域 (xmin, xmax, ymin, ymax)
TSS_A, TSS_B = (1250.0, -180.0), (2300.0, 650.0)                       # centre line, inbound = A -> B
TSS_HALF, TSS_SEP = 180.0, 25.0
DRAFT, UKC = 8.0, 2.0


def rect_dist(x, y, r):
    dx = max(r[0] - x, 0, x - r[1])
    dy = max(r[2] - y, 0, y - r[3])
    return math.hypot(dx, dy)


def depth(x, y):
    """Water depth in metres (negative = land)."""
    d = 32.0
    for r in LANDS:
        if r[0] <= x <= r[1] and r[2] <= y <= r[3]:
            return -3.0
        d = min(d, 2.0 + rect_dist(x, y, r) * 0.1)
    for (cx, cy), rad, mn, _ in SHOALS:
        t = math.hypot(x - cx, y - cy) / rad
        if t < 1.6:
            d = min(d, mn + (32 - mn) * min(1.0, t * t / 2.56))
    for r in DREDGED:
        if r[0] <= x <= r[1] and r[2] <= y <= r[3]:
            d = max(d, 14.0)
    return d


def grid():
    g = np.zeros((NY, NX))
    for j in range(NY):
        for i in range(NX):
            g[j, i] = depth(X0 + (j + 0.5) * CELL, Y0 + (i + 0.5) * CELL)
    return g


def to_px(x, y):
    return (y - Y0) / MPP, (X1 - x) / MPP


def tss_frame():
    ax, ay = TSS_A; bx, by = TSS_B
    L = math.hypot(bx - ax, by - ay)
    d = ((bx - ax) / L, (by - ay) / L)
    right = (-d[1], d[0])
    return d, right, L


def tss_info(x, y):
    """(lane, along) lane: 1 inbound, -1 outbound, 0 separation, None outside."""
    d, right, L = tss_frame()
    px, py = x - TSS_A[0], y - TSS_A[1]
    along = px * d[0] + py * d[1]
    off = px * right[0] + py * right[1]
    if along < 0 or along > L or abs(off) > TSS_SEP + TSS_HALF:
        return None
    if abs(off) <= TSS_SEP:
        return 0
    return 1 if off > 0 else -1


def blocked(x, y):
    if depth(x, y) < DRAFT + UKC + 1.0:
        return True
    return FORBID[0] <= x <= FORBID[1] and FORBID[2] <= y <= FORBID[3]


def astar(a, b, g):
    def cell(p):
        return (min(NY - 1, max(0, int((p[0] - X0) / CELL))), min(NX - 1, max(0, int((p[1] - Y0) / CELL))))
    def centre(c):
        return (X0 + (c[0] + 0.5) * CELL, Y0 + (c[1] + 0.5) * CELL)
    s, t = cell(a), cell(b)
    open_ = [(0, s)]
    cost = {s: 0}; prev = {}
    nb = [(1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)]
    while open_:
        _, c = heapq.heappop(open_)
        if c == t:
            break
        for dj, di in nb:
            n = (c[0] + dj, c[1] + di)
            if not (0 <= n[0] < NY and 0 <= n[1] < NX):
                continue
            p = centre(n)
            if blocked(*p) and n != t:
                continue
            step = math.hypot(dj, di) * CELL
            lane = tss_info(*p)
            if lane is not None:
                dx, dy = dj, di
                d, _, _ = tss_frame()
                fwd = dx * d[0] + dy * d[1]
                if lane == 0 or (lane == 1 and fwd < 0) or (lane == -1 and fwd > 0):
                    step *= 4.0
            step *= 1.0 + 0.6 * max(0.0, (20.0 - depth(*p)) / 10.0)
            nc = cost[c] + step
            if nc < cost.get(n, 1e18):
                cost[n] = nc; prev[n] = c
                h = math.hypot(t[0] - n[0], t[1] - n[1]) * CELL
                heapq.heappush(open_, (nc + h, n))
    path = [t]
    while path[-1] != s:
        path.append(prev[path[-1]])
    pts = [centre(c) for c in reversed(path)]
    pts[0], pts[-1] = a, b
    return pts


def clear_line(p, q):
    n = max(2, int(math.hypot(q[0] - p[0], q[1] - p[1]) / 25))
    for k in range(n + 1):
        x = p[0] + (q[0] - p[0]) * k / n; y = p[1] + (q[1] - p[1]) * k / n
        if blocked(x, y):
            return False
        lane = tss_info(x, y)
        if lane is not None:
            d, _, _ = tss_frame()
            fwd = (q[0] - p[0]) * d[0] + (q[1] - p[1]) * d[1]
            if lane == 0 or (lane == 1 and fwd < 0) or (lane == -1 and fwd > 0):
                return False
    return True


def simplify(pts):
    out = [pts[0]]; i = 0
    while i < len(pts) - 1:
        j = len(pts) - 1
        while j > i + 1 and not clear_line(pts[i], pts[j]):
            j -= 1
        out.append(pts[j]); i = j
    return out


def leg(a, b, g):
    if clear_line(a, b):
        return [a, b]
    return simplify(astar(a, b, g))


def suggest(g):
    harbor = [START]
    for a, b in zip([START] + GATES, GATES + [BERTH]):
        harbor += leg(a, b, g)[1:]
    free = leg(START, BERTH, g)
    return {"harbor": harbor, "free": free}


def draw(g, routes):
    from PIL import Image, ImageDraw, ImageFont
    img = Image.new("RGB", PX, (0, 0, 0))
    px = img.load()
    cols = [(-1e9, 0, (196, 178, 132)), (0, 5, (150, 205, 235)), (5, 10, (120, 185, 228)), (10, 20, (88, 155, 212)), (20, 1e9, (58, 118, 186))]
    D = np.zeros((PX[1], PX[0]))
    for v in range(PX[1]):
        for u in range(PX[0]):
            x = X1 - (v + 0.5) * MPP; y = Y0 + (u + 0.5) * MPP
            dd = depth(x, y); D[v, u] = dd
            for lo, hi, c in cols:
                if lo <= dd < hi:
                    px[u, v] = c; break
    # contours at 5/10/20 m
    for v in range(1, PX[1]):
        for u in range(1, PX[0]):
            for lev in (5, 10, 20):
                a, b, c = D[v, u], D[v - 1, u], D[v, u - 1]
                if a > 0 and ((a - lev) * (b - lev) < 0 or (a - lev) * (c - lev) < 0):
                    px[u, v] = (230, 240, 250) if lev < 20 else (170, 200, 230)
    dr = ImageDraw.Draw(img, "RGBA")
    font = ImageFont.truetype("C:/Windows/Fonts/meiryo.ttc", 22)
    small = ImageFont.truetype("C:/Windows/Fonts/meiryo.ttc", 16)
    # km grid
    for k in range(-1, 5):
        u0, v0 = to_px(k * 1000, Y0); dr.line([(0, v0), (PX[0], v0)], fill=(255, 255, 255, 50))
        dr.text((4, v0 + 2), "%+d km" % k, font=small, fill=(255, 255, 255, 160))
    for k in range(-1, 4):
        u0, v0 = to_px(X1, k * 1000); dr.line([(u0, 0), (u0, PX[1])], fill=(255, 255, 255, 50))
        dr.text((u0 + 3, 4), "%+d km" % k, font=small, fill=(255, 255, 255, 160))
    # TSS
    d, right, L = tss_frame()
    def lp(along, off):
        return to_px(TSS_A[0] + d[0] * along + right[0] * off, TSS_A[1] + d[1] * along + right[1] * off)
    outer = [lp(0, TSS_SEP + TSS_HALF), lp(L, TSS_SEP + TSS_HALF), lp(L, -TSS_SEP - TSS_HALF), lp(0, -TSS_SEP - TSS_HALF)]
    dr.polygon(outer, outline=(220, 60, 200, 255))
    dr.polygon([lp(0, TSS_SEP), lp(L, TSS_SEP), lp(L, -TSS_SEP), lp(0, -TSS_SEP)], fill=(220, 60, 200, 110))
    for along in (L * 0.3, L * 0.7):
        for side, sgn in ((1, 1), (-1, -1)):
            o = side * (TSS_SEP + TSS_HALF / 2)
            a0 = along - sgn * 90; a1 = along + sgn * 90
            dr.line([lp(a0, o), lp(a1, o)], fill=(220, 60, 200, 230), width=4)
            tip = lp(a1, o); bk = lp(a1 - sgn * 35, o + 25); bk2 = lp(a1 - sgn * 35, o - 25)
            dr.polygon([tip, bk, bk2], fill=(220, 60, 200, 230))
    lu, lv = lp(L * 0.45, -TSS_SEP - TSS_HALF - 40)
    dr.text((lu - 90, lv), "通航分離帯", font=small, fill=(250, 200, 250))
    # forbidden zone
    a = to_px(FORBID[1], FORBID[2]); b = to_px(FORBID[0], FORBID[3])
    w, h = int(b[0] - a[0]), int(b[1] - a[1])
    hatch = Image.new("RGBA", (w, h), (230, 40, 40, 60)); hd = ImageDraw.Draw(hatch)
    for k in range(0, w + h, 14):
        hd.line([(k, 0), (0, k)], fill=(230, 40, 40, 140), width=2)
    img.paste(hatch, (int(a[0]), int(a[1])), hatch)
    dr.rectangle([a, b], outline=(230, 40, 40, 255), width=3)
    dr.text((a[0] + 6, a[1] + 6), "進入禁止（工事区域）", font=small, fill=(255, 220, 220))
    # shoals
    for (cx, cy), rad, mn, name in SHOALS:
        u, v = to_px(cx, cy)
        dr.text((u - 30, v - 12), "%s %dm" % (name, mn), font=small, fill=(40, 60, 90))
    # land features
    for r in QUAYS + [BREAKWATER]:
        a = to_px(r[1], r[2]); b = to_px(r[0], r[3]); dr.rectangle([a, b], fill=(110, 110, 110))
    for x, y in LIGHTS:
        u, v = to_px(x, y); dr.polygon([(u, v - 9), (u - 7, v + 7), (u + 7, v + 7)], fill=(250, 230, 60), outline=(60, 60, 60))
    for (x, y), c in BUOYS:
        u, v = to_px(x, y); col = (40, 200, 80) if c == "G" else (230, 50, 50)
        dr.ellipse([u - 5, v - 5, u + 5, v + 5], fill=col, outline=(20, 20, 20))
    for k, (x, y) in enumerate(GATES):
        u, v = to_px(x, y); dr.text((u + 10, v - 10), "ゲート%d" % (k + 1), font=small, fill=(255, 255, 255))
    u, v = to_px(*START); dr.text((u + 12, v - 26), "出発港", font=font, fill=(40, 30, 10))
    u, v = to_px(*BERTH); dr.text((u - 40, v + 14), "北東ターミナル", font=font, fill=(40, 30, 10))
    # legend
    dr.rectangle([PX[0] - 250, PX[1] - 175, PX[0] - 10, PX[1] - 10], fill=(10, 20, 35, 190))
    for k, (lo, hi, c) in enumerate(cols[1:]):
        dr.rectangle([PX[0] - 240, PX[1] - 165 + k * 30, PX[0] - 210, PX[1] - 145 + k * 30], fill=c)
        lab = "%d〜%d m" % (lo, hi) if hi < 1e8 else "%d m 以上" % lo
        dr.text((PX[0] - 200, PX[1] - 167 + k * 30), lab, font=small, fill=(230, 240, 250))
    img.save(os.path.join(DATA, "Chart.png"))
    # preview with suggested routes (not imported)
    pv = img.copy(); pd = ImageDraw.Draw(pv)
    for key, colr in (("harbor", (255, 230, 0)), ("free", (0, 255, 160))):
        pd.line([to_px(*p) for p in routes[key]], fill=colr, width=3)
    pv.save(os.path.join(HERE, "..", "Previews", "chart_routes.png"))


def main():
    g = grid()
    routes = suggest(g)
    json.dump({"nx": NX, "ny": NY, "cell_m": CELL, "x0_m": X0, "y0_m": Y0, "depth": [round(float(v), 1) for v in g.flatten()]},
              open(os.path.join(DATA, "DepthGrid.json"), "w"))
    json.dump({k: [[round(p[0], 1), round(p[1], 1)] for p in v] for k, v in routes.items()},
              open(os.path.join(DATA, "Routes.json"), "w"), indent=1)
    draw(g, routes)
    for k, v in routes.items():
        print(k, len(v), [(round(p[0]), round(p[1])) for p in v])
    for p in GATES + [START, BERTH]:
        print("depth at", p, round(depth(*p), 1), "tss", tss_info(*p))


if __name__ == "__main__":
    main()

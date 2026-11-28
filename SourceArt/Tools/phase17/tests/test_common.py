#!/usr/bin/env python3
"""Common utilities for WAVE CREST Phase 17 E2E test suite.

Zero third-party dependencies (Python 3.12 standard library only).
"""

from __future__ import annotations

import builtins
import csv
import dataclasses
import heapq
import math
import os
import re
import runpy
import subprocess
import sys
import tempfile
import types
from pathlib import Path
from typing import Any, Callable, Dict, Iterable, List, Optional, Sequence, Tuple


TESTS_DIR = Path(__file__).resolve().parent
REPO_ROOT = TESTS_DIR.parents[3]
SOURCE_DIR = REPO_ROOT / "Source" / "MyProject"
WORLD_DATA_DIR = REPO_ROOT / "Content" / "CruiseShip" / "World" / "Data"
CPP_TESTS_DIR = TESTS_DIR / "cpp"
PROMPTS_DIR = REPO_ROOT / "Prompts"
TOOLS_DIR = REPO_ROOT / "SourceArt" / "Tools"
CONFIG_DIR = REPO_ROOT / "Config"

EARTH_KM = 6371.0
KM_PER_NM = 1.852
SKIP_PASSES = frozenset({"northwest", "northeast", "bering", "corinth", "kiel"})


@dataclasses.dataclass
class TestCaseResult:
    test_id: str
    tier: int
    feature: str
    passed: bool
    detail: str = ""


# ---------------------------------------------------------------------------
# C++20 compile & run helper
# ---------------------------------------------------------------------------

def compile_and_run_cpp(
    cpp_file: Path,
    include_dirs: Optional[Sequence[Path]] = None,
    args: Optional[Sequence[str]] = None,
    stdin_text: Optional[str] = None,
    timeout: int = 30,
) -> Tuple[bool, str, str, int]:
    """Compile a C++20 test file into a temp dir with -Wall -Wextra -Werror and run it."""
    if not cpp_file.is_file():
        return False, "", f"C++ test source missing: {cpp_file}", 1

    inc_dirs = list(include_dirs) if include_dirs is not None else [SOURCE_DIR]
    with tempfile.TemporaryDirectory(prefix="p17_cpp_") as tmpdir:
        bin_path = Path(tmpdir) / cpp_file.stem
        cmd = [
            "g++",
            "-std=c++20",
            "-Wall",
            "-Wextra",
            "-Werror",
            str(cpp_file),
            "-o",
            str(bin_path),
        ]
        for inc in inc_dirs:
            cmd.extend(["-I", str(inc)])

        try:
            comp = subprocess.run(
                cmd,
                capture_output=True,
                text=True,
                timeout=timeout,
            )
        except FileNotFoundError:
            return False, "", "g++ compiler not found in PATH", 127
        except subprocess.TimeoutExpired:
            return False, "", f"g++ compile timed out after {timeout}s", 124

        if comp.returncode != 0:
            err_msg = (comp.stderr or comp.stdout).strip()
            return False, "", f"g++ compile failed (rc={comp.returncode}): {err_msg}", comp.returncode

        run_cmd = [str(bin_path)]
        if args:
            run_cmd.extend(list(args))

        try:
            proc = subprocess.run(
                run_cmd,
                input=stdin_text,
                capture_output=True,
                text=True,
                timeout=timeout,
            )
        except subprocess.TimeoutExpired:
            return False, "", f"C++ binary timed out after {timeout}s", 124

        return proc.returncode == 0, proc.stdout, proc.stderr, proc.returncode


def parse_cpp_case_output(stdout: str) -> Dict[str, Tuple[bool, str]]:
    """Parse 'PASS <case_id> [detail]' / 'FAIL <case_id>: <reason>' lines."""
    parsed: Dict[str, Tuple[bool, str]] = {}
    for raw_line in stdout.splitlines():
        line = raw_line.strip()
        if line.startswith("PASS "):
            rest = line[5:].strip()
            parts = rest.split(":", 1)
            cid = parts[0].strip()
            detail = parts[1].strip() if len(parts) > 1 else "ok"
            parsed[cid] = (True, detail)
        elif line.startswith("FAIL "):
            rest = line[5:].strip()
            parts = rest.split(":", 1)
            cid = parts[0].strip()
            detail = parts[1].strip() if len(parts) > 1 else "failed"
            parsed[cid] = (False, detail)
    return parsed


# ---------------------------------------------------------------------------
# Encoding (UTF-8 BOM / CRLF) and static file inspection helpers
# ---------------------------------------------------------------------------

def has_utf8_bom(raw: bytes) -> bool:
    return raw.startswith(b"\xef\xbb\xbf")


def contains_non_ascii(text: str) -> bool:
    return any(ord(ch) > 127 for ch in text)


def has_bare_lf(raw: bytes) -> bool:
    """Return True if any LF byte is not immediately preceded by CR."""
    for idx, b in enumerate(raw):
        if b == 0x0A:
            if idx == 0 or raw[idx - 1] != 0x0D:
                return True
    return False


def validate_cpp_encoding(path: Path) -> Tuple[bool, str]:
    """Validate UTF-8 decodability, CRLF line endings, and BOM when non-ASCII is present."""
    if not path.is_file():
        return False, f"missing file: {path}"
    raw = path.read_bytes()
    try:
        text = raw.decode("utf-8-sig")
    except UnicodeDecodeError as exc:
        return False, f"invalid UTF-8: {exc}"

    issues: List[str] = []
    if contains_non_ascii(text) and not has_utf8_bom(raw):
        issues.append("non-ASCII content without UTF-8 BOM")
    if has_bare_lf(raw):
        issues.append("contains bare LF (expected CRLF)")
    if issues:
        return False, "; ".join(issues)
    return True, "ok"


def list_myproject_cpp_files() -> List[Path]:
    if not SOURCE_DIR.is_dir():
        return []
    files = [
        p for p in sorted(SOURCE_DIR.iterdir())
        if p.is_file() and p.suffix.lower() in {".h", ".cpp"}
    ]
    return files


def read_text_safe(path: Path) -> Tuple[bool, str]:
    if not path.is_file():
        return False, ""
    try:
        return True, path.read_text(encoding="utf-8-sig")
    except Exception:
        return False, ""


def strip_cpp_comments(code: str) -> str:
    """Remove // and /* */ comments while preserving string literals roughly."""
    code = re.sub(r"/\*.*?\*/", "", code, flags=re.DOTALL)
    code = re.sub(r"//[^\r\n]*", "", code)
    return code


def file_has_patterns(
    path: Path,
    patterns: Sequence[str],
    *,
    regex: bool = False,
    strip_comments: bool = False,
) -> Tuple[bool, str]:
    exists, text = read_text_safe(path)
    if not exists:
        return False, f"file missing: {path.relative_to(REPO_ROOT)}"
    body = strip_cpp_comments(text) if strip_comments else text
    missing: List[str] = []
    for pat in patterns:
        if regex:
            if not re.search(pat, body, flags=re.MULTILINE):
                missing.append(pat)
        else:
            if pat not in body:
                missing.append(pat)
    if missing:
        return False, f"{path.name} missing required pattern(s): {missing}"
    return True, f"{path.name} matched all {len(patterns)} pattern(s)"


# ---------------------------------------------------------------------------
# Spherical math & real CSV sea-lane graph (matching VoyageSubsystem.cpp)
# ---------------------------------------------------------------------------

def great_circle_km(lon1: float, lat1: float, lon2: float, lat2: float) -> float:
    rlat1 = math.radians(lat1)
    rlat2 = math.radians(lat2)
    dlat = rlat2 - rlat1
    dlon = math.radians(lon2 - lon1)
    a = (
        math.sin(dlat * 0.5) ** 2
        + math.cos(rlat1) * math.cos(rlat2) * (math.sin(dlon * 0.5) ** 2)
    )
    a = min(1.0, max(0.0, a))
    return 2.0 * EARTH_KM * math.asin(math.sqrt(a))


def initial_bearing_deg(lon1: float, lat1: float, lon2: float, lat2: float) -> float:
    rlat1 = math.radians(lat1)
    rlat2 = math.radians(lat2)
    dlon = math.radians(lon2 - lon1)
    y = math.sin(dlon) * math.cos(rlat2)
    x = math.cos(rlat1) * math.sin(rlat2) - math.sin(rlat1) * math.cos(rlat2) * math.cos(dlon)
    return (math.degrees(math.atan2(y, x)) + 360.0) % 360.0


def destination_lon_lat(
    lon: float, lat: float, bearing_deg: float, km: float
) -> Tuple[float, float]:
    d = km / EARTH_KM
    brng = math.radians(bearing_deg)
    rlat1 = math.radians(lat)
    rlon1 = math.radians(lon)
    rlat2 = math.asin(
        max(
            -1.0,
            min(
                1.0,
                math.sin(rlat1) * math.cos(d)
                + math.cos(rlat1) * math.sin(d) * math.cos(brng),
            ),
        )
    )
    rlon2 = rlon1 + math.atan2(
        math.sin(brng) * math.sin(d) * math.cos(rlat1),
        math.cos(d) - math.sin(rlat1) * math.sin(rlat2),
    )
    out_lon = ((math.degrees(rlon2) + 540.0) % 360.0) - 180.0
    out_lat = math.degrees(rlat2)
    return out_lon, out_lat


@dataclasses.dataclass(frozen=True)
class PortRecord:
    port_id: int
    name: str
    lon: float
    lat: float
    rank: int
    node: int
    snap_km: float


@dataclasses.dataclass(frozen=True)
class SeaEdgeRecord:
    edge_id: int
    a: int
    b: int
    km: float
    passage: str
    points: Tuple[Tuple[float, float], ...]


@dataclasses.dataclass
class PlannedRoute:
    from_port: int
    to_port: int
    points: List[Tuple[float, float]]
    cum_km: List[float]
    total_km: float
    passages: List[str]
    edge_ids: List[int]


class WorldGraph:
    """In-memory loader and A* router matching UVoyageSubsystem."""

    def __init__(self, data_dir: Path = WORLD_DATA_DIR) -> None:
        self.data_dir = data_dir
        self.ports: List[PortRecord] = []
        self.nodes: List[Tuple[float, float]] = []
        self.edges: List[SeaEdgeRecord] = []
        self.adj: List[List[Tuple[int, int]]] = []
        self._load()

    def _load(self) -> None:
        nodes_csv = self.data_dir / "sea_nodes.csv"
        edges_csv = self.data_dir / "sea_edges.csv"
        ports_csv = self.data_dir / "ports.csv"

        with nodes_csv.open("r", encoding="utf-8-sig", newline="") as f:
            reader = csv.reader(f)
            next(reader, None)
            for row in reader:
                if len(row) < 3:
                    continue
                self.nodes.append((float(row[1]), float(row[2])))

        self.adj = [[] for _ in range(len(self.nodes))]

        with edges_csv.open("r", encoding="utf-8-sig", newline="") as f:
            reader = csv.reader(f)
            next(reader, None)
            for eid, row in enumerate(reader):
                if len(row) < 5:
                    continue
                a = int(row[0])
                b = int(row[1])
                km = float(row[2])
                passage = row[3].strip()
                pts: List[Tuple[float, float]] = []
                for token in row[4].split("|"):
                    token = token.strip()
                    if not token:
                        continue
                    xy = token.split()
                    if len(xy) >= 2:
                        pts.append((float(xy[0]), float(xy[1])))
                edge = SeaEdgeRecord(eid, a, b, km, passage, tuple(pts))
                self.edges.append(edge)
                if passage not in SKIP_PASSES:
                    self.adj[a].append((eid, b))
                    self.adj[b].append((eid, a))

        with ports_csv.open("r", encoding="utf-8-sig", newline="") as f:
            reader = csv.reader(f)
            next(reader, None)
            for idx, row in enumerate(reader):
                if len(row) < 7:
                    continue
                self.ports.append(
                    PortRecord(
                        port_id=idx,
                        name=row[1].strip(),
                        lon=float(row[2]),
                        lat=float(row[3]),
                        rank=int(row[4]),
                        node=int(row[5]),
                        snap_km=float(row[6]),
                    )
                )

    def plan_route(self, from_port: int, to_port: int) -> Optional[PlannedRoute]:
        if (
            from_port < 0
            or to_port < 0
            or from_port >= len(self.ports)
            or to_port >= len(self.ports)
            or from_port == to_port
        ):
            return None

        pa = self.ports[from_port]
        pb = self.ports[to_port]
        start_n = pa.node
        goal_n = pb.node
        tlon, tlat = self.nodes[goal_n]

        n_count = len(self.nodes)
        inf = float("inf")
        g_cost = [inf] * n_count
        prev_node = [-1] * n_count
        prev_edge = [-1] * n_count
        g_cost[start_n] = 0.0

        def h(node_idx: int) -> float:
            nx, ny = self.nodes[node_idx]
            return great_circle_km(nx, ny, tlon, tlat)

        heap: List[Tuple[float, int]] = [(h(start_n), start_n)]
        found = False
        while heap:
            f_val, u = heapq.heappop(heap)
            if u == goal_n:
                found = True
                break
            if f_val - h(u) > g_cost[u] + 1e-6:
                continue
            gu = g_cost[u]
            for eid, v in self.adj[u]:
                cand = gu + self.edges[eid].km
                if cand < g_cost[v]:
                    g_cost[v] = cand
                    prev_node[v] = u
                    prev_edge[v] = eid
                    heapq.heappush(heap, (cand + h(v), v))

        if not found:
            return None

        edge_chain: List[Tuple[int, int]] = []
        cur = goal_n
        while cur != start_n:
            eid = prev_edge[cur]
            edge_chain.append((eid, cur))
            cur = prev_node[cur]
        edge_chain.reverse()

        points: List[Tuple[float, float]] = [(pa.lon, pa.lat)]
        passages: List[str] = []
        edge_ids: List[int] = []

        def push_pt(pt: Tuple[float, float]) -> None:
            if points:
                lx, ly = points[-1]
                if abs(lx - pt[0]) < 1e-6 and abs(ly - pt[1]) < 1e-6:
                    return
            points.append(pt)

        for eid, dst_node in edge_chain:
            edge = self.edges[eid]
            edge_ids.append(eid)
            if edge.passage and edge.passage not in passages:
                passages.append(edge.passage)
            pts = edge.points
            if edge.a == dst_node:
                pts = tuple(reversed(pts))
            for pt in pts:
                push_pt(pt)

        push_pt((pb.lon, pb.lat))

        cum_km: List[float] = [0.0]
        for i in range(1, len(points)):
            seg = great_circle_km(
                points[i - 1][0], points[i - 1][1], points[i][0], points[i][1]
            )
            cum_km.append(cum_km[-1] + seg)

        return PlannedRoute(
            from_port=from_port,
            to_port=to_port,
            points=points,
            cum_km=cum_km,
            total_km=cum_km[-1],
            passages=passages,
            edge_ids=edge_ids,
        )

    def plan_itinerary(
        self, port_indices: Sequence[int], max_ports: int = 7
    ) -> Optional[Tuple[List[PlannedRoute], float]]:
        if len(port_indices) < 2 or len(port_indices) > max_ports:
            return None
        legs: List[PlannedRoute] = []
        total_km = 0.0
        for i in range(len(port_indices) - 1):
            if port_indices[i] == port_indices[i + 1]:
                return None
            leg = self.plan_route(port_indices[i], port_indices[i + 1])
            if leg is None:
                return None
            legs.append(leg)
            total_km += leg.total_km
        return legs, total_km


_CACHED_WORLD_GRAPH: Optional[WorldGraph] = None


def load_world_graph() -> WorldGraph:
    global _CACHED_WORLD_GRAPH
    if _CACHED_WORLD_GRAPH is None:
        _CACHED_WORLD_GRAPH = WorldGraph(WORLD_DATA_DIR)
    return _CACHED_WORLD_GRAPH


# ---------------------------------------------------------------------------
# Isolated sys.modules Mock Harness for Blender (bpy / bmesh / mathutils)
# ---------------------------------------------------------------------------

class _MockVector:
    def __init__(self, seq: Any = (0.0, 0.0, 0.0), y: Optional[float] = None, z: Optional[float] = None) -> None:
        if y is not None:
            vals = [float(seq), float(y), float(z if z is not None else 0.0)]
        elif isinstance(seq, _MockVector):
            vals = [seq.x, seq.y, seq.z]
        else:
            lst = list(seq)
            while len(lst) < 3:
                lst.append(0.0)
            vals = [float(lst[0]), float(lst[1]), float(lst[2])]
        self.x, self.y, self.z = vals[0], vals[1], vals[2]

    def __iter__(self):
        yield self.x
        yield self.y
        yield self.z

    def __len__(self) -> int:
        return 3

    def __getitem__(self, idx: int) -> float:
        return (self.x, self.y, self.z)[idx]

    def __add__(self, other: Any) -> "_MockVector":
        o = _MockVector(other)
        return _MockVector((self.x + o.x, self.y + o.y, self.z + o.z))

    def __sub__(self, other: Any) -> "_MockVector":
        o = _MockVector(other)
        return _MockVector((self.x - o.x, self.y - o.y, self.z - o.z))

    def __mul__(self, scalar: float) -> "_MockVector":
        s = float(scalar)
        return _MockVector((self.x * s, self.y * s, self.z * s))

    __rmul__ = __mul__

    def __truediv__(self, scalar: float) -> "_MockVector":
        s = float(scalar)
        return _MockVector((self.x / s, self.y / s, self.z / s))

    def __neg__(self) -> "_MockVector":
        return _MockVector((-self.x, -self.y, -self.z))

    @property
    def length(self) -> float:
        return math.sqrt(self.x * self.x + self.y * self.y + self.z * self.z)

    def normalized(self) -> "_MockVector":
        l = self.length
        if l < 1e-12:
            return _MockVector((0.0, 0.0, 1.0))
        return _MockVector((self.x / l, self.y / l, self.z / l))

    def cross(self, other: Any) -> "_MockVector":
        o = _MockVector(other)
        return _MockVector((
            self.y * o.z - self.z * o.y,
            self.z * o.x - self.x * o.z,
            self.x * o.y - self.y * o.x,
        ))

    def dot(self, other: Any) -> float:
        o = _MockVector(other)
        return self.x * o.x + self.y * o.y + self.z * o.z

    def copy(self) -> "_MockVector":
        return _MockVector((self.x, self.y, self.z))


class _MockMatrix:
    def __init__(self, rows: Optional[Sequence[Sequence[float]]] = None) -> None:
        if rows is None:
            self.m = [
                [1.0, 0.0, 0.0, 0.0],
                [0.0, 1.0, 0.0, 0.0],
                [0.0, 0.0, 1.0, 0.0],
                [0.0, 0.0, 0.0, 1.0],
            ]
        else:
            self.m = [[float(v) for v in r] for r in rows]

    @staticmethod
    def Identity(size: int = 4) -> "_MockMatrix":
        rows = [[1.0 if i == j else 0.0 for j in range(size)] for i in range(size)]
        return _MockMatrix(rows)

    @staticmethod
    def Translation(vec: Any) -> "_MockMatrix":
        v = _MockVector(vec)
        return _MockMatrix([
            [1.0, 0.0, 0.0, v.x],
            [0.0, 1.0, 0.0, v.y],
            [0.0, 0.0, 1.0, v.z],
            [0.0, 0.0, 0.0, 1.0],
        ])

    @staticmethod
    def Diagonal(vec: Sequence[float]) -> "_MockMatrix":
        vals = [float(x) for x in vec]
        while len(vals) < 4:
            vals.append(1.0)
        return _MockMatrix([
            [vals[0], 0.0, 0.0, 0.0],
            [0.0, vals[1], 0.0, 0.0],
            [0.0, 0.0, vals[2], 0.0],
            [0.0, 0.0, 0.0, vals[3]],
        ])

    @staticmethod
    def Scale(factor: float, size: int = 4, axis: Optional[Sequence[float]] = None) -> "_MockMatrix":
        f = float(factor)
        if axis is None:
            return _MockMatrix.Diagonal([f, f, f, 1.0])
        ax = _MockVector(axis).normalized()
        s = f - 1.0
        return _MockMatrix([
            [1.0 + s * ax.x * ax.x, s * ax.x * ax.y, s * ax.x * ax.z, 0.0],
            [s * ax.y * ax.x, 1.0 + s * ax.y * ax.y, s * ax.y * ax.z, 0.0],
            [s * ax.z * ax.x, s * ax.z * ax.y, 1.0 + s * ax.z * ax.z, 0.0],
            [0.0, 0.0, 0.0, 1.0],
        ])

    @staticmethod
    def Rotation(angle: float, size: int = 4, axis: Any = "Z") -> "_MockMatrix":
        c = math.cos(angle)
        s = math.sin(angle)
        if isinstance(axis, str):
            ax = axis.upper()
            if ax == "X":
                r = [[1, 0, 0, 0], [0, c, -s, 0], [0, s, c, 0], [0, 0, 0, 1]]
            elif ax == "Y":
                r = [[c, 0, s, 0], [0, 1, 0, 0], [-s, 0, c, 0], [0, 0, 0, 1]]
            else:
                r = [[c, -s, 0, 0], [s, c, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]
            return _MockMatrix(r)
        v = _MockVector(axis).normalized()
        ic = 1.0 - c
        return _MockMatrix([
            [c + v.x * v.x * ic, v.x * v.y * ic - v.z * s, v.x * v.z * ic + v.y * s, 0.0],
            [v.y * v.x * ic + v.z * s, c + v.y * v.y * ic, v.y * v.z * ic - v.x * s, 0.0],
            [v.z * v.x * ic - v.y * s, v.z * v.y * ic + v.x * s, c + v.z * v.z * ic, 0.0],
            [0.0, 0.0, 0.0, 1.0],
        ])

    def __matmul__(self, other: Any) -> Any:
        if isinstance(other, _MockMatrix):
            out = [[0.0] * 4 for _ in range(4)]
            for i in range(4):
                for j in range(4):
                    out[i][j] = sum(self.m[i][k] * other.m[k][j] for k in range(4))
            return _MockMatrix(out)
        v = _MockVector(other)
        x = self.m[0][0] * v.x + self.m[0][1] * v.y + self.m[0][2] * v.z + self.m[0][3]
        y = self.m[1][0] * v.x + self.m[1][1] * v.y + self.m[1][2] * v.z + self.m[1][3]
        z = self.m[2][0] * v.x + self.m[2][1] * v.y + self.m[2][2] * v.z + self.m[2][3]
        return _MockVector((x, y, z))


def _redirect_windows_path(path: Any, tmp_root: Path) -> Any:
    if isinstance(path, (str, Path)):
        s = str(path).replace("\\", "/")
        if re.match(r"^[A-Za-z]:/", s):
            rel = s.split(":/", 1)[1].lstrip("/")
            return str(tmp_root / rel)
    return path


def run_blender_script_mock(
    script_path: Path, extra_argv: Optional[Sequence[str]] = None
) -> Dict[str, Any]:
    """Execute a Blender bmesh script inside an isolated sys.modules mock sandbox."""
    if not script_path.is_file():
        return {"ok": False, "error": f"script missing: {script_path}", "exports": []}

    with tempfile.TemporaryDirectory(prefix="p17_blender_mock_") as tmpdir:
        tmp_root = Path(tmpdir)

        class _BMVert:
            def __init__(self, co: Any) -> None:
                self.co = _MockVector(co)
                self.link_faces: List[Any] = []

        class _BMLoop:
            def __init__(self, vert: _BMVert) -> None:
                self.vert = vert
                self._uv: Dict[Any, Any] = {}

            def __getitem__(self, layer: Any) -> Any:
                if layer not in self._uv:
                    self._uv[layer] = types.SimpleNamespace(uv=(0.0, 0.0))
                return self._uv[layer]

        class _BMFace:
            def __init__(self, verts: Sequence[_BMVert]) -> None:
                self.verts = list(verts)
                self.loops = [_BMLoop(v) for v in self.verts]
                self.material_index = 0
                self.smooth = True
                if len(self.verts) >= 3:
                    a = self.verts[1].co - self.verts[0].co
                    b = self.verts[2].co - self.verts[0].co
                    self.normal = a.cross(b).normalized()
                else:
                    self.normal = _MockVector((0.0, 0.0, 1.0))
                for v in self.verts:
                    v.link_faces.append(self)

        class _BMVertSeq(list):
            def new(self, co: Any) -> _BMVert:
                v = _BMVert(co)
                self.append(v)
                return v

            def ensure_lookup_table(self) -> None:
                pass

        class _BMFaceSeq(list):
            def new(self, verts: Sequence[_BMVert]) -> _BMFace:
                f = _BMFace(verts)
                self.append(f)
                return f

            def ensure_lookup_table(self) -> None:
                pass

        class _UVLayers(dict):
            def new(self, name: str = "UVMap") -> str:
                self[name] = name
                return name

            def verify(self) -> str:
                return self.new("UVMap")

        class _BMesh:
            def __init__(self) -> None:
                self.verts = _BMVertSeq()
                self.faces = _BMFaceSeq()
                self.edges: List[Any] = []
                self.loops = types.SimpleNamespace(
                    layers=types.SimpleNamespace(uv=_UVLayers())
                )
                self.freed = False

            def to_mesh(self, mesh: Any) -> None:
                mesh._verts = [v.co.copy() for v in self.verts]
                mesh._face_count = len(self.faces)

            def free(self) -> None:
                self.freed = True

            def normal_update(self) -> None:
                pass

        def _create_cube(bm: _BMesh, size: float = 1.0, matrix: Optional[_MockMatrix] = None, **_kw: Any) -> Dict[str, Any]:
            m = matrix if matrix is not None else _MockMatrix.Identity()
            h = float(size) * 0.5
            corners = [
                (-h, -h, -h), (h, -h, -h), (h, h, -h), (-h, h, -h),
                (-h, -h, h), (h, -h, h), (h, h, h), (-h, h, h),
            ]
            vs = [bm.verts.new(m @ _MockVector(c)) for c in corners]
            quads = [
                (0, 1, 2, 3), (4, 5, 6, 7),
                (0, 1, 5, 4), (2, 3, 7, 6),
                (1, 2, 6, 5), (3, 0, 4, 7),
            ]
            fs = [bm.faces.new([vs[i] for i in q]) for q in quads]
            return {"verts": vs, "faces": fs}

        def _create_cone(
            bm: _BMesh,
            cap_ends: bool = True,
            cap_tris: bool = False,
            segments: int = 16,
            radius1: float = 1.0,
            radius2: float = 1.0,
            depth: float = 2.0,
            matrix: Optional[_MockMatrix] = None,
            **_kw: Any,
        ) -> Dict[str, Any]:
            m = matrix if matrix is not None else _MockMatrix.Identity()
            seg = max(3, int(segments))
            hz = float(depth) * 0.5
            r1 = float(radius1)
            r2 = float(radius2)
            bot = []
            top = []
            for i in range(seg):
                ang = 2.0 * math.pi * i / seg
                ca, sa = math.cos(ang), math.sin(ang)
                bot.append(bm.verts.new(m @ _MockVector((r1 * ca, r1 * sa, -hz))))
                top.append(bm.verts.new(m @ _MockVector((r2 * ca, r2 * sa, hz))))
            fs = []
            for i in range(seg):
                j = (i + 1) % seg
                fs.append(bm.faces.new([bot[i], bot[j], top[j], top[i]]))
            if cap_ends:
                fs.append(bm.faces.new(list(reversed(bot))))
                fs.append(bm.faces.new(top))
            return {"verts": bot + top, "faces": fs}

        def _create_uvsphere(
            bm: _BMesh,
            u_segments: int = 12,
            v_segments: int = 8,
            radius: float = 1.0,
            matrix: Optional[_MockMatrix] = None,
            **_kw: Any,
        ) -> Dict[str, Any]:
            m = matrix if matrix is not None else _MockMatrix.Identity()
            r = float(radius)
            pts = [
                (r, 0, 0), (-r, 0, 0), (0, r, 0), (0, -r, 0), (0, 0, r), (0, 0, -r)
            ]
            vs = [bm.verts.new(m @ _MockVector(p)) for p in pts]
            fs = [bm.faces.new(vs[:3]), bm.faces.new(vs[3:])]
            return {"verts": vs, "faces": fs}

        def _transform(bm: _BMesh, matrix: _MockMatrix, verts: Sequence[_BMVert], **_kw: Any) -> Dict[str, Any]:
            for v in verts:
                v.co = matrix @ v.co
            return {}

        bmesh_mod = types.ModuleType("bmesh")
        bmesh_mod.new = lambda: _BMesh()
        bmesh_mod.ops = types.SimpleNamespace(
            create_cube=_create_cube,
            create_cone=_create_cone,
            create_uvsphere=_create_uvsphere,
            create_icosphere=_create_uvsphere,
            recalc_face_normals=lambda bm, faces=None: {},
            remove_doubles=lambda bm, verts=None, dist=0.0001: {},
            transform=_transform,
            translate=lambda bm, vec=(0, 0, 0), verts=(): _transform(
                bm, _MockMatrix.Translation(vec), verts
            ),
            rotate=lambda bm, matrix=None, verts=(), cent=(0, 0, 0): {},
            scale=lambda bm, vec=(1, 1, 1), verts=(): _transform(
                bm, _MockMatrix.Diagonal([vec[0], vec[1], vec[2], 1.0]), verts
            ),
            bevel=lambda *a, **kw: {"verts": [], "edges": [], "faces": []},
            bisect_plane=lambda *a, **kw: {"geom": []},
            reverse_faces=lambda bm, faces=None: {},
            subdivide_edges=lambda bm, edges=None, cuts=1, **kw: {"geom": []},
        )

        mathutils_mod = types.ModuleType("mathutils")
        mathutils_mod.Vector = _MockVector
        mathutils_mod.Matrix = _MockMatrix
        mathutils_mod.Euler = lambda seq=(0, 0, 0), order="XYZ": _MockVector(seq)

        # Fake bpy data model
        class _MockMesh:
            def __init__(self, name: str) -> None:
                self.name = name
                self._verts: List[_MockVector] = []
                self._face_count = 0
                self.materials: List[Any] = []
                self.polygons: List[Any] = []

            def bbox(self) -> Optional[Tuple[float, float, float, float, float, float]]:
                if not self._verts:
                    return None
                xs = [v.x for v in self._verts]
                ys = [v.y for v in self._verts]
                zs = [v.z for v in self._verts]
                return (min(xs), max(xs), min(ys), max(ys), min(zs), max(zs))

        class _MockNodeInput:
            def __init__(self, default_value: Any = 0.0) -> None:
                self.default_value = default_value

        class _MockNode:
            def __init__(self, name: str) -> None:
                self.name = name
                self.inputs: Dict[str, _MockNodeInput] = {
                    "Base Color": _MockNodeInput((0.8, 0.8, 0.8, 1.0)),
                    "Metallic": _MockNodeInput(0.0),
                    "Roughness": _MockNodeInput(0.5),
                    "Specular IOR Level": _MockNodeInput(0.5),
                    "Emission Color": _MockNodeInput((0.0, 0.0, 0.0, 1.0)),
                    "Emission Strength": _MockNodeInput(0.0),
                    "Alpha": _MockNodeInput(1.0),
                    "Color": _MockNodeInput((0.5, 0.5, 0.5, 1.0)),
                    "Strength": _MockNodeInput(1.0),
                }
                self.outputs: Dict[str, Any] = {}

        class _MockNodeTree:
            def __init__(self) -> None:
                self.nodes: Dict[str, _MockNode] = {
                    "Principled BSDF": _MockNode("Principled BSDF"),
                    "Background": _MockNode("Background"),
                }
                self.links = types.SimpleNamespace(new=lambda a, b: None)

        class _MockMaterial:
            def __init__(self, name: str) -> None:
                self.name = name
                self.use_nodes = True
                self.node_tree = _MockNodeTree()

        class _MockModifiers:
            def __init__(self) -> None:
                self._mods: List[Any] = []

            def new(self, name: str, type: str) -> Any:
                m = types.SimpleNamespace(
                    name=name, type=type, width=0.02, segments=1, limit_method="ANGLE"
                )
                self._mods.append(m)
                return m

        class _MockObject:
            def __init__(self, name: str, data: Any = None, obj_type: str = "MESH") -> None:
                self.name = name
                self.data = data
                self.type = obj_type
                self.location = _MockVector((0.0, 0.0, 0.0))
                self.rotation_euler = _MockVector((0.0, 0.0, 0.0))
                self.scale = _MockVector((1.0, 1.0, 1.0))
                self.modifiers = _MockModifiers()
                self._selected = False
                self.hide_viewport = False
                self.hide_render = False

            def select_set(self, val: bool) -> None:
                self._selected = bool(val)

            def select_get(self) -> bool:
                return self._selected

        class _Collection(list):
            def __init__(self, factory: Callable[..., Any]) -> None:
                super().__init__()
                self._factory = factory
                self.removed: List[str] = []

            def new(self, *args: Any, **kwargs: Any) -> Any:
                item = self._factory(*args, **kwargs)
                self.append(item)
                return item

            def get(self, name: str, default: Any = None) -> Any:
                for it in self:
                    if getattr(it, "name", None) == name:
                        return it
                return default

            def __getitem__(self, key: Any) -> Any:
                if isinstance(key, str):
                    res = self.get(key)
                    if res is None:
                        raise KeyError(key)
                    return res
                return super().__getitem__(key)

            def remove(self, item: Any, do_unlink: bool = True) -> None:
                if item in self:
                    super().remove(item)
                    self.removed.append(getattr(item, "name", str(item)))

            def link(self, item: Any) -> None:
                if item not in self:
                    self.append(item)

            def unlink(self, item: Any) -> None:
                if item in self:
                    super().remove(item)

        objects_coll = _Collection(lambda name, data=None: _MockObject(name, data))
        meshes_coll = _Collection(lambda name: _MockMesh(name))
        materials_coll = _Collection(lambda name: _MockMaterial(name))
        lights_coll = _Collection(lambda name, type="SUN": types.SimpleNamespace(name=name, type=type, energy=1.0))
        cameras_coll = _Collection(lambda name: types.SimpleNamespace(name=name, lens=50.0, clip_end=10000.0))
        worlds_coll = _Collection(lambda name: types.SimpleNamespace(name=name, use_nodes=True, node_tree=_MockNodeTree()))

        # Pre-populate default Blender startup objects so we can verify deletion!
        default_names = ["Cube", "Light", "Camera"]
        for dname in default_names:
            objects_coll.append(_MockObject(dname, None, obj_type=dname.upper()))

        scene_objects = _Collection(lambda name, data=None: _MockObject(name, data))
        for obj in list(objects_coll):
            scene_objects.append(obj)

        view_layer_objects = types.SimpleNamespace(active=None)
        scene = types.SimpleNamespace(
            collection=types.SimpleNamespace(objects=scene_objects),
            render=types.SimpleNamespace(
                engine="CYCLES",
                resolution_x=1280,
                resolution_y=720,
                filepath="",
            ),
            cycles=types.SimpleNamespace(device="CPU", samples=32),
            camera=None,
            world=worlds_coll.new("World"),
        )

        exports: List[Dict[str, Any]] = []

        def _select_all(action: str = "DESELECT") -> set:
            act = action.upper()
            for o in objects_coll:
                if act == "DESELECT":
                    o.select_set(False)
                elif act == "SELECT":
                    o.select_set(True)
            return {"FINISHED"}

        def _delete(use_global: bool = False) -> set:
            for o in list(objects_coll):
                if o.select_get():
                    objects_coll.remove(o, do_unlink=True)
            return {"FINISHED"}

        def _read_factory_settings(use_empty: bool = False, **_kw: Any) -> set:
            if use_empty:
                for o in list(objects_coll):
                    objects_coll.remove(o, do_unlink=True)
                    scene_objects.unlink(o)
                view_layer_objects.active = None
            return {"FINISHED"}

        def _export_fbx(**kwargs: Any) -> set:
            selected = [o for o in objects_coll if o.select_get()]
            target = selected[0] if selected else view_layer_objects.active
            mesh = getattr(target, "data", None)
            bbox = mesh.bbox() if isinstance(mesh, _MockMesh) else None
            exports.append({
                "filepath": str(kwargs.get("filepath", "")),
                "kwargs": dict(kwargs),
                "object_name": getattr(target, "name", ""),
                "mesh_name": getattr(mesh, "name", ""),
                "bbox": bbox,
                "vert_count": len(mesh._verts) if isinstance(mesh, _MockMesh) else 0,
                "face_count": mesh._face_count if isinstance(mesh, _MockMesh) else 0,
                "material_names": [m.name for m in mesh.materials] if isinstance(mesh, _MockMesh) else [],
            })
            return {"FINISHED"}

        collections_coll = _Collection(
            lambda name: types.SimpleNamespace(
                name=name,
                objects=_Collection(lambda n, d=None: _MockObject(n, d)),
            )
        )

        bpy_mod = types.ModuleType("bpy")
        bpy_mod.data = types.SimpleNamespace(
            objects=objects_coll,
            meshes=meshes_coll,
            materials=materials_coll,
            lights=lights_coll,
            cameras=cameras_coll,
            worlds=worlds_coll,
            collections=collections_coll,
        )
        bpy_mod.context = types.SimpleNamespace(
            scene=scene,
            collection=scene.collection,
            view_layer=types.SimpleNamespace(objects=view_layer_objects),
        )
        bpy_mod.ops = types.SimpleNamespace(
            object=types.SimpleNamespace(
                select_all=_select_all,
                delete=_delete,
                shade_smooth=lambda: {"FINISHED"},
                modifier_apply=lambda **kw: {"FINISHED"},
                join=lambda: {"FINISHED"},
            ),
            export_scene=types.SimpleNamespace(fbx=_export_fbx),
            render=types.SimpleNamespace(render=lambda **kw: {"FINISHED"}),
            wm=types.SimpleNamespace(
                save_as_mainfile=lambda **kw: {"FINISHED"},
                read_factory_settings=_read_factory_settings,
            ),
        )

        saved_modules = {
            k: sys.modules.get(k) for k in ("bpy", "bmesh", "mathutils")
        }
        saved_argv = list(sys.argv)
        saved_makedirs = os.makedirs
        saved_open = builtins.open

        def _patched_makedirs(name: Any, mode: int = 0o777, exist_ok: bool = False) -> None:
            return saved_makedirs(_redirect_windows_path(name, tmp_root), mode=mode, exist_ok=exist_ok)

        def _patched_open(file: Any, *a: Any, **kw: Any) -> Any:
            return saved_open(_redirect_windows_path(file, tmp_root), *a, **kw)

        try:
            sys.modules["bpy"] = bpy_mod
            sys.modules["bmesh"] = bmesh_mod
            sys.modules["mathutils"] = mathutils_mod
            sys.argv = ["blender", "--python", str(script_path), "--"] + list(extra_argv or [])
            os.makedirs = _patched_makedirs  # type: ignore[assignment]
            builtins.open = _patched_open  # type: ignore[assignment]

            ns = runpy.run_path(str(script_path), run_name="__main__")
            # If script guarded main() behind a function without calling it, no-op since run_name="__main__".
            _ = ns

            remaining_defaults = [
                o.name for o in objects_coll if o.name in default_names
            ]
            return {
                "ok": True,
                "error": "",
                "deleted_default_objects": [
                    n for n in default_names if n in objects_coll.removed
                ],
                "remaining_default_objects": remaining_defaults,
                "exports": exports,
                "meshes": {
                    m.name: {
                        "bbox": m.bbox(),
                        "vert_count": len(m._verts),
                        "face_count": m._face_count,
                    }
                    for m in meshes_coll
                },
                "materials": [m.name for m in materials_coll],
            }
        except Exception as exc:
            return {
                "ok": False,
                "error": f"{type(exc).__name__}: {exc}",
                "deleted_default_objects": [],
                "remaining_default_objects": default_names,
                "exports": exports,
                "meshes": {},
                "materials": [],
            }
        finally:
            os.makedirs = saved_makedirs
            builtins.open = saved_open
            sys.argv = saved_argv
            for k, old_mod in saved_modules.items():
                if old_mod is None:
                    sys.modules.pop(k, None)
                else:
                    sys.modules[k] = old_mod


# ---------------------------------------------------------------------------
# Isolated sys.modules Mock Harness for UE 5.8 (unreal)
# ---------------------------------------------------------------------------

def run_ue_import_script_mock(script_path: Path) -> Dict[str, Any]:
    """Execute a UE 5.8 commandlet Python import script inside an isolated mock."""
    if not script_path.is_file():
        return {"ok": False, "error": f"script missing: {script_path}", "tasks": []}

    with tempfile.TemporaryDirectory(prefix="p17_ue_mock_") as tmpdir:
        tmp_root = Path(tmpdir)

        imported_tasks: List[Dict[str, Any]] = []
        saved_assets: List[str] = []
        loaded_assets: List[str] = []
        logs: List[str] = []

        class _PropBag:
            def __init__(self, **defaults: Any) -> None:
                for k, v in defaults.items():
                    setattr(self, k, v)

            def set_editor_property(self, name: str, value: Any) -> None:
                setattr(self, name, value)

            def get_editor_property(self, name: str) -> Any:
                return getattr(self, name, None)

        class _StaticMeshImportData(_PropBag):
            def __init__(self) -> None:
                super().__init__(
                    combine_meshes=False,
                    auto_generate_collision=True,
                    generate_lightmap_u_vs=True,
                    remove_degenerates=True,
                )

        class _FbxImportUI(_PropBag):
            def __init__(self) -> None:
                super().__init__(
                    import_mesh=True,
                    import_materials=True,
                    import_textures=False,
                    import_as_skeletal=False,
                    mesh_type_to_import="FBXIT_STATIC_MESH",
                    static_mesh_import_data=_StaticMeshImportData(),
                )

        class _AssetImportTask(_PropBag):
            def __init__(self) -> None:
                super().__init__(
                    filename="",
                    destination_path="",
                    destination_name="",
                    replace_existing=False,
                    automated=False,
                    save=False,
                    options=None,
                    imported_object_paths=[],
                )

        class _MockStaticMesh(_PropBag):
            def __init__(self, asset_path: str) -> None:
                super().__init__(
                    asset_path=asset_path,
                    static_materials=[],
                    nanite_settings=_PropBag(enabled=False),
                    body_setup=_PropBag(collision_trace_flag="CTF_USE_DEFAULT"),
                )

            def get_path_name(self) -> str:
                return self.asset_path

        class _AssetTools:
            def import_asset_tasks(self, tasks: Sequence[_AssetImportTask]) -> None:
                for t in tasks:
                    opts = t.options
                    sm_data = getattr(opts, "static_mesh_import_data", None)
                    dest_path = str(t.destination_path)
                    dest_name = str(t.destination_name)
                    full_path = f"{dest_path.rstrip('/')}/{dest_name}"
                    t.imported_object_paths = [full_path]
                    if bool(getattr(t, "save", False)):
                        saved_assets.append(full_path)
                    imported_tasks.append({
                        "filename": str(t.filename),
                        "destination_path": dest_path,
                        "destination_name": dest_name,
                        "replace_existing": bool(t.replace_existing),
                        "automated": bool(t.automated),
                        "combine_meshes": bool(getattr(sm_data, "combine_meshes", False)),
                        "import_as_skeletal": bool(getattr(opts, "import_as_skeletal", False)),
                        "mesh_type_to_import": getattr(opts, "mesh_type_to_import", None),
                    })

        class _EditorAssetLibrary:
            @staticmethod
            def save_loaded_asset(asset: Any, only_if_is_dirty: bool = False) -> bool:
                path = asset.get_path_name() if hasattr(asset, "get_path_name") else str(asset)
                saved_assets.append(path)
                return True

            @staticmethod
            def save_asset(asset_path: str, only_if_is_dirty: bool = False) -> bool:
                saved_assets.append(str(asset_path))
                return True

            @staticmethod
            def does_asset_exist(asset_path: str) -> bool:
                return True

            @staticmethod
            def make_directory(dir_path: str) -> bool:
                return True

            @staticmethod
            def load_asset(asset_path: str) -> _MockStaticMesh:
                loaded_assets.append(str(asset_path))
                return _MockStaticMesh(str(asset_path))

        unreal_mod = types.ModuleType("unreal")
        unreal_mod.AssetImportTask = _AssetImportTask
        unreal_mod.FbxImportUI = _FbxImportUI
        unreal_mod.FBXImportType = types.SimpleNamespace(
            FBXIT_STATIC_MESH="FBXIT_STATIC_MESH",
            FBXIT_SKELETAL_MESH="FBXIT_SKELETAL_MESH",
        )
        unreal_mod.CollisionTraceFlag = types.SimpleNamespace(
            CTF_USE_DEFAULT="CTF_USE_DEFAULT",
            CTF_USE_SIMPLE_AND_COMPLEX="CTF_USE_SIMPLE_AND_COMPLEX",
            CTF_USE_COMPLEX_AS_SIMPLE="CTF_USE_COMPLEX_AS_SIMPLE",
            CTF_USE_SIMPLE_AS_COMPLEX="CTF_USE_SIMPLE_AS_COMPLEX",
        )
        unreal_mod.AssetToolsHelpers = types.SimpleNamespace(
            get_asset_tools=lambda: _AssetTools()
        )
        unreal_mod.EditorAssetLibrary = _EditorAssetLibrary
        unreal_mod.load_asset = _EditorAssetLibrary.load_asset
        unreal_mod.log = lambda msg: logs.append(str(msg))
        unreal_mod.log_warning = lambda msg: logs.append(f"WARN: {msg}")
        unreal_mod.log_error = lambda msg: logs.append(f"ERR: {msg}")
        unreal_mod.Paths = types.SimpleNamespace(
            project_dir=lambda: str(tmp_root) + "/",
            project_saved_dir=lambda: str(tmp_root / "Saved") + "/",
        )

        saved_unreal = sys.modules.get("unreal")
        saved_makedirs = os.makedirs
        saved_open = builtins.open
        saved_exists = os.path.exists
        saved_isfile = os.path.isfile

        def _patched_makedirs(name: Any, mode: int = 0o777, exist_ok: bool = False) -> None:
            return saved_makedirs(_redirect_windows_path(name, tmp_root), mode=mode, exist_ok=exist_ok)

        def _patched_open(file: Any, *a: Any, **kw: Any) -> Any:
            target = _redirect_windows_path(file, tmp_root)
            if isinstance(target, str) and target.startswith(str(tmp_root)):
                saved_makedirs(os.path.dirname(target), exist_ok=True)
            return saved_open(target, *a, **kw)

        def _patched_exists(path: Any) -> bool:
            s = str(path).replace("\\", "/")
            if s.lower().endswith(".fbx"):
                return True
            return saved_exists(_redirect_windows_path(path, tmp_root))

        def _patched_isfile(path: Any) -> bool:
            s = str(path).replace("\\", "/")
            if s.lower().endswith(".fbx"):
                return True
            return saved_isfile(_redirect_windows_path(path, tmp_root))

        try:
            sys.modules["unreal"] = unreal_mod
            os.makedirs = _patched_makedirs  # type: ignore[assignment]
            builtins.open = _patched_open  # type: ignore[assignment]
            os.path.exists = _patched_exists  # type: ignore[assignment]
            os.path.isfile = _patched_isfile  # type: ignore[assignment]

            runpy.run_path(str(script_path), run_name="__main__")
            return {
                "ok": True,
                "error": "",
                "tasks": imported_tasks,
                "saved_assets": saved_assets,
                "loaded_assets": loaded_assets,
                "logs": logs,
            }
        except Exception as exc:
            return {
                "ok": False,
                "error": f"{type(exc).__name__}: {exc}",
                "tasks": imported_tasks,
                "saved_assets": saved_assets,
                "loaded_assets": loaded_assets,
                "logs": logs,
            }
        finally:
            os.makedirs = saved_makedirs
            builtins.open = saved_open
            os.path.exists = saved_exists
            os.path.isfile = saved_isfile
            if saved_unreal is None:
                sys.modules.pop("unreal", None)
            else:
                sys.modules["unreal"] = saved_unreal

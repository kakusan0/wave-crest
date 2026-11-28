"""Phase 18 (Stage 2 Harbour Variety) + Stage 3 (VFX) Linux verification suite."""
import ast
import csv
import subprocess
import sys
import tempfile
import types
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
SRC = ROOT / "Source" / "MyProject"
PORTS_CSV = ROOT / "Content" / "CruiseShip" / "World" / "Data" / "ports.csv"

CPP_TEST = r"""
#include <cassert>
#include <cmath>
#include <iostream>
#include "HarbourVarietyMath.h"

int main() {
    using namespace HarbourVarietyMath;

    // 1. All 5 styles have valid geometry, 20 m quay clearance, 0/180 berth heading, and consistent quay side
    for (int i = 0; i < static_cast<int>(EHarbourStyle::Count); ++i) {
        const auto S = static_cast<EHarbourStyle>(i);
        const auto L = GetHarbourLayout(S);
        assert(L.Style == S);
        assert(L.CodeName != nullptr && L.CodeName[0] != '\0');
        assert(L.BerthHeadingDeg == 0.0 || L.BerthHeadingDeg == 180.0);
        assert(std::fabs(std::fabs(L.QuayFaceYM - L.BerthM.Y) - 20.0) < 1e-6);
        assert(IsQuayOnDeclaredSide(L));
        assert(L.ArrivalStartM.X >= -1000.0 && L.ArrivalStartM.X <= 4000.0);
        assert(L.ArrivalStartM.Y >= -1500.0 && L.ArrivalStartM.Y <= 3000.0);
        assert(L.BerthM.X >= -1000.0 && L.BerthM.X <= 4000.0);
        assert(L.BerthM.Y >= -1500.0 && L.BerthM.Y <= 3000.0);

        FVec2 prev = L.ArrivalStartM;
        for (int g = 0; g < 3; ++g) {
            FVec2 gr, rd;
            ComputeGateBuoyPositions(prev, L.GatesM[g], L.GateHalfWidthM, gr, rd);
            const double span = std::hypot(rd.X - gr.X, rd.Y - gr.Y);
            assert(std::fabs(span - 2.0 * L.GateHalfWidthM) < 1e-4);
            const double dx = L.GatesM[g].X - prev.X;
            const double dy = L.GatesM[g].Y - prev.Y;
            const double dot = dx * (rd.X - gr.X) + dy * (rd.Y - gr.Y);
            assert(std::fabs(dot) < 1e-4);
            prev = L.GatesM[g];
        }
    }

    // 2. Classification rules & determinism
    assert(ClassifyPortStyle(0, 35.4, 139.6, 3) == EHarbourStyle::Metropolis); // Natural Earth scalerank <= 3 -> hub
    assert(ClassifyPortStyle(1, 60.4, 5.3, 5) == EHarbourStyle::Nordic);       // high latitude -> fjord
    assert(ClassifyPortStyle(2, -16.9, 145.7, 5) == EHarbourStyle::Tropical);  // low latitude -> tropical
    assert(ClassifyPortStyle(3, 35.1, 129.0, 5) == ClassifyPortStyle(3, 35.1, 129.0, 5)); // deterministic

    // 3. Check both port-side and starboard-side berthing exist across the 5 styles
    bool hasPort = false, hasStbd = false, hasRev = false;
    for (int i = 0; i < static_cast<int>(EHarbourStyle::Count); ++i) {
        const auto L = GetHarbourLayout(static_cast<EHarbourStyle>(i));
        if (L.QuaySideSign < 0) hasPort = true;
        if (L.QuaySideSign > 0) hasStbd = true;
        if (L.BerthHeadingDeg == 180.0) hasRev = true;
    }
    assert(hasPort && hasStbd && hasRev);

    std::cout << "CPP_UNIT_OK\n";
    return 0;
}
"""


def test_cpp_unit():
    with tempfile.TemporaryDirectory() as td:
        src_path = Path(td) / "test_harbour.cpp"
        bin_path = Path(td) / "test_harbour"
        src_path.write_text(CPP_TEST, encoding="utf-8")
        res = subprocess.run(
            ["g++", "-std=c++20", "-Wall", "-Wextra", "-Werror", f"-I{SRC}", str(src_path), "-o", str(bin_path)],
            capture_output=True, text=True, check=False,
        )
        assert res.returncode == 0, f"g++ failed:\n{res.stderr}"
        run = subprocess.run([str(bin_path)], capture_output=True, text=True, check=False)
        assert run.returncode == 0 and "CPP_UNIT_OK" in run.stdout, f"unit run failed:\n{run.stdout}\n{run.stderr}"


def test_real_ports_distribution():
    with tempfile.TemporaryDirectory() as td:
        prog = Path(td) / "dist.cpp"
        bin_path = Path(td) / "dist"
        prog.write_text(
            '#include <iostream>\n#include "HarbourVarietyMath.h"\n'
            'int main(){ int id, rk; double lat, lon; int cnt[5]={}; '
            'while(std::cin>>id>>lat>>lon>>rk){ cnt[static_cast<int>(HarbourVarietyMath::ClassifyPortStyle(id,lat,lon,rk))]++; } '
            'for(int i=0;i<5;i++) std::cout<<cnt[i]<<(i<4?" ":"\\n"); return 0; }\n',
            encoding="utf-8",
        )
        subprocess.run(["g++", "-std=c++20", f"-I{SRC}", str(prog), "-o", str(bin_path)], check=True)
        lines = []
        with PORTS_CSV.open("r", encoding="utf-8") as f:
            for row in csv.DictReader(f):
                lines.append(f"{row['id']} {row['lat']} {row['lon']} {row['rank']}\n")
        out = subprocess.run([str(bin_path)], input="".join(lines), capture_output=True, text=True, check=True).stdout.strip()
        counts = [int(x) for x in out.split()]
        assert len(counts) == 5 and all(c > 0 for c in counts), f"All 5 styles must appear in ports.csv: {counts}"
        print(f"  [ports.csv distribution] Metropolis={counts[0]} Tropical={counts[1]} Nordic={counts[2]} Mediterranean={counts[3]} Industrial={counts[4]}")


def test_bom_and_contracts():
    cpp_files = [
        "HarbourVarietyMath.h", "HarbourSceneryActor.h", "HarbourSceneryActor.cpp",
        "HarbourVarietyComponent.h", "HarbourVarietyComponent.cpp",
        "ShipVoyageComponent.h", "ShipVoyageComponent.cpp", "ShipKeyGuideComponent.cpp",
        "ShipWaveMotionComponent.h", "ShipWaveMotionComponent.cpp",
        "SeaStateDirector.h", "SeaStateDirector.cpp",
    ]
    for name in cpp_files:
        raw = (SRC / name).read_bytes()
        assert b"\r\n" in raw, f"{name} missing CRLF"
        txt = raw.decode("utf-8-sig")
        if any(ord(c) > 127 for c in txt):
            assert raw.startswith(b"\xef\xbb\xbf"), f"{name} has non-ASCII without UTF-8 BOM"

    scenery_h = (SRC / "HarbourSceneryActor.h").read_text(encoding="utf-8-sig")
    assert "public AActor" in scenery_h and "AStaticMeshActor" not in scenery_h.split("class MYPROJECT_API")[1].split("{")[0]
    variety_cpp = (SRC / "HarbourVarietyComponent.cpp").read_text(encoding="utf-8-sig")
    assert 'MeshName.Contains(TEXT("Seabed"))' in variety_cpp
    assert 'TEXT("Harbour.Style")' in variety_cpp
    voyage_cpp = (SRC / "ShipVoyageComponent.cpp").read_text(encoding="utf-8-sig")
    assert "ApplyPortStyle(V->Route.ToPort)" in voyage_cpp
    assert "Variety->SetAtSea(!bShow)" in voyage_cpp
    key_cpp = (SRC / "ShipKeyGuideComponent.cpp").read_text(encoding="utf-8-sig")
    assert "UHarbourVarietyComponent" in key_cpp
    wave_cpp = (SRC / "ShipWaveMotionComponent.cpp").read_text(encoding="utf-8-sig")
    assert "kBowSampleCount = 5" in wave_cpp and "bBowPrimed = true;" in wave_cpp
    sea_cpp = (SRC / "SeaStateDirector.cpp").read_text(encoding="utf-8-sig")
    assert "SunTwilightFade" in sea_cpp and "bFadeSunBelowHorizon" in sea_cpp


def test_python_scripts_mock():
    for rel in ("SourceArt/Tools/build_harbour_styles.py", "SourceArt/Tools/phase18/p18_import_harbours.py"):
        p = ROOT / rel
        ast.parse(p.read_text(encoding="utf-8"), filename=str(p))

    # Mock UE import script and verify 25 tasks with collision only on Quay
    imported_tasks = []
    saved_assets = []
    unreal_mod = types.ModuleType("unreal")

    class _ImportData:
        combine_meshes = False
        auto_generate_collision = False

    class _FbxImportUI:
        def __init__(self):
            self.static_mesh_import_data = _ImportData()

    class _Task:
        pass

    unreal_mod.AssetImportTask = _Task
    unreal_mod.FbxImportUI = _FbxImportUI
    unreal_mod.FBXImportType = types.SimpleNamespace(FBXIT_STATIC_MESH=1)
    unreal_mod.AssetToolsHelpers = types.SimpleNamespace(
        get_asset_tools=lambda: types.SimpleNamespace(import_asset_tasks=lambda t: imported_tasks.extend(t))
    )
    unreal_mod.EditorAssetLibrary = types.SimpleNamespace(
        save_asset=lambda path, only_if_is_dirty=False: saved_assets.append(path)
    )
    unreal_mod.log = lambda msg: None

    sys.modules["unreal"] = unreal_mod
    try:
        ns = {"__file__": str(ROOT / "SourceArt/Tools/phase18/p18_import_harbours.py"), "__name__": "__main__"}
        exec((ROOT / "SourceArt/Tools/phase18/p18_import_harbours.py").read_text(encoding="utf-8"), ns)
    finally:
        sys.modules.pop("unreal", None)

    assert len(imported_tasks) == 25, f"Expected 25 import tasks, got {len(imported_tasks)}"
    assert len(saved_assets) == 25
    quay_tasks = [t for t in imported_tasks if t.destination_name.endswith("_Quay")]
    other_tasks = [t for t in imported_tasks if not t.destination_name.endswith("_Quay")]
    assert len(quay_tasks) == 5 and all(t.options.static_mesh_import_data.auto_generate_collision for t in quay_tasks)
    assert len(other_tasks) == 20 and all(not t.options.static_mesh_import_data.auto_generate_collision for t in other_tasks)


def main():
    tests = [
        ("C++ HarbourVarietyMath unit tests (g++ -std=c++20 -Wall -Wextra -Werror)", test_cpp_unit),
        ("Real ports.csv 5-style distribution", test_real_ports_distribution),
        ("UTF-8 BOM / CRLF & C++ static contracts (Phase 18 + Stage 3)", test_bom_and_contracts),
        ("Blender & UE Python script syntax + mocked UE import", test_python_scripts_mock),
    ]
    for label, fn in tests:
        fn()
        print(f"[PASS] {label}")
    print(f"\nPhase 18 + Stage 3 verification: {len(tests)}/{len(tests)} PASS")


if __name__ == "__main__":
    main()

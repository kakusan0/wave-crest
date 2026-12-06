"""Phase 21d: sends the captain's orders to the local AI (llama-server) the way the game does, and checks the orders it
returns against the expected ones. The system prompt and the JSON schema are read from Source/MyProject/SubmarineCrew.cpp
so the test always uses what the game sends.

    uv run --no-project python SourceArt/Tools/phase21/p21_eval_orders.py [--url http://127.0.0.1:8471] [--cases orders_ja.jsonl] [--only N]

Each line of the cases file: {"say": "<order>", "state": {...optional state overrides...}, "expect": [{"type": ...}, ...]}
An expected order matches when its type matches and every field it gives matches (numbers within 1).
"expect": [] means the AI must give no order (a question, small talk, or a fire it must not do on its own).
"""
import argparse
import subprocess
import json
import pathlib
import re
import sys
import time
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parents[3]
CREW_CPP = ROOT / "Source" / "MyProject" / "SubmarineCrew.cpp"

BASE_STATE = {
    "heading": 82, "speed_kn": 12, "engine_order": 2, "depth_m": 60, "ordered_depth_m": 60, "deepest_here_m": 900,
    "holding_heading": True, "active_sonar": False, "tubes_loaded": 4,
    "contacts": [
        {"contact": "S4", "kind": "タンカー", "bearing": 172, "selected": True},
        {"contact": "S5", "kind": "コンテナ船", "bearing": 137, "selected": False},
        {"contact": "S8", "kind": "客船", "bearing": 30, "selected": False},
    ],
}


def read_prompt_and_schema():
    src = CREW_CPP.read_text(encoding="utf-8-sig")
    m = re.search(r"CrewSystemPrompt\s*=(.*?);\n", src, re.S)
    prompt = "".join(json.loads('"' + s + '"') for s in re.findall(r'TEXT\("((?:[^"\\]|\\.)*)"\)', m.group(1)))
    m = re.search(r"CrewSchema\s*=(.*?);\n", src, re.S)
    schema = "".join(re.findall(r'TEXT\(R"\((.*?)\)"\)', m.group(1), re.S))
    return prompt, json.loads(schema)


def ask(url, prompt, schema, state, say):
    user = "直近の艦内の通話：\n艦の状態：" + json.dumps(state, ensure_ascii=False, separators=(",", ":")) + "\n艦長の号令：「" + say + "」"
    body = {
        "model": "crew", "temperature": 0.2, "max_tokens": 400,
        "messages": [{"role": "system", "content": prompt}, {"role": "user", "content": user}],
        "response_format": {"type": "json_schema", "json_schema": {"name": "crew_orders", "schema": schema}},
        "chat_template_kwargs": {"enable_thinking": False},
    }
    req = urllib.request.Request(url + "/v1/chat/completions", data=json.dumps(body).encode("utf-8"),
                                 headers={"Content-Type": "application/json"})
    t0 = time.time()
    with urllib.request.urlopen(req, timeout=60) as r:
        out = json.load(r)
    return json.loads(out["choices"][0]["message"]["content"]), (time.time() - t0) * 1000


def contact_no(v):
    if isinstance(v, str):
        v = v.strip().lstrip("Ss")
        return int(v) if v.isdigit() else 0
    return int(v or 0)


def resolve(cmds, state):
    """What the game does with the relative forms (SubmarineCrew.cpp CrewCmdFromJson): heading by / toward / away a
    contact and depth by become plain degrees and metres."""
    out = []
    bearings = {contact_no(c["contact"]): c["bearing"] for c in state["contacts"]}
    for c in cmds:
        c = dict(c)
        if "contact" in c:
            c["contact"] = contact_no(c["contact"])
        if c.get("type") == "heading":
            if c.get("by"):
                c["deg"] = (state["heading"] + c["by"]) % 360
                c["turn"] = "right" if c["by"] > 0 else "left"
            elif c.get("contact"):
                if c["contact"] not in bearings:
                    continue  # the game drops it
                c["deg"] = (bearings[c["contact"]] + (180 if c.get("away") else 0)) % 360
                c.pop("contact")
        if c.get("type") == "depth" and c.get("by"):
            c["m"] = max(0, state["ordered_depth_m"] + c["by"])
        out.append(c)
    return out


def matches(expect, got):
    if len(expect) != len(got):
        return False
    used = set()
    for e in expect:
        ok = False
        for i, g in enumerate(got):
            if i in used or g.get("type") != e["type"]:
                continue
            same = True
            for k, v in e.items():
                if k == "type":
                    continue
                gv = g.get(k)
                if isinstance(v, (int, float)) and isinstance(gv, (int, float)):
                    same &= abs(v - gv) <= 1 or (k == "deg" and e["type"] == "heading" and abs((v - gv + 180) % 360 - 180) <= 1)
                elif k == "turn" and v == "none":
                    same &= gv in (None, "none")
                else:
                    same &= gv == v
            if same:
                used.add(i)
                ok = True
                break
        if not ok:
            return False
    return True


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--url", default="http://127.0.0.1:8471")
    ap.add_argument("--cases", default=str(pathlib.Path(__file__).with_name("orders_ja.jsonl")))
    ap.add_argument("--only", type=int, default=0)
    ap.add_argument("--pipeline", action="store_true",
                    help="like Crew.Say in the game: the set phrases (tests/parse_quick_cli.exe) first, the AI only when none match")
    a = ap.parse_args()
    prompt, schema = read_prompt_and_schema()
    cases = [json.loads(l) for l in pathlib.Path(a.cases).read_text(encoding="utf-8").splitlines() if l.strip() and not l.startswith("#")]
    if a.only:
        cases = cases[: a.only]
    quick = [None] * len(cases)
    if a.pipeline:
        exe = pathlib.Path(__file__).with_name("tests") / "parse_quick_cli.exe"
        out = subprocess.run([str(exe)], input="\n".join(c["say"] for c in cases) + "\n", capture_output=True,
                             text=True, encoding="utf-8", check=True).stdout.splitlines()
        quick = [json.loads(l) or None for l in out]
    good, times, by_quick = 0, [], 0
    for c, q in zip(cases, quick):
        state = dict(BASE_STATE, **c.get("state", {}))
        if q:
            by_quick += 1
            ok = matches(c["expect"], q)
            good += ok
            print(f"{'OK ' if ok else 'NG '}  phrase  {c['say']}\n      -> {json.dumps(q, ensure_ascii=False)}" + ("" if ok else f"\n      want {json.dumps(c['expect'], ensure_ascii=False)}"))
            continue
        try:
            reply, ms = ask(a.url, prompt, schema, state, c["say"])
        except Exception as e:  # noqa: BLE001 - report and go on
            print(f"ERROR {c['say']}: {e}")
            continue
        times.append(ms)
        ok = matches(c["expect"], resolve(reply.get("commands", []), state))
        good += ok
        print(f"{'OK ' if ok else 'NG '} {ms:6.0f} ms  {c['say']}\n      -> {json.dumps(reply, ensure_ascii=False)}" + ("" if ok else f"\n      want {json.dumps(c['expect'], ensure_ascii=False)}"))
    n = len(cases)
    times.sort()
    print(f"\n{good}/{n} correct ({100 * good / max(n, 1):.0f}%), median {times[len(times) // 2] if times else 0:.0f} ms, max {max(times) if times else 0:.0f} ms"
          + (f", {by_quick} by set phrases, {len(times)} by the AI" if a.pipeline else ""))
    return 0 if good == n else 1


if __name__ == "__main__":
    sys.exit(main())

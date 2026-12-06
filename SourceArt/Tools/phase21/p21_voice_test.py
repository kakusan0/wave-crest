"""Phase 21e: a round trip through the two voice servers without a microphone.

AivisSpeech Engine (http://127.0.0.1:10101, VOICEVOX-style API) reads the captain's orders aloud in each crew voice,
then whisper-server (http://127.0.0.1:8472, whisper.cpp, large-v3-turbo) hears the WAV and writes it down.
Prints how long each step took and whether the order came back right (after ParseQuick-style normalising, just text).

    uv run --no-project python SourceArt/Tools/phase21/p21_voice_test.py [--out Saved/Voice21e] [--voices N]
"""
import argparse
import json
import pathlib
import time
import urllib.parse
import urllib.request
import uuid

AIVIS = "http://127.0.0.1:10101"
WHISPER = "http://127.0.0.1:8472"

ORDERS = [
    "面舵、針路 090、深さ 150、強速",
    "取舵いっぱい",
    "ヨーソロー",
    "潜望鏡深度",
    "右に30度変針しろ",
    "S3に魚雷を撃て",
    "アクティブ・ソナー、ピンを打て",
    "後進いっぱい",
    "タンカーを追え",
    "状況を報告しろ",
]
CREW_LINES = ["面舵、針路 090 度", "深さ 80 m", "1 番管 前扉開放", "新しい探知 S4、方位 172、タンカー", "艦長、撃ちますか？"]


def post(url, data=None, headers=None):
    req = urllib.request.Request(url, data=data, headers=headers or {}, method="POST")
    with urllib.request.urlopen(req, timeout=120) as r:
        return r.read()


def synth(style_id, text, rate=16000):
    t0 = time.time()
    q = json.loads(post(f"{AIVIS}/audio_query?" + urllib.parse.urlencode({"speaker": style_id, "text": text})))
    q["outputSamplingRate"] = rate
    wav = post(f"{AIVIS}/synthesis?speaker={style_id}", json.dumps(q).encode(), {"Content-Type": "application/json"})
    return wav, (time.time() - t0) * 1000


def hear(wav):
    b = uuid.uuid4().hex
    body = (f"--{b}\r\nContent-Disposition: form-data; name=\"file\"; filename=\"a.wav\"\r\nContent-Type: audio/wav\r\n\r\n").encode() + wav
    body += (f"\r\n--{b}\r\nContent-Disposition: form-data; name=\"response_format\"\r\n\r\njson\r\n--{b}--\r\n").encode()
    t0 = time.time()
    out = json.loads(post(f"{WHISPER}/inference", body, {"Content-Type": f"multipart/form-data; boundary={b}"}))
    return out.get("text", "").strip(), (time.time() - t0) * 1000


def norm(s):
    for ch in " 、。，,.・「」!！?？":
        s = s.replace(ch, "")
    return s.upper()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="Saved/Voice21e")
    ap.add_argument("--voices", type=int, default=6)
    a = ap.parse_args()
    out = pathlib.Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    speakers = json.load(urllib.request.urlopen(f"{AIVIS}/speakers", timeout=30))
    voices = [(s["name"], s["styles"][0]["id"]) for s in speakers][: a.voices]
    print("voices:", ", ".join(f"{n}({i})" for n, i in voices))

    # 1) crew lines in each voice (44.1 kHz, kept for listening)
    tts = []
    for n, (name, sid) in enumerate(voices):
        for k, line in enumerate(CREW_LINES):
            wav, ms = synth(sid, line, 44100)
            tts.append(ms)
            (out / f"crew_{n}_{k}.wav").write_bytes(wav)
        print(f"TTS {name}: {len(CREW_LINES)} lines")
    tts.sort()
    print(f"TTS median {tts[len(tts) // 2]:.0f} ms, max {tts[-1]:.0f} ms (first includes loading the voice)")

    # 2) the captain's orders read by one voice, heard by whisper
    name, sid = voices[0]
    good, stt = 0, []
    for k, order in enumerate(ORDERS):
        wav, _ = synth(sid, order, 16000)
        (out / f"order_{k}.wav").write_bytes(wav)
        text, ms = hear(wav)
        stt.append(ms)
        ok = norm(text) == norm(order)
        good += ok
        print(f"{'OK' if ok else 'NG'} {ms:5.0f} ms  {order}  ->  {text}")
    stt.sort()
    print(f"STT exact {good}/{len(ORDERS)}, median {stt[len(stt) // 2]:.0f} ms, max {stt[-1]:.0f} ms (voice: {name})")


if __name__ == "__main__":
    main()

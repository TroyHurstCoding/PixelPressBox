#!/usr/bin/env python3
"""Preview the clock's phone page on a computer, without the clock.

    python3 tools/preview_page.py        then open http://localhost:8377

Serves the page out of src/webpage.h and fakes the clock's answers (settings from sdcard/config.json, kept in
memory only: nothing is written to disk)."""
import json
import os
import sys
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
STATE = {
    "cfg": open(os.path.join(ROOT, "sdcard", "config.json")).read(),
    "todo": [{"t": "Print the case", "d": False}, {"t": "Flash the clock", "d": True}],
    "wifi": ["Home", "Office"],
    "pin": "",
}


def page():
    src = open(os.path.join(ROOT, "src", "webpage.h")).read()
    a = src.index('R"HTML(') + 7
    return src[a:src.rindex(')HTML"')]


class H(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def out(self, body, kind="application/json", code=200):
        data = body.encode() if isinstance(body, str) else body
        self.send_response(code)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        u = urllib.parse.urlparse(self.path)
        q = {k: v[0] for k, v in urllib.parse.parse_qs(u.query, keep_blank_values=True).items()}
        p = u.path
        if p == "/":
            return self.out(page(), "text/html; charset=utf-8")
        if p == "/config":
            return self.out(STATE["cfg"])
        if p == "/status":
            return self.out(json.dumps({"line": "Busy light: auto (free now) | Next meeting: Standup at 9:30A",
                                        "ms": "Not signed in", "fw": "preview | Up to date (preview)"}))
        if p == "/frame":  # a sim frame of the clock, as the clock sends it (RGB565, little-endian)
            import glob, random, struct
            frames = sorted(glob.glob(os.path.join(ROOT, "test", "sim", "out", "0*.ppm"))) or [None]
            f = frames[int(__import__("time").time() / 4) % len(frames)]
            px = b"\0\0" * 2048
            if f:
                raw = open(f, "rb").read()
                data = raw[raw.index(b"255\n") + 4:]
                px = b"".join(struct.pack("<H", ((data[i] >> 3) << 11) | ((data[i + 1] >> 2) << 5) | (data[i + 2] >> 3))
                              for i in range(0, 64 * 32 * 3, 3))
            self.send_response(200)
            self.send_header("Content-Type", "application/octet-stream")
            self.send_header("X-Size", "64x32")
            self.send_header("X-Frame", os.path.basename(f or "x"))
            self.send_header("Content-Length", str(len(px)))
            self.end_headers()
            return self.wfile.write(px)
        if p == "/cards":
            return self.out(json.dumps({"pinned": STATE["pin"], "cards": [
                {"k": "clock", "l": "Clock"}, {"k": "nfl:1", "l": "LV @ KC (nfl)"}, {"k": "fire", "l": "Fireplace"}, {"k": "drive", "l": "Drive time"},
                {"k": "aquarium", "l": "Aquarium"}, {"k": "nixie", "l": "Nixie clock"}]}))
        if p == "/drive":  # a made-up route
            import time
            return self.out(json.dumps({"ok": True, "status": "", "label": "HOME", "to": "100 Main St, Burbank CA",
                                        "from": "", "minutes": 34, "typical": 26, "delay": 8, "miles": 14.0,
                                        "at": int(time.time()) - 240, "priority_from": 16, "priority_to": 19}))
        if p == "/sounds":
            return self.out(json.dumps(["td", "fg", "xp", "run", "score", "win", "chime", "focus", "startup"]))
        if p == "/motion":
            return self.out(json.dumps({"present": True, "cal": False, "mount": "panel", "orient": 0, "flat": False,
                                        "raw": [0.02, -0.97, 0.21], "g": [-0.02, 0.97, 0.21]}))
        if p == "/motion/cal":
            return self.out("Step %s saved (preview)" % q.get("s"), "text/plain")
        if p == "/pickem/games":  # a made-up week of games
            return self.out(json.dumps([
                {"lg": "nfl", "id": "401", "a": "MIA", "h": "BUF", "t": 1764525600, "s": "p", "ln": "BUF -6.5"},
                {"lg": "nfl", "id": "402", "a": "KC", "h": "DEN", "t": 1764537000, "s": "p"},
                {"lg": "nfl", "id": "403", "a": "LAR", "h": "SEA", "t": 1764450000, "s": "i"},
                {"lg": "nba", "id": "501", "a": "BOS", "h": "LAL", "t": 1764480000, "s": "p"}]))
        if p == "/stocks/list":
            return self.out(json.dumps([["AAPL", "Apple Inc."], ["AMZN", "Amazon.com"], ["GOOGL", "Alphabet"],
                                        ["MSFT", "Microsoft"], ["NVDA", "NVIDIA"], ["QQQ", "Invesco QQQ"],
                                        ["SPY", "SPDR S&P 500 ETF"], ["TSLA", "Tesla"]]))
        if p == "/wifi":
            return self.out(json.dumps({"current": STATE["wifi"][0] if STATE["wifi"] else "", "saved": STATE["wifi"]}))
        if p == "/wifi/del":
            STATE["wifi"] = [s for s in STATE["wifi"] if s != q.get("s")]
        elif p == "/jump":
            pass
        elif p == "/pin":
            STATE["pin"] = "clock" if q.get("k") == "__current__" else q.get("k", "")
        elif p == "/todo":
            return self.out(json.dumps(STATE["todo"]))
        elif p == "/todo/add":
            STATE["todo"].append({"t": q.get("t", "")[:80], "d": False})
        elif p == "/todo/done":
            STATE["todo"][int(q["i"])]["d"] ^= True
        elif p == "/todo/del":
            STATE["todo"].pop(int(q["i"]))
        elif p == "/todo/clear":
            STATE["todo"] = [t for t in STATE["todo"] if not t["d"]]
        self.out("ok", "text/plain")

    def do_POST(self):
        body = self.rfile.read(int(self.headers.get("Content-Length", 0))).decode()
        q = {k: v[0] for k, v in urllib.parse.parse_qs(body, keep_blank_values=True).items()}
        if self.path == "/save":
            try:
                json.loads(q.get("cfg", ""))
            except ValueError:
                return self.out("Not saved: that isn't valid JSON.", "text/plain", 400)
            # same rule as the clock (settings.cpp settingsLiveOnly): screens / night / clock apply at once
            old, new = json.loads(STATE["cfg"]), json.loads(q["cfg"])
            live = {"brightness", "night", "display", "twelve_hour", "clock", "card_dwell", "countdowns", "holidays",
                    "rotation", "focus", "cards"}
            changed = {k for k in set(old) | set(new) if old.get(k) != new.get(k)}
            snd = {k for k in set(old.get("sound", {})) | set(new.get("sound", {}))
                   if old.get("sound", {}).get(k) != new.get("sound", {}).get(k)}
            ok = all(k in live or (k == "sound" and snd <= {"volume", "quiet_at_night", "games"}) for k in changed)
            STATE["cfg"] = q["cfg"]
            return self.out("applied" if ok else "restart", "text/plain")
        if self.path == "/wifi/add":
            if not q.get("s"):
                return self.out("bad", "text/plain", 400)
            STATE["wifi"] = [q["s"]] + [s for s in STATE["wifi"] if s != q["s"]]
        self.out("ok", "text/plain")


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8377
    print("Phone page preview: http://localhost:%d" % port)
    ThreadingHTTPServer(("127.0.0.1", port), H).serve_forever()

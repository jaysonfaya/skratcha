#!/usr/bin/env python3
"""web_pack.py <params.json>  - the phone web app shows the plug-in's own screen: this packs the skin for it.
   plugin/skins (TUI.json + PNGs) + phone/index.src.html  ->  plugin/Content/Web/{index.html, icon.png, a.bin, b.bin, l0-l9.bin}
   a.bin = the DECK page (first), b.bin = the rest, l0-l9.bin = the turning labels of one look.  Format: uint32 length, JSON {"skin": ..., "files": {name: [offset, length]}}, data.
   Run it after every change of the skin or the page (tools/ui25.py, phone/index.src.html)."""
import base64, hashlib, io, json, os, struct, sys
from concurrent.futures import ThreadPoolExecutor
from PIL import Image
Image.MAX_IMAGE_PIXELS = None
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."); SK = os.path.join(ROOT, "plugin", "skins"); OUT = os.path.join(ROOT, "plugin", "Content", "Web")
P = json.load(open(sys.argv[1]))["params"]; name = [p["name"] for p in P]; idx = {}
for i, n in enumerate(name): idx.setdefault(n, i)
page = json.load(open(os.path.join(SK, "TUI.json"), encoding="utf-8"))["pageData"]
defs = {d["key"]: d["value"] for d in page["componentDefinitions"]["localComponentDefinitions"]}
par = lambda v: int(v.split()[1]) if isinstance(v, str) and v.startswith("Parameter ") and int(v.split()[1]) < len(P) else -1
rect = lambda s: [round(float(x), 2) for x in s.split()[:4]]


def prim(cd, r, m):
    t, d = cd["type"], cd.get("data", {}); h = lambda k: m.get(d.get(k, ""), -1)
    if t == "Image": return {"k": "i", "r": r, "f": d["image"]} if d.get("image") else None
    if t == "XYPad":
        x, y = h("xPositionHandle"), h("yPositionHandle")
        return {"k": "rec", "r": r, "p": idx["Platter"]} if x >= 0 and name[x] == "Touch X" else {"k": "xy", "r": r, "p": x, "q": y}
    if t == "Knob": return {"k": "k", "r": r, "f": d.get("filmStrip", ""), "n": max(1, int(d.get("numFrames", 1))), "p": h("handleName"), "o": {"Horizontal": "h", "AbsoluteRotaryKnob": "r"}.get(d.get("dragOrientation"), "v")}
    if t == "Button": return {"k": "b", "r": r, "f": d.get("offImage", ""), "g": d.get("onImage", ""), "id": int(d.get("buttonId", 0)), "n": max(1, int(d.get("numButtonsInGroup", 1))), "p": h("handleName")}
    if t == "Label":
        s = d["textStyle"]; j = s.get("justification", ""); c = s["colour"]
        return {"k": "t", "r": r, "p": h("handleName"), "nm": int(d.get("type") == "Name"), "h": s["font"]["height"], "c": "#" + c[2:8] + c[:2], "a": 0 if "left" in j else 2 if "right" in j else 1, "v": 0 if "top" in j else 2 if "bottom" in j else 1}
    return None


tabs = []
for t in page["tabs"]:
    nodes = []
    for c in defs[t["componentName"]]["componentsData"]:
        b, cd = c["bounds"], c["componentData"]; r = rect(b["bounds"]); n = {"r": r, "y": cd["type"], "c": [], "s": []}
        for h in b.get("additionalInvalidatingHandles") or []:
            q = h.split("/")
            if len(q) == 4 and q[0] == "IndexedEnabling": n["c"].append([par(q[3]), int(q[1]), max(1, int(q[2]))])
        m = {k["key"]: par(k["value"]) for k in (c.get("handle remapping") or {}).get("map", [])}
        d = defs.get(cd["type"])
        if d is None: subs = [(cd, r)]
        else:
            if d.get("ignoreMousePresses"): n["m"] = 1
            subs = []
            for s in d["componentsData"]:
                if s["bounds"].get("whenVisible") == "WhenFocussed": continue
                q = rect(s["bounds"]["bounds"]); subs.append((s["componentData"], [q[0] + r[0], q[1] + r[1], q[2], q[3]]))
        n["s"] = [x for x in (prim(a, q, m) for a, q in subs) if x]
        if not n["s"] or (b.get("showWhenDataModelInvalid") == "Hide" and any(x["k"] != "i" and x.get("p", -1) < 0 for x in n["s"])): continue
        nm = name[n["s"][0]["p"]] if len(n["s"]) == 1 and n["s"][0]["k"] == "k" and n["s"][0]["p"] >= 0 else ""
        if cd["type"].startswith("skLabel") and nm:                      # the turning record label: two strips of 48 positions
            if "Label2" in nm: continue
            f = n["s"][0]["f"]; n["l"] = [0 if nm.startswith("A ") else 1 if nm.startswith("B ") else 2, idx[nm], idx[nm.replace("Label ", "Label2 ")], f, f.replace("_f", "o_f")]
        nodes.append(n)
    tabs.append({"t": t["tabName"], "n": nodes})


def files(ts): return {f for t in ts for n in t["n"] for f in [s.get(k) for s in n["s"] for k in ("f", "g")] + (n["l"][3:] if "l" in n else []) if f}


def enc(f):
    im = Image.open(os.path.join(SK, f)); im = im.convert("RGBA" if im.mode in ("RGBA", "P", "LA") else "RGB")
    if im.mode == "RGBA" and im.getchannel("A").getextrema()[0] == 255: im = im.convert("RGB")
    best = None
    for kw in ({"quality": 80 if "sk_label" in f else 90, "alpha_quality": 90 if "sk_label" in f else 100}, {"lossless": True}):
        if kw.get("lossless") and im.size[0] * im.size[1] > 400000: continue
        b = io.BytesIO(); im.save(b, "WEBP", method=5, **kw)
        if best is None or len(b.getvalue()) < len(best) * (1.15 if kw.get("lossless") else 1): best = b.getvalue()
    return f, best


import re
lab = {f: int(re.match(r"sk_label(?:_small)?(\d)", f).group(1)) for f in files(tabs) if f.startswith("sk_label")}
first = files(tabs[:1]) - set(lab); rest = files(tabs) - first - set(lab)
with ThreadPoolExecutor(4) as ex: data = dict(ex.map(enc, sorted(first | rest | set(lab))))
data["font"] = open(os.path.join(ROOT, "tools", "fonts", "TitilliumWeb-Bold.ttf"), "rb").read()
used = {s["p"] for t in tabs for n in t["n"] for s in n["s"] if s["k"] == "k" or s.get("nm")}
skin = {"tabs": tabs, "names": {n: idx[n] for n in ("Language", "Platter", "Crossfader", "Cut Latch", "Load Pad 1", "Browser X", "Slot", "A Slot", "B Slot", "Deck", "Hold Latch", "Pad Hold", "Browser Pos")},
        "par": {str(i): [name[i], P[i]["label"], round(P[i]["default"], 5)] for i in sorted(used) if i >= 0}, "count": len(P)}


def pack(names, extra):
    o, fs, body = 0, {}, b""
    for f in names: fs[f] = [o, len(data[f])]; o += len(data[f]); body += data[f]
    j = json.dumps({"files": fs, **extra}, ensure_ascii=False, separators=(",", ":")).encode()
    return struct.pack("<I", len(j)) + j + body


os.makedirs(OUT, exist_ok=True); a = pack(["font"] + sorted(first), {"skin": skin}); b = pack(sorted(rest), {})
html = open(os.path.join(ROOT, "phone", "index.src.html"), encoding="utf-8").read()
html = html.replace("@@MP4@@", base64.b64encode(open(os.path.join(ROOT, "phone", "awake.mp4"), "rb").read()).decode()).replace("@@V@@", hashlib.sha1(a + b).hexdigest()[:10])
looks = [("l%d.bin" % i, pack(sorted(f for f in lab if lab[f] == i), {})) for i in range(10)]
for n, d in (*looks, ("a.bin", a), ("b.bin", b), ("index.html", html.encode()), ("icon.png", open(os.path.join(ROOT, "phone", "icon.png"), "rb").read())): open(os.path.join(OUT, n), "wb").write(d); print(n, len(d))

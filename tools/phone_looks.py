#!/usr/bin/env python3
"""The ten turntable looks for the phone web app (SKRATCHA Desktop): the same 3D renderer, materials and labels as the
plugin's skin, seen straight from above (the phone's record is round).
    phone_looks.py <params.json> <tmp skins> <tmp prev> <jf_logo.png> <fonts dir> <out dir> [look ...]
Writes look<i>.webp (platter + record, round, soft shadow), label<i>.webp (turns), wood<i>.webp (the plinth, tiles)."""
import math, os, sys
OUTD = sys.argv[6]; ONLY = [int(x) for x in sys.argv[7:]] or list(range(10)); sys.argv = sys.argv[:6]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ui25 as X
import ui2 as U
from ui2 import O3, M, PB, _np, Image, ImageDraw, ImageFilter, CX, CY, W, H
for m in (O3,):
    m.TILT = math.radians(3.0); m.COS, m.SIN = math.cos(m.TILT), math.sin(m.TILT); m.VIEW = _np.array([0.0, m.SIN, m.COS], _np.float32)
keep = lambda im, size=None: im
U.down = keep; M.down = keep; U._glow = lambda *a, **k: None; U.LABEL_FRAMES = 1
os.makedirs(OUTD, exist_ok=True)
S = U.SS; RP = U.R_PLATTER
for i in ONLY:
    D = X.DESIGNS[i]
    img, maps, hits, rgb = U.draw_deck(D["plinth"], D)
    strip, frames, rect = U.draw_label_frames(maps, hits, D)
    img = img.convert("RGBA"); img.save("/tmp/pl_full%d.png" % i)
    cx, cy = CX * S, O3.screen_v(O3.Y(CY) * S, U.Z_LP * S)          # the record's centre is the picture's centre
    r = (RP + (10 if D.get("neon") else 5)) * S; n = int(2 * r)
    sq = Image.new("RGBA", (n, n), (0, 0, 0, 0)); sq.paste(img, (int(round(n / 2 - cx)), int(round(n / 2 - cy))))
    # the deck's lamp stands over the rim at the lower left: the same piece of the rim from the lower right instead
    bx = (0, int(n * 0.60), int(n * 0.16), int(n * 0.86)); pc = sq.crop((n - bx[2], bx[1], n - bx[0], bx[3])).transpose(Image.FLIP_LEFT_RIGHT)
    fm = Image.new("L", (n, n), 0); ImageDraw.Draw(fm).polygon([(0, int(n * .64)), (int(n * .075), int(n * .64)), (int(n * .13), int(n * .83)), (0, int(n * .83))], fill=255)
    fm = fm.filter(ImageFilter.GaussianBlur(6)); pt = sq.copy(); pt.paste(pc, bx[:2]); sq = Image.composite(pt, sq, fm)
    m = Image.new("L", (n * 2, n * 2), 0); k = (RP + (9 if D.get("neon") else 0.5)) * S * 2
    ImageDraw.Draw(m).ellipse([n - k, n - k, n + k, n + k], fill=255)
    m = m.resize((n, n), Image.LANCZOS); sq.putalpha(m)
    sq.resize((1200, 1200), Image.LANCZOS).save(os.path.join(OUTD, "look%d.webp" % i), quality=88, method=6)
    lb = frames[0]; lx, ly = rect[0] * S, rect[1] * S; rl = (U.R_LAB + 1) * S; nl = int(2 * rl)
    la = Image.new("RGBA", (nl, nl), (0, 0, 0, 0)); la.paste(lb, (int(round(nl / 2 - (cx - lx))), int(round(nl / 2 - (cy - ly)))))
    la.resize((420, 420), Image.LANCZOS).save(os.path.join(OUTD, "label%d.webp" % i), quality=92, method=6)
    t = img.crop((632 * S, 420 * S, 688 * S, 620 * S)).convert("RGB")
    w = Image.new("RGB", (t.width * 2, t.height * 2)); a = t.transpose(Image.FLIP_LEFT_RIGHT)
    w.paste(t, (0, 0)); w.paste(a, (t.width, 0)); b = w.crop((0, 0, w.width, t.height)).transpose(Image.FLIP_TOP_BOTTOM); w.paste(b, (0, t.height))
    w.save(os.path.join(OUTD, "wood%d.webp" % i), quality=80, method=6)
    print(i, D["title"], "scale", 1200.0 / n, flush=True)

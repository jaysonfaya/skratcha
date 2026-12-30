#!/usr/bin/env python3
"""make_test_drive.py <folder> - a made-up drive for tools/take_test.cpp (/media/skrtest): songs with snippets, vocals, drums."""
import array, math, os, sys, wave
R = sys.argv[1] if len(sys.argv) > 1 else "/media/skrtest"


def wav(path, sec, freq, ch=1):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    a = array.array("h")
    for i in range(int(sec * 44100)):
        t = i / 44100                                     # an attack every two seconds
        v = int(12000 * math.sin(2 * math.pi * freq * t) * math.exp(-(t % 2) * 3)) if t % 2 < 1.9 else 0
        a.extend([v] * ch)
    with wave.open(path, "wb") as f:
        f.setnchannels(ch); f.setsampwidth(2); f.setframerate(44100); f.writeframes(a.tobytes())


wav(R + "/Songs/Big Song.wav", 150, 300, 2)
for i in range(1, 13): wav(R + "/Songs/Big Song Chop %d.wav" % i, 1.0, 200 + i * 10)
for i in range(1, 6): wav(R + "/Songs/Night Talk %02d.wav" % i, 2.0, 100 + i * 20)
wav(R + "/Songs/Zed.wav", 0.5, 500)
for i in range(1, 9): wav(R + "/Packs/Vocals/%s 0%d00.wav" % ("Female" if i % 2 else "Rapper", i), 0.3, 200 + i * 30)
wav(R + "/Packs/Drums/Kick 01.wav", 0.2, 60); wav(R + "/Scratch Sentences/FRESH.wav", 0.4, 400)
for d in ("Beats", "Loops"): wav(R + "/%s/Beat 1.wav" % d, 0.5, 90)

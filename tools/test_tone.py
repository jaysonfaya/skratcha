"""1 kHz sine, 15 s, for tools/standalone_test.cpp:  test_tone.py <out.wav>"""
import array, math, sys, wave
f = wave.open(sys.argv[1], "wb"); f.setnchannels(1); f.setsampwidth(2); f.setframerate(44100)
f.writeframes(array.array("h", [int(16000 * math.sin(2 * math.pi * 1000 * i / 44100)) for i in range(44100 * 15)]).tobytes()); f.close()

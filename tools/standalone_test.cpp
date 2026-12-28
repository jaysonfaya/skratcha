// SKRATCHA without any controller: touch screen platter, touch strip (pitch bend / notes / note strum), pads.
// Works like the MPC as host: parameters from a "UI thread", MIDI per block, real-time pacing.
//   standalone_test <skratcha.so>            all checks
//   SKR_TOUCH_FAKE=/path  the plugin reads the finger state from this file instead of /dev/input (test only)
#include "mpc_vst2_abi.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <string>
#include <thread>
#include <vector>
static VstTimeInfo g_time;
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterGetTime) { memset(&g_time, 0, sizeof(g_time)); g_time.sampleRate = 44100; g_time.tempo = 92; g_time.flags = kVstTempoValid; return (VstIntPtr)&g_time; }
    return 0;
}
static AEffect* fx; static std::vector<float> a(128), b(128); static float* o[2] = {a.data(), b.data()};
static std::vector<float> OUT; static long long blk = 0; static std::chrono::steady_clock::time_point t0;
static int pass = 0, fail = 0;
static void check(bool ok, const char* what, const std::string& info = "") { ok ? ++pass : ++fail; printf("%s  %s%s%s\n", ok ? "ok  " : "FAIL", what, info.empty() ? "" : "   ", info.c_str()); }
static int find(const char* n, bool must = true) { for (int i = 0; i < fx->numParams; ++i) { char x[256] = {0}; fx->dispatcher(fx, effGetParamName, i, 0, x, 0); if (!strcmp(x, n)) return i; } if (must) printf("(no parameter %s)\n", n); return -1; }
static std::string disp(int i) { char x[256] = {0}; if (i >= 0) fx->dispatcher(fx, effGetParamDisplay, i, 0, x, 0); return x; }
static void setP(const char* n, float v) { const int i = find(n); if (i >= 0) fx->setParameter(fx, i, v); }
static float getP(const char* n) { const int i = find(n); return i >= 0 ? fx->getParameter(fx, i) : -1.f; }
static std::vector<VstMidiEvent> q;
static void midi(int s, int d1, int d2, int off = 0) { VstMidiEvent e; memset(&e, 0, sizeof(e)); e.type = kVstMidiType; e.byteSize = sizeof(e); e.deltaFrames = off; e.midiData[0] = (char)s; e.midiData[1] = (char)d1; e.midiData[2] = (char)d2; q.push_back(e); }
static void pb(int v) { v += 8192; midi(0xE0, v & 127, v >> 7); }
static void block()
{
    struct { VstInt32 n; VstIntPtr r; VstEvent* e[64]; } list; list.n = (int)q.size(); list.r = 0;
    for (size_t i = 0; i < q.size(); ++i) list.e[i] = (VstEvent*)&q[i];
    if (!q.empty()) fx->dispatcher(fx, effProcessEvents, 0, 0, &list, 0);
    fx->processReplacing(fx, nullptr, o, 128); q.clear();
    for (int i = 0; i < 128; ++i) OUT.push_back(a[i]);
    ++blk; std::this_thread::sleep_until(t0 + std::chrono::microseconds((long long)(blk * 128 / 44100.0 * 1e6)));
}
static void run(double s) { for (int i = 0, n = (int)(s * 44100 / 128); i < n; ++i) block(); }
static double rms(double s) { const size_t n = (size_t)(s * 44100); double e = 0; for (size_t i = OUT.size() - n; i < OUT.size(); ++i) e += OUT[i] * OUT[i]; return std::sqrt(e / n); }
static double freq(double s) { const size_t n = (size_t)(s * 44100); int z = 0; for (size_t i = OUT.size() - n + 1; i < OUT.size(); ++i) if (OUT[i - 1] < 0 && OUT[i] >= 0) ++z; return z / s; }
static std::string num(double v, const char* f = "%.4f") { char x[64]; snprintf(x, sizeof(x), f, v); return x; }
static void finger(int n) { if (const char* p = getenv("SKR_TOUCH_FAKE")) if (strcmp(p, "none")) { FILE* f = fopen(p, "w"); if (f) { fprintf(f, "%d\n", n); fclose(f); } } }

static void open(const char* so)
{
    void* lib = dlopen(so, RTLD_NOW); if (!lib) { printf("%s\n", dlerror()); exit(2); }
    fx = ((AEffect* (*)(audioMasterCallback))dlsym(lib, "VSTPluginMain"))(host);
    fx->dispatcher(fx, effOpen, 0, 0, nullptr, 0); fx->dispatcher(fx, effSetSampleRate, 0, 0, nullptr, 44100.f);
    fx->dispatcher(fx, effSetBlockSize, 0, 128, nullptr, 0); fx->dispatcher(fx, effMainsChanged, 0, 1, nullptr, 0);
    t0 = std::chrono::steady_clock::now(); blk = 0;
}
// touch: angle in turns clockwise from the top, on the XY field (new) or the angle knob (2.9)
static void touch(double turn)
{
    const int x = find("Touch X", false), y = find("Touch Y", false);
    const double r = 0.36, w = turn * 2 * M_PI;
    if (x >= 0) { fx->setParameter(fx, x, (float)(0.5 + r * std::sin(w))); fx->setParameter(fx, y, (float)(0.5 + r * std::cos(w))); }
    else { double t = turn - std::floor(turn); fx->setParameter(fx, find("Platter"), (float)t); }
}
static void stopAll() { setP("Start/Stop", 0.f); run(0.7); }

int main(int, char** argv)
{
    open(argv[1]); finger(0);
    setP("Slot", 1.0f); run(1.0);       // slot 8 = the 1 kHz test record (SKRATCHA_TEST_SLOT8)
    printf("Record: %s\n", disp(find("Record")).c_str());

    printf("\n-- out of the box, no controller --\n");
    setP("Start/Stop", 1.f); run(0.8);
    check(std::fabs(freq(0.3) - 1000) < 12, "PLAY plays at the original speed", num(freq(0.3), "%.0f Hz"));

    printf("\n-- touch screen: finger holds the running record --\n");
    finger(1); touch(0.30); run(0.15); touch(0.301); run(0.05);
    run(0.8); const double held = rms(0.2);
    check(held < 0.01, "finger rests on the platter 1 s: record stands", num(held));
    run(2.0); check(rms(0.3) < 0.01, "... still stands after 3 s", num(rms(0.3)));
    finger(0); run(0.35);
    check(std::fabs(freq(0.15) - 1000) < 40, "finger off: runs on at once", num(freq(0.15), "%.0f Hz"));

    printf("\n-- touch screen: scratching --\n");
    stopAll(); finger(1); double th = 0.1; touch(th); run(0.05);
    // 33.3 rpm forward by finger = original speed
    { const auto s0 = blk; while (blk - s0 < (long long)(0.6 * 44100 / 128)) { th += (100.0 / 3.0 / 60.0) * 128.0 / 44100.0 * 6; touch(th); for (int k = 0; k < 6; ++k) block(); } }
    { const double f = freq(0.3); check(std::fabs(f - 1000) < 60, "turning the record by finger at 33 1/3 = original pitch", num(f, "%.0f Hz")); }
    finger(0); stopAll();

    printf("\n-- touch strip, PITCH BEND --\n");
    setP("Start/Stop", 1.f); run(0.8);
    for (int i = 0; i < 20; ++i) { pb(-3000 + i * 150); block(); block(); }
    run(1.0); check(rms(0.2) < 0.01, "finger rests on the strip 1 s: record stands", num(rms(0.2)));
    pb(0); run(0.3); check(std::fabs(freq(0.15) - 1000) < 40, "centre (finger off): runs on", num(freq(0.15), "%.0f Hz"));
    for (int i = 0; i < 20; ++i) { pb(4000 - i * 200); block(); block(); }
    run(3.0); check(rms(0.2) < 0.01, "second hold, 3 s", num(rms(0.2)));
    pb(0); run(0.3); check(std::fabs(freq(0.15) - 1000) < 40, "runs on", num(freq(0.15), "%.0f Hz"));

    printf("\n-- touch strip, NOTES (outside the pads) --\n");
    midi(0x90, 12, 100); block(); block();
    for (int n = 13; n < 24; ++n) { run(0.02); midi(0x80, n - 1, 0); midi(0x90, n, 100); block(); }
    run(1.0); check(rms(0.2) < 0.01, "finger rests on a strip note: record stands", num(rms(0.2)));
    midi(0x80, 23, 0); run(0.35); check(std::fabs(freq(0.15) - 1000) < 40, "note off: runs on", num(freq(0.15), "%.0f Hz"));
    { const float s = getP("Slot"); check(s > 0.99f, "strip notes do not trigger pads", disp(find("Slot"))); }

    if (find("Strip Input", false) >= 0)
    {
        printf("\n-- touch strip, NOTE STRUM --\n");
        stopAll(); setP("Strip Input", 1.f); run(0.1);
        for (int k = 0; k < 4; ++k) { midi(0x90, 36 + k, 90); }
        run(0.05); double peak = 0;
        for (int rep = 0; rep < 3; ++rep) for (int k = 0; k < 4; ++k) { midi(0x80, 36 + k, 0); midi(0x90, 36 + k, 90); run(0.06); peak = std::max(peak, rms(0.05)); }
        check(peak > 0.05, "strumming the held pads scratches", num(peak));
        run(0.6); check(rms(0.2) < 0.01, "pads held, no strum: record stands", num(rms(0.2)));
        check(getP("Slot") > 0.99f, "held pads do not change the record");
        for (int k = 0; k < 4; ++k) midi(0x80, 36 + k, 0);
        run(0.4); setP("Strip Input", 0.f);
    }

    printf("\n-- NOTE STRUM without choosing it (AUTO) --\n");
    stopAll(); setP("Slot", 1.f); setP("Fire", 0.f); run(0.3);
    midi(0x90, 43, 90); run(0.3);                          // pad 8 = the test record, held
    { double peak = 0; for (int k = 0; k < 6; ++k) { midi(0x90, 43, 90); run(0.05); peak = std::max(peak, rms(0.04)); } check(peak > 0.05, "a held pad that is struck again = strum", num(peak)); }
    midi(0x80, 43, 0); run(0.4); setP("Fire", 1.f);

    printf("\n-- two fingers: one on the crossfader, one on the record --\n");
    if (!getenv("SKR_NOTOUCHDEV")) {
        setP("Slot", 1.f); setP("Start/Stop", 1.f); run(0.8);
        finger(1); run(0.05); setP("Crossfader", 0.02f); run(0.1);
        finger(2); run(0.02); touch(0.2); run(0.05); touch(0.202); run(0.5); check(rms(0.2) < 0.01, "record finger holds", num(rms(0.2)));
        finger(1); run(0.35); check(std::fabs(freq(0.15) - 1000) < 40, "record finger off, fader finger stays: runs on", num(freq(0.15), "%.0f Hz"));
        finger(0); setP("Crossfader", 0.f); run(0.1);
        finger(1); touch(0.202); run(0.3); check(rms(0.1) < 0.01, "touching the same spot again holds again", num(rms(0.1)));
        finger(0); run(0.3); finger(1); touch(0.6); block(); finger(0); run(0.3);
        check(std::fabs(freq(0.15) - 1000) < 40, "a very short tap does not leave the record standing", num(freq(0.15), "%.0f Hz"));
    }

    printf("\n-- a strip that never sends the centre --\n");
    setP("Start/Stop", 1.f); run(0.8);
    for (int rep = 0; rep < 4; ++rep) { for (int i = 0; i < 10; ++i) { pb((rep & 1 ? 5000 : -5000) + i * 100); block(); block(); } run(0.4); }
    { run(0.3); check(std::fabs(freq(0.15) - 1000) < 40, "SKRATCHA notices and lets go by itself", num(freq(0.15), "%.0f Hz")); }
    for (int k = 0; k < 6; ++k) { for (int i = 0; i < 8; ++i) { pb(3000 + i * 100); block(); } pb(0); run(0.1); }
    for (int i = 0; i < 8; ++i) { pb(3000 + i * 100); block(); } run(0.8);
    check(rms(0.2) < 0.01, "the centre comes again: holds again", num(rms(0.2))); pb(0); run(0.3);

    printf("\n-- a project that was saved with the SC6000M, now without it --\n");
    stopAll(); setP("Controller", 1.f); setP("Platter Follow", 1.f); setP("Midi Monitor", 1.f); run(0.2);
    { void* data = nullptr; const VstIntPtr n = fx->dispatcher(fx, effGetChunk, 0, 0, &data, 0); std::vector<char> c((char*)data, (char*)data + n);
      fx->dispatcher(fx, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); fx->dispatcher(fx, effMainsChanged, 0, 0, nullptr, 0); fx->dispatcher(fx, effMainsChanged, 0, 1, nullptr, 0); run(0.6); }
    midi(0x90, 38, 100); run(0.05); midi(0x80, 38, 0); run(0.2);
    check(disp(find("Slot")) == "3", "pad 3 plays sample 3", "slot " + disp(find("Slot")));
    midi(0x90, 40, 100); run(0.05); midi(0x80, 40, 0); run(0.2);
    check(disp(find("Slot")) == "5", "pad 5 plays sample 5", "slot " + disp(find("Slot")));
    setP("Slot", 1.f); setP("Start/Stop", 1.f); run(0.8);
    for (int i = 0; i < 10; ++i) { pb(-3000 + i * 150); block(); }
    run(0.3); const double sc = rms(0.1); check(sc < 0.01, "the touch strip holds the record", num(sc)); pb(0); run(0.4);
    finger(1); touch(0.6); run(0.1); touch(0.602); run(0.3); check(rms(0.1) < 0.01, "the touch screen holds the record", num(rms(0.1)));
    finger(0); run(0.4); check(std::fabs(freq(0.15) - 1000) < 40, "finger off: the record runs on (2.9: stood still for ever)", num(freq(0.15), "%.0f Hz"));

    fx->dispatcher(fx, effClose, 0, 0, nullptr, 0); finger(0);
    printf("\n%d ok, %d failed\n", pass, fail); return fail ? 1 : 0;
}

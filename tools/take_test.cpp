// Scratches as MIDI: play -> take -> MIDI file -> play the file = the same scratch. Built together with the plugin's source.
#include <sstream>
#include <fstream>
#define private public
#define protected public
#include "../plugin/src/SKRATCHA.cpp"
#undef private
#undef protected
#ifndef TOUCH_SRC
#define TOUCH_SRC SKRATCHA::kSrcTouch
#endif
static int bad = 0, good = 0;
static void check(bool ok, const char* what, const std::string& i = "") { ok ? ++good : ++bad; printf("%s  %s   %s\n", ok ? "ok  " : "FAIL", what, i.c_str()); }
static std::string num(double v, const char* f = "%.3f") { char b[64]; snprintf(b, sizeof(b), f, v); return b; }
struct Ev { double t; uint8_t b[3]; };                       // seconds
constexpr int N = 128;
struct Rig
{
    SKRATCHA p; std::vector<float> l = std::vector<float>(N), r = l; float* o[2] = {l.data(), r.data()};
    long long n = 0; std::vector<double> x, g, vel; std::vector<float> out; std::vector<skrtake::Out> sent; double ppq0 = -1; bool rec = false; bool collect = true;
    std::vector<mpc::MidiEvent> q;
    Rig() { p.prepare(44100, N); p.reset(); }
    double now() const { return n / 44100.0; }
    void block(const std::vector<Ev>* ev = nullptr, size_t* at = nullptr, double t0 = 0.0)
    {
        if (ev) while (*at < ev->size() && (*ev)[*at].t + t0 < (n + N) / 44100.0)
        { const Ev& e = (*ev)[(*at)++]; mpc::MidiEvent m; m.size = 3; memcpy(m.data, e.b, 3); m.sampleOffset = std::max(0, std::min(N - 1, (int)std::lround((e.t + t0) * 44100.0 - n))); q.push_back(m); }
        mpc::ProcessContext c; c.outputs = o; c.numOutputs = 2; c.numFrames = N; c.sampleRate = 44100; c.midi = q.data(); c.numMidiEvents = (int)q.size();
        if (ppq0 != -1) { c.transport.valid = c.transport.playing = c.transport.ppqValid = c.transport.tempoValid = true; c.transport.bpm = 92; c.transport.recording = rec; c.transport.ppqPos = ppq0 + now() * 92 / 60; }
        p.process(c); q.clear(); n += N;
        SKRATCHA::Deck& D = p.deck_[p.activeDeck_]; x.push_back(D.x / D.samplesPerRev * 360.0); g.push_back(D.gain * D.cutGain); vel.push_back(D.handActive ? 1 : 0);
        out.insert(out.end(), l.begin(), l.end());
        std::this_thread::sleep_for(std::chrono::microseconds(120));
    }
    void run(double s) { for (int i = 0, k = (int)(s * 44100 / N); i < k; ++i) block(); }
    void set(int i, float v) { p.set(i, v); }
};
static std::vector<Ev> parse(const std::vector<uint8_t>& f, double& bpm)
{
    std::vector<Ev> v; size_t i = 22; const int div = f[12] << 8 | f[13]; double t = 0, us = 500000; uint8_t st = 0;
    auto var = [&] { uint32_t x = 0; uint8_t c; do { c = f[i++]; x = x << 7 | (c & 127); } while (c & 128); return x; };
    while (i < f.size())
    {
        t += var() * us / 1e6 / div; if (f[i] & 128) st = f[i++];
        if (st == 0xFF) { const int ty = f[i++]; const uint32_t n = var(); if (ty == 0x51) us = f[i] << 16 | f[i + 1] << 8 | f[i + 2]; i += n; if (ty == 0x2F) break; continue; }
        Ev e; e.t = t; e.b[0] = st; e.b[1] = f[i]; e.b[2] = f[i + 1]; i += 2; v.push_back(e);
    }
    bpm = 6e7 / us; return v;
}
// a baby / chirp / transformer performance with stops, long pushes (more than 2 turns), CUT and fader, sample change, reverse
static double hand(double t) { return t < 1.2 ? 0.18 * std::sin(t * 2 * M_PI * 2.2) : t < 1.7 ? 0.18 * std::sin(1.2 * 2 * M_PI * 2.2) : t < 2.6 ? 0.0943 * -1.0 * 0 + 0.18 * std::sin(1.2 * 2 * M_PI * 2.2) + 3.1 * std::pow((t - 1.7) / 0.9, 2) : 0.18 * std::sin(1.2 * 2 * M_PI * 2.2) + 3.1; }
int main()
{
    // ---- 1. perform ----
    Rig a; a.ppq0 = 0.0; a.run(1.0); a.set(SKRATCHA::kPlay, 1); a.run(1.0);
    a.p.takeClearReq_.store(true); a.run(0.3); a.p.tkLast_ = -1e12;
    a.x.clear(); a.g.clear(); a.vel.clear(); const double tA = a.now();
    SKRATCHA::Deck& D = a.p.deck_[0];
    auto phase = [&](double len, bool slot) {
        a.p.grab(TOUCH_SRC); a.p.anchorSrc_ = TOUCH_SRC; a.p.touchOn_ = true; a.p.touchFinger_ = -1; a.p.touchIdle_ = 0; double base = D.x; const double s0 = a.now(); (void)slot;
        while (a.now() - s0 < len) {
            const double t = a.now() - s0; D.rawTarget = D.handTarget = base + hand(t) * D.samplesPerRev; a.p.touchIdle_ = 0; a.p.idleSamples_ = 0;
            const bool cut = t > 0.3 && t < 1.2 && std::fmod(t, 0.12) > 0.07; a.set(SKRATCHA::kCutLatch, cut);
            a.set(SKRATCHA::kXFader, t > 1.75 && t < 2.4 ? (std::fmod(t, 0.2) > 0.1 ? 100.f : 0.f) : 0.f);
            a.block(); }
        a.set(SKRATCHA::kCutLatch, 0); a.set(SKRATCHA::kXFader, 0); a.p.touchOn_ = false; a.p.letGo(D); };
    phase(3.0, false); a.run(0.5);
    a.set(SKRATCHA::kASlot, 2); a.run(0.3); a.set(SKRATCHA::kReverse, 1); a.run(0.4); a.set(SKRATCHA::kReverse, 0); a.run(0.2);
    a.set(SKRATCHA::kCueTap, 1); a.run(0.2); phase(1.0, true); a.run(0.3); a.set(SKRATCHA::kPlay, 0); a.run(0.5);
    const std::vector<uint8_t> f = a.p.takeMidiFile(); double bpm = 0;
    if (f.empty()) { printf("no take\n"); return 1; }
    { std::ofstream o("take.mid", std::ios::binary); o.write((const char*)f.data(), (long)f.size()); }
    std::vector<Ev> ev = parse(f, bpm);
    int notes = 0, bends = 0, ccs = 0, hands = 0; for (auto& e : ev) { const int s = e.b[0] & 0xF0; notes += s == 0x90; bends += s == 0xE0; ccs += s == 0xB0; hands += s == 0x90 && e.b[1] == 96; }
    printf("take: %zu messages, %d notes, %d bends, %d CC, %d hands, %.1f bpm, %.1f KB, first at %.3f s\n", ev.size(), notes, bends, ccs, hands, bpm, f.size() / 1024.0, ev[0].t);
    check(std::fabs(bpm - 92) < 0.01, "tempo of the song in the file");
    // ---- 2. play the file; same start state ----
    auto play = [&](const std::vector<Ev>& e, const char* what, double lim, double limG, bool judge = true) {
        Rig b; b.ppq0 = 0.0; b.run(1.0); b.set(SKRATCHA::kPlay, 1); b.run(1.0); b.run(0.3); b.x.clear(); b.g.clear(); b.vel.clear(); b.p.deck_[0].x = 0;
        // bar line: the file starts at the bar before the performance; same song position = same beat
        const double bar = 4 * 60.0 / 92, t0 = std::floor((tA - skrtake::kLag) / bar) * bar; size_t at = 0; b.run(0); std::this_thread::sleep_for(std::chrono::milliseconds(20)); const size_t msg0 = b.p.take_.size();
        while (b.now() < a.now()) b.block(&e, &at, t0);
        double worst = 0, sum = 0; size_t k = 0, gbad = 0, m = std::min(a.x.size(), b.x.size());
        const bool rel = true; (void)rel;
        for (size_t i = 0; i < m; ++i) if (a.vel[i] > 0 && i > 4 && a.vel[i - 4] > 0) { double d = std::fmod(std::fabs(a.x[i] - b.x[i]), 1e9); const double L = 360.0 * (double)a.p.recOf(D)->length / D.samplesPerRev; (void)L;
            const double len = 360.0; d = std::fabs(a.x[i] - b.x[i]); (void)len; const Record* r0 = a.p.deck_[0].slot[0], *r2 = a.p.deck_[0].slot[2]; for (auto* r : {r0, r2}) if (r) { const double q = 360.0 * (double)r->length / D.samplesPerRev; const double e2 = std::fabs(std::remainder(a.x[i] - b.x[i], q)); if (e2 < d) d = e2; }
            if (getenv("TRACE") && !strcmp(what, getenv("TRACE")) && i % 4 == 0) printf("%.3f a %.1f b %.1f d %.2f\n", i * N / 44100.0, a.x[i], b.x[i], d);
            sum += d * d; ++k; if (d > worst) worst = d; }
        for (size_t i = 0; i < m; ++i) { double best = 9; for (int s = -2; s <= 2; ++s) if ((long)i + s >= 0 && i + s < m) best = std::min(best, std::fabs(a.g[i] - b.g[i + s])); if (best > 0.3) ++gbad; }
        const double rmsd = std::sqrt(sum / std::max<size_t>(1, k));
        if (judge) check(rmsd < lim && gbad <= limG, what, "record off by " + num(rmsd) + " deg rms, worst " + num(worst) + ", CUT/fader differs in " + std::to_string(gbad) + " of " + std::to_string(m) + " blocks");
        // compare speeds (what is heard)
        b.run(0.3); return b.p.take_.size() - msg0;
    };
    const size_t again = play(ev, "the file played back = the performance", 0.6, 4);
    check(again == 0, "playing back sends nothing new (no loop)", std::to_string(again));
    { auto e = ev; for (auto& x : e) x.b[0] = (x.b[0] & 0xF0) | 9; play(e, "on another MIDI channel", 0.6, 4); }
    { std::vector<Ev> e; double last = -1; for (size_t i = 0; i < ev.size(); ++i) { const Ev& x = ev[i]; if ((x.b[0] & 0xF0) == 0xE0) { double nx = 1e9; for (size_t k = i + 1; k < ev.size(); ++k) if ((ev[k].b[0] & 0xF0) == 0xE0) { nx = ev[k].t; break; } if (x.t - last < 0.0155 && nx - x.t < 0.015) continue; last = x.t; } e.push_back(x); } play(e, "host thins the curve to half", 3.0, 4); }
    // ---- 3. edited: a hand drawn from scratch: HAND note, straight ramp, nothing else ----
    {
        Rig b; b.run(1.0); std::vector<Ev> e; auto put = [&](double t, int s, int n, int v) { Ev x; x.t = t; x.b[0] = s; x.b[1] = n; x.b[2] = v; e.push_back(x); };
        put(0.1, 0x90, 96, 90); for (int i = 1; i <= 50; ++i) { const int v = 8192 + i * 4096 / 50; put(0.1 + i * 0.01, 0xE0, v & 127, v >> 7); } put(1.0, 0x80, 96, 0);
        put(1.2, 0x90, 105, 90); put(1.25, 0x80, 105, 0); put(1.3, 0xB0, 8, 127); put(1.4, 0xB0, 8, 0); put(1.5, 0x90, 101, 9); put(1.55, 0x80, 101, 0);
        size_t at = 0; const double t0 = b.now(); double x0 = b.x.back(); while (b.now() < t0 + 0.9) b.block(&e, &at, t0);
        check(std::fabs(b.x.back() - x0 - 360.0) < 1.0, "a drawn ramp of half the bend range = one turn", num(b.x.back() - x0));
        while (b.now() < t0 + 1.27) b.block(&e, &at, t0);
        check(b.p.deck_[0].cur == 1, "note 105 = sample 2");
        while (b.now() < t0 + 1.38) b.block(&e, &at, t0);
        check(b.p.getInt(SKRATCHA::kXFader) == 100, "CC 8 = crossfader", num(b.p.get(SKRATCHA::kXFader)));
        while (b.now() < t0 + 1.7) b.block(&e, &at, t0);
        check(b.p.activeDeck_ == 1, "note 101 = deck B");
    }
    // ---- 4. recording on the plugin's own track with MIDI thru: the echo changes nothing ----
    {
        Rig b; b.run(1.0); std::vector<skrtake::Out> back; double mx = 0; SKRATCHA::Deck& E = b.p.deck_[0];
        b.p.grab(TOUCH_SRC); b.p.touchOn_ = true; const double base = E.x, s0 = b.now(); size_t sent = 0;
        std::vector<skrtake::Out> pend;
        while (b.now() - s0 < 2.0)
        {
            const double t = b.now() - s0; if (t < 1.5) E.rawTarget = E.handTarget = base + 0.3 * std::sin(t * 12) * E.samplesPerRev; else if (b.p.touchOn_) { b.p.touchOn_ = false; b.p.letGo(E); }
            b.p.touchIdle_ = 0; b.p.touchFinger_ = -1;
            std::lock_guard<std::mutex> lk(b.p.takeMutex_);
            for (; sent < b.p.take_.ev_.size(); ++sent) { mpc::MidiEvent m; m.size = 3; memcpy(m.data, b.p.take_.ev_[sent].b, 3); b.q.push_back(m); }
            b.p.takeMutex_.unlock(); b.block(); b.p.takeMutex_.lock();
            if (t > 0.2 && t < 1.45) mx = std::max(mx, std::fabs(E.x - (base + 0.3 * std::sin(t * 12) * E.samplesPerRev)) / E.samplesPerRev * 360);
        }
        check(!b.p.tkHand_ && b.p.tkIn_[0].kind == 0 && b.p.tkW_ == 0, "MIDI thru while recording: every echo dropped", std::to_string(sent) + " sent, " + std::to_string(b.p.tkW_) + " played");
    }
    // ---- 5. vocals ----
    {
        struct { const char* d; const char* f; int c; } t[] = {
            {"Packs/Trap/Vocals", "Female_Hook_01.wav", skrvoc::kSong}, {"Acapellas", "Nas - NY State (Acapella).wav", skrvoc::kAcapella}, {"Loops", "Beat_No_Vocals.wav", 0},
            {"Drums/Kicks", "Kick 01.wav", 0}, {"Keys", "Vox Continental C3.wav", 0}, {"Packs/One Shots", "Ahh 03.wav", skrvoc::kAdlib}, {"Vocals and Drums", "Snare 2.wav", 0},
            {"Scratch Sentences", "Fresh.wav", skrvoc::kScratch}, {"x", "invoice.wav", 0}, {"x", "AdLib Yeah.wav", skrvoc::kAdlib}, {"x", "MaleVox-Dry_120.wav", skrvoc::kSong}, {"Splice/Pads", "Choir Pad.wav", 0}, {"Rap", "Rapper Verse 1.wav", skrvoc::kRap}, {"Synth", "Hey Lead 2.wav", 0}, {"Loops", "Instrumental Mix.wav", 0}};
        int w = 0; std::string s; for (auto& c : t) if (skrvoc::classify(c.d, c.f) != c.c) { ++w; s += std::string(c.f) + "=" + std::to_string(skrvoc::classify(c.d, c.f)) + " "; }
        check(w == 0, "vocal names", s);
    }
    if (SKRATCHA::isDir("/media/skrtest/Songs"))                      // a made-up drive (tools/make_test_drive.py)
    {
        typedef SKRATCHA S;
        Rig b; b.run(0.2); auto real = [&](double s) { for (int i = 0; i < (int)(s * 200); ++i) { std::this_thread::sleep_for(std::chrono::milliseconds(5)); b.block(); } };
        // a finger on the browser field: from / to in pixels, over `t` seconds
        auto fieldPut = [&](int px, int py, double w, double h, double x, double y) { b.p.setNormalised(px, (float)std::max(0.001, x / w)); b.p.setNormalised(py, (float)std::max(0.001, 1.0 - y / h)); };
        auto drag = [&](double x0, double y0, double x1, double y1, double t, bool ed = false) {
            const int px = ed ? S::kEdX : S::kBrX, py = ed ? S::kEdY : S::kBrY; const double w = ed ? 1200 : 1236, h = ed ? 176 : 500; const int n = std::max(1, (int)(t / 0.02));
            for (int i = 0; i <= n; ++i) { fieldPut(px, py, w, h, x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n); real(0.02); }
            real(0.7); };
        auto row = [&](const std::string& t) { std::lock_guard<std::mutex> lk(b.p.textMutex_); for (size_t i = 0; i < b.p.rows_.size(); ++i) if (b.p.rows_[i].text.find(t) != std::string::npos) return (int)i - b.p.rowTop_.load(); return -1; };
        auto count = [&] { std::lock_guard<std::mutex> lk(b.p.textMutex_); return (int)b.p.rows_.size(); };
        auto ry = [](int r) { return r * 62.0 + 30.0; }; auto padX = [](int p) { return 700.0 + (p % 4) * 134.0 + 60.0; }; auto padY = [](int p) { return 58.0 + (p < 4 ? 128.0 : 0.0) + 60.0; };
        real(0.4); { std::lock_guard<std::mutex> lk(b.p.textMutex_); b.p.cwd_ = "/media/skrtest"; } b.p.listReq_.store(true); real(0.8);
        int r = row("SONGS"); check(r >= 0, "drive opens, folders in the list", std::to_string(count()) + " rows");
        drag(200, ry(r), 200, ry(r), 0.04); real(0.4);
        check(b.p.cwd_ == "/media/skrtest/Songs" && count() == 3, "18 files = 3 entries (two songs, one sound)", b.p.cwd_ + " " + std::to_string(count()));
        r = row("BIG SONG"); drag(580, ry(r), 580, ry(r), 0.04); check(count() == 15, "arrow shows the snippets below their song", std::to_string(count()));
        drag(200, 400, 204, 100, 0.2); check(b.p.rowTop_.load() >= 4, "swipe scrolls", std::to_string(b.p.rowTop_.load()));
        b.p.rowTop_.store(0); r = row("BIG SONG"); drag(580, ry(r), 580, ry(r), 0.04); check(count() == 3, "arrow closes it");
        r = row("BIG SONG"); drag(200, ry(r), padX(3), padY(3), 0.4); real(4.0);
        const Record* R = b.p.deck_[0].slot[3];
        check(b.p.want_[0][3] == "/media/skrtest/Songs/Big Song.wav" && R && std::fabs(R->length / R->sampleRate - 150.0) < 0.1 && R->compact, "song dragged onto pad 4: all 150 s are there", R ? num(R->length / R->sampleRate) + " s" : "none");
        check(b.p.getInt(S::kASlot) == 3 && !b.p.getBool(S::kPlay), "pad chosen, nothing starts by itself");
        r = row("NIGHT TALK"); drag(200, ry(r), padX(5), padY(5), 0.4); real(1.0);
        const Record* T = b.p.deck_[0].slot[5]; check(T && std::fabs(T->length / T->sampleRate - 10.0) < 0.01, "only snippets: joined to the whole song", T ? num(T->length / T->sampleRate) + " s" : "none");
        drag(padX(5), padY(5), padX(6), padY(6), 0.3); real(1.0); check(b.p.want_[0][6] == "+/media/skrtest/Songs/Night Talk 01.wav", "pad onto pad = swap", b.p.want_[0][6]);
        r = row("ZED"); drag(200, ry(r), 200, ry(r), 0.04); check(b.p.selPath_ == "/media/skrtest/Songs/Zed.wav" && b.p.want_[0][6][0] == '+', "tap only listens");
        // ---- editor on pad 4 ----
        drag(padX(3), padY(3), padX(3), padY(3), 0.04); b.set(S::kEdit, 1); real(3.0);
        check(b.p.edOut_ > 149.9 * 44100 && b.p.edSong_, "editor shows the song", b.p.edTxt_[0] + " | " + b.p.edTxt_[3]);
        drag(2, 80, 400, 80, 0.3, true); real(2.0);                     // start to about 50 s; attacks sit at every 2 s
        const Spec sp = parseSpec(b.p.want_[0][3]); check(std::fabs(sp.in * 1e-6 - 50.0) < 0.15, "START marker dragged and snapped to the attack", num(sp.in * 1e-6, "%.4f"));
        R = b.p.deck_[0].slot[3]; check(R && std::fabs(R->length / R->sampleRate - (150.0 - sp.in * 1e-6)) < 0.01, "the pad plays only that part", R ? num(R->length / R->sampleRate) : "-");
        for (int i = 0; i < 5; ++i) { b.set(S::kEdZoom, 2); real(0.05); } const double sp0 = (b.p.edV1_ - b.p.edV0_) / 44100; check(sp0 < 6.0 && b.p.edV0_ <= b.p.edIn_ && b.p.edV1_ >= b.p.edIn_, "zoom stays on the marker", num(sp0) + " s wide");
        drag(900, 80, 900, 80, 0.04, true); check(b.p.getBool(S::kBrPreview) || b.p.prevGen_.load() > 0, "tap plays from there"); b.set(S::kBrPreview, 0);
        std::vector<uint8_t> st; b.p.saveExtraState(st);
        b.set(S::kEdit, 0); real(0.2);
        { Rig c; c.p.loadExtraState(st.data(), st.size()); check(c.p.want_[0][3] == b.p.want_[0][3] && c.p.want_[0][6] == b.p.want_[0][6] && !c.p.fireOff_.load(), "project keeps song and trim", ""); }
        b.p.setNormalised(S::kBpClear, 1.0f); real(0.5); check(b.p.want_[0][3].empty() && b.p.deck_[0].slot[3] && b.p.deck_[0].slot[3]->lv[0][0][100] == 0.0f, "LEEREN empties the pad");
        b.p.setNormalised(S::kFolderBackTap, 1.0f); real(0.4); check(b.p.cwd_ == "/media/skrtest" || b.p.cwd_.empty(), "back = the folder above (or the drives, when the folder is a drive itself)", b.p.cwd_);
        b.p.setNormalised(S::kVocals, 1); real(3.0); check(b.p.cwd_ == "@voc" && count() > 0, "vocals found on the drives", std::to_string(count()) + " kinds");
        drag(200, 30, 200, 30, 0.04); real(0.6); check(count() > 0 && b.p.cwd_.size() > 5, "open one kind", b.p.cwd_ + " " + std::to_string(count()) + " entries, " + std::to_string(b.p.navSounds_.size()) + " files");
        b.p.setNormalised(S::kBrHome, 1.0f); real(0.4); check(b.p.cwd_.empty(), "LAUFWERKE = all drives");
    }
    // ---- 6. pads, START / STOP, track mute ----
    {
        typedef SKRATCHA S; const double beat = 60.0 / 92;
        Rig b; b.run(1.0); auto note = [&](int n, int v) { mpc::MidiEvent m; m.size = 3; m.data[0] = v ? 0x90 : 0x80; m.data[1] = n; m.data[2] = v; b.q.push_back(m); };
        note(37, 100); b.run(0.4); check(!b.p.getBool(S::kPlay) && b.p.deck_[0].cur >= 0, "a sample pad does not press PLAY");
        b.ppq0 = -b.now() * 92 / 60; b.run(0.3); check(b.p.getBool(S::kPlay) && b.p.deck_[0].motorOn, "START of the MPC starts the record");
        b.ppq0 = -1; b.run(0.3); check(!b.p.getBool(S::kPlay), "STOP stops it"); b.set(S::kPlay, 1); b.run(0.2);
        { mpc::MidiEvent m; m.size = 3; m.data[0] = 0xB0; m.data[1] = 123; m.data[2] = 0; b.q.push_back(m); } b.run(0.1); check(!b.p.getBool(S::kPlay), "STOP while the song stands (all notes off)");
        b.set(S::kHostPlay, 0); b.ppq0 = -b.now() * 92 / 60; b.run(0.3); check(!b.p.getBool(S::kPlay), "switched off: nothing happens"); b.ppq0 = -1; b.run(0.1); b.set(S::kHostPlay, 1);
        // the track plays its markers; then it is muted; then not
        auto song = [&](double beats, bool muted) { double peak = 0; b.ppq0 = -b.now() * 92 / 60; const double t0 = b.now(); long s = -1; const size_t o0 = b.out.size(); while (b.now() - t0 < beats * beat) { const long k = (long)std::floor((b.now() - t0 + (double)N / 44100) / beat * 4); if (k != s) { s = k; if (!muted) { mpc::MidiEvent m; m.size = 3; m.data[0] = 0x9F; m.data[1] = 115; m.data[2] = 1; m.sampleOffset = N - 1; b.q.push_back(m); } } b.block(); }
            for (size_t i = o0 + (size_t)(beat * 0.5 * 44100); i < b.out.size(); ++i) peak = std::max(peak, (double)std::fabs(b.out[i])); b.ppq0 = -1; b.run(0.2); return peak; };
        const double p1 = song(4, false), p2 = song(4, true), p3 = song(4, false);
        check(p1 > 0.02 && p2 < 1e-4 && p3 > 0.02, "track mute: silent, and back again", num(p1) + " / " + num(p2, "%.6f") + " / " + num(p3));
        const double p4 = [&] { b.ppq0 = -b.now() * 92 / 60; b.run(1.0); const bool m = b.p.trackMute_; note(37, 100); b.run(0.2); const bool m2 = b.p.trackMute_; b.ppq0 = -1; b.run(0.1); return m && !m2 ? 1.0 : 0.0; }();
        {
            Rig c; c.run(0.3); c.p.takeSend.store(true);
            c.rec = true; const uint32_t w0 = c.p.gateCount_; c.ppq0 = -c.now() * 92 / 60; c.run(4 * beat); c.ppq0 = -1; c.run(0.1);
            check(c.p.gateCount_ - w0 >= 15 && c.p.gateCount_ - w0 <= 17, "recording writes one marker per sixteenth", std::to_string(c.p.gateCount_ - w0));
            c.rec = false; c.ppq0 = -c.now() * 92 / 60; c.run(4 * beat); check(!c.p.trackMute_, "recorded on another track: this one is not muted");
        }
        check(p4 > 0.5, "a pad brings the sound back at once");
    }
    printf("\n%d ok, %d failed\n", good, bad); return bad ? 1 : 0;
}

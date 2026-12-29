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
    long long n = 0; std::vector<double> x, g, vel; std::vector<float> out; std::vector<skrtake::Out> sent; double ppq0 = -1; bool collect = true;
    std::vector<mpc::MidiEvent> q;
    Rig() { p.prepare(44100, N); p.reset(); }
    double now() const { return n / 44100.0; }
    void block(const std::vector<Ev>* ev = nullptr, size_t* at = nullptr, double t0 = 0.0)
    {
        if (ev) while (*at < ev->size() && (*ev)[*at].t + t0 < (n + N) / 44100.0)
        { const Ev& e = (*ev)[(*at)++]; mpc::MidiEvent m; m.size = 3; memcpy(m.data, e.b, 3); m.sampleOffset = std::max(0, std::min(N - 1, (int)std::lround((e.t + t0) * 44100.0 - n))); q.push_back(m); }
        mpc::ProcessContext c; c.outputs = o; c.numOutputs = 2; c.numFrames = N; c.sampleRate = 44100; c.midi = q.data(); c.numMidiEvents = (int)q.size();
        if (ppq0 >= 0) { c.transport.valid = c.transport.playing = c.transport.ppqValid = c.transport.tempoValid = true; c.transport.bpm = 92; c.transport.ppqPos = ppq0 + now() * 92 / 60; }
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
    if (SKRATCHA::isDir("/media/skrtest"))                      // a made-up drive: search, list, load
    {
        Rig b; b.run(0.2); auto real = [&](double s) { for (int i = 0; i < (int)(s * 200); ++i) { std::this_thread::sleep_for(std::chrono::milliseconds(5)); b.block(); } };
        real(0.3); b.set(SKRATCHA::kVocals, 1); real(3.0);
        std::string all; { std::lock_guard<std::mutex> lk(b.p.textMutex_); for (auto& f : b.p.files_) all += f + "\n"; for (auto& d : b.p.dirs_) all += d.name + "\n"; }
        check(all.find("/media/skrtest/Packs/Vocals/Female 0100.wav") != std::string::npos && all.find("Kick") == std::string::npos && all.find("FRESH") != std::string::npos, "vocals of a drive found", std::to_string(b.p.numFiles_.load()) + " sounds, path " + b.p.cwd_);
        const int top0 = b.p.fileTop_.load(); b.p.setNormalised(SKRATCHA::kFileScroll, 0.7f); real(0.05); b.p.setNormalised(SKRATCHA::kFileScroll, 0.95f); real(1.0);
        check(b.p.fileTop_.load() > top0 + 6, "swipe scrolls and runs on", std::to_string(top0) + " -> " + std::to_string(b.p.fileTop_.load()));
        const int row = b.p.fileTop_.load() + 2; b.p.setNormalised(SKRATCHA::kFTap + 2, 1.0f); real(0.6);
        std::string want; { std::lock_guard<std::mutex> lk(b.p.textMutex_); want = b.p.files_[row]; }
        check(b.p.want_[0][b.p.getInt(SKRATCHA::kASlot)] == want && b.p.fileTop_.load() == row - 2, "tap loads it into the slot, the list stays", want);
        b.p.setNormalised(SKRATCHA::kFolderBackTap, 1.0f); real(0.4); check(b.p.cwd_.empty(), "back = all drives");
    }
    printf("\n%d ok, %d failed\n", good, bad); return bad ? 1 : 0;
}

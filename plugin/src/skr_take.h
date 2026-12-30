// skr_take.h - SKRATCHA's scratches as MIDI that can be read and edited (MPC and desktop, the same file in both repos).
//
//   note 96  HAND      held = the hand is on the record (length = how long)
//   note 97  CUT       held = sound off (CUT AUF mode: sound on)
//   note 98  START     note 99  STOP      the motor of the active deck
//   note 100 DECK A    note 101 DECK B
//   note 102 CUE       note 103 REVERSE (held)        note 114 SLIP (held)
//   note 104-111 SAMPLE 1-8                           note 112 = 33, note 113 = 45
//   pitch bend         the hand's way since HAND: +/- 8192 = +/- 2 turns; a flat line = the record stands
//   CC 16 (+ 48, 49 fine)  where on the record the hand grabs: 0 = start, 127 = end of the sample
//   CC 8 crossfader (0 = A, 127 = B)   CC 14 pitch (64 = middle)   CC 15 deck volume
//
// The way is sent every 8 ms, but only while it changes. Playing it back, a smooth line is drawn through the points, so
// edited or drawn curves work just as well.
#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "skr_phonecurve.h"

namespace skrtake {

enum { kHand = 96, kCut, kStart, kStop, kDeckA, kDeckB, kCue, kRev, kSample = 104, k33 = 112, k45, kSlip, kLast = kSlip,
       kCcFader = 8, kCcPitch = 14, kCcVol = 15, kCcPos = 16, kCcPosLo = 48, kCcPosFine = 49, kGateNote = 115 };
constexpr int kChannel = 15;                  // MIDI channel 16, the same as STRUMMA: one track setting for both
constexpr double kBendTurns = 2.0;            // pitch bend +/- 8192
constexpr double kKnotSec = 0.008;            // a point of the way every 8 ms
constexpr double kPlayDelay = 0.0085;         // playing back: the line needs the next point
constexpr double kTau = 0.0016;               // ... and a little smoothing (MIDI ticks are coarse); lag = 2 tau
constexpr double kLag = kPlayDelay + 2.0 * kTau;   // a take plays this much later; the MIDI file is written this much earlier

inline bool isTakeNote(int n) { return n >= kHand && n <= kLast; }

struct Out { uint64_t ns = 0; double sec = 0.0; float bpm = 120.0f; double ppq = -1.0; uint8_t b[3] = {0, 0, 0}; bool setup = false, gate = false; int off = 0; };

// audio thread -> sender thread
class Ring
{
public:
    static constexpr uint32_t N = 4096;
    void push(const Out& o) { const uint32_t w = w_.load(std::memory_order_relaxed); if (w - r_.load(std::memory_order_acquire) < N) { q_[w & (N - 1)] = o; w_.store(w + 1, std::memory_order_release); } }
    const Out* front() const { const uint32_t r = r_.load(std::memory_order_relaxed); return r == w_.load(std::memory_order_acquire) ? nullptr : &q_[r & (N - 1)]; }
    void pop() { r_.store(r_.load(std::memory_order_relaxed) + 1, std::memory_order_release); }
private:
    Out q_[N]; std::atomic<uint32_t> w_{0}, r_{0};
};

// what we sent comes back when the track listens to our port: every message is dropped once within 0.4 s
class Echo
{
public:
    void sent(const uint8_t* b, double clock) { E& e = e_[w_++ & 255]; e.k = key(b); e.t = clock; e.on = true; }
    bool isEcho(const uint8_t* b, double clock, double sr)
    {
        const uint32_t k = key(b);
        for (uint32_t i = 0; i < 256; ++i) { E& e = e_[(w_ + i) & 255]; if (e.on && e.k == k && clock - e.t < 0.4 * sr) { e.on = false; return true; } }
        return false;
    }
    void clear() { for (E& e : e_) e.on = false; }
private:
    static uint32_t key(const uint8_t* b)              // channel-blind; note off = note on with 0
    {
        const int st = b[0] & 0xF0; const bool off = st == 0x80 || (st == 0x90 && b[2] == 0);
        return (uint32_t)(st == 0x80 ? 0x90 : st) << 16 | (uint32_t)(b[1] & 127) << 8 | (uint32_t)(off ? 0 : st == 0x90 ? 1 : b[2] & 127);
    }
    struct E { uint32_t k = 0; double t = -1e12; bool on = false; };
    E e_[256]; uint32_t w_ = 0;
};

// the take that is kept for the MIDI file (sender thread + screen, guarded by the owner's mutex)
class Take
{
public:
    // a new take begins after 4 s without anything, or when the song starts again
    void add(const Out& o)
    {
        if (!ev_.empty() && !o.setup && o.sec - ev_.back().sec > 4.0) ev_.clear();
        if (o.setup && !ev_.empty() && o.sec - ev_.back().sec > 4.0) ev_.clear();
        if (ev_.size() < 400000) ev_.push_back(o);
    }
    void clear() { ev_.clear(); }
    bool empty() const { return ev_.empty(); }
    size_t size() const { return ev_.size(); }
    double seconds() const { return ev_.size() < 2 ? 0.0 : ev_.back().sec - ev_.front().sec; }
    int hands() const { int n = 0; for (const Out& o : ev_) if ((o.b[0] & 0xF0) == 0x90 && o.b[1] == kHand && o.b[2]) ++n; return n; }

    // standard MIDI file, one track, 960 ticks; song running: placed from the bar line, tempo = the song's
    // gates: the markers for track mute (note 115, sixteenths) under the whole take
    std::vector<uint8_t> midiFile(bool gates = false) const
    {
        std::vector<uint8_t> t;
        if (ev_.empty()) return t;
        const double bpm = ev_.front().bpm > 20.0f && ev_.front().bpm < 400.0f ? ev_.front().bpm : 120.0;
        const Out* anchor = nullptr; for (const Out& o : ev_) if (o.ppq >= 0.0) { anchor = &o; break; }
        double first = 0.0;                                            // beats of the first event after the bar line
        if (anchor != nullptr) { first = anchor->ppq - (anchor->sec - ev_.front().sec) * bpm / 60.0; first -= 4.0 * std::floor((first - kLag * bpm / 60.0) / 4.0); }
        else first = kLag * bpm / 60.0;
        auto var = [&](uint32_t v) { uint8_t b[5]; int n = 0; b[n++] = v & 127; while (v >>= 7) b[n++] = 128 | (v & 127); while (n) t.push_back(b[--n]); };
        auto put = [&](std::initializer_list<int> l) { for (int x : l) t.push_back((uint8_t)x); };
        const uint32_t us = (uint32_t)std::lround(6.0e7 / bpm);
        put({0, 0xFF, 0x03, 8, 'S', 'K', 'R', 'A', 'T', 'C', 'H', 'A'});
        put({0, 0xFF, 0x51, 3, (int)(us >> 16 & 255), (int)(us >> 8 & 255), (int)(us & 255)});
        put({0, 0xFF, 0x58, 4, 4, 2, 24, 8});
        long long last = 0; bool held[128] = {};
        const double endBeat = first + (ev_.back().sec - ev_.front().sec) * bpm / 60.0;
        const long long lastGate = gates && anchor != nullptr ? (long long)std::ceil(endBeat / 4.0) * 16 : 0; long long gate = 0; bool gOn = false;
        auto gatesTo = [&](long long tick) {
            while (gate < lastGate && gate * 240 + (gOn ? 168 : 0) <= tick)
            { const long long t2 = gate * 240 + (gOn ? 168 : 0); var((uint32_t)(t2 - last)); last = t2; put({gOn ? 0x80 : 0x90, kGateNote, gOn ? 0 : 1}); if (gOn) ++gate; gOn = !gOn; }
        };
        for (const Out& o : ev_)
        {
            const double beats = first + (o.sec - ev_.front().sec - kLag) * bpm / 60.0;
            long long tick = (long long)std::llround(std::max(0.0, beats) * 960.0); if (tick < last) tick = last;
            gatesTo(tick);
            var((uint32_t)(tick - last)); last = tick; put({o.b[0] & 0xF0, o.b[1], o.b[2]});        // the file: channel 1, so it lands on the track it is dropped on
            if ((o.b[0] & 0xE0) == 0x80) held[o.b[1] & 127] = (o.b[0] & 0xF0) == 0x90 && o.b[2] != 0;
        }
        gatesTo(1LL << 40);
        for (int n = 0; n < 128; ++n) if (held[n]) { var(n == 0 ? 0 : 1); put({0x80, n, 0}); }
        put({0, 0xFF, 0x2F, 0});
        std::vector<uint8_t> f = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 960 >> 8, 960 & 255, 'M', 'T', 'r', 'k',
                                  (uint8_t)(t.size() >> 24), (uint8_t)(t.size() >> 16), (uint8_t)(t.size() >> 8), (uint8_t)t.size()};
        f.insert(f.end(), t.begin(), t.end());
        return f;
    }
private:
    std::vector<Out> ev_;
};

} // namespace skrtake

// skr_phonecurve.h - the path of a finger, rebuilt from its samples (SKRATCHA Desktop, phone web app).
// The phone samples the finger 60-120 times a second and stamps every sample with its own clock. The connection layer
// (skr_phone.cpp) turns that stamp into a play time a little in the future, so the network's jitter is gone when the
// audio gets there. This class draws a smooth line through the samples: position AND speed are continuous (cubic
// Hermite), so the pitch of the scratch has no steps. If samples are missing it keeps the last speed, fading out, and
// joins the next real sample without a jump. Audio thread only: no allocation, no locks.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace skrdesk {

struct PhoneEvent
{
    double t = 0.0;       // play time in ns (steadyNs clock); 0 = at once
    double v = 0.0;       // turns since the finger went down / fader 0..1 / a number
    int kind = 0;
};
enum PhoneKind
{
    kPhDown = 10, kPhMove = 11, kPhUp = 12,                 // the hand
    kPhFade = 13, kPhFadeJump = 14, kPhCut = 15,            // crossfader (glides / jumps), CUT (1 = on)
    kPhFire = 20, kPhCue, kPhSetCue, kPhPlay, kPhReverse, kPhSlip, kPhDeck, kPhSpeed, kPhStyle,  // keys: at once
    kPhSet = 40                                             // a parameter: v = index, t = value
};

template <int N> struct PhoneFifo                            // audio thread's own queue
{
    PhoneEvent e[N]; uint32_t r = 0, w = 0;
    bool empty() const { return r == w; }
    int size() const { return (int)(w - r); }
    void push(const PhoneEvent& x) { if (w - r < (uint32_t)N) e[w++ & (N - 1)] = x; }
    const PhoneEvent& at(int i) const { return e[(r + (uint32_t)i) & (N - 1)]; }
    void pop() { ++r; }
    void clear() { r = w; }
};

class PhoneCurve
{
public:
    void start(double t) { t0_ = t1_ = lt_ = t; x0_ = x1_ = lx_ = 0.0; v0_ = v1_ = 0.0; s_ = 0.0; dtPrev_ = 0.0; lt2_ = t; lx2_ = s2_ = dt2_ = 0.0; seg_ = false; x_ = 0.0; v_ = 0.0; last_ = t; }

    // position in turns at time t (ns, rising); q = the hand's queue: its front may hold the next samples
    template <int N> double at(double t, PhoneFifo<N>& q)
    {
        const double step = std::max(0.0, t - last_); last_ = t;
        while (true)
        {
            if (seg_ && t < t1_)
            {
                const double h = t1_ - t0_, u = (t - t0_) / h, u2 = u * u, u3 = u2 * u;
                x_ = (2 * u3 - 3 * u2 + 1) * x0_ + (u3 - 2 * u2 + u) * h * v0_ + (-2 * u3 + 3 * u2) * x1_ + (u3 - u2) * h * v1_;
                v_ = ((6 * u2 - 6 * u) * (x0_ - x1_)) / h + (3 * u2 - 4 * u + 1) * v0_ + (3 * u2 - 2 * u) * v1_;
                return x_;
            }
            if (seg_) { x_ = x1_; v_ = v1_; seg_ = false; t0_ = t1_; }
            if (q.empty() || q.at(0).kind != kPhMove) break;
            const PhoneEvent k = q.at(0); q.pop();
            // slope at the new sample: from the last three (a parabola), or centred if the next one is already here
            // (a sample less than 5 ms after the last one replaces it: a speed measured over so short a time is noise)
            if (k.t - lt_ < 5.0e6 && lt2_ < lt_) { lt_ = lt2_; lx_ = lx2_; s_ = s2_; dtPrev_ = dt2_; }
            const double dt = std::max(5.0e6, k.t - lt_), s = (k.v - lx_) / dt;
            double v1 = dtPrev_ > 0.0 ? s + (s - s_) * dt / (dt + dtPrev_) : s;
            if (!q.empty() && q.at(0).kind == kPhMove && q.at(0).t > k.t + 1.0e5)
            {
                const double d2 = q.at(0).t - k.t, s2 = (q.at(0).v - k.v) / d2;
                v1 = (s * d2 + s2 * dt) / (dt + d2);
            }
            if (s * s_ <= 0.0 && std::fabs(s) < 1.0e-12) v1 = 0.0;                 // the finger rests: no overshoot
            else if (std::fabs(v1) > 3.0 * std::fabs(s) && std::fabs(v1) > 3.0 * std::fabs(s_)) v1 = s;
            v1 = std::max(-kTop, std::min(kTop, v1));
            lt2_ = lt_; lx2_ = lx_; s2_ = s_; dt2_ = dtPrev_;
            lt_ = k.t; lx_ = k.v; s_ = s; dtPrev_ = dt;
            if (k.t <= t && !q.empty() && q.at(0).kind == kPhMove) continue;       // late, and a newer one is here
            const double from = std::max(t - step, t0_);
            t0_ = from; x0_ = x_; v0_ = v_;
            t1_ = std::max(k.t, from + (k.t <= t ? 4.0e6 : 2.0e6)); x1_ = k.v; v1_ = v1;                // late: join it within 4 ms
            seg_ = true;
        }
        // nothing to go to: the last speed fades within a few ms (a lost packet, or the finger is about to rest)
        x_ += v_ * step; v_ *= std::exp(-step / 1.2e7);
        t0_ = t;
        return x_;
    }
    double speed() const { return v_; }

private:
    double t0_ = 0, t1_ = 0, x0_ = 0, x1_ = 0, v0_ = 0, v1_ = 0, x_ = 0, v_ = 0, last_ = 0;
    static constexpr double kTop = 1.0e-8;                    // 10 turns a second: no hand is faster
    double lt2_ = 0, lx2_ = 0, s2_ = 0, dt2_ = 0;
    double lt_ = 0, lx_ = 0, s_ = 0, dtPrev_ = 0;
    bool seg_ = false;
};

} // namespace skrdesk

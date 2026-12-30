    // skr_take_engine.inc - inside class SKRATCHA: record and play takes (skr_take.h). The same file in both repos.
    // takeBlock() at the block start, takeSample() before every output sample, takeMidi() for every host message.
public:
    // for the shell / the reporter (not the audio thread)
    skrtake::Ring takeRing;
#if defined(SKR_DESKTOP)
    skrtake::Ring takeRing2;                             // the same for the plug-in's own MIDI output
#endif
    std::atomic<int> takeBack{0};                        // so many of our own messages came back over the track
    std::atomic<int> takeBlockN{512};
    std::atomic<bool> takeSend{true};                    // MIDI AUFNAHME on
private:
    struct TkIn { double t = 0.0; int kind = 0; double v = 0.0, pos = -1.0; };      // kind: a take note number, or 1000 + CC, negative = note off
    enum { kTkFader = 1000 + skrtake::kCcFader, kTkPitch = 1000 + skrtake::kCcPitch, kTkVol = 1000 + skrtake::kCcVol };
    TkIn tkIn_[1024]; uint32_t tkR_ = 0, tkW_ = 0;
    skrdesk::PhoneFifo<1024> tkKnots_;
    skrdesk::PhoneCurve tkCurve_;
    skrtake::Echo tkEcho_;
    bool tkHand_ = false, tkNote_ = false, tkPosNew_ = false, tkCutTake_ = false, tkCutHost_ = false;
    struct TakeMute { bool& m; bool was; explicit TakeMute(bool& x) : m(x), was(x) { m = true; } ~TakeMute() { m = was; } };
    bool tkMute_ = false, tkHoldHost_ = false, tkDup_ = false, tkFirst_ = false;
    int tkAt_ = 0, tkRest_ = 0;
    double tkKnotT_ = -1.0e12, tkKnotV_ = 0.0;
    int tkPb_ = 0, tkRef_ = 0, tkPosHi_ = 0, tkPosLo_ = 0, tkPosFine_ = 0;
    double tkBase_ = 0.0, tkTurns_ = 0.0, tkSeen_ = -1.0e12, tkLiveEnd_ = -1.0e12;
    // out
    bool tkOut_ = false, tkJump_ = false, tkOutCut_ = false, tkQuiet_ = true;
    int tkOutPb_ = 0, tkTick_ = 0;
    double tkX0_ = 0.0, tkNext_ = 0.0, tkSec0_ = 0.0, tkPpq_ = -1.0, tkBpm_ = 120.0, tkLast_ = -1.0e12;
    uint64_t tkNs0_ = 0;
    struct TkSnap { int deck = 0, play[2] = {0, 0}, rev[2] = {0, 0}, spd[2] = {0, 0}, slip = 0, fader = 0, pitch[2] = {64, 64}, vol[2] = {110, 110}; } tkS_;

    TkSnap takeRead()
    {
        TkSnap s;
        s.deck = getInt(kDeck) ? 1 : 0; s.slip = getBool(kSlip) ? 1 : 0;
        s.fader = mpc::clamp((int)std::lround(get(kXFader) * 1.27f), 0, 127);
        for (int d = 0; d < 2; ++d)
        {
            const DeckParams& P = deckP_[d];
            s.play[d] = getBool(P.play) ? 1 : 0; s.rev[d] = getBool(P.reverse) ? 1 : 0; s.spd[d] = getInt(P.speed) == 1 ? 1 : 0;
            s.pitch[d] = mpc::clamp((int)std::lround(64.0f + get(P.pitch) * 0.64f), 0, 127);
            s.vol[d] = mpc::clamp((int)std::lround((get(P.vol) + 40.0f) / 46.0f * 127.0f), 0, 127);
        }
        return s;
    }

    void takePut(int i, int a, int b, int c, bool setup = false)
    {
        if (tkQuiet_ || !takeSend.load(std::memory_order_relaxed)) return;
        const double clock = blockClock_ + i;
        if (!setup && clock - tkLast_ > 4.0 * sr_)
        {   // a new take: first how the deck stands
            tkLast_ = clock;
            const TkSnap s = takeRead(); const int d = s.deck;
            takePut(i, 0x90, d ? skrtake::kDeckB : skrtake::kDeckA, 100, true); takePut(i, 0x80, d ? skrtake::kDeckB : skrtake::kDeckA, 0, true);
            takePut(i, 0xB0, skrtake::kCcFader, s.fader, true); takePut(i, 0xB0, skrtake::kCcPitch, s.pitch[d], true); takePut(i, 0xB0, skrtake::kCcVol, s.vol[d], true);
            const int m = s.play[d] ? skrtake::kStart : skrtake::kStop;
            if (!((a & 0xF0) == 0x90 && (b == skrtake::kStart || b == skrtake::kStop))) { takePut(i, 0x90, m, 100, true); takePut(i, 0x80, m, 0, true); }
        }
        tkLast_ = clock;
        skrtake::Out o;
        o.b[0] = (uint8_t)(a | skrtake::kChannel); o.b[1] = (uint8_t)b; o.b[2] = (uint8_t)c; o.setup = setup;
        o.ns = tkNs0_ + (uint64_t)(i / sr_ * 1.0e9); o.sec = clock / sr_; o.bpm = (float)tkBpm_; o.ppq = tkPpq_ >= 0.0 ? tkPpq_ + i / sr_ * tkBpm_ / 60.0 : -1.0;
        tkEcho_.sent(o.b, clock);
        o.off = i;
        takeRing.push(o);
#if defined(SKR_DESKTOP)
        takeRing2.push(o);
#endif
    }
    void takeHit(int i, int note) { takePut(i, 0x90, note, 100); takePut(i, 0x80, note, 0); }

    // changes made on the screen, by the phone, by the SC6000M; changes the host made by notes are only taken note of
    void takeChanges(int i, bool emit)
    {
        const TkSnap n = takeRead(); const int d = n.deck;
        if (emit)
        {
            if (n.deck != tkS_.deck) takeHit(i, d ? skrtake::kDeckB : skrtake::kDeckA);
            if (n.spd[d] != tkS_.spd[d]) takeHit(i, n.spd[d] ? skrtake::k45 : skrtake::k33);
            if (n.play[d] != tkS_.play[d]) takeHit(i, n.play[d] ? skrtake::kStart : skrtake::kStop);
            if (n.rev[d] != tkS_.rev[d]) takePut(i, n.rev[d] ? 0x90 : 0x80, skrtake::kRev, n.rev[d] ? 100 : 0);
            if (n.slip != tkS_.slip) takePut(i, n.slip ? 0x90 : 0x80, skrtake::kSlip, n.slip ? 100 : 0);
            if (n.fader != tkS_.fader) takePut(i, 0xB0, skrtake::kCcFader, n.fader);
            if (n.pitch[d] != tkS_.pitch[d]) takePut(i, 0xB0, skrtake::kCcPitch, n.pitch[d]);
            if (n.vol[d] != tkS_.vol[d]) takePut(i, 0xB0, skrtake::kCcVol, n.vol[d]);
        }
        tkS_ = n;
    }

    void takeReset()
    {
        tkR_ = tkW_; tkKnots_.clear(); tkEcho_.clear(); tkHand_ = tkNote_ = tkPosNew_ = tkCutTake_ = tkCutHost_ = tkOut_ = tkOutCut_ = tkJump_ = false;
        tkPb_ = tkRef_ = 0; tkQuiet_ = true; tkS_ = takeRead(); tkTick_ = 0;
    }

    void takeBlock(const mpc::ProcessContext& ctx)
    {
        tkNs0_ = (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        takeBlockN.store(ctx.numFrames, std::memory_order_relaxed);
        const mpc::Transport& T = ctx.transport;
        tkBpm_ = T.valid && T.tempoValid && T.bpm > 20.0 ? T.bpm : 120.0;
        tkPpq_ = T.valid && T.playing && T.ppqValid ? T.ppqPos : -1.0;
        if (tkQuiet_ && ++tkTick_ * ctx.numFrames > (int)(0.5 * sr_)) { tkQuiet_ = false; tkS_ = takeRead(); }   // a loading project is not a performance
        takeChanges(0, true);
    }

    // a hand that the host does not record by itself (it does record pads and the strip)
    bool takeIsLive(const Deck& D)
    {
        if (!D.handActive) return false;
        if (handSrc_ == kSrcJog)
        {   // the SC6000M's running motor is not a hand
            if (scActive() && getInt(kPlatMode) == 1) return scTouchSeen_ ? scTouch_[activeDeck_] : !platFree_[activeDeck_];
            return true;
        }
        if (handSrc_ == kSrcPad) return !tkHoldHost_;
#if defined(SKR_DESKTOP)
        if (handSrc_ == kSrcPhone) return true;
#endif
        return handSrc_ == kSrcTouch;
    }
    void takePos(int i, double x, const Record& r)
    {
        double f = x / (double)r.length; f -= std::floor(f);
        const int p = mpc::clamp((int)std::lround(f * 2097152.0), 0, 2097151);           // 21 bit: exact also in a whole song
        takePut(i, 0xB0, skrtake::kCcPos, p >> 14); takePut(i, 0xB0, skrtake::kCcPosLo, (p >> 7) & 127); takePut(i, 0xB0, skrtake::kCcPosFine, p & 127);
    }

    void takeSample(int i)
    {
        const double c = blockClock_ + i;
        tkAt_ = i;
        if (!cutHeld_) tkCutHost_ = false;
        if (!padHold_) tkHoldHost_ = false;
        // ---- play ----
        while (tkR_ != tkW_ && tkIn_[tkR_ & 1023].t <= c) { const TkIn e = tkIn_[tkR_++ & 1023]; takeApply(e, i); }
        Deck& D = deck_[activeDeck_];
        if (tkHand_)
        {
            if (!D.handActive || handSrc_ != kSrcTake) tkHand_ = false;          // a real hand took over
            else
            {
                if (!tkDup_ && c - tkKnotT_ > 0.032 * sr_)
                {   // the line has ended without a second point: the record comes to rest exactly at the last one
                    skrdesk::PhoneEvent h; h.kind = skrdesk::kPhMove; h.t = (c + 0.006 * sr_) * 1.0e9 / sr_; h.v = tkKnotV_;
                    tkKnots_.push(h); tkDup_ = true;
                }
                tkTurns_ = tkCurve_.at(c * 1.0e9 / sr_, tkKnots_);
                D.rawTarget = D.handTarget = tkBase_ + tkTurns_ * D.samplesPerRev; D.interpLeft = 0; idleSamples_ = 0;
            }
        }
        // ---- record ----
        const bool live = takeIsLive(D);
        if (tkOut_ && (!live || tkJump_)) { takePut(i, 0x80, skrtake::kHand, 0); takePut(i, 0xE0, 0, 64); tkOut_ = false; tkLiveEnd_ = c; }
        tkJump_ = false;
        if (live && !tkOut_)
        {
            const Record* r = recOf(D);
            if (r != nullptr && r->length > 0 && !D.live) takePos(i, D.x, *r);
            takePut(i, 0xE0, 0, 64); takePut(i, 0x90, skrtake::kHand, 100);
            tkOut_ = true; tkX0_ = D.x; tkOutPb_ = 0; tkNext_ = c + skrtake::kKnotSec * sr_;
        }
        else if (live && c >= tkNext_)
        {
            tkNext_ = c + skrtake::kKnotSec * sr_;
            const double b = (D.x - tkX0_) / std::max(1.0, D.samplesPerRev) / skrtake::kBendTurns * 8192.0;
            const int pb = (int)std::lround(b);
            if (pb > 8191 || pb < -8192) tkJump_ = true;                          // more than two turns: the hand re-grips
            else if (pb != tkOutPb_) { takePut(i, 0xE0, (pb + 8192) & 127, (pb + 8192) >> 7); tkOutPb_ = pb; tkRest_ = 0; }
            else if (tkRest_ < 1) { ++tkRest_; takePut(i, 0xE0, (pb + 8192) & 127, (pb + 8192) >> 7); }     // the last point twice: here it rests
        }
        const bool cut = (cutHeld_ && !tkCutHost_ && !tkCutTake_) || cutLatchOn_;
        if (cut != tkOutCut_) { tkOutCut_ = cut; takePut(i, cut ? 0x90 : 0x80, skrtake::kCut, cut ? 100 : 0); }
        if ((i & 127) == 127) takeChanges(i, true);
    }

    void takeApply(const TkIn& e, int i)
    {
        Deck& D = deck_[activeDeck_];
        const DeckParams& P = deckP_[activeDeck_];
        const TakeMute mute(tkMute_);
        switch (e.kind)
        {
            case skrtake::kHand:
            {
                while (!tkKnots_.empty() && tkKnots_.at(0).kind == skrdesk::kPhMove) tkKnots_.pop();
                if (!tkKnots_.empty()) tkKnots_.pop();                                    // the mark: this hand's points follow
                if (D.handActive && handSrc_ != kSrcTake) break;                          // your own hand is on it
                if (teacher_.running && teacher_.demo) break;
                const Record* r = recOf(D);
                if (e.pos >= 0.0 && r != nullptr && r->length > 0 && !D.live)
                {
                    const double len = (double)r->length;
                    double to = e.pos * len + len * std::floor(D.x / len); if (to - D.x > 0.5 * len) to -= len; else if (D.x - to > 0.5 * len) to += len;
                    if (std::fabs(to - D.x) > 0.0015 * r->sampleRate) jumpTo(D, to);
                }
                grab(kSrcTake); anchorSrc_ = kSrcTake; tkHand_ = true; tkTurns_ = 0.0;
                { const double tau = std::max(8.0, skrtake::kTau * sr_); D.springK = 1.0 / (tau * tau); D.springD = 2.0 / tau; }
                D.rawTarget = D.handTarget = D.x; D.interpLeft = 0; tkBase_ = D.x;
                tkCurve_.start(e.t * 1.0e9 / sr_);
                break;
            }
            case -skrtake::kHand:
                if (!tkHand_) break;
                if (tkR_ != tkW_) { const TkIn& n = tkIn_[tkR_ & 1023]; if (n.kind == skrtake::kHand && n.t - e.t < 0.004 * sr_) break; }   // re-grip
                tkHand_ = false; letGo(D); break;
            case skrtake::kCut:  tkCutTake_ = true; cutHeld_ = true; cutDeck_ = activeDeck_; break;
            case -skrtake::kCut: if (tkCutTake_) { tkCutTake_ = false; cutHeld_ = false; } break;
            case skrtake::kStart: setFromAudio(P.play, 1.0f); break;
            case skrtake::kStop:  setFromAudio(P.play, 0.0f); break;
            case skrtake::kDeckA: setFromAudio(kDeck, 0.0f); break;
            case skrtake::kDeckB: setFromAudio(kDeck, 1.0f); break;
            case skrtake::kCue:
            {
                const Record* r = recOf(D);
                jumpTo(D, e.pos >= 0.0 && r != nullptr && r->length > 0 ? e.pos * (double)r->length : D.cue[D.cur]);
                if (tkHand_) tkBase_ = D.x - tkTurns_ * D.samplesPerRev;
                cueFlash_ = (int)(0.15 * sr_); break;
            }
            case skrtake::kRev:   setFromAudio(P.reverse, 1.0f); break;
            case -skrtake::kRev:  setFromAudio(P.reverse, 0.0f); break;
            case skrtake::kSlip:  setFromAudio(kSlip, 1.0f); break;
            case -skrtake::kSlip: setFromAudio(kSlip, 0.0f); break;
            case skrtake::k33:    setFromAudio(P.speed, 0.0f); break;
            case skrtake::k45:    setFromAudio(P.speed, 1.0f); break;
            case kTkFader: setFromAudio(kXFader, (float)(e.v / 1.27)); takeFader(); break;
            case kTkPitch: setFromAudio(P.pitch, e.v == 64.0 ? 0.0f : mpc::clamp((float)((e.v - 64.0) / 0.64), -100.0f, 100.0f)); break;
            case kTkVol:   setFromAudio(P.vol, (float)(e.v / 127.0 * 46.0 - 40.0)); break;
            default:
                if (e.kind >= skrtake::kSample && e.kind < skrtake::kSample + kSlots)
                {
                    const bool held = tkHand_;
                    fire(activeDeck_, e.kind - skrtake::kSample, true);
                    if (held) { grab(kSrcTake); anchorSrc_ = kSrcTake; tkBase_ = D.x - tkTurns_ * D.samplesPerRev; }
                }
                break;
        }
        refreshMotors();
        takeChanges(i, false);
    }

    // the crossfader at once, not at the next block
    void takeFader()
    {
        const float xf = get(kXFader) * 0.01f, xc = get(kXCurve) * 0.01f, lag = get(kXLag) * 0.01f;
        for (int d = 0; d < 2; ++d)
        {
            Deck& D = deck_[d];
            float open = d == 0 ? 1.0f - xf : xf;
            if (getBool(kHamster)) open = 1.0f - open;
            const float g = (getBool(deckP_[d].chan) ? 1.0f : 0.0f) * xfShape(open, xc, lag);
            D.audibleTarget = g; D.gainTarget = g * mpc::dsp::dbToGain(get(deckP_[d].vol)) * kStyleGain[D.style];
        }
    }

    // a message from the track; true = it belongs to a take (or is our own echo)
    bool takeMidi(const mpc::MidiEvent& ev)
    {
        const double c = eventClock_, due = c + skrtake::kPlayDelay * sr_;
        auto in = [&](int kind, double v = 0.0, double pos = -1.0) { if (tkW_ - tkR_ < 1024) { TkIn& e = tkIn_[tkW_++ & 1023]; e.t = due; e.kind = kind; e.v = v; e.pos = pos; } tkSeen_ = c; };
        const bool note = ev.isNoteOn() || ev.isNoteOff();
        const bool mine = ev.isPitchBend() || (note && skrtake::isTakeNote(ev.note()))
                        || (ev.isController() && (ev.controller() == skrtake::kCcFader || (ev.controller() >= skrtake::kCcPitch && ev.controller() <= skrtake::kCcPos) || ev.controller() == skrtake::kCcPosLo || ev.controller() == skrtake::kCcPosFine));
        if (!mine) return false;
        uint8_t b[3] = {ev.data[0], ev.data[1], ev.data[2]};
        if (tkEcho_.isEcho(b, c, sr_)) { takeBack.fetch_add(1, std::memory_order_relaxed); return true; }      // the track hears our port
        const bool own = tkOut_ || c - tkLiveEnd_ < 0.4 * sr_;                                 // your hand is on the record: the take's hand waits
        if (ev.isPitchBend())
        {
            tkPb_ = ev.pitchBend();
            if (own) return true;
            if (tkNote_)
            {
                if (tkFirst_) { tkFirst_ = false; if (std::abs(tkPb_ - tkRef_) > 1024 && std::abs(tkPb_) <= 1024) tkRef_ = 0; }   // the host left the middle position out
                skrdesk::PhoneEvent k; k.kind = skrdesk::kPhMove; k.v = (tkPb_ - tkRef_) / 8192.0 * skrtake::kBendTurns;
                const double gap = due - tkKnotT_, step = skrtake::kKnotSec * sr_;
                if (gap > 1.5 * step && (tkDup_ || gap > 0.060 * sr_))
                {   // the record stood until just now: the line stays flat up to here
                    skrdesk::PhoneEvent h = k; h.t = (due - step) * 1.0e9 / sr_; h.v = tkKnotV_; tkKnots_.push(h);
                }
                tkDup_ = k.v == tkKnotV_; tkKnotV_ = k.v; tkKnotT_ = due;
                k.t = due * 1.0e9 / sr_;
                tkKnots_.push(k); tkSeen_ = c;
                return true;
            }
            return c - tkSeen_ < 0.05 * sr_;                                                   // the bend back to the middle after a hand
        }
        if (ev.isController())
        {
            const int n = ev.controller(), v = ev.controllerValue();
            if (n == skrtake::kCcPos) { tkPosHi_ = v; tkPosLo_ = tkPosFine_ = 0; tkPosNew_ = true; }
            else if (n == skrtake::kCcPosFine) { tkPosFine_ = v; tkPosNew_ = true; }
            else if (n == skrtake::kCcPosLo) { tkPosLo_ = v; tkPosNew_ = true; }
            else in(1000 + n, v);
            return true;
        }
        const int n = ev.note();
        if (n == skrtake::kHand)
        {
            if (ev.isNoteOn())
            {
                if (own) return true;
                tkRef_ = tkPb_; tkNote_ = true; tkFirst_ = true; tkDup_ = false; tkKnotV_ = 0.0; tkKnotT_ = due;
                skrdesk::PhoneEvent m; m.kind = skrdesk::kPhDown; m.t = due * 1.0e9 / sr_; tkKnots_.push(m);
                in(n, 0.0, tkPosNew_ ? (tkPosHi_ * 16384 + tkPosLo_ * 128 + tkPosFine_) / 2097152.0 : -1.0); tkPosNew_ = false;
            }
            else if (tkNote_) { tkNote_ = false; in(-n); }
            return true;
        }
        if (ev.isNoteOn() && n == skrtake::kCue) { in(n, 0.0, tkPosNew_ ? (tkPosHi_ * 16384 + tkPosLo_ * 128 + tkPosFine_) / 2097152.0 : -1.0); tkPosNew_ = false; }
        else if (ev.isNoteOn()) in(n); else if (n == skrtake::kCut || n == skrtake::kRev || n == skrtake::kSlip) in(-n);
        return true;
    }

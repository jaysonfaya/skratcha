    // skr_host.inc - inside class SKRATCHA: START / STOP of the MPC or DAW, and track mute.
    // A plugin is never told that its track is muted: it only stops getting the track's notes. So SKRATCHA records a quiet
    // marker (note 115, sixteenths) into its track while you record. It remembers where markers are; when they do not come
    // although the song is there, the track is muted. Any other sign of life from the track, or your hand, ends the mute.
    enum { kGate = 115, kGateBits = 8192 };
    std::atomic<uint32_t> gates_[kGateBits / 32] = {};
    bool hostRun_ = false, hostSeen_ = false, trackMute_ = false, wasMuted_ = false; double hostPpq_ = -1.0; float muteGain_ = 1.0f;
    long gateGot_ = -1, gateSent_ = -1, gateStep_ = -1; bool gateOn_ = false; uint32_t gateCount_ = 0;
    std::atomic<bool> liveMuted_{false}, hostStopReq_{false};

    bool gateKnown(long s) const { return s >= 0 && s < kGateBits && (gates_[s >> 5].load(std::memory_order_relaxed) >> (s & 31) & 1u); }
    void gateLearn(long s) { if (s >= 0 && s < kGateBits) gates_[s >> 5].fetch_or(1u << (s & 31), std::memory_order_relaxed); }
    uint32_t seen_[kGateBits / 32] = {};                          // steps that have a marker for sure or were just written
    bool gateSeen(long s) const { return s >= 0 && s < kGateBits && (seen_[s >> 5] >> (s & 31) & 1u); }
    void gateNote(long s) { if (s >= 0 && s < kGateBits) seen_[s >> 5] |= 1u << (s & 31); }
    void gateForget() { for (auto& g : gates_) g.store(0, std::memory_order_relaxed); trackMute_ = wasMuted_ = false; }

    void hostStop()
    {
        for (int d = 0; d < 2; ++d) if (getBool(deckP_[d].play)) setFromAudio(deckP_[d].play, 0.0f);
        previewPlaying_ = false; if (getBool(kBrPreview)) previewDoneFlag_ = true;
    }

    // block start: the MPC's / DAW's PLAY and STOP move the record
    void hostBlock(const mpc::ProcessContext& ctx)
    {
        const mpc::Transport& T = ctx.transport;
        const bool run = T.valid && T.playing;
        const double ppq = T.valid && T.ppqValid ? T.ppqPos : -1.0;
        bool allOff = false; for (int i = 0; i < ctx.numMidiEvents; ++i) if (ctx.midi[i].isAllNotesOff()) allOff = true;
        if (hostSeen_ && getBool(kHostPlay))
        {
            if (run && !hostRun_)
            {
                Deck& D = deck_[activeDeck_]; const DeckParams& P = deckP_[activeDeck_];
                if (ppq >= 0.0 && ppq < 0.1 && !D.handActive && !getBool(P.play)) { const TakeMute m(tkMute_); jumpTo(D, D.cue[D.cur]); }     // PLAY START: from the top
                setFromAudio(P.play, 1.0f);
            }
            // STOP, also STOP while the song stands (the MPC goes back to the start / silences everything)
            else if (!run && (hostRun_ || allOff || (hostPpq_ > 0.01 && ppq >= 0.0 && ppq < 0.001))) hostStop();
            if (run != hostRun_) { refreshMotors(); takeChanges(0, false); }
        }
        const bool begins = run && !hostRun_;
        hostRun_ = run; hostSeen_ = true; hostPpq_ = ppq;

        // ---- track mute ----
        const long step = run && ppq >= 0.0 ? (long)std::floor(ppq * 4.0) : -1;
        const double frac = step >= 0 ? ppq * 4.0 - (double)step : 0.0;
        if (!getBool(kTrackMute) || step < 0) { trackMute_ = false; if (gateOn_) gateSend(false); }
        else
        {
            if (begins && wasMuted_ && gateKnown(step)) trackMute_ = true;            // muted when it stopped: silent from the first beat
            if (T.recording) trackMute_ = false;
            else if (frac > 0.6 && gateKnown(step) && gateGot_ != step && gateStep_ == step) trackMute_ = wasMuted_ = true;
            // write the markers while recording (not where the track already plays some)
            if (T.recording && takeSend.load(std::memory_order_relaxed))
            {
                if (step != gateSent_ && gateGot_ != step && (gateSeen(step) || gateKnown(step) ? frac > 0.3 : true) && frac < 0.6) { if (gateOn_) gateSend(false); gateSend(true); gateSent_ = step; gateNote(step); }
                else if (gateOn_ && frac > 0.7) gateSend(false);
            }
            else if (gateOn_) gateSend(false);
        }
        gateStep_ = step;
        liveMuted_.store(trackMute_, std::memory_order_relaxed);
    }
    void gateSend(bool on)
    {
        gateOn_ = on; if (on) ++gateCount_;
        skrtake::Out o; o.b[0] = (uint8_t)((on ? 0x90 : 0x80) | skrtake::kChannel); o.b[1] = kGate; o.b[2] = on ? 1 : 0; o.gate = true;
        o.ns = tkNs0_; o.sec = blockClock_ / sr_;
        tkEcho_.sent(o.b, blockClock_); takeRing.push(o);
#if defined(SKR_DESKTOP)
        takeRing2.push(o);
#endif
    }
    // true = a marker, nothing else to do
    bool hostGate(const mpc::MidiEvent& ev, const mpc::ProcessContext& ctx)
    {
        if (!(ev.isNoteOn() || ev.isNoteOff()) || ev.note() != kGate) return false;
        if (ev.isNoteOn() && ctx.transport.valid && ctx.transport.playing && ctx.transport.ppqValid)
        {
            const double p = ctx.transport.ppqPos + ev.sampleOffset / sr_ * tkBpm_ / 60.0;
            const long s = (long)std::floor(p * 4.0 + 0.05);
            gateGot_ = s; gateNote(s); trackMute_ = wasMuted_ = false;
            if (!ctx.transport.recording) gateLearn(s);                  // only what the track really plays counts
        }
        return true;
    }
    void hostAliveTake() {}                                       // our own echo or the take: nothing new
    void hostAlive() { if (trackMute_) gateForget(); }           // something else from the track, or a hand: not muted after all
    float muteStep() { const float t = trackMute_ ? 0.0f : 1.0f, k = (float)(1.0 / (0.006 * sr_)); muteGain_ += mpc::clamp(t - muteGain_, -k, k); return muteGain_; }

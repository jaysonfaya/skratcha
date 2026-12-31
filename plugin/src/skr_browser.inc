    // skr_browser.inc - inside class SKRATCHA: the 3.2 browser. One list (folders, songs, snippets below their song), the eight
    // pads beside it, a finger that taps, scrolls and carries sounds onto pads, and the editor for the sound of a pad.
    // Everything here runs on the reporter thread (15 ms), the lists come from the scanner thread.
    enum { kRows = 8, kEdCols = 100, kEdH = 22,
           kRiNone = 0, kRiFolder, kRiDrive, kRiSound, kRiSong, kRiSongOpen, kRiPart, kRiVocal };
    struct Row { int kind = 0; std::string text, info, path; int group = -1; };
    // guarded by textMutex_
    std::vector<DirEntry> navDirs_;
    std::vector<std::string> navSounds_;                 // whole paths
    std::vector<skrgrp::Group> navGroups_;
    std::set<std::string> navOpen_;                      // songs that show their snippets
    std::vector<Row> rows_;
    std::string selPath_, prevSpec_, brHelp_ = "SOUND ANTIPPEN = HOEREN", edTxt_[4];
    std::map<std::string, int> topMemo_;
    std::atomic<int> rowTop_{0}, prevGen_{0};
    std::atomic<int> deskFinger_{0}, deskScroll_{0};     // the mouse (desktop) or a finger on the phone: down 1 / 0; wheel rows
    std::atomic<bool> deskStart_{false};                 // ... it has just come down
    std::atomic<float> prevSec_{-1.0f}, deckSec_{-1.0f}; // where it sounds: preview, record of the active deck (seconds)
    double prevBase_ = 0.0;                              // reporter: where in the song the preview began
    std::mutex edMutex_;
    std::shared_ptr<const Song> edSong_;                 // the song in the editor (loader -> reporter)
    std::string edWant_;                                 // guarded by edMutex_
    std::atomic<bool> edFail_{false};

    static std::string kindOf(const std::string& p) { const size_t k = p.find_last_of('.'); std::string s = k == std::string::npos ? "" : p.substr(k + 1); for (char& c : s) c = (char)std::toupper((unsigned char)c); return s; }
    // call with textMutex_ held
    void buildRows()
    {
        rows_.clear();
        const bool voc = !cwd_.empty() && cwd_[0] == '@', deep = getBool(kSubFolders);
        for (const DirEntry& e : navDirs_)
        {
            Row r; r.kind = e.path.rfind("@voc", 0) == 0 ? kRiVocal : e.kind == 2 ? kRiDrive : kRiFolder;
            r.text = e.name; for (char& c : r.text) if ((unsigned char)c < 128) c = (char)std::toupper((unsigned char)c);
            r.info = r.kind == kRiVocal ? "SAMMLUNG" : e.kind == 2 ? "LAUFWERK" : "ORDNER"; r.path = e.path; rows_.push_back(r);
        }
        for (size_t g = 0; g < navGroups_.size(); ++g)
        {
            const skrgrp::Group& G = navGroups_[g];
            Row r; r.group = (int)g;
            const std::string& p = navSounds_[(size_t)(G.whole >= 0 ? G.whole : G.parts[0])];
            std::string dir = fileOf(skrgrp::dirPart(p)); for (char& c : dir) if ((unsigned char)c < 128) c = (char)std::toupper((unsigned char)c);
            if (G.parts.empty()) { r.kind = kRiSound; r.path = p; r.text = displayName(fileOf(p), 30); r.info = voc || deep ? dir : kindOf(p); rows_.push_back(r); continue; }
            r.path = G.whole >= 0 ? p : "+" + p;
            r.text = displayName(G.name + ".x", 30);
            const bool open = navOpen_.count(r.path) != 0;
            r.kind = open ? kRiSongOpen : kRiSong;
            r.info = "GANZER SONG, " + std::to_string(G.parts.size()) + " SCHNIPSEL";
            rows_.push_back(r);
            if (!open) continue;
            int k = 0;
            for (int i : G.parts)
            {
                Row c; c.kind = kRiPart; c.group = (int)g; c.path = navSounds_[(size_t)i]; c.text = displayName(fileOf(c.path), 28);
                c.info = "SCHNIPSEL " + std::to_string(++k); rows_.push_back(c);
            }
        }
    }
    void showRows() { for (int r = 0; r < kRows; ++r) { bump(kBrRowT + r); bump(kBrRowI + r); } bump(kBrPath); bump(kBrInfo); rowsNew_.store(true); }
    std::atomic<bool> rowsNew_{true};

    // scanner thread: what is in the current place
    void navPublish(const std::string& cwd, const std::vector<DirEntry>& dirs, const std::vector<std::string>& sounds, bool searching)
    {
        std::vector<skrgrp::Group> g = skrgrp::group(sounds);
        {
            std::lock_guard<std::mutex> lk(textMutex_);
            if (cwd != cwd_) return;
            navDirs_ = dirs; navSounds_ = sounds; navGroups_ = std::move(g); filesSearching_ = searching;
            buildRows();
        }
        showRows();
    }
    void navScan(const std::string& cwd, std::vector<DirEntry> dirs)
    {
        dirs.erase(std::remove_if(dirs.begin(), dirs.end(), [](const DirEntry& e) { return e.kind == 0; }), dirs.end());
        std::vector<std::string> s;
        if (cwd.empty() || cwd == "@voc") { navPublish(cwd, dirs, s, cwd == "@voc" && vocBusy_.load()); return; }
        if (cwd[0] == '@')
        {
            const int c = std::atoi(cwd.c_str() + 5);
            { std::lock_guard<std::mutex> lk(vocMutex_); for (const skrvoc::Item& it : voc_) if (c == 0 || it.cat == c) s.push_back(it.path); }
            navPublish(cwd, {}, s, vocBusy_.load());
            return;
        }
        listWavs(cwd, s);
        const bool deep = getBool(kSubFolders) && cwd != "/";
        navPublish(cwd, dirs, s, deep);
        if (!deep) return;
        std::vector<std::pair<std::string, int>> q;
        for (const DirEntry& e : dirs) q.push_back({e.path, 1});
        auto last = std::chrono::steady_clock::now(); size_t shown = s.size();
        for (size_t i = 0; i < q.size() && s.size() < 20000; ++i)
        {
            if (listReq_.load() || stopThread_.load()) return;                     // somewhere else already
            const std::string d = q[i].first; const int depth = q[i].second;
            listWavs(d, s);
            if (depth < 8 && q.size() < 20000) for (const std::string& n : subDirs(d)) q.push_back({d + "/" + n, depth + 1});
            const auto now = std::chrono::steady_clock::now();
            if (s.size() != shown && now - last > std::chrono::milliseconds(700)) { shown = s.size(); navPublish(cwd, dirs, s, true); last = now; }
        }
        navPublish(cwd, dirs, s, false);
    }

    // ---- reporter ----
    // the touch field covers the list and the pads: 1236 x 500, the rows 62 apart, the pads at the right (tools/ui32.py)
    static constexpr float kFw = 1236.0f, kFh = 500.0f, kRowP = 62.0f, kListW = 618.0f, kArrowX = 540.0f, kPadX = 700.0f, kPadY = 58.0f, kPadPX = 134.0f, kPadPY = 128.0f, kPadW = 126.0f, kPadH = 120.0f;
    struct Gest { bool on = false, known = false, desk = false; int mode = 0, idle = 0, age = 0, row = -1, pad = -1, hover = -1; float x0 = 0, y0 = 0, x = 0, y = 0, lastY = 0, acc = 0, vel = 0; std::string path, name; };
    Gest ge_, gd_;                                       // browser field, editor field
    int brQuiet_ = 0, edQuiet_ = 0, tapTick_ = -1000, tapRow_ = -1, helpHold_ = 0;
    float rowVel_ = 0.0f, rowAcc_ = 0.0f, lastBrPos_ = -1.0f;
    bool edOpen_ = false, edDirty_ = false, edWait_ = false;
    int edDeck_ = 0, edSlot_ = 0, edFocus_ = 0, edDrag_ = 0, edStill_ = 0;
    double edIn_ = 0, edOut_ = 0, edV0_ = 0, edV1_ = 0, edDragBase_ = 0, edSeenLen_ = 0;
    int edCol_[kEdCols] = {};
    std::string edPath_;
    std::vector<float> edPeak_;                          // loudest sample of every 256 frames

    static int padAt(float x, float y)
    {
        const int c = (int)std::floor((x - kPadX) / kPadPX), r = (int)std::floor((y - kPadY) / kPadPY);
        if (c < 0 || c > 3 || r < 0 || r > 1 || x - kPadX - c * kPadPX > kPadW || y - kPadY - r * kPadPY > kPadH) return -1;
        return c + (r == 0 ? 4 : 0);
    }
    void help(const std::string& t, int ticks = 200) { helpHold_ = ticks; bool n; { std::lock_guard<std::mutex> lk(textMutex_); n = brHelp_ != t; brHelp_ = t; } if (n) bump(kBrHelp); }
    template <class N> void put(int p, float v, N& notify) { if (getInt(p) != (int)v) { set(p, v); notify(p); } }

    void preview(const std::string& spec, double base = 0.0)
    {
        { std::lock_guard<std::mutex> lk(textMutex_); prevSpec_ = spec; }
        prevBase_ = base; prevGen_.fetch_add(1);
        set(kBrPreview, 1.0f); bump(kBrPreview);
    }
    void slotWant(int d, int s, const std::string& spec, bool loading = true)
    {
        { std::lock_guard<std::mutex> lk(wantMutex_); want_[d][s] = spec; }
        if (loading) { std::lock_guard<std::mutex> lk(textMutex_); slotName_[d][s] = spec.empty() ? "-" : "LADE ..."; }
        bump(kANames + s); bump(kCName); bump(deckP_[d].names + s); bump(deckP_[d].name);
    }
    std::string slotSpec(int d, int s) { std::lock_guard<std::mutex> lk(wantMutex_); return want_[d][s]; }
    template <class N> void selectPad(int d, int s, N& notify) { set(deckP_[d].slot, (float)s); notify(deckP_[d].slot); }

    template <class N> void browserTick(int tick, N& notify)
    {
        const int d = mpc::clamp(getInt(kDeck), 0, 1);
        int slot = mpc::clamp(getInt(deckP_[d].slot), 0, kSlots - 1);
        auto tapped = [this](int p, float& last) { const float v = getNormalised(p); const bool t = v != last; last = v; return t; };
        static const bool first = true; (void)first;
        if (!tapsInit_) { tapsInit_ = true; for (int i = 0; i < 6; ++i) lastTap_[i] = getNormalised(tapParam(i)); lastSubs_ = getBool(kSubFolders); }
        // ---- keys ----
        const bool back = tapped(tapParam(0), lastTap_[0]), home = tapped(tapParam(1), lastTap_[1]), voc = tapped(tapParam(2), lastTap_[2]), clear = tapped(tapParam(3), lastTap_[3]);
        if (back || home || voc) go(voc ? "@voc" : home ? "" : up());
        if (getBool(kSubFolders) != lastSubs_) { lastSubs_ = getBool(kSubFolders); listReq_.store(true); }
        if (clear) { slotWant(d, slot, ""); help("PAD " + std::to_string(slot + 1) + " IST LEER"); }

        int n; { std::lock_guard<std::mutex> lk(textMutex_); n = (int)rows_.size(); }
        const int maxTop = std::max(0, n - kRows);
        auto scrollTo = [&](int t) { t = mpc::clamp(t, 0, maxTop); if (t != rowTop_.load()) { rowTop_.store(t); showRows(); } };

        if (topWant_ >= 0 && maxTop >= topWant_) { scrollTo(topWant_); topWant_ = -1; }        // back in a folder: where you were

        // ---- the finger ----
        Gest& g = ge_;
        const bool ended = fingerStep(g, kBrX, kBrY, kFw, kFh, brQuiet_, notify);
        if (g.on && g.age == 0)
        {
            g.mode = 0; g.hover = -1; g.lastY = g.y; g.acc = 0; g.pad = padAt(g.x, g.y); g.row = -1; g.path.clear(); rowVel_ = 0.0f; topWant_ = -1;
            if (g.x < kListW)
            {
                const int r = rowTop_.load() + (int)(g.y / kRowP);
                std::lock_guard<std::mutex> lk(textMutex_);
                if (g.y >= 0 && r >= 0 && r < (int)rows_.size() && (int)(g.y / kRowP) < kRows) { g.row = r; const Row& R = rows_[(size_t)r]; if (R.kind >= kRiSound && R.kind != kRiVocal) { g.path = R.path; g.name = R.text; } }
            }
            else if (g.pad >= 0) { g.path = slotSpec(d, g.pad); std::lock_guard<std::mutex> lk(textMutex_); g.name = slotName_[d][g.pad]; }
        }
        if (g.on || ended)
        {
            const float dx = g.x - g.x0, dy = g.y - g.y0;
            if (g.mode == 0 && (g.row >= 0 || g.pad >= 0))
            {
                // sideways = carry it, up / down = scroll; a long still hold also picks it up
                if (!g.path.empty() && std::fabs(dx) > 20.0f && (g.pad >= 0 || std::fabs(dx) > 0.7f * std::fabs(dy))) g.mode = 2;
                else if (g.pad >= 0 && !g.path.empty() && std::fabs(dy) > 24.0f) g.mode = 2;
                else if (g.row >= 0 && std::fabs(dy) > 12.0f) { g.mode = 1; g.lastY = g.y0; }
            }
            if (g.mode == 1)
            {
                const float dr = (g.lastY - g.y) / kRowP; g.lastY = g.y; g.acc += dr;
                rowVel_ = dr != 0.0f ? rowVel_ * 0.5f + dr * 0.5f / (float)std::max(1, std::min(g.idle + 1, 4)) : rowVel_ * 0.8f;
                const int st = (int)g.acc; if (st != 0) { g.acc -= (float)st; scrollTo(rowTop_.load() + st); }
            }
            if (g.mode == 2)
            {
                const int h = padAt(g.x, g.y);
                if (h != g.hover || g.age == 0) { g.hover = h; }
                help(h >= 0 ? "LOSLASSEN = AUF PAD " + std::to_string(h + 1) : "ZIEH ES AUF EIN PAD ...", 8);
            }
        }
        if (ended)
        {
            if (g.mode == 2 && g.hover >= 0 && !(g.pad == g.hover))
            {
                if (g.pad >= 0)
                {   // pad onto pad: they change places
                    const std::string a = slotSpec(d, g.pad), b = slotSpec(d, g.hover);
                    if (a.rfind("MEM:", 0) == 0 || b.rfind("MEM:", 0) == 0) help("DIESE AUFNAHME IST NUR IM SPEICHER");
                    else { slotWant(d, g.pad, b); slotWant(d, g.hover, a); help("PAD " + std::to_string(g.pad + 1) + " UND " + std::to_string(g.hover + 1) + " GETAUSCHT"); }
                }
                else { slotWant(d, g.hover, g.path); help("GELADEN AUF PAD " + std::to_string(g.hover + 1)); }
                selectPad(d, g.hover, notify); slot = g.hover;
            }
            else if (g.mode == 0 && g.pad >= 0)
            {
                selectPad(d, g.pad, notify); slot = g.pad;
                if (!g.path.empty() && !getBool(deckP_[d].play) && getBool(kAutoPreview) && g.path.rfind("MEM:", 0) != 0) preview(g.path, parseSpec(g.path).in * 1.0e-6);
                help(g.path.empty() ? "LEER: ZIEH EINEN SOUND HIERHER" : "BEARBEITEN = START UND ENDE SETZEN");
            }
            else if (g.mode == 0 && g.row >= 0) tapRow(g.row, g.x > kArrowX, tick, d, slot, notify);
            g.hover = -1; g.path.clear();
            if (g.mode != 1) rowVel_ = 0.0f;
            g.mode = 0;
        }
        if (!g.on && std::fabs(rowVel_) > 0.03f)
        {   // the list runs on
            rowAcc_ += rowVel_; rowVel_ *= 0.94f;
            const int st = (int)rowAcc_; if (st != 0) { rowAcc_ -= (float)st; const int t0 = rowTop_.load(); scrollTo(t0 + st); if (rowTop_.load() == t0) rowVel_ = 0.0f; }
        }
        const int wheel = deskScroll_.exchange(0); if (wheel != 0) { rowVel_ = 0.0f; scrollTo(rowTop_.load() + wheel); }
        // scroll bar
        if (std::fabs(getNormalised(kBrPos) - lastBrPos_) > 1e-4f) { if (lastBrPos_ >= 0.0f) { rowVel_ = 0.0f; scrollTo((int)std::lround((1.0f - getNormalised(kBrPos)) * maxTop)); } lastBrPos_ = getNormalised(kBrPos); }
        else { const float want = maxTop > 0 ? 1.0f - (float)mpc::clamp(rowTop_.load(), 0, maxTop) / (float)maxTop : 1.0f; if (std::fabs(want - lastBrPos_) > 0.004f) { setNormalised(kBrPos, want); lastBrPos_ = getNormalised(kBrPos); notify(kBrPos); } }
        if (rowTop_.load() > maxTop) scrollTo(maxTop);

        // ---- what the screen shows ----
        {
            int icon[kRows], sel = 0;
            {
                std::lock_guard<std::mutex> lk(textMutex_);
                for (int r = 0; r < kRows; ++r) { const int i = rowTop_.load() + r; icon[r] = i < (int)rows_.size() ? rows_[(size_t)i].kind : 0; if (icon[r] >= kRiSound && icon[r] != kRiVocal && rows_[(size_t)i].path == selPath_) sel = r + 1; }
            }
            for (int r = 0; r < kRows; ++r) put(kBrRowK + r, (float)icon[r], notify);
            put(kBrRowSel, (float)sel, notify);
            const bool carry = g.on && g.mode == 2;
            for (int p = 0; p < kSlots; ++p)
            {
                bool ld; { std::lock_guard<std::mutex> lk(textMutex_); ld = slotName_[d][p] == "LADE ..."; }
                put(kBpSt + p, carry ? (p == g.hover ? 2.0f : 4.0f) : ld ? 3.0f : p == slot ? 1.0f : 0.0f, notify);
            }
        }
        if (helpHold_ > 0 && --helpHold_ == 0)
        {
            bool have; { std::lock_guard<std::mutex> lk(textMutex_); have = !selPath_.empty(); }
            help(have ? "SOUND AUF EIN PAD ZIEHEN" : "SOUND ANTIPPEN = HOEREN", 0);
        }
        editTick(d, slot, notify);
    }

    bool tapsInit_ = false, lastSubs_ = false; float lastTap_[6] = {};
    static int tapParam(int i) { static const int p[6] = {kFolderBackTap, kBrHome, kVocals, kBpClear, kEdAll, kEdPlay}; return p[i]; }

    std::string up()
    {
        std::lock_guard<std::mutex> lk(textMutex_);
        if (cwd_.empty() || cwd_ == "@voc" || cwd_ == "/") return std::string();
        if (cwd_[0] == '@') return "@voc";
        if (isRootPath(cwd_)) return std::string();
        const size_t s = cwd_.find_last_of('/');
        return s == std::string::npos ? std::string() : s == 0 ? std::string("/") : cwd_.substr(0, s);
    }
    void go(const std::string& to)
    {
        {
            std::lock_guard<std::mutex> lk(textMutex_);
            if (to == cwd_) return;
            topMemo_[cwd_] = rowTop_.load();
            if (topMemo_.size() > 500) topMemo_.clear();
            const bool deeper = to.size() > cwd_.size();
            cwd_ = to; navDirs_.clear(); navSounds_.clear(); navGroups_.clear(); rows_.clear(); filesSearching_ = true;
            rowTop_.store(0); topWant_ = deeper ? -1 : (topMemo_.count(to) ? topMemo_[to] : -1);
        }
        rowVel_ = 0.0f;
        listReq_.store(true); showRows();
    }
    int topWant_ = -1;

    template <class N> void tapRow(int row, bool arrow, int tick, int d, int slot, N& notify)
    {
        Row R; { std::lock_guard<std::mutex> lk(textMutex_); if (row >= (int)rows_.size()) return; R = rows_[(size_t)row]; }
        if (R.kind == kRiFolder || R.kind == kRiDrive || R.kind == kRiVocal) { go(R.path); return; }
        if ((R.kind == kRiSong || R.kind == kRiSongOpen) && arrow)
        {
            { std::lock_guard<std::mutex> lk(textMutex_); if (!navOpen_.erase(R.path)) navOpen_.insert(R.path); buildRows(); }
            showRows(); return;
        }
        const bool twice = tapRow_ == row && tick - tapTick_ < 34;
        tapRow_ = row; tapTick_ = tick;
        { std::lock_guard<std::mutex> lk(textMutex_); selPath_ = R.path; }
        if (twice) { tapRow_ = -1; slotWant(d, slot, R.path); help("GELADEN AUF PAD " + std::to_string(slot + 1)); selectPad(d, slot, notify); return; }
        if (getBool(kAutoPreview)) preview(R.path);
        help("JETZT AUF EIN PAD ZIEHEN", 400);
    }

    // One finger on a field (two parameters). Rest position = 0 / 0, so the same place can be touched again.
    // true once, when the finger has gone. g.x / g.y are in pixels from the top left.
    template <class N> bool fingerStep(Gest& g, int px, int py, float w, float h, int& quiet, N& notify)
    {
        const float x = getNormalised(px), y = getNormalised(py);
        const bool there = x > 0.0005f || y > 0.0005f;
        if (!g.on) g.desk = deskFinger_.load() == 1 || (there && deskStart_.exchange(false));
        const bool desk = g.desk, real = desk || touch_.ok();
        const bool down = desk ? deskFinger_.load() == 1 : touch_.ok() && touch_.count() > 0;
        auto rest = [&] { setNormalised(px, 0.0f); setNormalised(py, 0.0f); notify(px); notify(py); };
        if (quiet > 0) { --quiet; if (there && !down) rest(); if (there && down) quiet = 0; else return false; }
        const float X = x * w, Y = (!desk && getInt(kTouchDir) == 1 ? y : 1.0f - y) * h;
        if (!g.on)
        {
            if (!there) return false;
            deskStart_.store(false);
            g.on = true; g.known = false; g.age = 0; g.idle = 0; g.x0 = g.x = X; g.y0 = g.y = Y;
            if (down) g.known = true;
            return false;
        }
        if (++g.age == 1 && !g.known) { g.x0 = X; g.y0 = Y; }          // both values have arrived now
        if (down) g.known = true;
        const bool moved = std::fabs(X - g.x) > 0.3f || std::fabs(Y - g.y) > 0.3f;
        if (moved && there) { g.x = X; g.y = Y; g.idle = 0; } else ++g.idle;
        const bool gone = real ? (g.known ? !down : g.age > 4) : g.idle > (g.mode == 0 ? 10 : 24);
        if (!gone) return false;
        g.on = false; quiet = 6; rest();
        return true;
    }

    // ---- the editor: the song of the chosen pad, start and end ----
    double edSec(double f) const { return f / std::max(1.0, edRate_); }
    double edRate_ = 44100.0;
    static std::string timeText(double s) { char b[24]; const int m = (int)(s / 60.0); std::snprintf(b, sizeof(b), "%d:%06.3f", m, s - m * 60.0); for (char* c = b; *c; ++c) if (*c == ',') *c = '.'; return b; }

    // the attack next to `at` (within +/- win frames), otherwise at itself
    double snapTo(const Song& s, double at, double win) const
    {
        const long n = (long)s.frames(), hop = std::max(1L, (long)(s.rate * 0.001));
        const long a = std::max(0L, (long)(at - win)), b = std::min(n - hop, (long)(at + win));
        if (b <= a + 4 * hop) return at;
        std::vector<float> e; for (long i = a; i < b; i += hop) { float v = 1.0e-4f; for (long k = i; k < i + hop; ++k) v = std::max(v, std::fabs(s.s[0][(size_t)k] / 32768.0f)); e.push_back(v); }
        double best = 2.5; long pos = -1;
        for (size_t i = 3; i < e.size(); ++i) { const float before = std::max({e[i - 1], e[i - 2], e[i - 3]}); if (e[i] < 0.02f) continue; const double q = e[i] / before; if (q > best) { best = q; pos = a + (long)i * hop; } }
        return pos < 0 ? at : (double)std::max(0L, pos - hop);
    }

    template <class N> void editTick(int d, int slot, N& notify)
    {
        const bool want = getBool(kEdit);
        auto text = [&](int i, const std::string& t) { bool n; { std::lock_guard<std::mutex> lk(textMutex_); n = edTxt_[i] != t; edTxt_[i] = t; } if (n) bump(kEdName + i); };
        const std::string spec = slotSpec(d, slot); const Spec sp = parseSpec(spec);
        const bool mem = spec.rfind("MEM:", 0) == 0;
        if (want && (!edOpen_ || edPath_ != sp.path || edSlot_ != slot || edDeck_ != d))
        {
            edOpen_ = true; edDeck_ = d; edSlot_ = slot; edPath_ = sp.path; edWait_ = true; edDirty_ = false; edFail_.store(false); edPeak_.clear();
            { std::lock_guard<std::mutex> lk(edMutex_); edWant_ = mem ? std::string() : sp.path; }
            text(0, "PAD " + std::to_string(slot + 1) + (sp.path.empty() ? "  LEER" : "  " + (mem ? sp.path.substr(4) : titleOf(sp.path))));
            for (int c = 0; c < kEdCols; ++c) { edCol_[c] = 0; put(kEdCol + c, 0.0f, notify); }
            text(1, sp.path.empty() ? "ZIEH ZUERST EINEN SOUND DARAUF" : mem ? "NUR IM SPEICHER" : "LADE DEN SONG ..."); text(2, ""); text(3, "");
        }
        if (!want) { if (edOpen_) { edCommit(); edOpen_ = false; edPath_.clear(); std::lock_guard<std::mutex> lk(edMutex_); edWant_.clear(); edSong_.reset(); } return; }
        std::shared_ptr<const Song> S; { std::lock_guard<std::mutex> lk(edMutex_); S = edSong_; }
        if (!S || S->path != edPath_ || edPath_.empty()) { if (edFail_.load()) text(1, "DATEI NICHT GEFUNDEN"); fingerStep(gd_, kEdX, kEdY, 1200.0f, 176.0f, edQuiet_, notify); return; }
        const double len = (double)S->frames();
        if (edWait_)
        {
            edWait_ = false; edRate_ = S->rate; edIn_ = std::min(len - 16.0, sp.in * 1.0e-6 * S->rate); edOut_ = sp.out > 0 ? std::min(len, sp.out * 1.0e-6 * S->rate) : len;
            edPeak_.assign(S->frames() / 256 + 1, 0.0f);
            for (size_t i = 0; i < S->frames(); ++i) { float& p = edPeak_[i / 256]; const float v = std::fabs((float)S->s[0][i]); if (v > p) p = v; }
            edV0_ = 0.0; edV1_ = len; edFocus_ = 0; edDrag_ = 0; edShown_ = false;
            if (sp.trimmed()) { const double m = (edOut_ - edIn_) * 0.25; edV0_ = std::max(0.0, edIn_ - m); edV1_ = std::min(len, edOut_ + m); }
        }
        const double span = edV1_ - edV0_, col = span / kEdCols;
        bool change = !edShown_;
        auto limits = [&] { const double mn = 0.02 * S->rate; edIn_ = mpc::clamp(edIn_, 0.0, len - mn); edOut_ = mpc::clamp(edOut_, mn, len); if (edOut_ - edIn_ < mn) { if (edFocus_ == 0) edIn_ = edOut_ - mn; else edOut_ = edIn_ + mn; } };
        auto see = [&](double v0, double v1) { double w = mpc::clamp(v1 - v0, 0.05 * S->rate, len); v0 = mpc::clamp(v0, 0.0, len - w); edV0_ = v0; edV1_ = v0 + w; change = true; };
        // ---- finger on the wave: near a marker = move it, beside = scroll, tap = listen from there ----
        const bool ended = fingerStep(gd_, kEdX, kEdY, 1200.0f, 176.0f, edQuiet_, notify);
        Gest& g = gd_;
        const double at = edV0_ + g.x / 1200.0 * span;
        if (g.on && g.age == 0)
        {
            const double px = span / 1200.0, a = std::fabs(edIn_ - at) / px, b = std::fabs(edOut_ - at) / px;
            edDrag_ = std::min(a, b) < 48.0 ? (a <= b && !(a == b && at > edIn_) ? 1 : 2) : 3;
            edDragBase_ = edDrag_ == 1 ? edIn_ - at : edDrag_ == 2 ? edOut_ - at : edV0_; g.mode = 0;
            if (edDrag_ < 3) edFocus_ = edDrag_ - 1;
        }
        if (g.on || ended)
        {
            if (g.mode == 0 && std::fabs(g.x - g.x0) > 6.0f) g.mode = 1;
            if (g.mode == 1 && edDrag_ == 1) { edIn_ = at + edDragBase_; limits(); change = edDirty_ = true; edStill_ = 0; }
            if (g.mode == 1 && edDrag_ == 2) { edOut_ = at + edDragBase_; limits(); change = edDirty_ = true; edStill_ = 0; }
            if (g.mode == 1 && edDrag_ == 3) see(edDragBase_ - (g.x - g.x0) / 1200.0 * span, edDragBase_ - (g.x - g.x0) / 1200.0 * span + span);
        }
        if (ended)
        {
            if (g.mode == 1 && edDrag_ < 3 && getBool(kEdSnap)) { double& m = edDrag_ == 1 ? edIn_ : edOut_; m = snapTo(*S, m, mpc::clamp(col * 1.5, 0.006 * S->rate, 0.4 * S->rate)); limits(); change = true; }
            if (g.mode == 0) edPreview(*S, mpc::clamp(edV0_ + g.x0 / 1200.0 * span, 0.0, len - 1.0), len);
            edDrag_ = 0; g.mode = 0;
        }
        // ---- keys ----
        const int z = getInt(kEdZoom);
        if (z > 0)
        {
            set(kEdZoom, 0.0f); notify(kEdZoom);
            const double c = edFocus_ == 0 ? edIn_ : edOut_, w = z == 1 ? span * 2.0 : span * 0.5;
            if (z == 3) see(0.0, len); else see(c - w * (edFocus_ == 0 ? 0.35 : 0.65), c + w * (edFocus_ == 0 ? 0.65 : 0.35));
        }
        const int nu = getInt(kEdNudge);
        if (nu > 0)
        {
            set(kEdNudge, 0.0f); notify(kEdNudge);
            const double st = std::max(0.0005 * S->rate, col * 0.5); edFocus_ = nu <= 2 ? 0 : 1;
            (nu <= 2 ? edIn_ : edOut_) += (nu & 1) ? -st : st; limits(); change = edDirty_ = true; edStill_ = 0;
        }
        if (getNormalised(kEdAll) != lastTap_[4]) { lastTap_[4] = getNormalised(kEdAll); edIn_ = 0.0; edOut_ = len; see(0.0, len); edDirty_ = true; edStill_ = 0; }
        if (getNormalised(kEdPlay) != lastTap_[5])
        {
            lastTap_[5] = getNormalised(kEdPlay);
            if (getBool(kBrPreview)) { set(kBrPreview, 0.0f); notify(kBrPreview); } else edPreview(*S, edIn_, edOut_);
        }
        if (edDirty_ && !g.on && ++edStill_ > 20) edCommit();
        // ---- show ----
        double head = -1.0;
        const float ps = prevSec_.load(), ds = deckSec_.load();
        if (ps >= 0.0f) head = (prevBase_ + ps) * S->rate; else if (ds >= 0.0f) head = (parseSpec(spec).in * 1.0e-6 + ds) * S->rate;
        const int hc = head >= edV0_ && head < edV1_ ? (int)((head - edV0_) / (edV1_ - edV0_) * kEdCols) : -1;
        if (change || hc != edHead_)
        {
            edHead_ = hc; edShown_ = true;
            const double cw = (edV1_ - edV0_) / kEdCols;
            const int ci = (int)std::floor((edIn_ - edV0_) / cw), co = (int)std::ceil((edOut_ - edV0_) / cw) - 1;
            for (int c = 0; c < kEdCols; ++c)
            {
                if (change)
                {
                    const size_t a = (size_t)(edV0_ + c * cw), b = std::min(S->frames(), (size_t)(edV0_ + (c + 1) * cw) + 1);
                    float v = 0.0f;
                    if (cw > 2048.0) for (size_t k = a / 256; k <= b / 256 && k < edPeak_.size(); ++k) v = std::max(v, edPeak_[k]);
                    else for (size_t k = a; k < b; ++k) v = std::max(v, std::fabs((float)S->s[0][k]));
                    edH_[c] = mpc::clamp((int)std::lround(std::pow(v / 32768.0f, 0.7f) * (kEdH - 1)), 0, (int)kEdH - 1);
                }
                const int st = c == hc ? 3 : (c == ci || c == co) ? 2 : (c > ci && c < co) ? 1 : 0;
                put(kEdCol + c, (float)(st * kEdH + edH_[c]), notify);
            }
        }
        text(1, "START " + timeText(edSec(edIn_))); text(2, "ENDE " + timeText(edSec(edOut_)));
        text(3, "LAENGE " + timeText(edSec(edOut_ - edIn_)) + (S->cut ? " (GEKUERZT)" : ""));
    }
    int edHead_ = -1, edH_[kEdCols] = {}; bool edShown_ = false;
    void edPreview(const Song& s, double a, double b)
    {
        Spec p; p.path = s.path; p.in = (long long)(a / s.rate * 1.0e6); p.out = std::max(p.in + 20000, (long long)(b / s.rate * 1.0e6));
        preview(p.str(), a / s.rate);
    }
    void edCommit()
    {
        if (!edDirty_) return;
        edDirty_ = false;
        std::shared_ptr<const Song> S; { std::lock_guard<std::mutex> lk(edMutex_); S = edSong_; }
        if (!S || S->path != edPath_) return;
        Spec p; p.path = edPath_; p.in = edIn_ < 1.0 ? 0 : (long long)std::llround(edIn_ / S->rate * 1.0e6); p.out = edOut_ >= (double)S->frames() - 1.0 ? 0 : (long long)std::llround(edOut_ / S->rate * 1.0e6);
        slotWant(edDeck_, edSlot_, p.str(), false);
    }
    // loader thread
    void editLoad()
    {
        std::string w; { std::lock_guard<std::mutex> lk(edMutex_); w = edWant_; if (w.empty() || (edSong_ && edSong_->path == w)) return; }
        auto s = std::make_shared<Song>();
        const bool ok = loadSong(w, kSongSeconds, *s, &stopThread_);
        std::lock_guard<std::mutex> lk(edMutex_);
        if (edWant_ != w) return;
        if (ok) edSong_ = s; else { edWant_.clear(); edFail_.store(true); }
    }
    // a sound for a pad or the preview: from the editor's song when it is the same, otherwise from the drive
    Record* recordOf(const std::string& spec, double maxSeconds)
    {
        const Spec p = parseSpec(spec);
        std::shared_ptr<const Song> S; { std::lock_guard<std::mutex> lk(edMutex_); S = edSong_; }
        if (S && S->path == p.path)
        {
            const size_t a = (size_t)(p.in * 1.0e-6 * S->rate + 0.5), b = p.out > 0 ? (size_t)(p.out * 1.0e-6 * S->rate + 0.5) : S->frames();
            return recordFrom(*S, a, std::min(b, a + (size_t)(maxSeconds * S->rate)));
        }
        return loadRecord(spec, maxSeconds, &stopThread_);
    }

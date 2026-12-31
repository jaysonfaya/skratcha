    // skr_handy.inc - inside class SKRATCHA: the HANDY page. On the MPC the plug-in runs the phone web app's server itself
    // (on the desktop the window does, with its HANDY button). On from the start; the code stays the same for this MPC.
    std::string phAddr_, phCode_ = "", phInfo_ = "STARTET ...";      // texts of the page (textMutex_)
#if !defined(SKR_DESKTOP)
    struct PhoneFace                                                  // what the link sees of the engine (all of it is public in mpc::Plugin or here)
    {
        SKRATCHA& s;
        int numParams() const { return s.numParams(); }
        const mpc::Param& param(int i) const { return s.param(i); }
        int getInt(int i) const { return s.getInt(i); }
        bool getBool(int i) const { return s.getBool(i); }
        float get(int i) const { return s.get(i); }
        float getNormalised(int i) const { return s.getNormalised(i); }
        std::string displayText(int i) { return s.displayText(i); }
        double desktopValue(int w) { return s.desktopValue(w); }
        void desktopPhone(int k, double v, double ns) { s.desktopPhone(k, v, ns); }
        void desktopCommand(int w, double v) { s.desktopCommand(w, v); }
    };
    PhoneFace phFace_{*this};
    std::unique_ptr<skrdesk::PhoneLinkT<PhoneFace>> phLink_;
    std::string phCodeS_, phId_, phQrFor_; int phSeen_ = -1, phAddrTick_ = -10000, phRetry_ = 0;

    // code + id: random, the same after every start and every update
    void phoneIdentity()
    {
        std::vector<std::string> files;
        for (const char* pat : {"/media/*/MPC Documents", "/nvme/MPC Documents", "/sdcard/MPC Documents"})
        { glob_t g; if (glob(pat, 0, nullptr, &g) == 0) { for (size_t i = 0; i < g.gl_pathc; ++i) files.push_back(std::string(g.gl_pathv[i]) + "/.skratcha-handy"); globfree(&g); } }
        const std::string pf = mpc::pluginFolder(); if (!pf.empty()) files.insert(files.begin(), pf + "/handy.txt");
        for (const std::string& f : files)
        {
            std::string t; if (!skrdesk::readFile(f, t) || t.size() < 15) continue;
            const std::string c = t.substr(0, 6), i = t.substr(7, 8);
            if (c.find_first_not_of("0123456789") == std::string::npos && i.find_first_not_of("0123456789abcdef") == std::string::npos) { phCodeS_ = c; phId_ = i; break; }
        }
        if (phCodeS_.empty())
        {
            uint32_t r[2] = {(uint32_t)skrdesk::steadyNs(), (uint32_t)(skrdesk::steadyNs() >> 7)};
            if (FILE* u = std::fopen("/dev/urandom", "rb")) { if (std::fread(r, 4, 2, u) != 2) r[1] ^= 0x5bd1e995u; std::fclose(u); }
            char b[16]; std::snprintf(b, sizeof(b), "%06u", 100000u + r[0] % 900000u); phCodeS_ = b; std::snprintf(b, sizeof(b), "%08x", r[1]); phId_ = b;
        }
        const std::string all = phCodeS_ + "\n" + phId_ + "\n";
        for (const std::string& f : files) { std::string t; if (skrdesk::readFile(f, t) && t == all) continue; if (FILE* o = std::fopen(f.c_str(), "wb")) { std::fwrite(all.data(), 1, all.size(), o); std::fclose(o); } }
    }
    template <class N> void showQr(const std::string& url, N& notify)
    {
        if (url == phQrFor_) return;
        phQrFor_ = url;
        uint8_t tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(3)], out[qrcodegen_BUFFER_LEN_FOR_VERSION(3)];
        const bool ok = !url.empty() && skrqr::qrcodegen_encodeText(url.c_str(), tmp, out, skrqr::qrcodegen_Ecc_MEDIUM, 3, 3, skrqr::qrcodegen_Mask_AUTO, true);
        for (int r = 0; r < 15; ++r) for (int c = 0; c < 8; ++c)
        {
            int v = 0; for (int k = 0; k < 8 && ok; ++k) if (skrqr::qrcodegen_getModule(out, c * 4 + (k & 3), r * 2 + (k >> 2))) v |= 1 << k;
            put(kQr + r * 8 + c, (float)v, notify);
        }
    }
    template <class N> void handyTick(int tick, N& notify)
    {
        if (tick < 100) return;                                       // a host that only looks at the plug-in opens no port
        const bool on = getBool(kPhone);
        if (phCodeS_.empty()) phoneIdentity();
        if (!on && phLink_) phLink_.reset();
        if (on && !phLink_ && tick >= phRetry_)
        {
            phLink_ = std::make_unique<skrdesk::PhoneLinkT<PhoneFace>>(phFace_);
            if (!phLink_->start(phCodeS_, phId_, "MPC")) { phLink_.reset(); phRetry_ = tick + 400; }
            phAddrTick_ = -10000;
        }
        const int n = phLink_ ? phLink_->srv.phones() : 0;
        if (tick - phAddrTick_ < 130 && n == phSeen_ && on == (phLink_ != nullptr)) return;
        phAddrTick_ = tick; phSeen_ = n;
        const std::string ip = phLink_ ? skrdesk::mainAddress() : std::string();
        const std::string ad = ip.empty() ? std::string() : ip + ":" + std::to_string(phLink_->srv.port());
        std::string page; const bool files = skrdesk::readFile(skrdesk::webDir() + "index.html", page);
        setText(phAddr_, ad.empty() ? "-" : ad, kPhoneAddr);
        setText(phCode_, "CODE " + phCodeS_, kPhoneCode);
        setText(phInfo_, !on ? "HANDY IST AUS" : !phLink_ ? "KEIN FREIER PORT" : !files ? "ORDNER CONTENT/WEB FEHLT" : ip.empty() ? "KEIN NETZ: WLAN DER MPC AN?"
                : n > 0 ? "HANDY VERBUNDEN" + (phLink_->srv.delayMs() > 0 ? "  " + std::to_string((int)std::lround(phLink_->srv.delayMs())) + " MS" : std::string()) : "WARTET AUF DAS HANDY", kPhoneInfo);
        showQr(ad.empty() ? std::string() : "http://" + ad + "/?k=" + phCodeS_, notify);
    }
#else
    template <class N> void handyTick(int tick, N&)
    {
        if (tick != 100) return;
        setText(phAddr_, "-", kPhoneAddr); setText(phInfo_, "AM PC: TASTE HANDY OBEN RECHTS", kPhoneInfo);
    }
#endif

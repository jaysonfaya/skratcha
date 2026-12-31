// skr_phone_link.h - connects the phone web app (skr_phone.h) with one SKRATCHA engine (MPC and desktop)
#pragma once
#include "mpc_plugin.h"
#include "skr_phone.h"
#include "skr_phonecurve.h"
#include <cstdio>
#include <string>

namespace skrdesk {

inline std::string webDir() { const std::string p = mpc::pluginFolder(); return p.empty() ? p : p + "/Content/Web/"; }
inline bool readFile(const std::string& path, std::string& out)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if (f == nullptr) return false;
    char b[16384]; size_t n; out.clear();
    while ((n = std::fread(b, 1, sizeof(b), f)) > 0) out.append(b, n);
    std::fclose(f);
    return !out.empty();
}

template <class Engine> class PhoneLinkT
{
public:
    explicit PhoneLinkT(Engine& e) : eng(e)
    {
        auto f = [&](const char* n) { for (int i = 0; i < e.numParams(); ++i) if (e.param(i).name == n) return i; return 0; };
        play[0] = f("A Start/Stop"); play[1] = f("B Start/Stop"); rev[0] = f("A Reverse"); rev[1] = f("B Reverse"); slot[0] = f("A Slot"); slot[1] = f("B Slot");
        spd[0] = f("A Speed"); spd[1] = f("B Speed"); deck = f("Deck"); fader = f("Crossfader"); slip = f("Slip"); cut = f("Pad Cut"); lang = f("Language"); style[0] = f("A Style"); style[1] = f("B Style");
    }
    ~PhoneLinkT() { srv.stop(); }
    std::function<bool(const std::string&, std::string&)> file = [](const std::string& n, std::string& d) { return readFile(webDir() + n, d); };
    bool start(const std::string& code, const std::string& id, const std::string& kind)
    {
        PhoneHooks h;
        h.event = [this](int k, double v, double ns) { eng.desktopPhone(k, v, ns); };
        h.state = [this] {
            const int d = eng.getInt(deck) ? 1 : 0; char b[160];
            std::snprintf(b, sizeof(b), "%d %.5f %.5f %d %d %.4f %d %d %d %d %d %d %d", d, eng.desktopValue(0), eng.desktopValue(1), eng.getBool(play[0]) ? 1 : 0, eng.getBool(play[1]) ? 1 : 0,
                          (double)eng.get(fader) * 0.01, eng.getBool(rev[d]) ? 1 : 0, eng.getBool(slip) ? 1 : 0, eng.getInt(slot[0]), eng.getInt(slot[1]), eng.getBool(cut) ? 1 : 0, eng.getInt(spd[d]), eng.getInt(style[d]));
            return std::string(b);
        };
        h.lang = [this] { return eng.getInt(lang); };
        h.file = file;
        h.numParams = eng.numParams();
        h.value = [this](int i) { return eng.getNormalised(i); };
        h.text = [this](int i) { return eng.displayText(i); };
        h.set = [this](int i, float v) { eng.desktopPhone(kPhSet, (double)i, (double)v); };
        h.command = [this](int w, double v) { eng.desktopCommand(w, v); };
        return srv.start(code, 8390, 10, id, kind, h);
    }
    PhoneServer srv;
private:
    Engine& eng;
    int style[2], play[2], rev[2], slot[2], spd[2], deck, fader, slip, cut, lang;
};

} // namespace skrdesk

// skr_vocals.h - finds the vocal samples on all drives by the names of files and folders (no audio is read).
#pragma once
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace skrvoc {

enum Cat { kAll = 0, kScratch, kAcapella, kAdlib, kRap, kSong, kOther, kNumCats };
inline const char* catName(int c)
{
    static const char* const n[kNumCats] = {"ALLE VOCALS", "SCRATCH + PHRASEN", "ACAPELLAS + STEMS", "ADLIBS + SHOUTS", "RAP + SPRACHE", "GESANG + HOOKS", "ANDERE VOCALS"};
    return n[c < 0 || c >= kNumCats ? 0 : c];
}

inline std::vector<std::string> words(const std::string& s)      // lower case; "FemaleVox_01" -> female vox 01
{
    std::vector<std::string> w; std::string cur; char prev = 0;
    auto flush = [&] { if (!cur.empty()) w.push_back(cur); cur.clear(); };
    for (char ch : s)
    {
        const unsigned char u = (unsigned char)ch;
        const bool al = std::isalpha(u) || u >= 128, dg = std::isdigit(u) != 0;
        if (!al && !dg) { flush(); prev = 0; continue; }
        if (prev != 0 && ((dg != (std::isdigit((unsigned char)prev) != 0)) || (std::isupper(u) && std::islower((unsigned char)prev)))) flush();
        cur += (char)(u < 128 ? std::tolower(u) : u); prev = ch;
    }
    flush();
    return w;
}
inline bool number(const std::string& s) { for (char c : s) if (!std::isdigit((unsigned char)c)) return false; return !s.empty(); }
template <size_t N> bool in(const std::string& w, const char* const (&l)[N]) { for (const char* x : l) if (w == x) return true; return false; }
inline bool starts(const std::string& w, const char* p) { return w.rfind(p, 0) == 0; }

struct Hit { bool vocal = false, no = false; int cat = kOther; };

inline Hit look(const std::vector<std::string>& w)
{
    static const char* const voice[] = {"vocal", "vocals", "vox", "vocs", "voc", "voice", "voices", "vocalist", "stimme", "stimmen", "voicetag"};
    static const char* const song[] = {"singer", "singers", "singing", "sing", "sung", "gesang", "chorus", "acoustic", "melody", "melodic", "harmony", "harmonies", "hook", "hooks", "female", "male", "soul", "rnb"};
    static const char* const rap[] = {"rap", "raps", "rapper", "verse", "verses", "spoken", "speech", "speeches", "sprache", "dialog", "dialogue", "talking", "interview", "announcer", "rede"};
    static const char* const adl[] = {"adlib", "adlibs", "shout", "shouts", "yell", "yells", "scream", "screams", "whisper", "whispers", "chant", "chants", "crowd"};
    static const char* const scr[] = {"scratch", "scratches", "scratching", "phrase", "phrases", "sentence", "skit", "skits", "acapellacuts"};
    static const char* const strong[] = {"singer", "singers", "singing", "sung", "gesang", "rapper", "raps", "spoken", "speech", "speeches", "dialogue", "adlib", "adlibs", "shout", "shouts", "chant", "chants", "whisper", "whispers", "beatbox", "beatboxing"};
    static const char* const amp[] = {"continental", "organ", "ac", "amp", "jaguar", "guitar", "wah"};
    Hit h; bool v = false, isScr = false, isAca = false, isAdl = false, isRap = false, isSong = false;
    for (size_t i = 0; i < w.size(); ++i)
    {
        const std::string& a = w[i]; const std::string nx = i + 1 < w.size() ? w[i + 1] : std::string(), pv = i > 0 ? w[i - 1] : std::string();
        if (starts(a, "instrumental")) h.no = true;
        if ((pv == "no" || pv == "without" || pv == "minus" || pv == "ohne") && in(a, voice)) h.no = true;
        if (in(a, voice) || starts(a, "vocal")) { if (!(a == "vox" && in(nx, amp))) v = true; }
        if (starts(a, "acapel") || starts(a, "acappel") || starts(a, "accapel") || (a == "a" && (starts(nx, "capel") || starts(nx, "cappel")))) { v = true; isAca = true; }
        if (a == "ad" && starts(nx, "lib")) { v = true; isAdl = true; }
        if (in(a, strong)) v = true;
        if (a == "stem" || a == "stems") isAca = true;
        if (in(a, scr)) isScr = true;
        if (in(a, adl)) isAdl = true;
        if (in(a, rap)) isRap = true;
        if (in(a, song)) isSong = true;
    }
    h.vocal = v;
    h.cat = isScr ? kScratch : isAdl ? kAdlib : isAca ? kAcapella : isRap ? kRap : isSong ? kSong : kOther;
    return h;
}

// 0 = no vocal, otherwise the category (1..6). `dirs` = the folders under the drive, `file` = name without the folder.
inline int classify(const std::string& dirs, const std::string& file)
{
    static const char* const drum[] = {"kick", "kicks", "snare", "snares", "hat", "hats", "hihat", "clap", "claps", "bass", "drum", "drums", "perc", "tom", "toms", "rim", "rimshot", "cymbal", "crash", "ride", "shaker", "guitar", "piano", "synth", "organ", "strings", "horn", "horns", "break", "beat", "sub", "fx", "pad", "lead", "keys", "other"};
    static const char* const call[] = {"ah", "ahh", "aah", "uh", "uhh", "oh", "ooh", "ohh", "hey", "heyy", "yo", "yeah", "yea", "yeh", "fresh", "huh", "woo", "wooh", "hoo", "ha", "haha", "what", "check", "listen", "one", "two", "come", "on", "go", "ay", "ayy", "hah"};
    const size_t dot = file.find_last_of('.');
    const std::vector<std::string> f = words(dot == std::string::npos ? file : file.substr(0, dot)), d = words(dirs);
    const Hit hf = look(f), hd = look(d);
    if (hf.no) return 0;
    if (hf.vocal) return hf.cat != kOther ? hf.cat : (hd.vocal ? hd.cat : (int)kOther);
    bool allCall = !f.empty(), any = false, isDrum = false;
    for (const std::string& a : f) { if (in(a, drum)) isDrum = true; if (number(a)) continue; if (in(a, call)) any = true; else allCall = false; }
    if (allCall && any) return hd.cat == kScratch ? kScratch : kAdlib;      // "Ahh 03", "Yeah", "Fresh"
    if (hd.vocal && !hd.no && !isDrum) return hf.cat != kOther ? hf.cat : hd.cat;
    if (hd.cat == kScratch && hf.cat == kScratch && !isDrum) return kScratch;
    return 0;
}

inline bool skipDir(const std::string& name)                    // system folders: nothing to find there
{
    std::string n; for (char c : name) n += (char)std::tolower((unsigned char)c);
    return n.empty() || n[0] == '.' || n[0] == '$' || n == "windows" || n == "appdata" || n == "node_modules" || n == "program files" || n == "program files (x86)"
        || n == "lost+found" || n == "system volume information" || n == "windowsapps" || n == "recovery" || n == "proc" || n == "sys" || n == "dev" || n == "trash"
        || n == "library" || n == "system" || n == "applications";
}

struct Item { std::string path; int cat = 0; };
} // namespace skrvoc

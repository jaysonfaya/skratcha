// skr_record.h - SKRATCHA: records (band-limited sample mip-maps), WAV loading and the drive browser index.
//
// SPDX-License-Identifier: MIT
//
// Nothing in here runs on the audio thread except Record reads (readAt / readLevel in SKRATCHA.cpp).
#pragma once

#include "mpc_plugin.h"
#include "dsp/wav.h"
#include "skr_audio_impl.h"
#include "skr_group.h"

#include <memory>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#if defined(SKR_DESKTOP)
  #include "skr_desktop.h"
#elif defined(_WIN32)
  #include <io.h>
#else
  #include <dirent.h>
  #include <glob.h>
  #include <sys/stat.h>
#endif

namespace skr {

constexpr double kPi = 3.14159265358979323846;
constexpr int    kMipLevels = 6;          // 1x, 2x, 4x, 8x, 16x, 32x
constexpr double kMaxSeconds = 15.0;      // recordings
constexpr double kSongSeconds = 900.0;    // a whole song on a pad
constexpr double kFloatSeconds = 30.0;    // longer sounds are kept in 16 bit (half the memory)

// ---- one loaded record ---------------------------------------------------------------------------------------
struct Record
{
    std::string name;                          // display name
    std::string path;                          // where it came from (state, browser)
    double sampleRate = 44100.0;
    int channels = 1;
    size_t length = 0;                         // level-0 frames
    std::vector<float> lv[kMipLevels][2];      // [level][channel]
    size_t len[kMipLevels] = {0, 0, 0, 0, 0, 0};
    std::vector<int16_t> sv[kMipLevels][2];    // compact: the same in 16 bit
    bool compact = false, cut = false;         // cut: not all of the song fitted into the memory
};

// A 31-tap windowed-sinc low-pass at a quarter of the sample rate (half of Nyquist), for 2:1 decimation.
struct HalfbandFir
{
    static constexpr int N = 31;
    float h[N];
    HalfbandFir()
    {
        const double fc = 0.225;
        double sum = 0.0;
        for (int i = 0; i < N; ++i)
        {
            const double m = i - (N - 1) * 0.5;
            const double sinc = (m == 0.0) ? 2.0 * fc : std::sin(2.0 * kPi * fc * m) / (kPi * m);
            const double w = 0.42 - 0.5 * std::cos(2.0 * kPi * i / (N - 1)) + 0.08 * std::cos(4.0 * kPi * i / (N - 1));
            h[i] = (float)(sinc * w); sum += h[i];
        }
        for (int i = 0; i < N; ++i) h[i] = (float)(h[i] / sum);
    }
};

inline float mipPut(float v, float*) { return std::fabs(v) < 1e-20f ? 0.0f : v; }
inline int16_t mipPut(float v, int16_t*) { return (int16_t)std::lround(v < -32768.0f ? -32768.0f : v > 32767.0f ? 32767.0f : v); }

template <class T> void buildMipsT(std::vector<T> (&lv)[kMipLevels][2], size_t (&len)[kMipLevels], int channels)
{
    static const HalfbandFir fir;
    constexpr int N = HalfbandFir::N, H = (N - 1) / 2;
    for (int k = 1; k < kMipLevels; ++k)
    {
        const size_t srcLen = len[k - 1];
        const size_t dstLen = (srcLen + 1) / 2;
        len[k] = dstLen;
        for (int c = 0; c < channels; ++c)
        {
            const std::vector<T>& s = lv[k - 1][c];
            std::vector<T>& d = lv[k][c];
            d.assign(dstLen, (T)0);
            const T* sp = s.data();
            for (size_t j = 0; j < dstLen; ++j)
            {
                const long centre = (long)(2 * j);
                float acc;
                if (centre >= H && centre + H < (long)srcLen)
                {
                    // symmetric taps: fold the two halves, half the multiplies
                    const T* p = sp + centre;
                    acc = fir.h[H] * (float)p[0];
                    for (int t = 1; t <= H; ++t) acc += fir.h[H + t] * ((float)p[t] + (float)p[-t]);
                }
                else
                {
                    acc = 0.0f;
                    for (int t = 0; t < N; ++t)
                    {
                        const long idx = centre + t - H;
                        if (idx >= 0 && idx < (long)srcLen) acc += fir.h[t] * (float)sp[idx];
                    }
                }
                d[j] = mipPut(acc, (T*)nullptr);
            }
        }
    }
}
inline void buildMips(Record& r) { if (r.compact) buildMipsT(r.sv, r.len, r.channels); else buildMipsT(r.lv, r.len, r.channels); }

inline std::string fileOf(const std::string& path)
{
    const size_t s = path.find_last_of("/\\");
    return s == std::string::npos ? path : path.substr(s + 1);
}

inline std::string displayName(const std::string& file, size_t maxLen = 22)
{
    std::string s = file;
    const size_t dot = s.find_last_of('.');
    if (dot != std::string::npos) s = s.substr(0, dot);
    if (s.size() > 3 && std::isdigit((unsigned char)s[0]) && std::isdigit((unsigned char)s[1]) && (s[2] == ' ' || s[2] == '_' || s[2] == '-'))
        s = s.substr(3);
    for (char& ch : s) { if (ch == '_') ch = ' '; else ch = (char)std::toupper((unsigned char)ch); }
    if (s.size() > maxLen) s = s.substr(0, maxLen);
    return s;
}

// ---- what a pad holds: a file (or "+first snippet" = all snippets of a song joined), and the part of it that plays ----
struct Spec
{
    std::string path; long long in = 0, out = 0;       // microseconds; out = 0: to the end
    std::string str() const { return in == 0 && out == 0 ? path : path + "\x1f" + std::to_string(in) + ":" + std::to_string(out); }
    bool trimmed() const { return in != 0 || out != 0; }
};
inline Spec parseSpec(const std::string& s)
{
    Spec p; const size_t k = s.find('\x1f'); p.path = s.substr(0, k);
    if (k != std::string::npos) { p.in = std::atoll(s.c_str() + k + 1); const size_t c = s.find(':', k); if (c != std::string::npos) p.out = std::atoll(s.c_str() + c + 1); }
    if (p.in < 0) p.in = 0;
    if (p.out < 0) p.out = 0;
    return p;
}

inline void listWavs(const std::string& dir, std::vector<std::string>& out);

// the files behind a path: itself, or for "+..." every snippet of that song in order
inline std::vector<std::string> filesOfPath(const std::string& path)
{
    if (path.empty() || path[0] != '+') return {path};
    const std::string first = path.substr(1);
    std::vector<std::string> all, r; listWavs(skrgrp::dirPart(first), all);
    for (const skrgrp::Group& g : skrgrp::group(all))
        if (!g.parts.empty() && std::any_of(g.parts.begin(), g.parts.end(), [&](int i) { return all[(size_t)i] == first; })) { for (int i : g.parts) r.push_back(all[(size_t)i]); return r; }
    return {first};
}
inline std::string titleOf(const std::string& path, size_t maxLen = 22)
{
    if (path.empty() || path[0] != '+') return displayName(fileOf(path), maxLen);
    const std::string f = path.substr(1), st = skrgrp::keyOf(fileOf(f)).stem;
    return displayName((st.empty() ? fileOf(skrgrp::dirPart(f)) : st) + ".x", maxLen);
}

inline double freeMemory()                              // bytes; unknown = plenty
{
#if !defined(_WIN32) && !defined(__APPLE__)
    if (FILE* f = std::fopen("/proc/meminfo", "rb"))
    {
        char l[128]; double kb = -1.0;
        while (std::fgets(l, sizeof(l), f) != nullptr) if (std::string(l).rfind("MemAvailable:", 0) == 0) { kb = (double)std::atoll(l + 13); break; }
        std::fclose(f);
        if (kb > 0.0) return kb * 1024.0;
    }
#endif
    return 8.0e9;
}

// a whole song in 16 bit, without mips: what the editor cuts from, what long pads are made of
struct Song { std::string path; double rate = 44100.0; int channels = 1; std::vector<int16_t> s[2]; bool cut = false; size_t frames() const { return s[0].size(); } };

inline bool loadSong(const std::string& path, double maxSeconds, Song& o, const std::atomic<bool>* stop = nullptr)
{
    o = Song(); o.path = path;
    bool first = true; const double mem = freeMemory();
    auto q = [](float v) { v *= 32767.0f; return (int16_t)(v != v ? 0 : v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : (int)std::lround(v)); };
    for (const std::string& f : filesOfPath(path))
    {
        if (o.cut) break;
        decodeChunks(f, [&](const float* b, size_t n, unsigned ch, double rate) {
            if (stop != nullptr && stop->load()) return false;
            if (first) { o.rate = rate; o.channels = ch > 1 ? 2 : 1; first = false; }
            if (std::fabs(rate - o.rate) > 1.0) return false;                      // a snippet with another rate is left out
            for (int c = 0; c < o.channels; ++c)
            {
                std::vector<int16_t>& d = o.s[c]; const size_t at = d.size(); d.resize(at + n);
                const unsigned from = ch > (unsigned)c ? (unsigned)c : 0;
                for (size_t i = 0; i < n; ++i) d[at + i] = q(b[i * ch + from]);
            }
            if ((double)o.frames() > maxSeconds * o.rate) { for (auto& d : o.s) if (!d.empty()) d.resize((size_t)(maxSeconds * o.rate)); o.cut = true; return false; }
            // everything of the song on the pad = 3 x this; never more than half of what is free
            if ((double)o.frames() * o.channels * 6.0 > mem * 0.5) { o.cut = true; return false; }
            return true;
        });
    }
    return o.frames() >= 16;
}

inline Record* recordFrom(const Song& s, size_t a, size_t b)
{
    b = std::min(b, s.frames()); if (a + 16 > b) return nullptr;
    const size_t n = b - a;
    Record* r = new Record();
    r->path = s.path; r->name = titleOf(s.path); r->sampleRate = s.rate; r->channels = s.channels; r->length = n; r->len[0] = n;
    r->compact = (double)n > kFloatSeconds * s.rate; r->cut = s.cut && b == s.frames();
    const size_t f = std::min(n / 4, (size_t)(0.002 * s.rate));                     // 2 ms fades: no click at the ends
    for (int c = 0; c < s.channels; ++c)
    {
        auto gain = [&](size_t i) { return i < f ? (float)i / (float)f : n - 1 - i < f ? (float)(n - 1 - i) / (float)f : 1.0f; };
        if (r->compact) { r->sv[0][c].assign(s.s[c].begin() + (long)a, s.s[c].begin() + (long)b); for (size_t i = 0; i < f; ++i) { r->sv[0][c][i] = (int16_t)(r->sv[0][c][i] * gain(i)); r->sv[0][c][n - 1 - i] = (int16_t)(r->sv[0][c][n - 1 - i] * gain(n - 1 - i)); } }
        else { r->lv[0][c].resize(n); for (size_t i = 0; i < n; ++i) r->lv[0][c][i] = (float)s.s[c][a + i] / 32767.0f * gain(i); }
    }
    buildMips(*r);
    return r;
}

// Loads a sound (any format the readers take, any length) and builds the mips. Short files keep their full resolution.
inline Record* loadRecord(const std::string& spec, double maxSeconds = kSongSeconds, const std::atomic<bool>* stop = nullptr)
{
    const Spec sp = parseSpec(spec);
    if (!sp.trimmed() && !sp.path.empty() && sp.path[0] != '+')
    {
        AudioData a;
        if (!decodeAudio(sp.path, std::min(maxSeconds, kFloatSeconds + 0.5), a) || a.l.size() < 16) return nullptr;
        if ((double)a.l.size() <= kFloatSeconds * a.sampleRate || maxSeconds <= kFloatSeconds)
        {
            Record* r = new Record();
            r->path = sp.path; r->name = displayName(fileOf(sp.path)); r->sampleRate = a.sampleRate; r->channels = a.r.empty() ? 1 : 2;
            const size_t n = a.l.size();
            r->length = n; r->len[0] = n;
            r->lv[0][0] = std::move(a.l);
            if (r->channels > 1) r->lv[0][1] = std::move(a.r);
            for (int c = 0; c < r->channels; ++c)
            {
                // 2 ms fade-in / fade-out so a one-shot never clicks at its ends when it is scratched past them
                const size_t f = std::min(n / 4, (size_t)(0.002 * r->sampleRate));
                for (size_t i = 0; i < f; ++i) { const float g = (float)i / (float)f; r->lv[0][c][i] *= g; r->lv[0][c][n - 1 - i] *= g; }
            }
            buildMips(*r);
            return r;
        }
    }
    Song s;
    const double upTo = sp.out > 0 ? std::min(kSongSeconds, sp.out * 1.0e-6 + 0.01) : std::min(kSongSeconds, sp.in * 1.0e-6 + maxSeconds);
    if (!loadSong(sp.path, upTo, s, stop)) return nullptr;
    size_t a = (size_t)(sp.in * 1.0e-6 * s.rate + 0.5), b = sp.out > 0 ? (size_t)(sp.out * 1.0e-6 * s.rate + 0.5) : s.frames();
    b = std::min(b, a + (size_t)(maxSeconds * s.rate));
    Record* r = recordFrom(s, a, b);
    return r;
}

inline bool hasWavExt(const std::string& f)
{
    return isAudioName(f);
}

inline bool hasWavExtOld(const std::string& f)
{
    if (f.size() < 5 || f[0] == '.') return false;
    std::string e = f.substr(f.size() - 4);
    for (char& ch : e) ch = (char)std::tolower((unsigned char)ch);
    return e == ".wav";
}

inline bool lessNoCase(const std::string& a, const std::string& b)
{
    const size_t n = std::min(a.size(), b.size());
    for (size_t i = 0; i < n; ++i)
    {
        const int ca = std::tolower((unsigned char)a[i]), cb = std::tolower((unsigned char)b[i]);
        if (ca != cb) return ca < cb;
    }
    return a.size() < b.size();
}

inline void listWavs(const std::string& dir, std::vector<std::string>& out)
{
    std::vector<std::string> found;
#if defined(SKR_DESKTOP)
    for (const skrdesk::DirItem& e : skrdesk::listDir(dir))
        if (!e.dir && hasWavExt(e.name.c_str())) found.push_back(dir + "/" + e.name);
#elif defined(_WIN32)
    struct _finddata_t fd;
    intptr_t h = _findfirst((dir + "/*.wav").c_str(), &fd);
    if (h != -1)
    {
        do { if (!(fd.attrib & _A_SUBDIR) && hasWavExt(fd.name)) found.push_back(dir + "/" + fd.name); } while (_findnext(h, &fd) == 0);
        _findclose(h);
    }
#else
    if (DIR* d = opendir(dir.c_str()))
    {
        while (dirent* e = readdir(d))
            if (hasWavExt(e->d_name)) found.push_back(dir + "/" + e->d_name);
        closedir(d);
    }
#endif
    std::sort(found.begin(), found.end(), lessNoCase);
    out.insert(out.end(), found.begin(), found.end());
}

// ---- the drive browser index -----------------------------------------------------------------------------------
// Every folder that holds WAV files, found by walking the drives (depth and count limited, hidden folders skipped).
struct BrowserFolder
{
    std::string path;                       // absolute
    std::string label;                      // "DRIVE › Samples › Vox"
    std::vector<std::string> files;         // file names (not paths), sorted
};

struct BrowserIndex
{
    std::vector<BrowserFolder> folders;
    static constexpr int kMaxFolders = 1500;
    static constexpr int kMaxFilesPerFolder = 4000;
    static constexpr int kMaxDepth = 7;
    int visitedDirs = 0;

    void addFolder(const std::string& path, const std::string& label)
    {
        if ((int)folders.size() >= kMaxFolders) return;
        BrowserFolder f; f.path = path; f.label = label;
#if defined(SKR_DESKTOP)
        for (const skrdesk::DirItem& e : skrdesk::listDir(path)) if (!e.dir && hasWavExt(e.name.c_str())) f.files.push_back(e.name);
#elif !defined(_WIN32)
        if (DIR* d = opendir(path.c_str()))
        {
            while (dirent* e = readdir(d)) if (hasWavExt(e->d_name)) f.files.push_back(e->d_name);
            closedir(d);
        }
#else
        std::vector<std::string> p; listWavs(path, p); for (auto& s : p) f.files.push_back(fileOf(s));
#endif
        if (f.files.empty()) return;
        std::sort(f.files.begin(), f.files.end(), lessNoCase);
        if ((int)f.files.size() > kMaxFilesPerFolder) f.files.resize(kMaxFilesPerFolder);
        for (const BrowserFolder& g : folders) if (g.path == f.path) return;
        folders.push_back(std::move(f));
    }

    // walk a tree; label = what the user sees for the root ("SSD", "SD CARD", ...)
    void walk(const std::string& root, const std::string& label, int depth = 0)
    {
#if defined(SKR_DESKTOP)
        if (depth > kMaxDepth || (int)folders.size() >= kMaxFolders || visitedDirs > 20000) return;
        ++visitedDirs;
        addFolder(root, label);
        std::vector<std::string> subs;
        for (const skrdesk::DirItem& e : skrdesk::listDir(root)) if (e.dir && !e.name.empty() && e.name[0] != '.') subs.push_back(e.name);
        std::sort(subs.begin(), subs.end(), lessNoCase);
        for (const std::string& s : subs) walk(root + "/" + s, label + " > " + s, depth + 1);
#elif !defined(_WIN32)
        if (depth > kMaxDepth || (int)folders.size() >= kMaxFolders || visitedDirs > 20000) return;
        ++visitedDirs;
        addFolder(root, label);
        std::vector<std::string> subs;
        if (DIR* d = opendir(root.c_str()))
        {
            while (dirent* e = readdir(d))
            {
                const std::string n = e->d_name;
                if (n.empty() || n[0] == '.' || n == "lost+found" || n == "System Volume Information" || n == "$RECYCLE.BIN") continue;
                bool isDir = e->d_type == DT_DIR;
                if (e->d_type == DT_UNKNOWN)
                {
                    struct stat st;
                    if (stat((root + "/" + n).c_str(), &st) == 0) isDir = S_ISDIR(st.st_mode);
                }
                if (isDir) subs.push_back(n);
            }
            closedir(d);
        }
        std::sort(subs.begin(), subs.end(), lessNoCase);
        for (const std::string& s : subs) walk(root + "/" + s, label + " > " + s, depth + 1);
#else
        addFolder(root, label); (void)depth;
#endif
    }

    void scan(const std::string& builtIn, const std::string& mySamples)
    {
        folders.clear(); visitedDirs = 0;
        addFolder(builtIn, "SKRATCHA SAMPLES");
        if (!mySamples.empty()) walk(mySamples, "MY SAMPLES");
#if defined(SKR_DESKTOP)
        for (auto& r : skrdesk::browserRoots()) walk(r.second, displayName(r.first, 14));
#elif !defined(_WIN32)
        std::vector<std::pair<std::string, std::string>> roots;
        glob_t g;
        if (glob("/media/*", 0, nullptr, &g) == 0)
        {
            for (size_t i = 0; i < g.gl_pathc; ++i) { std::string p = g.gl_pathv[i]; roots.push_back({p, displayName(fileOf(p), 14)}); }
            globfree(&g);
        }
        for (const char* p : {"/nvme", "/sdcard", "/mnt/usb", "/run/media"})
        {
            struct stat st;
            if (stat(p, &st) == 0 && S_ISDIR(st.st_mode)) roots.push_back({p, displayName(fileOf(p), 14)});
        }
        for (auto& r : roots) walk(r.first, r.second);
#endif
    }
};

inline float hermite(float xm1, float x0, float x1, float x2, float t)
{
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * t + c2) * t + c1) * t + x0;
}

} // namespace skr

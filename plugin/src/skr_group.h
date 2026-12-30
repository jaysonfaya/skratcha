// skr_group.h - a song and its snippets: files that belong together become ONE entry of the browser, the snippets below it.
#pragma once
#include <algorithm>
#include <cctype>
#include <map>
#include <string>
#include <vector>

namespace skrgrp {

struct Key { std::string stem; long index = -1; bool letter = false; };      // index < 0: no number at the end = the whole song

inline bool sepc(char c) { return c == ' ' || c == '_' || c == '-' || c == '.' || c == '(' || c == ')' || c == '[' || c == ']' || c == '#' || c == '~'; }
inline std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
inline void rtrim(std::string& s) { while (!s.empty() && sepc(s.back())) s.pop_back(); }

// "My Song - Chop 12.wav" -> "My Song", 12;   "FDR 1941 C.wav" -> "FDR 1941", 3
inline Key keyOf(const std::string& file)
{
    static const char* const words[] = {"slice", "slices", "slc", "sl", "chop", "chops", "ch", "part", "pt", "teil", "region", "seg", "segment", "cut", "snippet", "clip", "split", "loop", "no", "nr"};
    Key k; std::string s = file;
    const size_t dot = s.find_last_of('.'); if (dot != std::string::npos && dot > 0) s.resize(dot);
    if (s.size() > 3 && std::isdigit((unsigned char)s[0]) && std::isdigit((unsigned char)s[1]) && (s[2] == ' ' || s[2] == '_' || s[2] == '-')) s = s.substr(3);   // "07 Name": the track number
    rtrim(s);
    const std::string whole = s;
    size_t e = s.size(); while (e > 0 && std::isdigit((unsigned char)s[e - 1])) --e;
    const size_t digits = s.size() - e;
    if (digits > 0 && digits <= 5) { k.index = std::atol(s.c_str() + e); s.resize(e); }
    else if (s.size() > 2 && sepc(s[s.size() - 2]) && std::isalpha((unsigned char)s.back())) { k.index = std::toupper((unsigned char)s.back()) - 'A' + 1; k.letter = true; s.resize(s.size() - 1); }
    rtrim(s);
    if (k.index >= 0 && !k.letter)
        for (int again = 0; again < 2; ++again)
        {
            size_t b = s.size(); while (b > 0 && std::isalpha((unsigned char)s[b - 1])) --b;
            const std::string w = lower(s.substr(b));
            bool hit = false; for (const char* x : words) if (w == x) hit = true;
            if (!hit) break;
            s.resize(b); rtrim(s);
        }
    if (s.empty() && k.index < 0) s = whole;
    k.stem = s;
    return k;
}

struct Group { std::string name; int whole = -1; std::vector<int> parts; };  // indexes into the list; whole = the complete song's file

inline std::string dirPart(const std::string& p) { const size_t s = p.find_last_of('/'); return s == std::string::npos ? std::string() : p.substr(0, s); }
inline std::string filePart(const std::string& p) { const size_t s = p.find_last_of('/'); return s == std::string::npos ? p : p.substr(s + 1); }

// the list in its order; a group stands where its first member stood. Single files are groups without parts.
inline std::vector<Group> group(const std::vector<std::string>& paths)
{
    struct Tmp { std::string name; std::vector<int> whole; std::vector<std::pair<long, int>> num, let; int first = 0; };
    std::map<std::string, Tmp> m;
    std::vector<std::string> ks(paths.size()); std::vector<Key> key(paths.size());
    for (size_t i = 0; i < paths.size(); ++i)
    {
        const std::string d = dirPart(paths[i]);
        key[i] = keyOf(filePart(paths[i]));
        ks[i] = lower(d) + "\n" + lower(key[i].stem);
        Tmp& t = m[ks[i]];
        if (t.whole.empty() && t.num.empty() && t.let.empty()) t.first = (int)i;
        if (t.name.empty()) t.name = key[i].stem.empty() ? filePart(d) : key[i].stem;
        if (key[i].index < 0) t.whole.push_back((int)i); else (key[i].letter ? t.let : t.num).push_back({key[i].index, (int)i});
    }
    std::vector<Group> out;
    for (size_t i = 0; i < paths.size(); ++i)
    {
        Tmp& t = m[ks[i]];
        if (t.first < 0 && key[i].index >= 0) continue;
        std::vector<std::pair<long, int>> parts = t.num;
        if (t.let.size() >= 3 || (!t.num.empty() && !t.let.empty())) parts.insert(parts.end(), t.let.begin(), t.let.end());
        const bool grouped = parts.size() >= 3 || (t.whole.size() == 1 && parts.size() >= 2);
        const bool lone = key[i].index >= 0 && key[i].letter && t.let.size() < 3 && t.num.empty();
        const bool member = grouped && !lone && (key[i].index >= 0 || t.whole.size() == 1);
        if (!member) { Group g; g.whole = (int)i; out.push_back(g); continue; }
        if (t.first < 0) continue;                       // the song is in the list already
        std::stable_sort(parts.begin(), parts.end());
        Group g; g.name = t.name; g.whole = t.whole.size() == 1 ? t.whole[0] : -1;
        for (auto& a : parts) g.parts.push_back(a.second);
        out.push_back(g); t.first = -1;
    }
    return out;
}

} // namespace skrgrp

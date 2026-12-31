// skr_phone_impl.h - see skr_phone.h. Included once: by SKRATCHA.cpp (MPC) or by desktop/engine/skr_phone.cpp.
#pragma once
#if defined(_WIN32)
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #define WIN32_LEAN_AND_MEAN
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #pragma comment(lib, "ws2_32.lib")
  #pragma comment(lib, "winmm.lib")
  extern "C" __declspec(dllimport) unsigned int __stdcall timeBeginPeriod(unsigned int);
  extern "C" __declspec(dllimport) unsigned int __stdcall timeEndPeriod(unsigned int);
  using sock_t = SOCKET;
  static const sock_t kNoSock = INVALID_SOCKET;
  static void closeSock(sock_t s) { ::closesocket(s); }
  static bool wouldBlock() { return ::WSAGetLastError() == WSAEWOULDBLOCK; }
  static const int kSockFlags = 0;
  static void setNonBlocking(sock_t s) { u_long on = 1; ::ioctlsocket(s, FIONBIO, &on); }
#else
  #include <arpa/inet.h>
  #include <cerrno>
  #include <csignal>
  #include <fcntl.h>
  #include <ifaddrs.h>
  #include <net/if.h>
  #include <netinet/in.h>
  #include <netinet/tcp.h>
  #include <poll.h>
  #include <sys/socket.h>
  #include <unistd.h>
  using sock_t = int;
  static const sock_t kNoSock = -1;
  static void closeSock(sock_t s) { ::close(s); }
  static bool wouldBlock() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
#if defined(__linux__)
  #include <time.h>
  static void setNonBlocking(sock_t) {}              // made that way (SOCK_NONBLOCK), and never handed to a child process
  static const int kSockFlags = SOCK_NONBLOCK | SOCK_CLOEXEC;
#else
  static void setNonBlocking(sock_t s) { ::fcntl(s, F_SETFL, ::fcntl(s, F_GETFL, 0) | O_NONBLOCK); ::fcntl(s, F_SETFD, FD_CLOEXEC); }
  static const int kSockFlags = 0;
#endif
#endif
#ifndef MSG_NOSIGNAL
  #define MSG_NOSIGNAL 0
#endif

#include "skr_phone.h"
#if defined(SKR_DESKTOP)
#include "skr_desktop.h"
#endif
#include "skr_phonecurve.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

namespace skrdesk {
#if !defined(SKR_DESKTOP)
uint64_t steadyNs() { timespec t; ::clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec; }
#endif
namespace {

int waitSock(sock_t s, bool write, int ms)          // 1 = ready, 0 = time out, -1 = gone
{
#if defined(_WIN32)
    WSAPOLLFD p; p.fd = s; p.events = write ? POLLWRNORM : POLLRDNORM; p.revents = 0;
    const int r = ::WSAPoll(&p, 1, ms);
#else
    pollfd p; p.fd = s; p.events = write ? POLLOUT : POLLIN; p.revents = 0;
    const int r = ::poll(&p, 1, ms);
    if (r < 0 && errno == EINTR) return 0;
#endif
    if (r < 0) return -1;
    if (r == 0) return 0;
    return 1;
}

bool sendAll(sock_t s, const char* d, size_t n, int limitMs = 2000)
{
    const auto t0 = std::chrono::steady_clock::now();
    while (n > 0)
    {
        const auto k = ::send(s, d, (int)std::min<size_t>(n, 60000), MSG_NOSIGNAL);
        if (k > 0) { d += k; n -= (size_t)k; continue; }
        if (k == 0 || !wouldBlock()) return false;
        if (std::chrono::steady_clock::now() - t0 > std::chrono::milliseconds(limitMs)) return false;
        if (waitSock(s, true, 50) < 0) return false;
    }
    return true;
}
bool sendAll(sock_t s, const std::string& d) { return sendAll(s, d.data(), d.size()); }

// SHA-1 + base64: only for the WebSocket handshake (RFC 6455)
std::string wsAccept(const std::string& key)
{
    std::string m = key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    const uint64_t bits = (uint64_t)m.size() * 8;
    m += (char)0x80; while (m.size() % 64 != 56) m += (char)0;
    for (int i = 7; i >= 0; --i) m += (char)(bits >> (8 * i));
    uint32_t h[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
    auto rol = [](uint32_t x, int n) { return (x << n) | (x >> (32 - n)); };
    for (size_t o = 0; o < m.size(); o += 64)
    {
        uint32_t w[80];
        for (int i = 0; i < 16; ++i) { const auto* p = (const unsigned char*)m.data() + o + 4 * i; w[i] = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
        for (int i = 16; i < 80; ++i) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; ++i)
        {
            const uint32_t f = i < 20 ? ((b & c) | (~b & d)) + 0x5A827999u : i < 40 ? (b ^ c ^ d) + 0x6ED9EBA1u
                             : i < 60 ? ((b & c) | (b & d) | (c & d)) + 0x8F1BBCDCu : (b ^ c ^ d) + 0xCA62C1D6u;
            const uint32_t t = rol(a, 5) + f + e + w[i];
            e = d; d = c; c = rol(b, 30); b = a; a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
    }
    unsigned char dg[21] = {0};
    for (int i = 0; i < 20; ++i) dg[i] = (unsigned char)(h[i / 4] >> (24 - 8 * (i % 4)));
    static const char* A = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (int i = 0; i < 21; i += 3)
    {
        const uint32_t v = (uint32_t)dg[i] << 16 | (uint32_t)dg[i + 1] << 8 | dg[i + 2];
        out += A[v >> 18]; out += A[(v >> 12) & 63]; out += A[(v >> 6) & 63]; out += A[v & 63];
    }
    out.back() = '=';
    return out;
}

std::string wsFrame(const std::string& t, int op = 1)
{
    std::string f; f += (char)(0x80 | op);
    if (t.size() < 126) f += (char)t.size();
    else if (t.size() < 65536) { f += (char)126; f += (char)(t.size() >> 8); f += (char)(t.size() & 255); }
    else { f += (char)127; for (int i = 7; i >= 0; --i) f += (char)((uint64_t)t.size() >> (8 * i)); }
    return f + t;
}

bool localAddress(uint32_t ip)                       // host order: only the home network, link-local, this computer
{
    return (ip >> 24) == 127 || (ip >> 24) == 10 || (ip >> 20) == (172u << 4 | 1u) || (ip >> 16) == (192u << 8 | 168u) || (ip >> 16) == (169u << 8 | 254u);
}

std::string ipText(uint32_t ip) { char t[32]; std::snprintf(t, sizeof(t), "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255); return t; }

struct Net { uint32_t ip, all; };                    // an address of this device, the broadcast address of its network
std::vector<Net> networks()
{
    std::vector<Net> v;
#if defined(_WIN32)
    char h[256] = {0}; addrinfo hint; std::memset(&hint, 0, sizeof(hint)); hint.ai_family = AF_INET; addrinfo* r = nullptr;
    if (::gethostname(h, sizeof(h) - 1) == 0 && ::getaddrinfo(h, nullptr, &hint, &r) == 0)
    {
        for (addrinfo* a = r; a != nullptr; a = a->ai_next) { const uint32_t ip = ntohl(((sockaddr_in*)a->ai_addr)->sin_addr.s_addr); if (localAddress(ip) && (ip >> 24) != 127) v.push_back({ip, 0xFFFFFFFFu}); }
        ::freeaddrinfo(r);
    }
#else
    ifaddrs* r = nullptr;
    if (::getifaddrs(&r) == 0)
    {
        for (ifaddrs* a = r; a != nullptr; a = a->ifa_next)
        {
            if (a->ifa_addr == nullptr || a->ifa_addr->sa_family != AF_INET || (a->ifa_flags & IFF_UP) == 0) continue;
            const uint32_t ip = ntohl(((sockaddr_in*)a->ifa_addr)->sin_addr.s_addr), m = a->ifa_netmask != nullptr ? ntohl(((sockaddr_in*)a->ifa_netmask)->sin_addr.s_addr) : 0xFFFFFF00u;
            if (localAddress(ip) && (ip >> 24) != 127) v.push_back({ip, ip | ~m});
        }
        ::freeifaddrs(r);
    }
#endif
    return v;
}

std::string headerOf(const std::string& head, const char* name)
{
    std::string low = head; for (char& c : low) c = (char)std::tolower((unsigned char)c);
    const size_t p = low.find(std::string("\r\n") + name + ":");
    if (p == std::string::npos) return {};
    size_t a = p + 3 + std::strlen(name), b = head.find("\r\n", a);
    while (a < b && head[a] == ' ') ++a;
    return head.substr(a, b == std::string::npos ? std::string::npos : b - a);
}
} // namespace

// phone clock -> play time (one per connection)
struct PhoneClock
{
    double minA = 1e300, minB = 1e300, slot = 0;     // fastest message of the running / the last 5 seconds (ms)
    double jit[256]; int jn = 0;
    double interval = 16.7, off = 0, delay = 0, lastPlay[2] = {0, 0}, lastMove = 0, lastAdj = 0;
    bool have = false;

    void seen(double nowMs, double t)
    {
        const double o = nowMs - t;
        if (slot == 0 || nowMs - slot > 5000.0) { minB = minA; minA = o; slot = nowMs; }
        minA = std::min(minA, o);
        jit[jn++ & 255] = o - std::min(minA, minB);
        have = true;
    }
    double jitter() const                            // 98.5 % of the messages were not later than this
    {
        const int n = std::min(jn, 256);
        if (n < 8) return 6.0;
        double s[256]; std::copy(jit, jit + n, s);
        const int k = std::min(n - 1, (int)(n * 0.985));
        std::nth_element(s, s + k, s + n);
        return s[k];
    }
    double want() const { return std::min(130.0, std::max(9.0, interval + jitter() + 2.0)); }
    void touchDown(double nowMs) { off = std::min(minA, minB); delay = want(); lastMove = 0; lastAdj = nowMs; }
    void adjust(double nowMs)                        // while the finger is down: only so slowly that no pitch is heard
    {
        const double dt = std::min(50.0, nowMs - lastAdj); lastAdj = nowMs;
        const double goal = std::min(minA, minB) + want(), cur = off + delay, d = goal - cur;
        if (d > 0.0) delay += std::min(0.04 * dt, d);      // shorter only at the next touch
    }
    double play(double t, int lane = 0) { const double p = std::max(t + off + delay, lastPlay[lane]); lastPlay[lane] = p; return p * 1.0e6; }   // 0 hand, 1 fader
};

struct PhoneServer::Impl
{
    std::atomic<bool> quit{true};
    std::atomic<int> port{0}, phones{0};
    std::atomic<float> delay{0}, jitter{0};
    sock_t lst = kNoSock;
    std::thread acc;
    struct Conn { std::thread th; std::atomic<bool> done{false}; };
    std::vector<std::unique_ptr<Conn>> conns;
    std::string code;
    std::string id, kind;
    sock_t udp = kNoSock; double lastHello = 0;
    struct Peer { std::string id, kind, addr; double seen = 0; };
    std::vector<Peer> others;                           // guarded by addrM
    PhoneHooks hk;
    std::mutex evM, addrM;
    std::string addr;
    std::atomic<int> badCodes{0};
    std::atomic<long long> badSince{0};
    std::atomic<int> handOwner{0};
    std::atomic<int> nextId{1};

    void ev(int kind, double v, double playNs) { std::lock_guard<std::mutex> g(evM); if (hk.event) hk.event(kind, v, playNs); }

    void acceptLoop()
    {
        while (!quit.load())
        {
            for (size_t i = 0; i < conns.size();)
                if (conns[i]->done.load()) { conns[i]->th.join(); conns.erase(conns.begin() + (long)i); } else ++i;
            hello();
            if (waitSock(lst, false, 100) <= 0) continue;
            sockaddr_in a; socklen_t n = sizeof(a);
#if defined(__linux__)
            const sock_t s = ::accept4(lst, (sockaddr*)&a, &n, kSockFlags);
#else
            const sock_t s = ::accept(lst, (sockaddr*)&a, &n);
#endif
            if (s == kNoSock) { std::this_thread::sleep_for(std::chrono::milliseconds(5)); continue; }
            const uint32_t ip = ntohl(a.sin_addr.s_addr);
            if (!localAddress(ip) || conns.size() >= 12) { closeSock(s); continue; }
            int one = 1;
            ::setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char*)&one, sizeof(one));
            setNonBlocking(s);
            char txt[32]; std::snprintf(txt, sizeof(txt), "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
            auto c = std::make_unique<Conn>();
            Conn* cp = c.get();
            const std::string from = txt;
            c->th = std::thread([this, cp, s, from] { serve(s, from); closeSock(s); cp->done.store(true); });
            conns.push_back(std::move(c));
        }
        for (auto& c : conns) c->th.join();
        conns.clear();
    }

    // ---- the other SKRATCHAs ("SKRATCHA1 <h: answer me / r> <id> <port> <kind>" on UDP 8389) ----
    void openUdp()
    {
        udp = ::socket(AF_INET, SOCK_DGRAM | kSockFlags, 0);
        if (udp == kNoSock) return;
        int one = 1;
        ::setsockopt(udp, SOL_SOCKET, SO_REUSEADDR, (const char*)&one, sizeof(one));
        ::setsockopt(udp, SOL_SOCKET, SO_BROADCAST, (const char*)&one, sizeof(one));
        sockaddr_in a; std::memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_ANY); a.sin_port = htons(8389);
        if (::bind(udp, (sockaddr*)&a, sizeof(a)) != 0) { closeSock(udp); udp = kNoSock; return; }
        setNonBlocking(udp); lastHello = 0;
    }
    void say(sock_t s, uint32_t to, char what)
    {
        const std::string m = std::string("SKRATCHA1 ") + what + " " + id + " " + std::to_string(port.load()) + " " + kind;
        sockaddr_in a; std::memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(to); a.sin_port = htons(8389);
        ::sendto(s, m.data(), (int)m.size(), MSG_NOSIGNAL, (sockaddr*)&a, sizeof(a));
    }
    void hello()
    {
        if (udp == kNoSock) return;
        const double now = (double)steadyNs() / 1.0e6;
        if (lastHello == 0 || now - lastHello > 2500.0)
        {
            lastHello = now;
#if defined(_WIN32)
            for (const Net& n : networks())                      // Windows sends a broadcast into one network only: once from every address
            {
                const sock_t s = ::socket(AF_INET, SOCK_DGRAM, 0); if (s == kNoSock) break;
                int one = 1; ::setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char*)&one, sizeof(one));
                sockaddr_in a; std::memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(n.ip);
                if (::bind(s, (sockaddr*)&a, sizeof(a)) == 0) say(s, n.all, 'h');
                closeSock(s);
            }
#else
            for (const Net& n : networks()) say(udp, n.all, 'h');
#endif
            say(udp, 0x7FFFFFFFu, 'h');                          // a second SKRATCHA on this device
            std::lock_guard<std::mutex> g(addrM);
            others.erase(std::remove_if(others.begin(), others.end(), [&](const Peer& p) { return now - p.seen > 9000.0; }), others.end());
        }
        for (int k = 0; k < 20; ++k)
        {
            char b[128]; sockaddr_in a; socklen_t n = sizeof(a);
            const auto r = ::recvfrom(udp, b, sizeof(b) - 1, 0, (sockaddr*)&a, &n);
            if (r <= 0) break;
            b[r] = 0;
            char what = 0, i[17] = {0}, kd[9] = {0}; int pt = 0;
            if (std::sscanf(b, "SKRATCHA1 %c %16[0-9a-f] %d %8[A-Z0-9]", &what, i, &pt, kd) != 4 || pt < 1024 || pt > 65535) continue;
            const uint32_t from = ntohl(a.sin_addr.s_addr);
            const bool self = (from >> 24) == 127;                // the same device: the page knows its address ("*")
            if (!localAddress(from) || (id == i && pt == port.load())) continue;
            const std::string ad = (self ? std::string("*") : ipText(from)) + ":" + std::to_string(pt);
            if (what == 'h') say(udp, from, 'r');
            std::lock_guard<std::mutex> g(addrM);
            Peer* q = nullptr; for (Peer& p : others) if (p.id == i && p.addr.substr(p.addr.find(':')) == ad.substr(ad.find(':'))) q = &p;
            if (q == nullptr) { if (others.size() >= 12) continue; others.push_back({}); q = &others.back(); q->id = i; }
            else if (self && q->addr != ad) continue;
            else if (q->addr != ad && q->addr[0] != '*' && now - q->seen < 6000.0 && id != i) continue;       // two ways to the same device: stay with the first
            q->kind = kd; q->addr = ad; q->seen = now;
        }
    }
    std::string peers()
    {
        std::lock_guard<std::mutex> g(addrM);
        std::string j = "[";
        for (const Peer& p : others) j += (j.size() > 1 ? ",[\"" : "[\"") + p.id + "\",\"" + p.kind + "\",\"" + p.addr + "\"]";
        return j + "]";
    }

    void reply(sock_t s, const char* status, const std::string& type, const void* d, size_t n, bool keep = false)
    {
        std::string h = std::string("HTTP/1.1 ") + status + "\r\nContent-Type: " + type + "\r\nContent-Length: " + std::to_string(n)
                      + "\r\nCache-Control: " + (keep ? "max-age=31536000, immutable" : "no-store") + "\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nConnection: close\r\n\r\n";
        if (sendAll(s, h) && n > 0) sendAll(s, (const char*)d, n, 30000);
#if defined(_WIN32)
        ::shutdown(s, SD_SEND);
#else
        ::shutdown(s, SHUT_WR);
#endif
        char b[256]; for (int i = 0; i < 20 && waitSock(s, false, 50) == 1; ++i) if (::recv(s, b, sizeof(b), 0) <= 0) break;
    }

    void serve(sock_t s, const std::string& from)
    {
        std::string in; char b[4096];
        const auto t0 = std::chrono::steady_clock::now();
        size_t he;
        while ((he = in.find("\r\n\r\n")) == std::string::npos)
        {
            if (quit.load() || in.size() > 16000 || std::chrono::steady_clock::now() - t0 > std::chrono::seconds(5)) return;
            const int w = waitSock(s, false, 100);
            if (w < 0) return;
            if (w == 0) continue;
            const auto n = ::recv(s, b, sizeof(b), 0);
            if (n == 0 || (n < 0 && !wouldBlock())) return;
            if (n > 0) in.append(b, (size_t)n);
        }
        const std::string head = in.substr(0, he + 2);
        in.erase(0, he + 4);
        if (head.compare(0, 4, "GET ") != 0) { reply(s, "405 Method Not Allowed", "text/plain", "", 0); return; }
        const std::string url = head.substr(4, head.find(' ', 4) - 4);
        const std::string path = url.substr(0, url.find('?'));
        if (path == "/ws")
        {
            const std::string key = headerOf(head, "sec-websocket-key");
            if (key.empty()) { reply(s, "400 Bad Request", "text/plain", "", 0); return; }
            const long long now = (long long)(steadyNs() / 1000000ull);
            if (now - badSince.load() > 60000) badCodes.store(0);
            const size_t k = url.find("k=");
            const bool good = k != std::string::npos && url.substr(k + 2, url.find('&', k) == std::string::npos ? std::string::npos : url.find('&', k) - k - 2) == code && badCodes.load() < 30;
            if (!sendAll(s, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + wsAccept(key) + "\r\n\r\n")) return;
            if (!good)
            {
                if (badCodes.fetch_add(1) == 0) badSince.store(now);
                for (int i = 0; i < 8 && !quit.load(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
                sendAll(s, wsFrame("{\"code\":0}")); sendAll(s, wsFrame(std::string("\x03\xe8", 2), 8));
                return;
            }
            { std::lock_guard<std::mutex> g(addrM); addr = from; }
            phones.fetch_add(1);
            const int id = nextId.fetch_add(1);
            const bool held = socketLoop(s, in, id);
            if (held) { ev(kPhUp, 0.0, 0.0); }
            int me = id; handOwner.compare_exchange_strong(me, 0);
            phones.fetch_sub(1);
            return;
        }
        const std::string name = path == "/" ? "index.html" : path.substr(1);
        const bool known = name == "index.html" || name == "icon.png" || name == "a.bin" || name == "b.bin" || (name.size() == 6 && name[0] == 'l' && name[1] >= '0' && name[1] <= '9' && name.compare(2, 4, ".bin") == 0);
        std::string data;
        if (known && hk.file && hk.file(name, data))
        {
            reply(s, "200 OK", name == "index.html" ? "text/html; charset=utf-8" : name == "icon.png" ? "image/png" : "application/octet-stream", data.data(), data.size(), url.find("?v=") != std::string::npos);
            return;
        }
        reply(s, "404 Not Found", "text/plain", "", 0);
    }

    // true = the finger was still down when the connection ended
    bool socketLoop(sock_t s, std::string& in, int id)
    {
        const std::string& id_ = this->id;
        PhoneClock ck;
        bool down = false, cut = false, ended = false, field = false;
        std::vector<int> pv, pt; std::vector<float> lv; std::vector<std::string> lt; double lastText = 0;     // what this page shows
        double lastHand = 0, lastState = 0, lastNames = 0, echo = -1, lastT = 0;
        std::string names, msg; char b[8192];
        const auto nowMs = [] { return (double)steadyNs() / 1.0e6; };
        double lastIn = nowMs();
        auto lift = [&](double playNs) { if (down) { down = false; ev(kPhUp, 0.0, playNs); int me = id; handOwner.compare_exchange_strong(me, 0); } };

        auto handle = [&](const std::string& m)
        {
            if (m.size() < 2) return;
            const double now = nowMs();
            const char* p = m.c_str() + 1; char* e = nullptr;
            if (m[0] == 'w' || m[0] == 't')                                     // w <i> <i> ...: values wanted, t: texts wanted
            {
                std::vector<int>& v = m[0] == 'w' ? pv : pt; v.clear();
                for (int x = 0; v.size() < 900; ++p) { if (*p >= '0' && *p <= '9') { if (x < 100000) x = x * 10 + *p - '0'; } else { if (p > m.c_str() + 2 && p[-1] >= '0' && x < hk.numParams) v.push_back(x); x = 0; if (*p == 0) break; } }
                if (m[0] == 'w') lv.assign(v.size(), -1.0f); else { lt.assign(v.size(), "\x01"); lastText = 0; }
                lastState = 0;
                return;
            }
            const double t = std::strtod(p, &e);
            if (e == p || !std::isfinite(t)) return;
            const char c = m[0];
            if (c == 'v')                                                       // v <parameter> <value>: a control was moved
            {
                const double v = std::strtod(e, nullptr); const int i = (int)t;
                if (i >= 0 && i < hk.numParams && std::isfinite(v) && hk.set) { hk.set(i, (float)std::min(1.0, std::max(0.0, v))); lastState = 0; }
                return;
            }
            if (c == 'g' || c == 'y') { if (hk.command) hk.command(c == 'g' ? 9 : 8, t); if (c == 'g') field = t > 0.5; return; }
            if (c == 'k')                                                       // k <number> <value>: a key, at once
            {
                const double v = std::strtod(e, nullptr); const int kind = (int)t;
                if (kind >= kPhFire && kind <= kPhStyle && std::isfinite(v)) ev(kind, v, 0.0);
                return;
            }
            if (c == 'm')                                                       // m <t> <turns> [<t> <turns> ...]
            {
                double ts[32], vs[32]; int n = 0; const char* q = p;
                while (n < 32) { char* a; const double tt = std::strtod(q, &a); if (a == q) break; char* z; const double vv = std::strtod(a, &z); if (z == a) break; q = z; if (std::isfinite(tt) && std::isfinite(vv)) { ts[n] = tt; vs[n] = vv; ++n; } }
                if (n == 0) return;
                ck.seen(now, ts[n - 1]);
                if (!down) return;
                for (int i = 0; i < n; ++i)
                {
                    if (ts[i] <= ck.lastMove) continue;
                    if (ck.lastMove > 0) { const double g = ts[i] - ck.lastMove; if (g < 90.0) ck.interval += (g - ck.interval) * 0.05; }
                    ck.lastMove = ts[i];
                    ev(kPhMove, vs[i], ck.play(ts[i]));
                }
                ck.adjust(now); lastHand = now;
                return;
            }
            ck.seen(now, t);
            const double v = std::strtod(e, nullptr);
            if (!std::isfinite(v)) return;
            if (c == 'd')
            {
                int none = 0;
                if (!handOwner.compare_exchange_strong(none, id) && none != id) return;   // another phone has the record
                if (down) ev(kPhUp, 0.0, 0.0);
                down = true; ck.touchDown(now); ck.lastMove = t; lastHand = now;
                ev(kPhDown, 0.0, 0.0);                                           // the record stops at once ...
                ev(kPhMove, 0.0, ck.play(t));                                    // ... and moves on the phone's clock
                delay.store((float)ck.delay); jitter.store((float)ck.jitter());
            }
            else if (c == 'u') { if (down) { const double pt = ck.play(t); lift(pt); } }
            else if (c == 'f' || c == 'j') { if (!down) { ck.off = std::min(ck.minA, ck.minB); ck.delay = std::max(ck.want(), 0.0); } ev(c == 'f' ? kPhFade : kPhFadeJump, std::min(1.0, std::max(0.0, v)), ck.play(t, 1)); }
            else if (c == 'c') { if (!down) { ck.off = std::min(ck.minA, ck.minB); ck.delay = ck.want(); } cut = v > 0.5; ev(kPhCut, cut ? 1.0 : 0.0, ck.play(t, 1)); }
            else if (c == 'q') { echo = t; lastState = 0; }
            lastT = t;
        };

        while (!quit.load() && !ended)
        {
            const double now = nowMs();
            if (now - lastNames > 400.0)
            {
                lastNames = now;
                const std::string n = "{\"l\":" + std::to_string(hk.lang ? hk.lang() : 0) + ",\"me\":[\"" + id_ + "\",\"" + kind + "\"," + std::to_string(port.load()) + "],\"p\":" + peers() + "}";
                if (n != names) { names = n; if (!sendAll(s, wsFrame(names))) break; }
            }
            if (now - lastState >= 20.0)
            {
                lastState = now;
                char x[96]; std::snprintf(x, sizeof(x), "s %.1f %.1f ", echo, down ? ck.delay : ck.want());
                echo = -1;
                if (!sendAll(s, wsFrame(x + (hk.state ? hk.state() : std::string())))) break;
            }
            if (lastState == now && hk.value)
            {
                std::string f; char x[40];
                for (size_t i = 0; i < pv.size(); ++i) { const float v = hk.value(pv[i]); if (v != lv[i]) { lv[i] = v; std::snprintf(x, sizeof(x), " %d %.5g", pv[i], (double)v); f += x; } }
                if (!f.empty() && !sendAll(s, wsFrame("p" + f))) break;
            }
            if (now - lastText > 90.0 && hk.text)
            {
                lastText = now;
                std::string f;
                for (size_t i = 0; i < pt.size(); ++i) { const std::string v = hk.text(pt[i]); if (v != lt[i]) { lt[i] = v; f += (f.empty() ? "" : "\n") + std::to_string(pt[i]) + " "; for (char ch : v) f += (unsigned char)ch < 32 ? ' ' : ch; } }
                if (!f.empty() && !sendAll(s, wsFrame("t" + f))) break;
            }
            if (down && now - lastHand > 700.0) lift(0.0);                       // the finger's reports stopped: let go
            if (now - lastIn > 15000.0) break;                                   // the phone is gone
            const int w = waitSock(s, false, std::max(1, (int)std::min(20.0, 20.0 - (nowMs() - lastState))));
            if (w < 0) break;
            if (w == 0) continue;
            const auto n = ::recv(s, b, sizeof(b), 0);
            if (n == 0 || (n < 0 && !wouldBlock())) break;
            if (n < 0) continue;
            lastIn = nowMs();
            in.append(b, (size_t)n);
            // frames
            while (in.size() >= 2)
            {
                const auto* d = (const unsigned char*)in.data();
                const int op = d[0] & 15; const bool fin = (d[0] & 128) != 0, masked = (d[1] & 128) != 0;
                uint64_t len = d[1] & 127; size_t h = 2;
                if (len == 126) { if (in.size() < 4) break; len = (uint64_t)d[2] << 8 | d[3]; h = 4; }
                else if (len == 127) { ended = true; break; }
                if (!masked || len > 8000) { ended = true; break; }
                if (in.size() < h + 4 + len) break;
                std::string pl(in, h + 4, (size_t)len);
                for (size_t i = 0; i < pl.size(); ++i) pl[i] = (char)(pl[i] ^ (char)d[h + (i & 3)]);
                in.erase(0, h + 4 + (size_t)len);
                if (op == 8) { sendAll(s, wsFrame(pl.substr(0, 2), 8)); ended = true; break; }
                if (op == 9) { sendAll(s, wsFrame(pl, 10)); continue; }
                if (op == 10) continue;
                if (op == 1 || op == 2) msg = pl; else if (op == 0) msg += pl; else { ended = true; break; }
                if (fin) { handle(msg); msg.clear(); }
                else if (msg.size() > 20000) { ended = true; break; }
            }
        }
        (void)lastT;
        if (cut) ev(kPhCut, 0.0, 0.0);
        if (field && hk.command) hk.command(9, 0.0);
        return down;
    }
};

std::string mainAddress()
{
    if (const char* t = std::getenv("SKR_PHONE_IP")) return t;       // screenshots / tests
#if defined(_WIN32)
    WSADATA w; ::WSAStartup(MAKEWORD(2, 2), &w);
#endif
    std::string out;
    const sock_t s = ::socket(AF_INET, SOCK_DGRAM | kSockFlags, 0);
    if (s != kNoSock)
    {   // "connecting" a UDP socket sends nothing; it only asks the system which network leads outside
        sockaddr_in a; std::memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_port = htons(53); a.sin_addr.s_addr = htonl(0x09090909u);
        sockaddr_in me; socklen_t n = sizeof(me);
        if (::connect(s, (sockaddr*)&a, sizeof(a)) == 0 && ::getsockname(s, (sockaddr*)&me, &n) == 0)
        {
            const uint32_t ip = ntohl(me.sin_addr.s_addr); char t[32];
            std::snprintf(t, sizeof(t), "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
            if (localAddress(ip) && (ip >> 24) != 127) out = t;
        }
        closeSock(s);
    }
    if (out.empty()) for (const Net& n : networks()) { out = ipText(n.ip); break; }     // a network without a way out
#if defined(_WIN32)
    ::WSACleanup();
#endif
    return out;
}

PhoneServer::PhoneServer() : im(new Impl)
{
#if defined(_WIN32)
    WSADATA w; ::WSAStartup(MAKEWORD(2, 2), &w);
#endif
}
PhoneServer::~PhoneServer()
{
    stop();
#if defined(_WIN32)
    ::WSACleanup();
#endif
}

bool PhoneServer::start(const std::string& code, int firstPort, int ports, const std::string& id, const std::string& kind, PhoneHooks hooks)
{
    stop();
    for (int p = firstPort; p < firstPort + ports; ++p)
    {
        const sock_t s = ::socket(AF_INET, SOCK_STREAM | kSockFlags, 0);
        if (s == kNoSock) return false;
        int one = 1;
#if defined(_WIN32)
        ::setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char*)&one, sizeof(one));   // a second SKRATCHA takes the next port
#else
        ::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&one, sizeof(one));
#endif
        sockaddr_in a; std::memset(&a, 0, sizeof(a));
        a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_ANY); a.sin_port = htons((unsigned short)p);
        if (::bind(s, (sockaddr*)&a, sizeof(a)) != 0 || ::listen(s, 8) != 0) { closeSock(s); continue; }
        setNonBlocking(s);
        im->lst = s; im->port.store(p); im->code = code; im->id = id; im->kind = kind; im->hk = std::move(hooks); im->openUdp();
        im->quit.store(false);
#if defined(_WIN32)
        ::timeBeginPeriod(1);
#endif
        im->acc = std::thread([this] { im->acceptLoop(); });
        return true;
    }
    return false;
}

void PhoneServer::stop()
{
    if (im->quit.exchange(true)) return;
    if (im->acc.joinable()) im->acc.join();
    if (im->udp != kNoSock) { closeSock(im->udp); im->udp = kNoSock; }
    { std::lock_guard<std::mutex> g(im->addrM); im->others.clear(); }
    closeSock(im->lst); im->lst = kNoSock; im->port.store(0);
#if defined(_WIN32)
    ::timeEndPeriod(1);
#endif
}
bool PhoneServer::running() const { return !im->quit.load(); }
int PhoneServer::port() const { return im->port.load(); }
int PhoneServer::phones() const { return im->phones.load(); }
double PhoneServer::delayMs() const { return im->delay.load(); }
double PhoneServer::jitterMs() const { return im->jitter.load(); }
std::string PhoneServer::peers() const { return im->peers(); }
std::string PhoneServer::lastPhone() const { std::lock_guard<std::mutex> g(im->addrM); return im->addr; }

} // namespace skrdesk

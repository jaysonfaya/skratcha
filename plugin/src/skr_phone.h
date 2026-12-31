// skr_phone.h - the phone web app's connection: a small web server inside the plug-in (HTTP + WebSocket, one TCP port).
// The same code runs in the MPC plug-in and in SKRATCHA Desktop, so there is one web app for both: every SKRATCHA in the
// network says hello on UDP port 8389, the page lists them and switches between them.
// Plain C++ and sockets, no JUCE, so it is tested on its own (desktop/test/phone_test.cpp, Linux and Windows).
//   - the page shows the plug-in's own screen: it asks for the parameters and texts it needs and gets what changes
//   - answers only addresses of the local network; the WebSocket needs the 6-digit code (it is in the QR code)
//   - every finger sample carries the phone's time; the server maps it to a play time: phone clock + offset + delay.
//     offset = the fastest message of the last seconds, delay = one finger interval + the jitter really measured
//   - a finger whose connection dies is lifted (the record is never stuck)
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace skrdesk {


struct PhoneHooks
{
    std::function<void(int kind, double value, double playNs)> event;   // PhoneKind, from the connection threads (serialised)
    std::function<std::string()> state;                                 // the live line for the phone (30-60 / s)
    std::function<int()> lang;                                         // 0 German, 1 English
    std::function<bool(const std::string& name, std::string& data)> file;   // "index.html", "a.bin" ... (tools/web_pack.py)
    int numParams = 0;
    std::function<float(int)> value;                                   // normalised
    std::function<std::string(int)> text;
    std::function<void(int, float)> set;                               // a control on the phone was moved (normalised)
    std::function<void(int, double)> command;                          // 8 = scroll the browser, 9 = a finger is on a finger field
};

std::string mainAddress();        // this device's address in the home network ("" = none)
#if !defined(SKR_DESKTOP)
uint64_t steadyNs();
#endif

class PhoneServer
{
public:
    PhoneServer();
    ~PhoneServer();
    bool start(const std::string& code, int firstPort, int ports, const std::string& id, const std::string& kind, PhoneHooks hooks);   // id: stays the same for this device; kind: "MPC", "PC"
    void stop();
    bool running() const;
    int port() const;
    int phones() const;             // connected right now
    double delayMs() const;         // the delay the last finger got (network + finger interval), 0 = none yet
    double jitterMs() const;
    std::string lastPhone() const;  // address of the phone
    std::string peers() const;      // JSON list of the other SKRATCHAs
private:
    struct Impl;
    std::unique_ptr<Impl> im;
};

} // namespace skrdesk

// skr_touch.h - SKRATCHA: is the finger still on the screen?
//
// The MPC tells a plugin only that a touched value CHANGED, never that the finger was lifted. A finger that rests on
// the record would therefore look like "nobody there". This reader listens (read only, never grabs, never writes) to the
// touch screen's own Linux input device and publishes which fingers are down. If the device cannot be read, ok() stays
// false and SKRATCHA falls back to a time-out.
// Raw system calls are used on purpose: add-ins that hook open / read / poll inside the MPC process stay unaffected.
#pragma once

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#if defined(__linux__)
  #include <cerrno>
  #include <ctime>
  #include <fcntl.h>
  #include <linux/input.h>
  #include <poll.h>
  #include <sys/syscall.h>
  #include <unistd.h>
#endif

namespace skrtouch {

constexpr int kFingers = 10;

class Reader
{
public:
    // audio thread ------------------------------------------------------------------------------------------------
    bool ok() const { return ok_.load(std::memory_order_acquire); }
    int count() const { int n = 0; for (const auto& i : id_) if (i.load(std::memory_order_acquire) != 0) ++n; return n; }
    // the finger that went down last (the one that has just touched the record); false = no finger on the screen
    bool newest(int& slot, uint32_t& id) const
    {
        uint32_t best = 0; slot = -1;
        for (int s = 0; s < kFingers; ++s)
        {
            const uint32_t v = id_[s].load(std::memory_order_acquire);
            if (v != 0 && (slot < 0 || (int32_t)(v - best) > 0)) { best = v; slot = s; }
        }
        id = best;
        return slot >= 0;
    }
    bool down(int slot, uint32_t id) const { return slot >= 0 && slot < kFingers && id_[slot].load(std::memory_order_acquire) == id; }

    // reader thread -----------------------------------------------------------------------------------------------
    const std::string& name() const { return name_; }

    // waits up to ~20 ms for news; call it in a loop from one thread
    void service()
    {
#if defined(__linux__)
        if (fake_ == nullptr) fake_ = std::getenv("SKR_TOUCH_FAKE");          // test harness only
        if (fake_ != nullptr && *fake_ != 0) { serviceFake(); return; }
        if (fd_ < 0)
        {
            if (wait_ > 0) { --wait_; nap(20); return; }
            wait_ = 150;                                                        // look again after 3 s
            find();
            if (fd_ < 0) return;
        }
        struct pollfd p; p.fd = fd_; p.events = POLLIN; p.revents = 0;
        struct timespec ts; ts.tv_sec = 0; ts.tv_nsec = 20000000;
        const long r = syscall(SYS_ppoll, &p, 1, &ts, nullptr, 0);
        if (r <= 0) return;
        struct input_event ev[64];
        const long n = syscall(SYS_read, fd_, ev, sizeof(ev));
        if (n < (long)sizeof(ev[0]))
        {
            if (n < 0 && (errno == EAGAIN || errno == EINTR)) return;
            close();                                                            // device gone
            return;
        }
        for (long i = 0; i < n / (long)sizeof(ev[0]); ++i) handle(ev[i].type, ev[i].code, ev[i].value);
#endif
    }

    void close()
    {
#if defined(__linux__)
        if (fd_ >= 0) syscall(SYS_close, fd_);
        fd_ = -1;
#endif
        ok_.store(false, std::memory_order_release);
        for (auto& i : id_) i.store(0, std::memory_order_release);
    }

    // exposed for the test: one input event
    void handle(int type, int code, int value)
    {
#if defined(__linux__)
        if (type == EV_SYN && code == SYN_DROPPED) { resync(); return; }
        if (type == EV_ABS && mt_)
        {
            if (code == ABS_MT_SLOT) slot_ = value;
            else if (code == ABS_MT_TRACKING_ID && slot_ >= 0 && slot_ < kFingers) set(slot_, value >= 0);
        }
        else if (type == EV_KEY && code == BTN_TOUCH)
        {
            if (!mt_) set(0, value != 0);
            else if (value == 0) for (int s = 0; s < kFingers; ++s) set(s, false);       // nobody on the screen at all
        }
#else
        (void)type; (void)code; (void)value;
#endif
    }
    void setMt(bool v) { mt_ = v; }

private:
    void set(int s, bool on)
    {
        if (on) { if (++next_ == 0) ++next_; id_[s].store(next_, std::memory_order_release); }     // every touch gets its own number
        else id_[s].store(0, std::memory_order_release);
    }

#if defined(__linux__)
    static void nap(int ms) { struct timespec t; t.tv_sec = 0; t.tv_nsec = ms * 1000000L; nanosleep(&t, nullptr); }
    static long io(int fd, unsigned long req, void* p) { return syscall(SYS_ioctl, fd, req, p); }
    static bool bit(const unsigned char* b, int n) { return (b[n >> 3] >> (n & 7)) & 1; }

    void find()
    {
        for (int i = 0; i < 16; ++i)
        {
            char path[32]; std::snprintf(path, sizeof(path), "/dev/input/event%d", i);
            const int fd = (int)syscall(SYS_openat, AT_FDCWD, path, O_RDONLY | O_NONBLOCK | O_CLOEXEC, 0);
            if (fd < 0) continue;
            unsigned char ab[(ABS_MAX >> 3) + 1], kb[(KEY_MAX >> 3) + 1];
            std::memset(ab, 0, sizeof(ab)); std::memset(kb, 0, sizeof(kb));
            io(fd, EVIOCGBIT(EV_ABS, sizeof(ab)), ab);
            io(fd, EVIOCGBIT(EV_KEY, sizeof(kb)), kb);
            const bool mt = bit(ab, ABS_MT_SLOT) && bit(ab, ABS_MT_TRACKING_ID);
            const bool st = bit(ab, ABS_X) && bit(ab, ABS_Y) && bit(kb, BTN_TOUCH);
            if (!mt && !st) { syscall(SYS_close, fd); continue; }
            char nm[64]; std::memset(nm, 0, sizeof(nm));
            io(fd, EVIOCGNAME(sizeof(nm) - 1), nm);
            fd_ = fd; mt_ = mt; name_ = nm;
            resync();
            ok_.store(true, std::memory_order_release);
            return;
        }
    }

    // read the present state (start, or events were lost)
    void resync()
    {
        if (fd_ < 0) return;
        if (mt_)
        {
            struct { int32_t code; int32_t v[kFingers]; } q;
            q.code = ABS_MT_TRACKING_ID; for (int32_t& v : q.v) v = -1;
            if (io(fd_, EVIOCGMTSLOTS(sizeof(q)), &q) >= 0)
                for (int s = 0; s < kFingers; ++s)
                {
                    const bool on = q.v[s] >= 0, was = id_[s].load() != 0;
                    if (on != was) set(s, on);
                }
            struct input_absinfo ai; std::memset(&ai, 0, sizeof(ai));
            if (io(fd_, EVIOCGABS(ABS_MT_SLOT), &ai) >= 0) slot_ = ai.value;
        }
        else
        {
            unsigned char kb[(KEY_MAX >> 3) + 1]; std::memset(kb, 0, sizeof(kb));
            if (io(fd_, EVIOCGKEY(sizeof(kb)), kb) >= 0) { const bool on = bit(kb, BTN_TOUCH); if (on != (id_[0].load() != 0)) set(0, on); }
        }
    }

    void serviceFake()
    {
        name_ = "TEST";
        if (std::strcmp(fake_, "none") == 0) { nap(20); return; }
        int n = 0;
        if (FILE* f = std::fopen(fake_, "r")) { if (std::fscanf(f, "%d", &n) != 1) n = count(); std::fclose(f); }
        for (int s = 0; s < kFingers; ++s) if ((s < n) != (id_[s].load() != 0)) set(s, s < n);
        ok_.store(true, std::memory_order_release);
        nap(2);
    }
    int fd_ = -1, wait_ = 0;
    const char* fake_ = nullptr;
#endif
    std::atomic<bool> ok_{false};
    std::atomic<uint32_t> id_[kFingers] = {};
    uint32_t next_ = 0;
    bool mt_ = true;
    int slot_ = 0;
    std::string name_;
};

} // namespace skrtouch

// phone_mpc.cpp - the MPC plug-in (not the desktop engine) running in real time with its own phone web app server, for
// desktop/test/phone_page_test.py.   phone_mpc <seconds> <log.csv>   (MPC_PLUGIN_FOLDER = a folder with Content/)
#define private public
#define protected public
#include "../plugin/src/SKRATCHA.cpp"
#undef private
#undef protected
int main(int argc, char** argv)
{
    if (argc < 3) return 2;
    const int bs = 128; const double sr = 44100;
    SKRATCHA p; p.prepare(sr, bs); p.reset();
    FILE* log = std::fopen(argv[2], "w"); std::vector<float> L(bs), R(bs); float* o[2] = {L.data(), R.data()};
    const auto t0 = std::chrono::steady_clock::now(); const double secs = std::atof(argv[1]); bool told = false;
    for (long long n = 0; n < (long long)(secs * sr); n += bs)
    {
        const double at = (double)skrdesk::steadyNs() / 1e6;
        mpc::ProcessContext c; c.outputs = o; c.numOutputs = 2; c.numFrames = bs; c.sampleRate = sr; p.process(c);
        double e = 0; for (float v : L) e += v * v;
        std::fprintf(log, "%.3f,%.6f,%.6f,%.5f,0\n", at, p.desktopValue(0), p.desktopValue(1), std::sqrt(e / bs));
        if (!told) { std::lock_guard<std::mutex> g(p.textMutex_); if (p.phInfo_.find("STARTET") == std::string::npos) { told = true; int q = 0; for (int i = 0; i < 120; ++i) q += p.getInt(SKRATCHA::kQr + i) > 0; std::printf("%s|%s|%s|%d\n", p.phAddr_.c_str(), p.phCode_.c_str(), p.phInfo_.c_str(), q); std::fflush(stdout); } }
        std::this_thread::sleep_until(t0 + std::chrono::microseconds((long long)((n + bs) / sr * 1e6)));
    }
    std::fclose(log);
    return 0;
}

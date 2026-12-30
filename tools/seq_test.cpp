// The real ALSA port "SKRATCHA" against a real listener (aseqdump), as the MPC listens to it.
#include "../plugin/src/skr_seq.h"
#include <cstdlib>
#include <unistd.h>
int main()
{
    skrseq::Out o;
    if (!o.open("SKRATCHA")) { std::perror("open /dev/snd/seq"); return 2; }
    std::printf("listeners before: %d\n", o.listeners());
    if (o.listeners() != 0) return 1;
    std::system("aseqdump -l; (timeout 4 aseqdump -p SKRATCHA > seq.txt 2>&1) &");
    for (int i = 0; i < 40 && o.listeners() < 1; ++i) usleep(50000);
    std::printf("listeners after: %d\n", o.listeners());
    if (o.listeners() != 1) return 1;
    const uint8_t m[][3] = {{0xBF, 16, 40}, {0xEF, 0, 64}, {0x9F, 96, 100}, {0xEF, 0, 80}, {0x9F, 97, 100}, {0x8F, 97, 0}, {0x8F, 96, 0}};
    for (auto& b : m) if (!o.send(b)) { std::perror("send"); return 1; }
    sleep(1);
    return 0;
}

// TID + KRYP-motorn i BETONG XL: g++ -std=c++17 -O2 -Isrc tests/tid_test.cpp -o tid_test && ./tid_test
#include "Tid.h"
#include <cstdio>
#include <cmath>
using namespace betong::tid;
static int fel = 0;
#define KOLLA(c, m) do { if (! (c)) { std::printf ("FEL: %s\n", m); ++fel; } else std::printf ("ok: %s\n", m); } while (0)

int main()
{
    Cfg av; for (int i = 0; i < 16; ++i) av.steg[i] = (i % 3) * 0.4f;   // vridna rattar, TID av
    bool samma = true;
    for (double q = 0.0; q < 64.0; q += 0.0625) samma &= pos (av, q) == q;
    KOLLA (samma, "TID av: varje position exakt som förut");

    Cfg c; c.pa = true; c.steg[0] = 1.0f; c.steg[3] = 0.2f; c.steg[9] = 0.85f;
    bool ettor = true, stigande = true; double fore = -1.0; int flyttade = 0;
    for (double q = 0.0; q < 32.0; q += 0.0625)
    {
        const double p = pos (c, q);
        if (std::fmod (q, 4.0) == 0.0 && std::abs (p - q) > 1e-9) ettor = false;
        if (p <= fore) stigande = false;
        if (std::abs (p - q) > 1e-6) ++flyttade;
        fore = p;
    }
    KOLLA (ettor, "TID: ettan i varje takt ligger kvar");
    KOLLA (stigande, "TID: tiden går alltid framåt");
    KOLLA (flyttade > 100, "TID: andra 16-delar flyttar sig");
    KOLLA (std::abs ((pos (c, 0.25) - pos (c, 0.0)) / (pos (c, 0.5) - pos (c, 0.25)) - 2.0) < 1e-9, "TID: full ratt = dubbelt så lång 16-del");

    Cfg k; k.kryp = 1.0f;
    double maxMs = 0; bool lika = true;
    for (int64_t bar = 0; bar < 64; ++bar) { maxMs = std::max (maxMs, std::abs (krypMs (k, 3, bar))); lika &= krypMs (k, 3, bar) == krypMs (k, 3, bar); }
    Cfg hem = k; hem.fran = 40;
    KOLLA (maxMs > 1.0 && maxMs <= 8.0, "KRYP: timingen kryper lite, högst 8 ms");
    KOLLA (lika && krypMs (hem, 3, 40) == 0.0 && krypMs (hem, 3, 30) == 0.0, "KRYP: samma varje gång, HEM börjar om från noll");
    Cfg k0; KOLLA (krypMs (k0, 3, 20) == 0.0, "KRYP av: ingenting");

    std::printf (fel ? "\n%d FEL\n" : "\nALLT OK\n", fel);
    return fel ? 1 : 0;
}

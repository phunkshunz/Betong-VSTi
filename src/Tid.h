#pragma once
// TID + KRYP (samma motor som KUGGE), för BETONG XL.
// TID: takten delas i 16 fält som var och ett får en egen längd (halva till dubbla). Takten håller sin
// längd, så ettan ligger alltid kvar mot allt annat. KRYP: TID och spårens timing kryper långsamt över
// takterna, som slitna potentiometrar. Allt räknas från takten, så samma ställe låter alltid likadant.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace betong::tid
{
struct Cfg
{
    float steg[16] { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    bool pa = false;
    float kryp = 0.0f;
    int64_t fran = 0;   // takten då HEM trycktes
};

inline double hash (uint64_t a, uint64_t b, uint64_t c)
{
    uint64_t x = a * 0x9E3779B97F4A7C15ull ^ (b + 0x7F4A7C15ull) * 0xBF58476D1CE4E5B9ull ^ (c + 0x94D049BB133111EBull);
    x ^= x >> 31; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 27; x *= 0x94D049BB133111EBull; x ^= x >> 31;
    return (double) (x >> 11) / 9007199254740992.0;   // 0..1
}
// mjukt brus -1..1 som ändrar sig långsamt med x
inline double mjukt (uint64_t salt, int i, double x)
{
    const double x0 = std::floor (x), f = x - x0, w = f * f * (3.0 - 2.0 * f);
    auto h = [&] (double xi) { return hash (salt, (uint64_t) (i + 101), (uint64_t) (int64_t) xi) * 2.0 - 1.0; };
    return h (x0) + (h (x0 + 1.0) - h (x0)) * w;
}
inline double krypMangd (const Cfg& c, int64_t bar)
{
    if (c.kryp <= 0.0f) return 0.0;
    return (double) c.kryp * std::clamp ((double) (bar - c.fran) / 8.0, 0.0, 1.0);
}
// var en position (i kvartsnoter) hamnar med TID
inline double pos (const Cfg& c, double ppq, double barPpq = 4.0)
{
    if (! c.pa) return ppq;
    const int64_t bar = (int64_t) std::floor (ppq / barPpq + 1e-9);
    const double x = (ppq - (double) bar * barPpq) / barPpq * 16.0;
    const int seg = std::clamp ((int) std::floor (x), 0, 15);
    const double km = krypMangd (c, bar);
    double f[16], sum = 0.0;
    for (int i = 0; i < 16; ++i)
    {
        double v = c.steg[i];
        if (km > 0.0) v += 0.15 * km * mjukt (0x71D0u, i, (double) (bar - c.fran) / 6.0);
        f[i] = std::exp2 ((std::clamp (v, 0.0, 1.0) - 0.5) * 2.0);
        sum += f[i];
    }
    double start = 0.0;
    for (int i = 0; i < seg; ++i) start += f[i];
    return (double) bar * barPpq + (start + (x - seg) * f[seg]) / sum * barPpq;
}
// KRYP på ett spårs timing i ms (kicken anropar aldrig den här)
inline double krypMs (const Cfg& c, int lane, int64_t bar)
{
    const double km = krypMangd (c, bar);
    if (km <= 0.0) return 0.0;
    return 8.0 * km * mjukt (0x6B52u, lane, (double) (bar - c.fran) / 5.0);
}
} // namespace betong::tid

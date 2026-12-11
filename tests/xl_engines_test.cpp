// BETONG XL: provspelar alla syntmotorer utan JUCE.
// g++ -O2 -std=c++17 tests/xl_engines_test.cpp -o xltest && ./xltest [ut.wav]
// Skriver topp, RMS och längd per motor, och (valfritt) alla motorerna efter varandra i en WAV.
#include "../src/Xl.h"
#include <cstdio>
#include <vector>
#include <cmath>

static void writeWav (const char* path, const std::vector<float>& x, int sr)
{
    FILE* f = std::fopen (path, "wb"); if (! f) return;
    const int n = (int) x.size(), bytes = n * 2;
    auto u32 = [f] (unsigned v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [f] (unsigned short v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (1); u32 (sr); u32 (sr * 2); u16 (2); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    for (float v : x) { v = v > 1 ? 1 : (v < -1 ? -1 : v); short s = (short) std::lrint (v * 32000.0f); std::fwrite (&s, 2, 1, f); }
    std::fclose (f);
}

int main (int argc, char** argv)
{
    const int sr = 48000;
    std::vector<float> all;
    int bad = 0;
    for (int e = 0; e < betong::xl::kNumEngines; ++e)
    {
        for (float kar : { 0.0f, 0.5f, 1.0f })
        {
            betong::xl::SynthVoice v;
            v.start (e, (float) sr, 0.0f, 0.0f, kar, 0.5f, 1234u + (unsigned) e);
            double s2 = 0; float pk = 0; int n = 0; bool nan = false;
            std::vector<float> buf;
            while (v.active && n < sr * 8) { const float y = v.tick(); nan |= ! std::isfinite (y); s2 += y * y; pk = std::fmax (pk, std::fabs (y)); buf.push_back (y); ++n; }
            const double rms = std::sqrt (s2 / std::max (1, n));
            std::printf ("%-11s kar %.1f  topp %.2f  rms %.3f  längd %4.0f ms%s\n", betong::xl::engineName (e), kar, pk, rms, n * 1000.0 / sr, nan ? "  NAN" : "");
            if (nan || pk > 1.6f || pk < 0.15f || n >= sr * 8) ++bad;
            if (kar == 0.5f) { all.insert (all.end(), buf.begin(), buf.end()); all.insert (all.end(), (size_t) (sr / 4), 0.0f); }
        }
    }
    // tonhöjd och längd följer rattarna
    for (float len : { 0.0f, 1.0f })
    {
        betong::xl::SynthVoice v; v.start (betong::xl::Kick808, (float) sr, 0, 0, 0.5f, len, 1);
        int n = 0; while (v.active) { v.tick(); ++n; }
        std::printf ("KICK 808 längd %.0f -> %d ms\n", len, n * 1000 / sr);
    }
    if (argc > 1) writeWav (argv[1], all, sr);
    std::printf ("avvikande: %d\n", bad);
    return bad ? 1 : 0;
}

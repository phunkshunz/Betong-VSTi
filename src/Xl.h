#pragma once

// BETONG XL: syntmotorerna.
//
// Varje pad har en syntröst bredvid sitt sampel. BLEND glider mellan dem:
// 0 = bara sampel (som vanliga BETONG), 1 = bara synt. Mitt emellan spelar båda,
// lika starkt (equal power), så en syntkick kan läggas under en sampelkick.
//
// Tjugo motorer, alla gjorda för techno: 808- och 909-kickar, hats ur sex
// fyrkantsvågor som på originalen, clap med tre smällar, knack av modalsyntes,
// FM-klocka, chip-blipp och mikroklick. Tre rattar per motor:
//   TON    -12..+12 halvtoner runt motorns grundton
//   KARAKTÄR  0..1, betyder olika saker per motor (drive, brus, ratio, Q ...)
//   LÄNGD     0..1, 0.5 = motorns egen längd, 0 = en fjärdedel, 1 = fyra gånger
//
// Ingen JUCE här: rena C++ och matte, så att motorerna går att testa var för sig.

#include <array>
#include <cmath>
#include <cstdint>

namespace betong::xl
{
enum Engine
{
    Kick808, Kick909, KickHard, Snare909, Snare808, Clap, HatClosed, HatOpen, Metall, Rim,
    Tom, Konga, FmBell, Cowbell, Knack, Shaker, Zap, Chip, Klick, SubPluck,
    kNumEngines
};

inline const char* engineName (int e)
{
    static const char* n[kNumEngines] = {
        "KICK 808", "KICK 909", "KICK HÅRD", "SNARE 909", "SNARE 808", "CLAP", "HAT STÄNGD", "HAT ÖPPEN",
        "METALL", "RIM", "TOM", "KONGA", "FM-KLOCKA", "KOBJÄLLRA", "KNACK", "SHAKER", "ZAP", "CHIP",
        "KLICK", "SUB-PLUCK" };
    return (e >= 0 && e < kNumEngines) ? n[e] : "?";
}

inline const char* engineNameEn (int e)
{
    static const char* n[kNumEngines] = {
        "KICK 808", "KICK 909", "KICK HARD", "SNARE 909", "SNARE 808", "CLAP", "HAT CLOSED", "HAT OPEN",
        "METAL", "RIM", "TOM", "CONGA", "FM BELL", "COWBELL", "KNOCK", "SHAKER", "ZAP", "CHIP",
        "CLICK", "SUB PLUCK" };
    return (e >= 0 && e < kNumEngines) ? n[e] : "?";
}

// Motorn varje pad öppnar med, efter padrollerna i Presets.h
constexpr int kDefaultEngine[16] = { Kick909, Kick808, HatClosed, HatOpen, Clap, Snare909, Tom, Tom,
                                     Knack, Cowbell, Rim, Shaker, SubPluck, FmBell, Metall, Zap };
constexpr float kDefaultTon[16] = { 0, -3, 0, 0, 0, 0, -5, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

// Motorer som passar en roll, för slumpen
inline int randomEngineForPad (int pad, float r)
{
    static const int kick[] = { Kick808, Kick909, KickHard, SubPluck };
    static const int hatC[] = { HatClosed, Klick, Shaker, Chip };
    static const int hatO[] = { HatOpen, Metall, Shaker };
    static const int clap[] = { Clap, Snare909, Snare808, Rim };
    static const int tom[]  = { Tom, Konga, Knack, Kick808 };
    static const int perc[] = { Knack, Cowbell, FmBell, Konga, Chip, Klick, Rim, Zap, Metall };
    static const int fx[]   = { Zap, Chip, Metall, FmBell, Knack, Klick };
    auto pick = [r] (const int* a, int n) { int i = (int) (r * (float) n); return a[i < 0 ? 0 : (i >= n ? n - 1 : i)]; };
    switch (pad)
    {
        case 0: case 1:   return pick (kick, 4);
        case 2:           return pick (hatC, 4);
        case 3:           return pick (hatO, 3);
        case 4: case 5:   return pick (clap, 4);
        case 6: case 7:   return pick (tom, 4);
        case 12:          return r < 0.6f ? SubPluck : pick (kick, 4);
        case 14: case 15: return pick (fx, 6);
        default:          return pick (perc, 9);
    }
}

//==============================================================================
// Små byggstenar

struct Noise
{
    uint32_t s = 0x9E3779B9u;
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (int32_t) s * (1.0f / 2147483648.0f); }
};

// Cytomic/TPT state variable filter: LP, BP och HP på en gång
struct Svf
{
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    float lp = 0, bp = 0, hp = 0;
    void set (float freq, float q, float sr)
    {
        freq = freq < 10.0f ? 10.0f : (freq > sr * 0.45f ? sr * 0.45f : freq);
        g = std::tan (3.14159265f * freq / sr);
        k = 1.0f / (q < 0.1f ? 0.1f : q);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void tick (float x)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
};

inline float decayCoef (float seconds, float sr) { return std::exp (-1.0f / ((seconds < 0.0005f ? 0.0005f : seconds) * sr)); }
inline float softClip (float x) { return std::tanh (x); }
constexpr float kTwoPi = 6.28318530718f;

//==============================================================================
// En syntröst. Startas av start(), renderas sampel för sampel av tick().
struct SynthVoice
{
    bool fresh=false;
    int releaseAt=0;
    float lockEnv=1,lockCoef=1,lockCut=1,lockTone=0,lockBoost=1;
    float load=0,loadK=0,colour=0,prev=0;
    bool active = false, releasing = false;
    int engine = 0, lane = 0, pad = 0, delay = 0;
    float gain = 1, gl = 1, gr = 1, fade = 1, fadeStep = 0;

    // inre läge
    float sr = 48000, t = 0, dt = 1.0f / 48000.0f;
    float f0 = 50, kar = 0.5f, lenMul = 1;
    double ph[6] {};
    float amp = 1, ampK = 1, amp2 = 1, amp2K = 1, amp3 = 1, amp3K = 1;
    float pEnv = 1, pEnvK = 1;
    float drive = 1, trim = 1;
    float holdVal = 0, holdPhase = 0;
    Svf fa, fb, fc;
    Noise rng;
    int samplesLeft = 0;

    // semi = padens pitch + ton från sekvensern, ton = TON-ratten, kar och len 0..1
    void start (int eng, float sampleRate, float semi, float ton, float karakter, float len, uint32_t seed)
    {
        engine = eng < 0 ? 0 : (eng >= kNumEngines ? kNumEngines - 1 : eng);
        sr = sampleRate; dt = 1.0f / sr; t = 0;
        kar = karakter < 0 ? 0 : (karakter > 1 ? 1 : karakter);
        lenMul = std::exp2 ((len - 0.5f) * 4.0f);
        const float fs = std::exp2 ((semi + ton) / 12.0f);
        for (auto& p : ph) p = 0.0;
        fa = {}; fb = {}; fc = {};
        rng.s = seed | 1u;
        holdVal = 0; holdPhase = 1;
        amp = 1; amp2 = 1; amp3 = 1; pEnv = 1; drive = 1; trim = 1;
        active = true; releasing = false; fade = 1; fadeStep = 0;
        samplesLeft = (int) (sr * 8.0f);

        switch (engine)
        {
            case Kick808:
                f0 = 49.0f * fs;
                pEnvK = decayCoef (0.010f + kar * 0.035f, sr);
                ampK = decayCoef (0.42f * lenMul, sr);
                drive = 1.1f + kar * 1.4f; trim = 0.92f;
                break;
            case Kick909:
                f0 = 54.0f * fs;
                pEnvK = decayCoef (0.007f + kar * 0.012f, sr);
                ampK = decayCoef (0.24f * lenMul, sr);
                amp2K = decayCoef (0.0025f, sr);               // klicket
                fa.set (2500.0f, 0.7f, sr);
                drive = 1.6f + kar * 2.5f; trim = 0.72f;
                break;
            case KickHard:
                f0 = 51.0f * fs;
                pEnvK = decayCoef (0.018f, sr);
                ampK = decayCoef (0.30f * lenMul, sr);
                fa.set (5200.0f - kar * 2400.0f, 0.6f, sr);    // tämjer fräset efter disten
                drive = 4.0f + kar * 14.0f; trim = 0.85f;
                break;
            case Snare909:
                f0 = 182.0f * fs;
                pEnvK = decayCoef (0.012f, sr);
                ampK = decayCoef (0.07f * lenMul, sr);          // ton
                amp2K = decayCoef (0.14f * lenMul, sr);         // brus
                fa.set (1300.0f, 0.7f, sr);                     // HP
                fb.set (9000.0f, 0.7f, sr);                     // LP
                trim = 0.75f;
                break;
            case Snare808:
                f0 = 236.0f * fs;
                ampK = decayCoef (0.095f * lenMul, sr);
                amp2K = decayCoef ((0.04f + kar * 0.12f) * lenMul, sr);
                fa.set (5200.0f * std::sqrt (fs), 0.9f, sr);    // snärjan
                trim = 0.68f;
                break;
            case Clap:
                f0 = 1150.0f * fs;
                fa.set (f0, 2.2f, sr);
                fb.set (f0 * 2.1f, 1.2f, sr);
                ampK = decayCoef (0.0035f, sr);                  // smällarna
                amp2K = decayCoef (0.16f * lenMul, sr);          // svansen
                trim = 0.85f;
                break;
            case HatClosed:
            case HatOpen:
                f0 = fs;                                        // skalar de sex frekvenserna
                fa.set (10000.0f * std::sqrt (fs), 1.0f, sr);   // BP
                fb.set (7000.0f + kar * 2000.0f, 0.7f, sr);     // HP
                ampK = decayCoef ((engine == HatClosed ? 0.045f : 0.30f) * lenMul, sr);
                trim = 2.8f;
                break;
            case Metall:
                f0 = 410.0f * fs;
                fa.set (3200.0f + kar * 5000.0f, 1.4f, sr);
                fb.set (1800.0f, 0.7f, sr);                     // HP
                ampK = decayCoef (0.65f * lenMul, sr);
                trim = 1.0f;
                break;
            case Rim:
                f0 = fs;
                fa.set (480.0f * fs, 14.0f, sr);
                fb.set (1680.0f * fs, 18.0f, sr);
                fc.set (600.0f, 0.7f, sr);                      // HP
                ampK = decayCoef (0.035f * lenMul, sr);
                trim = 1.6f;
                break;
            case Tom:
                f0 = 110.0f * fs;
                pEnvK = decayCoef (0.05f, sr);
                ampK = decayCoef (0.32f * lenMul, sr);
                amp2K = decayCoef (0.012f, sr);
                fa.set (1800.0f * fs, 1.0f, sr);
                trim = 0.85f;
                break;
            case Konga:
                f0 = 290.0f * fs;
                pEnvK = decayCoef (0.009f, sr);
                ampK = decayCoef ((0.08f + kar * 0.12f) * lenMul, sr);
                trim = 0.8f;
                break;
            case FmBell:
                f0 = 620.0f * fs;
                pEnvK = decayCoef (0.06f, sr);                  // modulationsindex
                ampK = decayCoef (0.55f * lenMul, sr);
                trim = 0.85f;
                break;
            case Cowbell:
                f0 = fs;
                fa.set (2400.0f * fs * (0.8f + kar * 0.6f), 2.5f, sr);
                ampK = decayCoef (0.16f * lenMul, sr);          // svansen (styr när rösten är klar)
                amp2K = decayCoef (0.012f, sr);                 // första smällen
                trim = 0.8f;
                break;
            case Knack:
                f0 = 240.0f * fs;
                ampK = decayCoef ((0.02f + kar * 0.28f) * lenMul, sr);
                amp2K = decayCoef ((0.02f + kar * 0.28f) * 0.55f * lenMul, sr);
                amp3K = decayCoef ((0.02f + kar * 0.28f) * 0.30f * lenMul, sr);
                pEnvK = decayCoef (0.006f, sr);
                trim = 0.45f;
                break;
            case Shaker:
                f0 = fs;
                fa.set (6500.0f * fs, 1.3f, sr);
                fb.set (3500.0f, 0.7f, sr);
                amp2 = 0.0f;                                    // insvängning
                amp2K = 1.0f / ((0.002f + kar * 0.03f) * sr);
                ampK = decayCoef (0.065f * lenMul, sr);
                trim = 0.85f;
                break;
            case Zap:
                f0 = 70.0f * fs;
                pEnvK = decayCoef (0.004f + kar * 0.045f, sr);
                ampK = decayCoef (0.13f * lenMul, sr);
                trim = 0.75f;
                break;
            case Chip:
                f0 = 420.0f * fs;
                pEnvK = decayCoef (0.03f, sr);
                ampK = decayCoef (0.12f * lenMul, sr);
                trim = 0.7f;
                break;
            case Klick:
                f0 = 2600.0f * fs;
                fa.set (3500.0f, 0.7f, sr);                     // HP på bruset
                ampK = decayCoef (0.004f * lenMul, sr);
                amp2K = decayCoef (0.0012f, sr);
                trim = 0.9f;
                break;
            case SubPluck:
                f0 = 55.0f * fs;
                pEnvK = decayCoef (0.02f, sr);
                ampK = decayCoef (0.26f * lenMul, sr);
                amp2 = 0.0f; amp2K = 1.0f / (0.002f * sr);      // 2 ms insvängning mot klick
                drive = 1.0f + kar * 5.0f;
                fa.set (900.0f + kar * 2500.0f, 0.8f, sr);
                trim = 0.85f;
                break;
            default: break;
        }
    }

    // ett sampel ut (mono). Sätter active = false när rösten har klingat ut.
    float tick()
    {
        float y = 0.0f;
        auto osc = [this] (int i, float f) { ph[i] += (double) (f * dt); if (ph[i] >= 1.0) ph[i] -= std::floor (ph[i]); return (float) ph[i]; };
        // PolyBLEP: smooth each edge of the free-running metal oscillators.
        auto sq=[&](int i,float f){
            float delta=f*dt;
            float p=osc(i,f);
            if(delta>=.5f || delta<=0)return 0.f;
            auto edge=[delta](float x){
                if(x<delta){x/=delta;return 2*x-x*x-1;}
                if(x>1-delta){x=(x-1)/delta;return x*x+2*x+1;}
                return 0.f;
            };
            return (p<.5f?1.f:-1.f)+edge(p)-edge(p<.5f?p+.5f:p-.5f);
        };

        switch (engine)
        {
            case Kick808:
            {
                const float f = f0 * (1.0f + (1.5f + kar * 3.5f) * pEnv);
                y = std::sin (kTwoPi * osc (0, f));
                y = softClip (y * drive) / softClip (drive) * amp;
                pEnv *= pEnvK; amp *= ampK;
                break;
            }
            case Kick909:
            {
                const float f = f0 * (1.0f + (2.4f + kar * 3.0f) * pEnv);
                float body = std::sin (kTwoPi * osc (0, f));
                body = softClip (body * drive) / softClip (drive);
                fa.tick (rng.next()); const float click = fa.hp * amp2 * 0.45f;
                y = body * amp + click;
                pEnv *= pEnvK; amp *= ampK; amp2 *= amp2K;
                break;
            }
            case KickHard:
            {
                const float f = f0 * (1.0f + 6.0f * pEnv);
                float body = std::sin (kTwoPi * osc (0, f)) * amp;
                body = softClip (body * drive);
                fa.tick (body);
                y = fa.lp * (0.4f + 0.6f * amp);
                pEnv *= pEnvK; amp *= ampK;
                break;
            }
            case Snare909:
            {
                const float pe = 1.0f + 0.5f * pEnv;
                const float tone = std::sin (kTwoPi * osc (0, f0 * pe)) * 0.6f + std::sin (kTwoPi * osc (1, f0 * 1.82f * pe)) * 0.4f;
                fa.tick (rng.next()); fb.tick (fa.hp);
                const float nz = fb.lp;
                y = tone * amp * (1.0f - 0.55f * kar) + nz * amp2 * (0.45f + 0.75f * kar);
                pEnv *= pEnvK; amp *= ampK; amp2 *= amp2K;
                break;
            }
            case Snare808:
            {
                const float tone = std::sin (kTwoPi * osc (0, f0)) * 0.65f + std::sin (kTwoPi * osc (1, f0 * 2.0f)) * 0.25f;
                fa.tick (rng.next());
                y = tone * amp + fa.bp * amp2 * 1.4f;
                amp *= ampK; amp2 *= amp2K;
                break;
            }
            case Clap:
            {
                const float spread = 0.007f + kar * 0.010f;
                // tre korta smällar, sedan svansen från den sista
                float e = 0.0f;
                for (int b = 0; b < 3; ++b)
                {
                    const float tb = t - spread * (float) b;
                    if (tb >= 0.0f) e += std::exp (-tb / 0.0035f) * (b == 2 ? 1.0f : 0.8f);
                }
                const float tail = t > spread * 2.0f ? amp2 : 0.0f;
                if (t > spread * 2.0f) amp2 *= amp2K;
                const float n = rng.next();
                fa.tick (n); fb.tick (n);
                y = fa.bp * (e + tail * 0.9f) + fb.bp * e * 0.25f;
                amp = e + tail;                                  // för att veta när den är klar
                break;
            }
            case HatClosed:
            case HatOpen:
            {
                static const float fr[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
                float m = 0.0f;
                for (int i = 0; i < 6; ++i) m += sq (i, fr[i] * f0 * 2.0f);
                m = m * (1.0f / 6.0f) + rng.next() * kar * 0.5f;
                fa.tick (m); fb.tick (fa.bp);
                y = fb.hp * amp;
                amp *= ampK;
                break;
            }
            case Metall:
            {
                static const float rt[6] = { 1.0f, 1.342f, 1.2312f, 1.6532f, 1.9523f, 2.1523f };
                const float a = sq (0, f0 * rt[0]) * sq (1, f0 * rt[1]);
                const float b = sq (2, f0 * rt[2]) * sq (3, f0 * rt[3]);
                const float c = sq (4, f0 * rt[4]) * sq (5, f0 * rt[5]);
                fa.tick ((a + b + c) * (1.0f / 3.0f)); fb.tick (fa.bp);
                y = fb.hp * amp;
                amp *= ampK;
                break;
            }
            case Rim:
            {
                const float ex = (t < 0.0012f ? rng.next() * 0.6f : 0.0f) + (t == 0.0f ? 1.0f : 0.0f);
                fa.tick (ex); fb.tick (ex);
                const float mix = fa.bp * (1.0f - 0.5f * kar) + fb.bp * (0.5f + 0.5f * kar);
                fc.tick (mix);
                y = fc.hp * amp;
                amp *= ampK;
                break;
            }
            case Tom:
            {
                const float f = f0 * (1.0f + (0.5f + kar * 1.6f) * pEnv);
                fa.tick (rng.next());
                y = std::sin (kTwoPi * osc (0, f)) * amp + fa.bp * amp2 * 0.35f;
                pEnv *= pEnvK; amp *= ampK; amp2 *= amp2K;
                break;
            }
            case Konga:
            {
                const float f = f0 * (1.0f + 0.35f * pEnv);
                const float p = osc (0, f);
                y = (std::sin (kTwoPi * p) + 0.18f * std::sin (2.0f * kTwoPi * p)) * amp;
                pEnv *= pEnvK; amp *= ampK;
                break;
            }
            case FmBell:
            {
                const float ratio = 1.4f + kar * 2.1f;
                const float idx = 0.6f + 5.5f * pEnv;
                const float m = std::sin (kTwoPi * osc (1, f0 * ratio));
                ph[0] += (double) (f0 * dt); if (ph[0] >= 1.0) ph[0] -= 1.0;
                y = std::sin (kTwoPi * (float) ph[0] + idx * m) * amp;
                pEnv *= pEnvK; amp *= ampK;
                break;
            }
            case Cowbell:
            {
                const float m = sq (0, 540.0f * f0) * 0.5f + sq (1, 800.0f * f0) * 0.5f;
                fa.tick (m);
                y = fa.bp * (0.6f * amp2 + 0.4f * amp);
                amp *= ampK; amp2 *= amp2K;
                break;
            }
            case Knack:
            {
                // modalsyntes: tre deltoner, trä åt ena hållet och metall åt andra
                const float r2 = 2.32f + kar * 0.44f, r3 = 4.25f + kar * 1.6f;
                const float f = f0 * (1.0f + 0.08f * pEnv);
                y = std::sin (kTwoPi * osc (0, f)) * amp + std::sin (kTwoPi * osc (1, f * r2)) * amp2 * 0.5f
                  + std::sin (kTwoPi * osc (2, f * r3)) * amp3 * 0.25f;
                if (t < 0.0008f) y += rng.next() * 0.3f;
                pEnv *= pEnvK; amp *= ampK; amp2 *= amp2K; amp3 *= amp3K;
                break;
            }
            case Shaker:
            {
                if (amp2 < 1.0f) amp2 += amp2K; else amp *= ampK;
                const float e = (amp2 < 1.0f ? amp2 : 1.0f) * amp;
                fa.tick (rng.next()); fb.tick (fa.bp);
                y = fb.hp * e;
                break;
            }
            case Zap:
            {
                const float f = f0 + 2900.0f * f0 / 70.0f * pEnv;
                y = std::sin (kTwoPi * osc (0, f)) * amp;
                pEnv *= pEnvK; amp *= ampK;
                break;
            }
            case Chip:
            {
                // fyrkant med tonfall, få bitar och låg samplingsfrekvens, stegad envelope
                const float f = f0 * (1.0f + 0.5f * pEnv);
                const float s = sq (0, f);
                const float holdRate = (12000.0f - kar * 9000.0f) * dt;
                holdPhase += holdRate;
                if (holdPhase >= 1.0f)
                {
                    holdPhase -= 1.0f;
                    const float bits = std::exp2 (8.0f - kar * 5.0f);
                    const float env = std::floor (amp * 15.0f + 0.5f) / 15.0f;
                    holdVal = std::floor (s * env * bits + 0.5f) / bits;
                }
                y = holdVal;
                pEnv *= pEnvK; amp *= ampK;
                break;
            }
            case Klick:
            {
                fa.tick (rng.next());
                y = std::sin (kTwoPi * osc (0, f0)) * amp * (1.0f - 0.6f * kar) + fa.hp * amp2 * (0.3f + 0.7f * kar);
                if (t == 0.0f) y += 0.6f;
                amp *= ampK; amp2 *= amp2K;
                break;
            }
            case SubPluck:
            {
                if (amp2 < 1.0f) amp2 += amp2K;
                const float f = f0 * (1.0f + 0.12f * pEnv);
                const float p = osc (0, f);
                float s = std::sin (kTwoPi * p) + 0.25f * std::sin (2.0f * kTwoPi * p);
                s = softClip (s * drive) / softClip (drive);
                fa.tick (s);
                y = fa.lp * amp * (amp2 < 1.0f ? amp2 : 1.0f);
                pEnv *= pEnvK; amp *= ampK;
                break;
            }
            default: break;
        }

        t += dt;
        if (--samplesLeft <= 0 || (t > 0.006f && amp < 0.0005f)) active = false;
        return y * trim;
    }
};

//==============================================================================
// Färdiga XL-kit: syntröst och sampelläge för varje pad. Samplen kommer från kitet med
// samma namn i Presets.h. Kit som inte finns här spelar bara sampel (blend 0), som i BETONG.
struct HybridPad { int eng; float blend, ton, kar, len; int smode; float djup, storlek; };
struct HybridKit { const char* name; HybridPad pads[16]; };
inline const HybridKit kHybridKits[] = {
    { "XL Hybridtunnel", { { 1, 0.45f, 0.0f, 0.4f, 0.45f, 0, 0.5f, 0.5f }, { 0, 0.35f, -3.0f, 0.3f, 0.7f, 0, 0.5f, 0.5f }, { 6, 0.3f, 0.0f, 0.2f, 0.5f, 0, 0.5f, 0.5f }, { 7, 0.25f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 5, 0.4f, 0.0f, 0.6f, 0.5f, 0, 0.5f, 0.5f }, { 3, 0.3f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 10, 0.5f, -5.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 10, 0.5f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 14, 0.6f, 0.0f, 0.4f, 0.5f, 0, 0.5f, 0.5f }, { 13, 0.25f, -2.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 9, 0.5f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 15, 0.4f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 19, 0.4f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 12, 0.3f, -5.0f, 0.3f, 0.5f, 0, 0.5f, 0.5f }, { 8, 0.0f, 0.0f, 0.5f, 0.5f, 3, 0.6f, 0.5f }, { 16, 0.0f, 0.0f, 0.5f, 0.5f, 2, 0.5f, 0.3f } } },
    { "XL 808 Bunker", { { 0, 0.55f, -2.0f, 0.6f, 0.6f, 0, 0.5f, 0.5f }, { 2, 0.4f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 6, 0.5f, 0.0f, 0.4f, 0.5f, 0, 0.5f, 0.5f }, { 7, 0.4f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 4, 0.5f, 0.0f, 0.6f, 0.5f, 0, 0.5f, 0.5f }, { 5, 0.35f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 10, 0.6f, -7.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 10, 0.6f, -2.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 13, 0.6f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 12, 0.3f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 9, 0.6f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 15, 0.3f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 19, 0.5f, -2.0f, 0.8f, 0.5f, 0, 0.5f, 0.5f }, { 12, 0.0f, 0.0f, 0.5f, 0.5f, 1, 0.4f, 0.6f }, { 8, 0.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 16, 0.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f } } },
    { "XL Klickfabrik", { { 1, 0.3f, 2.0f, 0.2f, 0.35f, 0, 0.5f, 0.5f }, { 18, 0.5f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 18, 0.6f, 3.0f, 0.3f, 0.5f, 0, 0.5f, 0.5f }, { 7, 0.3f, 0.0f, 0.5f, 0.3f, 0, 0.5f, 0.5f }, { 5, 0.2f, 0.0f, 0.5f, 0.5f, 2, 0.3f, 0.15f }, { 3, 0.2f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 11, 0.5f, -5.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 11, 0.5f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 17, 0.5f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 14, 0.7f, 5.0f, 0.2f, 0.5f, 0, 0.5f, 0.5f }, { 9, 0.5f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 15, 0.5f, 0.0f, 0.1f, 0.5f, 0, 0.5f, 0.5f }, { 19, 0.3f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 12, 0.0f, 0.0f, 0.5f, 0.5f, 1, 0.3f, 0.8f }, { 17, 0.4f, 7.0f, 0.7f, 0.5f, 0, 0.5f, 0.5f }, { 16, 0.4f, 0.0f, 0.2f, 0.5f, 0, 0.5f, 0.5f } } },
    { "XL Kornfält", { { 0, 0.3f, -1.0f, 0.3f, 0.65f, 0, 0.5f, 0.5f }, { 0, 0.25f, -5.0f, 0.5f, 0.8f, 0, 0.5f, 0.5f }, { 6, 0.2f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 8, 0.3f, 0.0f, 0.3f, 0.5f, 0, 0.5f, 0.5f }, { 5, 0.25f, 0.0f, 0.5f, 0.5f, 3, 0.4f, 0.3f }, { 3, 0.2f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 10, 0.4f, -6.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 10, 0.4f, -1.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 14, 0.5f, -5.0f, 0.8f, 0.5f, 0, 0.5f, 0.5f }, { 12, 0.5f, -7.0f, 0.2f, 0.5f, 0, 0.5f, 0.5f }, { 9, 0.3f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 15, 0.3f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 19, 0.35f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 12, 0.0f, 0.0f, 0.5f, 0.5f, 3, 0.8f, 0.7f }, { 8, 0.0f, 0.0f, 0.5f, 0.5f, 3, 0.9f, 0.9f }, { 16, 0.0f, 0.0f, 0.5f, 0.5f, 3, 0.6f, 0.4f } } },
    { "XL Klonkrig", { { 2, 0.45f, 0.0f, 0.6f, 0.5f, 0, 0.5f, 0.5f }, { 1, 0.3f, -2.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 6, 0.3f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 7, 0.3f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 5, 0.3f, 0.0f, 0.5f, 0.5f, 2, 0.5f, 0.2f }, { 3, 0.3f, 0.0f, 0.5f, 0.5f, 2, 0.3f, 0.1f }, { 10, 0.5f, -4.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 10, 0.5f, 1.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 13, 0.3f, 0.0f, 0.5f, 0.5f, 2, 0.4f, 0.25f }, { 8, 0.3f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 9, 0.4f, 0.0f, 0.5f, 0.5f, 2, 0.6f, 0.05f }, { 15, 0.3f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 19, 0.3f, 0.0f, 0.9f, 0.5f, 0, 0.5f, 0.5f }, { 12, 0.0f, 0.0f, 0.5f, 0.5f, 2, 0.5f, 0.4f }, { 8, 0.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 16, 0.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f } } },
    { "XL Ren Synt", { { 1, 1.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 0, 1.0f, -3.0f, 0.5f, 0.7f, 0, 0.5f, 0.5f }, { 6, 1.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 7, 1.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 5, 1.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 3, 1.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 10, 1.0f, -5.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 10, 1.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 14, 1.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 13, 1.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 9, 1.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 15, 1.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 19, 1.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 12, 1.0f, -5.0f, 0.3f, 0.5f, 0, 0.5f, 0.5f }, { 8, 1.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 16, 1.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f } } },
    { "XL Metallverkstad", { { 2, 0.5f, 0.0f, 0.7f, 0.5f, 0, 0.5f, 0.5f }, { 0, 0.35f, -4.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 6, 0.4f, 0.0f, 0.6f, 0.5f, 1, 0.3f, 0.2f }, { 8, 0.5f, 0.0f, 0.6f, 0.5f, 0, 0.5f, 0.5f }, { 5, 0.3f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 3, 0.35f, 0.0f, 0.8f, 0.5f, 0, 0.5f, 0.5f }, { 10, 0.4f, -6.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 8, 0.6f, -5.0f, 0.5f, 0.4f, 0, 0.5f, 0.5f }, { 14, 0.6f, 0.0f, 1.0f, 0.5f, 0, 0.5f, 0.5f }, { 12, 0.6f, 0.0f, 0.9f, 0.5f, 0, 0.5f, 0.5f }, { 9, 0.4f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 15, 0.3f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 19, 0.3f, 0.0f, 1.0f, 0.5f, 0, 0.5f, 0.5f }, { 12, 0.0f, 0.0f, 0.5f, 0.5f, 1, 0.5f, 0.4f }, { 8, 0.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 8, 0.4f, -12.0f, 0.5f, 0.8f, 0, 0.5f, 0.5f } } },
    { "XL Detroit Hybrid", { { 1, 0.4f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 0, 0.3f, -3.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 6, 0.35f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 7, 0.35f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 5, 0.35f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 3, 0.4f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 10, 0.5f, -5.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 10, 0.5f, 2.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 12, 0.4f, 0.0f, 0.4f, 0.5f, 0, 0.5f, 0.5f }, { 11, 0.4f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 9, 0.5f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 15, 0.3f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 19, 0.3f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 12, 0.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 8, 0.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f }, { 16, 0.0f, 0.0f, 0.5f, 0.5f, 0, 0.5f, 0.5f } } },
};
constexpr int kNumHybridKits = (int) (sizeof (kHybridKits) / sizeof (kHybridKits[0]));
} // namespace betong::xl

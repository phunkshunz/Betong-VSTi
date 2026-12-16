#pragma once

#include <juce_dsp/juce_dsp.h>
#include <cmath>

// Små DSP-byggstenar för BETONG. Allt här körs i ljudtråden: inga allokeringar.
namespace betong
{
inline float fastTanh (float x) noexcept
{
    // Padé-approximation, mjuk och billig, klipps vid ±3
    x = juce::jlimit (-3.0f, 3.0f, x);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

//==============================================================================
// Zavalishin TPT state-variable filter (stabil vid snabb modulering och hög resonans)
struct Svf
{
    enum Mode { LP, HP, BP, Notch };

    void reset() noexcept { ic1 = ic2 = 0.0f; }

    void setParams (float cutoffHz, float resonance01, double sampleRate) noexcept
    {
        cutoffHz = juce::jlimit (16.0f, (float) (sampleRate * 0.45), cutoffHz);
        g = std::tan (juce::MathConstants<float>::pi * cutoffHz / (float) sampleRate);
        // resonans 0..1 -> k 2..0.02 (nära självsvängning i toppen)
        k = 2.0f - 1.98f * juce::jlimit (0.0f, 1.0f, resonance01);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    float process (float x, Mode mode) noexcept
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        switch (mode)
        {
            case LP:    return v2;
            case HP:    return x - k * v1 - v2;
            case BP:    return v1;
            case Notch: return x - k * v1;
        }
        return v2;
    }

    float g = 0, k = 2, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
};

struct OnePole
{
    float z = 0.0f, a = 0.0f;
    void setCutoff (float hz, double sr) noexcept { a = std::exp (-juce::MathConstants<float>::twoPi * hz / (float) sr); }
    float lp (float x) noexcept { z = x + a * (z - x); return z; }
    float hp (float x) noexcept { return x - lp (x); }
};

//==============================================================================
// Ett spårs kedja: drive -> techno-filter (med envelope) -> crush. Körs 2x översamplat.
class LaneChain
{
public:
    enum FilterType { LP24, LP12, HP12, BP12, Notch, Off };

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        oversampler->initProcessing ((size_t) maxBlock);
        for (auto& f : svfA) f.reset();
        for (auto& f : svfB) f.reset();
        env = 0.0f;
        for(auto& channel:poles)for(auto& x:channel)x=0;
        count=0;
        holdL = holdR = 0.0f; holdCount = 0.0f;
    }

    float getLatency() const { return oversampler ? oversampler->getLatencyInSamples() : 0.0f; }

    void trigger (float amount) noexcept { env = juce::jmax (env, amount); }

    float poles[2][4]{};
    unsigned count=0;
    struct Params
    {
        int type = LP24, model=0;
        bool after=false;
        float bass=0;
        const float* hits=nullptr;
        float cutoff = 18000.0f, resonance = 0.1f, drive = 0.0f;
        float envAmount = 0.0f, envDecayMs = 150.0f, crush = 0.0f;
    };

    void process (juce::AudioBuffer<float>& buffer, int numSamples, const Params& p)
    {
        if (numSamples <= 0)
            return;

        juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), 2, (size_t) numSamples);
        auto up = oversampler->processSamplesUp (block);
        const double osr = sr * 2.0;
        const int n = (int) up.getNumSamples();
        auto* L = up.getChannelPointer (0);
        auto* R = up.getChannelPointer (1);

        const float driveGain = 1.0f + p.drive * p.drive * 7.0f; // max ca +18 dB in i mättningen
        const float makeUp = 1.0f / std::sqrt (driveGain);
        const float envCoef = std::exp (-1.0f / (0.001f * juce::jmax (5.0f, p.envDecayMs) * (float) osr));
        const auto mode = p.type == HP12 ? Svf::HP : p.type == BP12 ? Svf::BP : p.type == Notch ? Svf::Notch : Svf::LP;
        // hög resonans: sänk nivån in i filtret (som en klassisk ladder) så toppen inte tar över
        const float resIn = 1.0f - 0.55f * p.resonance * p.resonance;

        for (int i = 0; i < n; ++i)
        {
            bool hit=!(i&1) && p.hits && p.hits[i/2]>0;
            if(hit) trigger(p.hits[i/2]);
            if (((count++ & 15u) == 0 || hit) && p.type != Off)
            {
                const float octaves = p.envAmount * env * 6.0f;
                const float cut = p.cutoff * std::exp2 (octaves);
                // steg 1 bär resonansen, steg 2 (bara LP 24) är odämpat Butterworth-likt
                svfA[0].setParams (cut, p.resonance, osr); svfA[1] = copyCoeffs (svfA[1], svfA[0]);
                svfB[0].setParams (cut, 0.3f, osr); svfB[1] = copyCoeffs (svfB[1], svfB[0]);
            }
            env *= envCoef;

            float l = L[i], r = R[i];
            if (!p.after && p.drive > 0.001f)
            {
                l = fastTanh (l * driveGain) * makeUp;
                r = fastTanh (r * driveGain) * makeUp;
            }
            if (p.type != Off)
            {
                if(p.model==1 || p.model==2){
                    auto ladder=[&](float x,int k){
                        auto& z=poles[k];
                        float a=std::min(.82f,1-std::exp(-2*svfA[0].g));
                        float u=fastTanh(x*(1+p.bass*p.resonance)-3.75f*p.resonance*z[3]);
                        for(auto& state:z){
                            float shaped=p.model==2 ? fastTanh(1.35f*u+.13f)-fastTanh(.13f) : fastTanh(u);
                            state+=a*(shaped-state);
                            u=state;
                        }
                        return u;
                    };
                    l=ladder(l,0); r=ladder(r,1);
                } else {
                if(p.model==3){
                    l=fastTanh(l*2.4f-.35f*svfA[0].ic1)*.65f;
                    r=fastTanh(r*2.4f-.35f*svfA[1].ic1)*.65f;
                }
                l = svfA[0].process (l * resIn, p.model==4?Svf::BP:mode);
                r = svfA[1].process (r * resIn, p.model==4?Svf::BP:mode);
                if (p.type == LP24 && p.model==0)
                {
                    l = svfB[0].process (l, mode);
                    r = svfB[1].process (r, mode);
                }
                }
                // resonansen får dista, som på en gammal modulärsynt
                l = fastTanh (l * 1.2f) / 1.2f;
                r = fastTanh (r * 1.2f) / 1.2f;
            }
            if(p.after && p.drive>.001f){
                l=fastTanh(l*driveGain)*makeUp; r=fastTanh(r*driveGain)*makeUp;
            }
            L[i] = l; R[i] = r;
        }

        oversampler->processSamplesDown (block);

        if (p.crush > 0.001f)
        {
            // bitdjup 16 -> 4 och sample-and-hold ner mot ~4 kHz
            const float bits = 16.0f - p.crush * 12.0f;
            const float q = std::exp2 (bits - 1.0f);
            const float holdLen = 1.0f + p.crush * p.crush * (float) (sr / 4000.0 - 1.0);
            auto* l = buffer.getWritePointer (0);
            auto* r = buffer.getWritePointer (1);
            for (int i = 0; i < numSamples; ++i)
            {
                holdCount += 1.0f;
                if (holdCount >= holdLen) { holdCount -= holdLen; holdL = l[i]; holdR = r[i]; }
                l[i] = std::round (holdL * q) / q;
                r[i] = std::round (holdR * q) / q;
            }
        }
    }

private:
    static Svf copyCoeffs (Svf target, const Svf& src) noexcept
    {
        target.g = src.g; target.k = src.k; target.a1 = src.a1; target.a2 = src.a2; target.a3 = src.a3;
        return target;
    }

    double sr = 44100.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    Svf svfA[2], svfB[2];
    float env = 0.0f;
    float holdL = 0, holdR = 0, holdCount = 0;
};

//==============================================================================
// Dub-delay: ping-pong, filter i återkopplingen, tejp-wobble och freeze.
class DubDelay
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const int size = (int) (sr * 4.0) + 8;
        buf.setSize (2, size);
        buf.clear();
        writePos = 0;
        for (auto& f : hp) { f.setCutoff (180.0f, sr); f.z = 0; }
        for (auto& f : lp) { f.setCutoff (3000.0f, sr); f.z = 0; }
        phase = slow = flutterPhase = drift = 0;
        smoothedDelay.setCurrentAndTargetValue(.25f);
        smoothedDelay.reset (sr, 0.25);
    }

    void clear(){buf.clear(); envelope=0; for(auto& f:hp)f.z=0; for(auto& f:lp)f.z=0;}
    // delaySec: tid, fb 0..0.98, tone 0..1 (mörk..ljus), wobble 0..1
    void process (const float* inL, const float* inR, float* outL, float* outR, int n,
                  float delaySec, float fb, float tone, float wobble, bool freeze, int style, float flutter,float diffusion,float duck,float spread)
    {
        const int size = buf.getNumSamples();
        auto* bl = buf.getWritePointer (0);
        auto* br = buf.getWritePointer (1);
        const float lpHz = style==3 ? 18000.f : 800.0f + tone * tone * (style==2?3300.f:7000.f);
        const float hpHz = 120.0f + tone * 400.0f;
        for (auto& f : lp) f.setCutoff (lpHz, sr);
        for (auto& f : hp) f.setCutoff (hpHz, sr);
        smoothedDelay.setTargetValue (juce::jlimit (0.01f, 3.5f, delaySec));
        const float inGain = freeze ? 0.0f : 1.0f;
        const float feedback = freeze ? 1.0f : juce::jlimit (0.0f, 0.98f, fb);
        const float release=std::exp(-9.f/(float)sr);
        const float lfoInc = juce::MathConstants<float>::twoPi * 0.55f / (float) sr;

        for (int i = 0; i < n; ++i)
        {
            phase += lfoInc;
            if (phase > juce::MathConstants<float>::twoPi) phase -= juce::MathConstants<float>::twoPi;
            auto advance=[&](float& x,float ratio){
                x+=ratio*lfoInc;
                if(x>=juce::MathConstants<float>::twoPi)x-=juce::MathConstants<float>::twoPi;
                return std::sin(x);
            };
            float wob=wobble*(.004f*std::sin(phase)+.0015f*advance(slow,2.7f))
                +flutter*.00038f*advance(flutterPhase,12.37f);
            if(style==1)wob+=.0012f*advance(drift,.27f);
            const float d = (smoothedDelay.getNextValue() + wob) * (float) sr;

            auto tap=[&](const float* data,float time){
            float rp = (float) writePos - juce::jlimit(2.f,(float)size-3,time);
            while (rp < 0) rp += (float) size;
            const int i0 = (int) rp;
            const int i1 = (i0 + 1) % size;
            const float fr = rp - (float) i0;
            float a=data[(i0+size-1)%size], b=data[i0], c=data[i1], e=data[(i1+1)%size];
            return b+.5f*fr*(c-a+fr*(2*a-5*b+4*c-e+fr*(3*(b-c)+e-a)));
            };
            const float dl=tap(bl,d*(1-spread)), dr=tap(br,d*(1+spread));
            float level=std::max(std::abs(inL[i]),std::abs(inR[i]));
            envelope=std::max(level,envelope*release);
            float wet=1/(1+duck*8*envelope);
            outL[i]=wet*(dl+diffusion*.4f*(tap(bl,d*.773f)-dl));
            outR[i]=wet*(dr+diffusion*.4f*(tap(br,d*.813f)-dr));

            // ping-pong: vänster matar höger och tvärtom
            float fl = freeze ? dr : lp[0].lp (hp[0].hp (dr));
            float frr = freeze ? dl : lp[1].lp (hp[1].hp (dl));
            float colour=style==2?2.8f:style==1?1.8f:style==3?.3f:1.1f;
            fl=fastTanh(fl*feedback*colour)/colour;
            frr=fastTanh(frr*feedback*colour)/colour;

            const float mono = 0.5f * (inL[i] + inR[i]) * inGain;
            bl[writePos] = mono + fl;
            br[writePos] = frr;
            if (++writePos >= size) writePos = 0;
        }
    }

private:
    double sr = 44100.0;
    juce::AudioBuffer<float> buf;
    int writePos = 0;
    OnePole hp[2], lp[2];
    float phase=0,slow=0,flutterPhase=0,drift=0,envelope=0;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedDelay;
};

//==============================================================================
// Rumble: reverb 100 % vått -> distorsion -> lowpass 24 dB -> duckas av kicken -> mono.
class Rumble
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        reverb.setSampleRate (sr);
        reverb.reset(); tuned.reset();
        for (auto& f : lp) f.reset();
        hpf.z = 0;
        hpf.setCutoff (28.0f, sr);
        tmp.setSize (2, maxBlock);
        duckEnv = 0.0f;
    }

    void clear(){reverb.reset(); tuned.reset(); for(auto& f:lp)f.reset(); hpf.z=0;}
    void kickHit() noexcept { duckEnv = 1.0f; }

    void process (const float* in, float* out, int n, float size, float drive, float cutoff, float duck, double beatSec,const float* hits,int room,float hz,float amount,float tail,bool freeze)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.55f + 0.44f * size;
        if(room)rp.roomSize=room==1?.92f:room==2?.61f:.985f;
        rp.damping=room==3?.28f:room==1?.82f:.65f;
        tuned.setParams(hz,.92f,sr);
        rp.wetLevel = 1.0f;
        rp.dryLevel = 0.0f;
        rp.width = 0.0f;
        rp.freezeMode = freeze ? 1.f:0.f;
        reverb.setParameters (rp);

        auto* t = tmp.getWritePointer (0);
        std::copy (in, in + n, t);
        reverb.processMono (t, n);

        for (auto& f : lp) f.setParams (cutoff, 0.15f, sr);
        const float dg = 1.0f + drive * drive * 30.0f;
        const float makeUp = 1.0f / (0.5f + 0.5f * std::sqrt (dg));
        // ducken återhämtar sig över ungefär ett taktslag
        const float rec = std::exp (-1.0f / (float) (beatSec * 0.35 * tail * sr));

        for (int i = 0; i < n; ++i)
        {
            if(hits[i]>0)kickHit();
            float tone=tuned.process(t[i],Svf::BP);
            float x = fastTanh ((t[i]+amount*.45f*tone) * 6.0f * dg) * makeUp;
            x = lp[0].process (x, Svf::LP);
            x = lp[1].process (x, Svf::LP);
            x = hpf.hp (x);
            duckEnv *= rec;
            out[i] = x * (1.0f - duck * duckEnv) * 0.5f;
        }
    }

private:
    double sr = 44100.0;
    juce::Reverb reverb;
    Svf lp[2], tuned;
    OnePole hpf;
    juce::AudioBuffer<float> tmp;
    float duckEnv = 0.0f;
};

//==============================================================================
// Stutter: spelar en frusen bit av master-ljudet i loop medan knappen hålls inne.
class Stutter
{
public:
    void prepare (double sampleRate)
    {
        buf.setSize (2, (int) (sampleRate * 2.0) + 4);
        buf.clear();
        writePos = 0; active = false; pos = 0; fadeIn = 0.0f;
    }

    void process (float* L, float* R, int n, bool on, int loopLen)
    {
        const int size = buf.getNumSamples();
        loopLen = juce::jlimit (32, size - 4, loopLen);
        auto* bl = buf.getWritePointer (0);
        auto* br = buf.getWritePointer (1);

        if (on && ! active)
        {
            active = true;
            start = (writePos - loopLen + size) % size;
            len = loopLen; pos = 0;
        }
        else if (! on && active)
        {
            active = false; fadeIn = 0.0f;
        }

        for (int i = 0; i < n; ++i)
        {
            if (active)
            {
                const int idx = (start + pos) % size;
                // korta toningar i loopens kanter mot klick
                const int edge = juce::jmin (64, len / 4);
                float g = 1.0f;
                if (pos < edge) g = (float) pos / (float) edge;
                else if (pos > len - edge) g = (float) (len - pos) / (float) edge;
                L[i] = bl[idx] * g;
                R[i] = br[idx] * g;
                if (++pos >= len) pos = 0;
            }
            else
            {
                bl[writePos] = L[i];
                br[writePos] = R[i];
                if (++writePos >= size) writePos = 0;
                if (fadeIn < 1.0f) { fadeIn = juce::jmin (1.0f, fadeIn + 0.01f); L[i] *= fadeIn; R[i] *= fadeIn; }
            }
        }
    }

private:
    juce::AudioBuffer<float> buf;
    int writePos = 0, start = 0, len = 0, pos = 0;
    bool active = false;
    float fadeIn = 1.0f;
};
} // namespace betong

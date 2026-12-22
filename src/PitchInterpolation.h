#pragma once
#include <array>
#include <cmath>
#include <algorithm>
namespace betong {
// 16-tap Blackman-windowed, normalized sinc, 64 fractional phases and 16
// log-spaced rate bands. Prepared outside the audio thread, no per-sample trig.
struct PitchTable {
    static constexpr int taps=16, phases=64, bands=16;
    std::array<std::array<std::array<float,taps>,phases>,bands> coeff{};
    void prepare(){constexpr double pi=3.141592653589793;for(int b=0;b<bands;++b){double rate=std::pow(2.,double(b)/4.0);double f=.47/rate;for(int p=0;p<phases;++p){double fr=double(p)/phases,total=0;for(int t=0;t<taps;++t){double x=(t-7)-fr;double w=.42+.5*std::cos(pi*x/8.)+.08*std::cos(2*pi*x/8.);double sinc=std::abs(x)<1e-10?2*f:std::sin(2*pi*f*x)/(pi*x);double v=std::abs(x)<8.?w*sinc:0.;coeff[b][p][t]=(float)v;total+=v;}if(std::abs(total)>1e-12)for(float& c:coeff[b][p])c=(float)(c/total);}}}
    static int band(double inc){return std::clamp((int)std::ceil(4*std::log2(std::max(1.,std::abs(inc)))),0,bands-1);}
    float sample(const float* data,int lo,int hi,int idx,float fr,int b)const noexcept {int p=std::clamp((int)(fr*phases+.5f),0,phases-1);const auto& c=coeff[b][p];float out=0;for(int t=0;t<taps;++t)out+=data[std::clamp(idx+t-7,lo,hi)]*c[t];return out;}
};
}

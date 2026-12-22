#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
namespace betong {
// Original analytic drum voices. Synthesis stays in the sample domain; no allocations.
// Sample mode has no cost/output change. Modes 1..3 synth-only, 4..6 hybrid.
// Bandlimited metallic partials, filtered noise and independent transient/body envelopes.
struct HybridDrum
{
    int kind=0;
    float blend=0,body=.65f,strike=.4f,colour=.5f,decay=.5f;
    double sr=48000,age=0,phase=0,tune=1,lp=0,band=0,lp2=0;
    uint32_t noise=1;
    void init(int mode,float mix,float b,float a,float c,float d,float semi,double rate,uint32_t seed) noexcept
    {
        kind=mode>0?1+(mode-1)%3:0;blend=mode==0?0:mode<=3?1:mix;
        body=b;strike=a;colour=c;decay=d;sr=rate;age=phase=lp=band=lp2=0;
        tune=std::exp2(std::clamp(semi,-24.f,24.f)/12.0);noise=seed?seed:1;
    }
    bool done() const noexcept {return !kind||age>0.85;}
    float next() noexcept
    {
        if(done())return 0;
        const double t=age;age+=1.0/sr;
        noise^=noise<<13;noise^=noise>>17;noise^=noise<<5;
        const double n=((double)(noise&0xffffff)/8388607.5-1.0)*std::sqrt(sr/48000.0);
        const double fc=std::min(sr*.24,1400+6500.0*colour);
        lp+=(n-lp)*(1-std::exp(-6.28318530718*fc/sr));
        lp2+=(lp-lp2)*(1-std::exp(-6.28318530718*std::min(sr*.22,fc*1.25)/sr));
        band+=(lp2-band)*(1-std::exp(-6.28318530718*300.0/sr));
        const double hi=lp2-band;
        const double dec=.025+.235*decay,env=std::exp(-t/dec);
        double y=0;
        if(kind==1){
            const double hz=(42+18*colour)*tune;
            phase+=6.28318530718*(hz+(95+80*strike)*std::exp(-t/.012)*tune)/sr;
            y=.76*body*std::sin(phase)*env+.17*body*std::sin(phase*2)*std::exp(-t/.045)+.12*strike*hi*std::exp(-t/.006);
        }else if(kind==2){
            const double ratios[6]={2903,4199,6321,8539,11681,13931};
            double m=0;
            for(int i=0;i<6;++i){const double f=ratios[i]*tune*(.8+.35*colour);if(f<sr*.43)m+=std::sin(6.28318530718*f*t+i*.57)/6.0;}
            y=(.30*body*m+.42*strike*hi)*std::exp(-t/(.012+.135*decay));
        }else{
            const double f=(105+150*colour)*tune;
            const double mode=std::sin(6.28318530718*f*t)+.42*std::sin(6.28318530718*f*1.73*t)+.18*std::sin(6.28318530718*f*2.39*t);
            y=.38*body*mode*std::exp(-t/(.023+.1*decay))+.24*strike*hi*std::exp(-t/.027);
        }
        // Calibrated source headroom, sub-millisecond click-free edge.
        return (float)(y*std::min(1.0,t*3000.0)*std::min(1.0,(.85-t)*200.0));
    }
};
}

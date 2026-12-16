#pragma once
#include "Lab.h"
#include <juce_dsp/juce_dsp.h>
namespace metal {
constexpr float tau=6.28318530718f;
inline float coeff(float hz,float rate){ return -std::expm1(-tau*hz/rate); }
struct Colour {
    float bass=0, flux=0, hf=0, dc=0, load=0;
    float run(float x,int mode,float gain,float low,float high,float block,float memory,float trim) {
        bass+=low*(x-bass);
        load+=memory*(std::abs(x)-load);
        float input=x*gain/(1+load*.45f);
        flux+=memory*4*(input-flux);
        float y=input;
        switch(mode) {
            case 1: y=std::tanh(input+.36f*bass*gain-.15f*flux); break;
            case 2: y=std::tanh(input+.14f*flux); hf+=high*(y-hf); y=hf; break;
            case 3: y=std::tanh(input+.24f)-.23549575f; break;
            case 4: y=std::tanh(input*1.6f-.45f*gain*bass+.28f)-.27290508f;
                    y-=.18f*std::tanh(3*y); break;
        }
        dc+=block*(y-dc);
        return (y-dc)*trim;
    }
};
struct Bus {
    using OS=juce::dsp::Oversampling<float>;
    std::unique_ptr<OS> os[3];
    int latency=0, last=-1, cursor=0;
    float sr=0, detector=0, hp[2]{}, tape[2]{}, gain=1;
    std::vector<float> fifo[2];
    Colour colour[2];
    juce::SmoothedValue<float> drive,blend;
    void prepare(double rate,int n){
        sr=(float)rate; last=-1; latency=cursor=0; detector=hp[0]=hp[1]=tape[0]=tape[1]=0; gain=1;
        for(int i=0;i<3;++i){
            os[i]=std::make_unique<OS>(2,i+1,OS::filterHalfBandPolyphaseIIR,true,true);
            os[i]->initProcessing((size_t)n);
            latency=std::max(latency,juce::roundToInt(os[i]->getLatencyInSamples()));
        }
        for(auto& f:fifo) f.assign((size_t)latency+1,0);
        drive.reset(sr,.015); blend.reset(sr,.015);
        drive.setCurrentAndTargetValue(1); blend.setCurrentAndTargetValue(0);
    }
    void process(float* l,float* r,int n,lab::Rack& a,float glue,float clip){
        int mode=(int)a[0], quality=(int)a[4], comp=(int)a[10];
        float* ch[2]{l,r};
        int pad=latency;
        bool active=mode || glue>.001f || clip>1.f;
        int next=active ? quality : -1;
        if(last!=next){
            last=next;
            if(active) os[quality]->reset();
            for(auto& c:colour)c={};
            for(auto& f:fifo)std::fill(f.begin(),f.end(),0);
            cursor=0;
        }
        if(active){
            auto& stage=*os[quality];
            pad-=juce::roundToInt(stage.getLatencyInSamples());
            juce::dsp::AudioBlock<float> base(ch,2,(size_t)n);
            auto up=stage.processSamplesUp(base);
            int factor=2<<quality;
            float rate=sr*factor;
            float low=coeff(160,rate), high=coeff(12000,rate), block=coeff(8,rate), mem=coeff(19,rate);
            float bias=.15f*glue, offset=std::tanh(bias), level=1+4*glue;
            float norm=std::pow(level,-.6f), glueMix=std::min(1.f,1.5f*glue);
            drive.setTargetValue(1+12*a[1]*a[1]); blend.setTargetValue(a[2]);
            for(int i=0;i<n;++i){
                float g=drive.getNextValue(), mix=blend.getNextValue(), trim=std::pow(g,-.69f);
                for(int k=0;k<2;++k){
                    auto* samples=up.getChannelPointer(k)+i*factor;
                    for(int j=0;j<factor;++j){
                        float& x=samples[j];
                        if(mode)x+=mix*(colour[k].run(x,mode,g,low,high,block,mem,trim)-x);
                        if(glue>.001f){
                            float y=(std::tanh(x*level+bias)-offset)*norm;
                            tape[k]+=high*(y-tape[k]);
                            x+=glueMix*(tape[k]-x);
                        }
                        if(clip>1.f)x=.97f*std::tanh(x*clip);
                    }
                }
            }
            stage.processSamplesDown(base);
        }
        float sc=coeff(a[15],sr), atk=coeff(159.155f/a[13]*(comp==2?4.f:1.f),sr);
        float rel=coeff(159.155f/a[14]*(comp==3?.48f:1.f),sr);
        float threshold=juce::Decibels::decibelsToGain(a[11]), power=1/a[12]-1;
        float mix=a[16], makeup=juce::Decibels::decibelsToGain(a[17]);
        for(int i=0;i<n;++i){
            float peak=0;
            for(int k=0;k<2;++k){
                auto& x=ch[k][i];
                if(pad){
                    std::swap(x,fifo[k][(size_t)cursor]);
                }
                hp[k]+=sc*(x-hp[k]);
                peak=std::max(peak,std::abs(x-hp[k]));
            }
            if(++cursor>=pad)cursor=0;
            detector+=(peak>detector?atk:rel)*(peak-detector);
            float target=comp && detector>threshold?std::pow(detector/threshold,power):1;
            gain+=.08f*(target-gain);
            float g=makeup*(1+mix*(gain-1));
            l[i]*=g; r[i]*=g;
        }
        a.meter[0].store(-juce::Decibels::gainToDecibels(gain));
    }
};
// Independent sample-rate conversion and analogue output pole for each voice.
struct Converter {
    float phase=1, hold[2]{}, pre[2]{}, post[2]{}, step=1, a=1, q=1;
    void prepare(int mode,float rate){
        float hz=mode==2?32000.f:mode==3?26040.f:mode==4?15625.f:22050.f;
        step=std::min(1.f,hz/rate);
        a=coeff(mode==5?3300.f:hz*.37f,rate);
        q=mode==4?128.f:mode==3?1024.f:2048.f;
    }
    void tick(float& l,float& r){
        float* pair[]{&l,&r};
        for(int k=0;k<2;++k){
            float& x=*pair[k];
            pre[k]+=a*(x-pre[k]);
            if(phase>=1)hold[k]=std::round(std::tanh(1.3f*pre[k])*q)/q;
            post[k]+=a*(hold[k]-post[k]); x=post[k]*.87f;
        }
        if(phase>=1)phase-=1;
        phase+=step;
    }
};
struct Drum {
    float phase=0, env=0, bend=0, decay=0, rate=0, hz=0, click=0, other=0, pitchDecay=0;
    unsigned noise=137;
    int type=0;
    void hit(int pad,float vel,float sampleRate,const lab::Rack& a){
        int i=30+pad*5;
        type=(int)a[i+1]; rate=sampleRate; hz=a[i+2];
        env=vel*a[i+4]; decay=std::exp(-6907.755f/(rate*a[i+3]));
        phase=other=0; click=1; bend=type==1?4.f:type==3?.6f:0;
        pitchDecay=std::exp(-110.f/rate);
    }
    float tick(){
        if(!type || env<.00001f)return 0;
        noise=noise*1664525u+1013904223u;
        float white=(float)(noise>>8)/8388608.f-1;
        phase+=tau*hz*(1+bend)/rate;
        other+=tau*hz*(type==5?4.317f:1.591f)/rate;
        if(phase>=tau)phase-=tau;
        if(other>=tau)other-=tau;
        float y=std::sin(phase);
        switch(type){
            case 1:y=std::tanh(1.65f*y)+.19f*click*white;break;
            case 3:y=.74f*y+.26f*std::sin(other)+.35f*white*click;break;
            case 4:y=white;break;
            case 5:y=std::sin(phase+2.7f*std::sin(other))*.65f+.35f*white;break;
            case 6:y=.6f*y+.4f*std::sin(other);break;
        }
        bend*=pitchDecay; click*=pitchDecay*pitchDecay; env*=decay;
        return env*y;
    }
};
}

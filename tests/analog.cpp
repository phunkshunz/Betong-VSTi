#include "../src/PluginProcessor.h"
#include <cstdio>
#include <cassert>
using namespace juce;
struct Play : AudioPlayHead {
    double rate=48000;
    int64_t frame=0;
    Optional<PositionInfo> getPosition() const override {
        PositionInfo pos;pos.setIsPlaying(true);pos.setBpm(128);
        pos.setPpqPosition(frame*128./(rate*60));return pos;
    }
};
int main(){
    ScopedJuceInitialiser_GUI gui;
    betong::Lane lane, restored;
    lane.steps[0].on=true;lane.steps[0].toneLock=3;lane.steps[0].decayLock=4;lane.steps[0].driveLock=1;
    betong::laneFromString(restored,betong::laneToString(lane));
    assert(restored.steps[0].toneLock==3 && restored.steps[0].decayLock==4 && restored.steps[0].driveLock==1);
    Play clock;
    auto source=std::make_unique<BetongProcessor>();
    source->setParam("mOn",0);source->setParam("liv",0);source->setParam("utbrott",0);
    MemoryBlock state;source->getStateInformation(state);
    for(int run=0;run<13;++run){
        auto p=std::make_unique<BetongProcessor>();
        p->setStateInformation(state.getData(),(int)state.getSize());
        clock.frame=0;clock.rate=run<5?48000:run%2?44100:96000;
        int bs=run<5?256:run%2?97:1024;
        p->setPlayHead(&clock);p->setRateAndBufferSizeDetails(clock.rate,bs);
        p->setSeedForTest(1234);p->prepareToPlay(clock.rate,bs);
        auto set=[&](int i,float x){p->setParam(lab::id(i),x);};
        if(run){
            set(0,1+(run-1)%4);set(1,run<5?.45f:.98f);set(2,.85f);set(4,run<5?0:run%3);
            if(run>=5){
                set(3,.8f);set(5,1+run%4);set(6,-.3f);set(7,.5f);set(8,run%2);
                set(10,1+run%3);set(18,1+run%3);set(20,.8f);
                set(24,1+run%3);set(25,.8f);set(26,.7f);set(27,.5f);set(28,-.35f);
                for(int i=0;i<16;++i){
                    set(30+i*5,1+(i+run)%5);set(31+i*5,1+(i+run)%6);
                    p->setParam(p->padId(i,"blend"),run%3*.5f);
                    p->setParam(p->padId(i,"smode"),(run+i)%4);
                }
                for(int i=0;i<8;++i){
                    p->setParam(p->laneId(i,"type"),0);p->setParam(p->laneId(i,"cut"),2100);
                    p->setParam(p->laneId(i,"res"),.97f);
                }
            }
        }
        MemoryBlock saved;p->getStateInformation(saved);
        float mode=p->rack[0]; set(0,0);p->setStateInformation(saved.getData(),(int)saved.getSize());
        assert(p->rack[0]==mode);
        AudioBuffer<float> data(2,bs);
        FILE* file=run<5?fopen(("preview"+std::to_string(run)+".raw").c_str(),"wb"):nullptr;
        double sq=0; float peak=0;
        while(clock.frame<(run<5?360000:54000)){
            MidiBuffer midi;p->processBlock(data,midi);
            for(int j=0;j<bs;++j)for(int c=0;c<2;++c){
                auto x=data.getSample(c,j); assert(std::isfinite(x));peak=std::max(peak,std::abs(x));
                sq+=x*x;
                if(file)fwrite(&x,sizeof(x),1,file);
            }
            clock.frame+=bs;
        }
        if(file)fclose(file);
        printf("Test %d  %.0f Hz  %d  peak %.3f  RMS %.4f\n",run,clock.rate,bs,peak,std::sqrt(sq/(2*clock.frame)));
        assert(peak>.001f && peak<=1.f);
    }
}

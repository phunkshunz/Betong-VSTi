#include "../src/PluginEditor.h"
#include "../src/Presets.h"
#include <iostream>
#include <set>
using namespace juce;using namespace betong;
struct BetongTestAccess { static void unlock(BetongProcessor& p){p.xlUnlocked.store(true);} static void legacyAliasRoundTrip(BetongProcessor& p){auto tree=p.buildState();for(auto pad:tree.getChildWithName("PADS")){pad.removeProperty("alias",nullptr);for(auto layer:pad)layer.removeProperty("alias",nullptr);}p.restoreState(tree);} static bool unchokedPad(BetongProcessor& p,int pad){for(auto& v:p.voices)if(v.s&&v.pad==pad&&!v.releasing)return true;return false;} };
#define REQUIRE(x) do{if(!(x)){std::cerr<<"CHECK FAILED line "<<__LINE__<<": "<<#x<<std::endl;return 1;}}while(false)
static Component* byID(Component& c,const String& id){if(c.getComponentID()==id)return &c;for(auto* child:c.getChildren())if(auto* f=byID(*child,id))return f;return nullptr;}
static bool clean(Component& c){if(!c.isVisible())return true;String x;if(auto* b=dynamic_cast<Button*>(&c))x=b->getButtonText();if(auto* b=dynamic_cast<ComboBox*>(&c))x=b->getText();if(auto* l=dynamic_cast<Label*>(&c))x=l->getText();if(x.containsChar(0x00c3)||x.containsChar(0x00c2)||x.containsChar(0x00e2)||x.containsChar(0xfffd))return false;for(auto* child:c.getChildren())if(!clean(*child))return false;return true;}
static float peak(AudioBuffer<float>& b,int ch){return b.getMagnitude(ch,0,b.getNumSamples());}
static bool wav(File f,float rate,float hz){WavAudioFormat fmt;auto out=f.createOutputStream();if(!out)return false;std::unique_ptr<AudioFormatWriter> wr(fmt.createWriterFor(out.release(),rate,2,24,{},0));if(!wr)return false;AudioBuffer<float> b(2,(int)rate/2);for(int i=0;i<b.getNumSamples();++i)for(int c=0;c<2;++c)b.setSample(c,i,.25f*std::sin(6.2831853f*hz*i/rate)*std::exp(-i/rate*8));return wr->writeFromAudioSampleBuffer(b,0,b.getNumSamples());}
struct TestHost final : AudioPlayHead { PositionInfo pos; Optional<PositionInfo> getPosition() const override{return pos;} };
static int loopTest(BetongProcessor& p,File tail){
 TestHost host;p.setPlayHead(&host);p.setParam("mOn",0);p.setParam("midiOut",2);p.setParam("midiMap",0);p.setParam("morph",0);p.setParam("seqMode",0);p.setParam("grid",1);p.setParam("swing",0);p.setParam("svaj",0);p.setParam("glitch",0);p.setParam("hammer",0);p.setParam("fill",0);p.fillHeld.store(false);REQUIRE(p.loadFileToPad(1,tail));
 Pattern pat{};for(auto& lane:pat.lanes){lane.mute=true;}auto& kick=pat.lanes[0];kick.mute=false;kick.pad=0;kick.length=15;kick.steps[32%15].on=true;p.setPattern(pat);
 for(double rate:{44100.,48000.,96000.})for(int block:{64,257,1024})for(int bars:{1,2,4,8,16})for(bool inside:{true,false}){
  p.prepareToPlay(rate,block); const double start=8.0,end=start+4*bars,bpm=123.0,bps=bpm/(60*rate);const int split=inside?block/2:block;
  host.pos.setBpm(bpm);host.pos.setIsPlaying(true);host.pos.setIsLooping(true);host.pos.setLoopPoints(AudioPlayHead::LoopPoints{start,end});host.pos.setPpqPosition(end-split*bps);
  AudioBuffer<float>b(2,block);MidiBuffer m;m.addEvent(MidiMessage::noteOn(1,37,.9f),0);p.processBlock(b,m);int ons=0;for(auto e:m)if(e.getMessage().isNoteOn()){++ons;REQUIRE(inside&&e.getMessage().getNoteNumber()==36&&std::abs(e.samplePosition-split)<=1);}REQUIRE(ons==(inside?1:0));REQUIRE(BetongTestAccess::unchokedPad(p,1));
  host.pos.setPpqPosition(start+(block-split)*bps);m.clear();p.processBlock(b,m);ons=0;for(auto e:m)if(e.getMessage().isNoteOn()){++ons;REQUIRE(!inside&&e.getMessage().getNoteNumber()==36&&e.samplePosition<=1);}REQUIRE(ons==(inside?0:1)&&BetongTestAccess::unchokedPad(p,1));
  // Deliberate seek mid-loop: release the pending MIDI note and fade the old voice. A stop does not retrigger.
  host.pos.setPpqPosition(start+0.125);m.clear();p.processBlock(b,m);bool off=false;for(auto e:m){REQUIRE(!e.getMessage().isNoteOn());off|=e.getMessage().isNoteOff()&&e.getMessage().getNoteNumber()==36;}REQUIRE(off&&!BetongTestAccess::unchokedPad(p,1));
  host.pos.setIsPlaying(false);m.clear();p.processBlock(b,m);for(auto e:m)REQUIRE(!e.getMessage().isNoteOn());
 }
 p.setPlayHead(nullptr);p.setParam("grid",0);std::cout<<"DAW loop: 90 host PPQ wraps with non-dividing 15-step pattern, callback/in-block, 1/2/4/8/16 bars, 44.1/48/96 kHz, 64/257/1024, exact note-on and preserved live tail, deliberate seek MIDI release.\n";return 0;
}
// Exercise exactly the processor and editLane path used by M/S controls; not a mock mix.
static int muteTest(File source){
 BetongProcessor p;if constexpr(kIsXL)BetongTestAccess::unlock(p);
 p.setParam("mOn",0);p.setParam("seqMode",1);p.setParam("midiMap",0);p.setParam("midiOut",0);p.setParam("clip",0);p.setParam("tapeglue",0);p.setParam("sweep",0);p.setParam("mcrush",0);p.setParam("hammer",0);p.setParam("glow",0);p.setParam("dRet",0);p.setParam("rRet",0);p.setParam("dFreeze",0);p.setParam("stutter",0);
 Pattern pat{};for(int li=0;li<kLanes;++li){auto& l=pat.lanes[(size_t)li];l.pad=li;l.mute=false;l.solo=false;l.steps[0].on=true;p.setParam(p.laneId(li,"type"),0);p.setParam(p.laneId(li,"vol"),1);p.setParam(p.laneId(li,"sendA"),1);p.setParam(p.laneId(li,"sendB"),1);}
 for(int pad=0;pad<kPads;++pad){REQUIRE(p.loadFileToPad(pad,source));p.setParam(p.padId(pad,"decay"),1);p.setParam(p.padId(pad,"vol"),0);p.setParam(p.padId(pad,"pitch"),0);p.setParam(p.padId(pad,"rev"),0);if constexpr(kIsXL){p.setParam(p.padId(pad,"layerMode"),0);p.setPadOutput(pad,pad>=1&&pad<kLanes?pad:pad==kPads-1?16:0);}}
 if constexpr(kIsXL){auto layout=p.getBusesLayout();for(int bus=1;bus<=16;++bus)layout.outputBuses.set(bus,AudioChannelSet::stereo());REQUIRE(p.setBusesLayout(layout));}
 const int channels=kIsXL?34:2;
 for(double rate:{44100.,48000.,96000.})for(int block:{64,257,1024}){
  p.setPattern(pat);p.setParam("seqMode",1);p.setParam("dRet",0);p.setParam("rRet",0);p.setParam("dFreeze",0);p.setParam("stutter",0);p.prepareToPlay(rate,block);AudioBuffer<float> b(channels,block);MidiBuffer m;
  auto render=[&](bool trigger){m.clear();if(trigger)for(int pad=0;pad<kPads;++pad)m.addEvent(MidiMessage::noteOn(1,36+pad,.5f),0);p.processBlock(b,m);};
  auto settle=[&](bool trigger){for(int n=0;n<juce::jmax(3,(int)std::ceil(.008*rate/block)+2);++n)render(trigger&&n==0);};
  auto silent=[&](int first,int last){for(int c=first;c<last;++c)if(peak(b,c)>1.e-7f)return false;return true;};
  render(true);REQUIRE(peak(b,0)>.001f);if constexpr(kIsXL)for(int bus=1;bus<=16;++bus)REQUIRE(peak(b,2*bus)>.001f);
  // Single lane mute stops already sounding voices and later MIDI, retaining other tracks.
  p.editLane(1,[](Lane& l){l.mute=true;});settle(true);REQUIRE(peak(b,0)>.001f);if constexpr(kIsXL){REQUIRE(silent(2,4));REQUIRE(peak(b,4)>.001f);}
  // Solo isolates the selected lane and overrides orphan bypass. Muted+solo is silent.
  p.editLane(2,[](Lane& l){l.solo=true;});settle(true);if constexpr(kIsXL){REQUIRE(peak(b,4)>.001f);for(int bus=1;bus<=16;++bus)if(bus!=2)REQUIRE(silent(2*bus,2*bus+2));}
  p.editLane(2,[](Lane& l){l.mute=true;});settle(true);REQUIRE(silent(0,channels));
  // Prepare real shared delay, rumble and master stutter history before muting both banks.
  p.setPattern(pat);p.setParam("dRet",1);p.setParam("rRet",1);p.setParam("dTime",0);p.setParam("dFb",.9f);for(int n=0;n<(int)std::ceil(.35*rate/block);++n)render(n==0||n%(juce::jmax(1,(int)(.07*rate/block)))==0);REQUIRE(peak(b,0)>.001f);
  p.setParam("dFreeze",1);p.setParam("stutter",1);render(false);
  for(int li=0;li<kLanes;++li)p.editLane(li,[](Lane& l){l.mute=true;});
  int elapsed=0;for(int x=0;x<(int)std::ceil(.25*rate/block);++x){p.triggerPad(kPads-1);render(true);for(int j=0;j<block;++j)if(elapsed+j>=(int)std::ceil(.005*rate)+2)for(int c=0;c<channels;++c)REQUIRE(std::abs(b.getSample(c,j))<=1.e-7f);elapsed+=block;}
  // Repeat with the actual step sequencer running and all M, also ensure no new MIDI note-ons.
  p.setParam("seqMode",0);p.setParam("midiOut",2);p.internalPlay.store(true);for(int x=0;x<8;++x){render(true);REQUIRE(silent(0,channels));for(auto e:m)REQUIRE(!e.getMessage().isNoteOn());}p.internalPlay.store(false);p.setParam("midiOut",0);p.setParam("seqMode",1);
  // Unmute must restore sound smoothly; frozen global FX no longer audible at all-M.
  p.setParam("dFreeze",0);p.setParam("stutter",0);p.setParam("dRet",0);p.setParam("rRet",0);p.editLane(0,[](Lane& l){l.mute=false;});settle(true);REQUIRE(peak(b,0)>.001f);
 }
 std::cout<<"M/S regression: 8/16 lane all-M, solo precedence, held voices, incoming MIDI, unassigned audition, active freeze/rumble/stutter, exact silence all outputs within 5ms across 44.1/48/96kHz and 64/257/1024; unmute restored audio.\n";return 0;
}
// Direct nonlinear lane-chain measurement, actual 4x path for XL.
static int oversamplingProof(){
  if constexpr(kIsXL){
    LaneChain chain;chain.prepare(48000,512);LaneChain::Params prm;prm.type=LaneChain::Off;prm.drive=.85f;
    AudioBuffer<float> b(2,512);double fundamentalRe=0,fundamentalIm=0,aliasRe=0,aliasIm=0;
    for(int pos=0;pos<512*100;pos+=512){
      for(int j=0;j<512;++j){float x=.75f*std::sin(6.28318530718*(pos+j)*13000/48000.);b.setSample(0,j,x);b.setSample(1,j,x);}
      chain.process(b,512,prm);
      if(pos>=512*5)for(int j=0;j<512;++j){const double y=b.getSample(0,j),a=6.28318530718*(pos+j);fundamentalRe+=y*std::cos(a*13000/48000.);fundamentalIm+=y*std::sin(a*13000/48000.);aliasRe+=y*std::cos(a*9000/48000.);aliasIm+=y*std::sin(a*9000/48000.);}
    }
    const double ratio=std::sqrt((aliasRe*aliasRe+aliasIm*aliasIm)/(fundamentalRe*fundamentalRe+fundamentalIm*fundamentalIm));
    REQUIRE(std::isfinite(ratio)&&ratio<.032);std::cout<<"XL nonlinear lane 4x, 13k fundamental / folded 3rd 9k = "<<20*std::log10(std::max(1e-12,ratio))<<" dB"<<std::endl;
  }
  return 0;
}
static int hybridLoopProof(){
  if constexpr(kIsXL){
    BetongProcessor p;BetongTestAccess::unlock(p);TestHost host;p.setPlayHead(&host);
    p.setParam("mOn",0);p.setParam("midiOut",2);p.setParam("midiMap",0);p.setParam("morph",0);p.setParam("seqMode",0);p.setParam("grid",0);p.setParam("swing",0);p.setParam("svaj",0);p.setParam("glitch",0);p.setParam("fill",0);
    Pattern pat{};for(auto& l:pat.lanes)l.mute=true;
    auto& l=pat.lanes[1];l.mute=false;l.pad=2;l.length=15;l.timingProfile=2;l.steps[2].on=true;l.steps[2].grooveLock=100;
    p.setPattern(pat);
    for(double rate:{44100.,48000.,96000.})for(int block:{64,257,1024})for(int bars:{1,2,4,8,16}){
      p.prepareToPlay(rate,block);const double start=8,end=start+4*bars,bpm=130,bps=bpm/(60*rate);const int split=block/2;
      host.pos.setBpm(bpm);host.pos.setIsPlaying(true);host.pos.setIsLooping(true);host.pos.setLoopPoints(AudioPlayHead::LoopPoints{start,end});host.pos.setPpqPosition(end-split*bps);
      AudioBuffer<float>b(2,block);MidiBuffer m;int count=0;
      for(int cb=0;cb<(int)std::ceil((split+.04*rate)/block)+1;++cb){
        m.clear();p.processBlock(b,m);
        for(auto event:m)if(event.getMessage().isNoteOn()){++count;REQUIRE(event.getMessage().getNoteNumber()==38&&std::abs(cb*block+event.samplePosition-(split+(int)(.018*rate)))<=2);}
        host.pos.setPpqPosition(start+((cb+1)*block-split)*bps);
      }
      REQUIRE(count==1);
    }
    p.setPlayHead(nullptr);std::cout<<"XL groove-lock delay: exact one 18ms-shifted event at 45 legal DAW loop wraps, all requested rate/block/bar combinations."<<std::endl;
  }
  return 0;
}
// Actual processor factory grooves: no outside recordings, synth mock, or external backing.
static int foundationProof(){
  // Fresh factory state using the actual shipped sample library. The existing
  // test-only unlock helper is required for XL's positive DSP fixture; native
  // ABI hosts independently check that normal unlicensed XL remains silent.
  REQUIRE(kNumKits==(kIsXL?32:12)&&kNumPatterns==(kIsXL?57:37)&&kNumFx==(kIsXL?13:9));
  for (double rate:{44100.,48000.,96000.}) for(int block:{64,257,1024}){
    BetongProcessor p;if constexpr(kIsXL)BetongTestAccess::unlock(p);
    REQUIRE(p.getPad(0).sample&&p.getPad(0).sample->source=="builtin:KRG01_Core_Dry");
    REQUIRE(p.getParam("midiOut")==0&&std::abs(p.getParam("out")-1.f)<.01f);
    REQUIRE(std::abs(p.getParam("bpm")-130.f)<.01f);
    const auto pattern=p.getPattern();REQUIRE(pattern.lanes[0].length==16);
    for(int k=0;k<16;++k)REQUIRE(pattern.lanes[0].steps[k].on==(k%4==0));
    p.setRateAndBufferSizeDetails(rate,block);p.prepareToPlay(rate,block);
    p.internalPlay.store(true);AudioBuffer<float> b(2,block);MidiBuffer m;
    const int count=(int)std::ceil(rate*8.0*60/130.0);int done=0;double sum=0;float pk=0;
    while(done<count){b.clear();m.clear();p.processBlock(b,m);
      for(auto e:m)REQUIRE(!e.getMessage().isNoteOn());
      const int n=std::min(block,count-done);
      for(int c=0;c<2;++c)for(int j=0;j<n;++j){const float v=b.getSample(c,j);REQUIRE(std::isfinite(v));pk=std::max(pk,std::abs(v));sum+=double(v)*v;}done+=n;
    }
    const double rms=std::sqrt(sum/(count*2));
    REQUIRE(pk>.03f&&pk<.999f&&rms>.008&&rms<.45);
    p.internalPlay.store(false);
    std::cout<<"Foundation Dry actual native startup "<<rate<<" Hz / "<<block<<" samples, peak "<<pk<<", RMS "<<rms<<", no unsolicited MIDI note-on"<<std::endl;
  }
  BetongProcessor p;if constexpr(kIsXL)BetongTestAccess::unlock(p);
  int found=0;for(int pi=0;pi<kNumPatterns;++pi){
    if(juce::String::fromUTF8(kPatterns[pi].group?kPatterns[pi].group:"")!="Foundation")continue;
    ++found;p.applyPattern(pi);const auto pattern=p.getPattern();REQUIRE(pattern.lanes[0].length==16);
    for(int k=0;k<16;++k)REQUIRE(pattern.lanes[0].steps[k].on==(k%4==0));
    p.setParam("bpm",130);p.setRateAndBufferSizeDetails(48000,512);p.prepareToPlay(48000,512);
    p.internalPlay.store(true);AudioBuffer<float> b(2,512);MidiBuffer m;float pk=0;double sum=0;int count=0;
    for(int k=0;k<350;++k){b.clear();m.clear();p.processBlock(b,m);for(auto e:m)REQUIRE(!e.getMessage().isNoteOn());
      for(int c=0;c<2;++c)for(int j=0;j<512;++j){const float v=b.getSample(c,j);REQUIRE(std::isfinite(v));pk=std::max(pk,std::abs(v));sum+=double(v)*v;++count;}}
    p.internalPlay.store(false);b.clear();m.clear();p.processBlock(b,m);
    const double rms=std::sqrt(sum/count);REQUIRE(pk>.03f&&pk<.999f&&rms>.008&&rms<.45);
    std::cout<<kPatterns[pi].name<<" native factory audio peak "<<pk<<", RMS "<<rms<<std::endl;
  }
  REQUIRE(found==(kIsXL?16:8));
  // Capture real fresh editor, not a reconstruction; no fixture audio uploaded.
  for(bool en:{true,false}){sprak::sattEngelska(en);BetongProcessor fresh;if constexpr(kIsXL)BetongTestAccess::unlock(fresh);
    auto editor=std::unique_ptr<AudioProcessorEditor>(fresh.createEditor());REQUIRE(editor&&editor->isResizable()&&clean(*editor));
    auto img=editor->createComponentSnapshot(editor->getLocalBounds());REQUIRE(img.isValid());
    FileOutputStream stream(File::getCurrentWorkingDirectory().getChildFile(String(kIsXL?"BETONG_XL":"BETONG_FREE")+(en?"-FOUNDATION-EN.png":"-FOUNDATION-SV.png")));
    REQUIRE(stream.openedOk()&&PNGImageFormat().writeImageToStream(img,stream));
  }
  return 0;
}
static int factoryProof(){
  BetongProcessor p;if constexpr(kIsXL)BetongTestAccess::unlock(p);
  REQUIRE(p.library().getNames().size()>=100);
  for(auto& n:p.library().getNames()){REQUIRE(n.contains("RG"));auto snd=p.library().get(n);REQUIRE(snd&&snd->sampleRate==48000&&snd->data.getMagnitude(0,snd->data.getNumSamples())>.02f&&snd->data.getMagnitude(0,snd->data.getNumSamples())<.9f);}
  // Legacy exact IDs remain resolvable but hidden from browser.
  REQUIRE(!p.library().getNames().contains("K22_Grund_Techno_F")&&p.library().get("K22_Grund_Techno_F"));
  REQUIRE(kNumKits==(kIsXL?32:12)&&kNumPatterns==(kIsXL?57:37)&&kNumFx==(kIsXL?13:9));
  REQUIRE(p.library().getNames().size()==(kIsXL?140:108));
  REQUIRE((p.library().get("KRGX01_Deep_Plunger")!=nullptr)==kIsXL);
  struct Recipe { const char* kit;const char* pattern;const char* fx;int bpm;const char* name; };
  const Recipe recipes[]={
      {kIsXL?"Blue Hour":"Dust Loop",kIsXL?"Blue Hour Drift":"Afterhours Cloth","Pocket Echo",124,"ROMANIAN_LATE_POCKET"},
      {kIsXL?"Thread Pocket":"Pocket Steel",kIsXL?"Thread Motif":"Late Pocket","Dry Reference",126,"HYPNOTIC_THREAD"},
      {kIsXL?"Fivefold Loop":"Counterweight",kIsXL?"Fivefold Return":"Three Gears","Pocket Echo",130,"POLY_13_15_7"},
      {kIsXL?"Deep Chamber":"Low Tunnel",kIsXL?"Echo Transit":"Tunnel Air",kIsXL?"Dub Chamber":"Soft Repeat",128,"DUB_SPACE"}};
  auto find=[](auto& table,const char* name){int n=0;for(auto& x:table){if(String::fromUTF8(x.name)==name)return n;++n;}return -1;};
  for(auto& r:recipes){
    const int ki=find(kKits,r.kit),pi=find(kPatterns,r.pattern),fi=find(kFx,r.fx);REQUIRE(ki>=0&&pi>=0&&fi>=0);
    p.applyKit(ki);p.applyPattern(pi);p.applyFx(fi);
    p.setParam("mOn",0);p.setParam("glitch",0);p.setParam("bpm",(float)r.bpm);p.setParam("seqMode",0);p.setParam("out",-3);
    auto pattern=p.getPattern();REQUIRE(pattern.lanes[0].length==16);
    for(int k=0;k<16;++k)REQUIRE(pattern.lanes[0].steps[k].on==(k%4==0));
    float hitCount=0;for(auto& l:pattern.lanes)for(int k=0;k<l.length;++k)if(l.steps[k].on)hitCount+=16.f/l.length;REQUIRE(hitCount>=8&&hitCount<30);
    p.prepareToPlay(48000,512);p.internalPlay.store(true);
    int samples=(int)std::round(48000.0*32*60/r.bpm);
    AudioBuffer<float> out(2,samples),b(2,512);MidiBuffer m;int pos=0;double sum=0;float pk=0;
    while(pos<samples){b.clear();m.clear();p.processBlock(b,m);const int n=std::min(512,samples-pos);for(int c=0;c<2;++c)for(int j=0;j<n;++j){float v=b.getSample(c,j);REQUIRE(std::isfinite(v));sum+=v*v;pk=std::max(pk,std::abs(v));out.setSample(c,pos+j,v);}pos+=n;}
    p.internalPlay.store(false);b.clear();m.clear();p.processBlock(b,m);
    const double rms=std::sqrt(sum/(samples*2));REQUIRE(pk>.08f&&pk<.99f&&rms>.015&&rms<.4);
    WavAudioFormat fmt;auto file=File::getCurrentWorkingDirectory().getChildFile(String(kIsXL?"BETONG_XL_":"BETONG_FREE_")+r.name+".wav");file.deleteFile();auto stream=file.createOutputStream();REQUIRE(stream);std::unique_ptr<AudioFormatWriter> wr(fmt.createWriterFor(stream.release(),48000,2,24,{},0));REQUIRE(wr&&wr->writeFromAudioSampleBuffer(out,0,samples));
    std::cout<<r.name<<" "<<r.bpm<<" bpm, "<<hitCount<<" pattern hits, peak "<<pk<<", RMS "<<rms<<std::endl;
  }
  // Save/recall the seed counter; same roll must pick identical stock sounds and pattern.
  p.setSamplePool(0);MemoryBlock beforeRoll;p.getStateInformation(beforeRoll);p.randomKit();p.randomPattern();
  std::array<String,kPads> samplesAfter;for(int pad=0;pad<kPads;++pad){auto info=p.getPad(pad);samplesAfter[(size_t)pad]=info.sample?info.sample->source:String();}
  auto patternAfter=p.getPattern();p.setStateInformation(beforeRoll.getData(),(int)beforeRoll.getSize());p.randomKit();p.randomPattern();
  for(int pad=0;pad<kPads;++pad){auto info=p.getPad(pad);REQUIRE((info.sample?info.sample->source:String())==samplesAfter[(size_t)pad]);}
  for(int lane=0;lane<kLanes;++lane)REQUIRE(laneToString(patternAfter.lanes[(size_t)lane])==laneToString(p.getPattern().lanes[(size_t)lane]));
  if constexpr(kIsXL){
    // Fresh synth-only voices on an empty pad, custom hybrid controls survive exact state restoration.
    p.setParam("seqMode",1);p.setParam("dRet",0);p.setParam("rRet",0);
    p.setPad(0,{});p.setParam(p.padId(0,"sourceMode"),1);p.setParam(p.padId(0,"hybridDecay"),.8f);p.setParam(p.padId(0,"hybridStrike"),.9f);
    p.editLane(0,[](Lane& l){l.pad=0;l.timingProfile=2;l.steps[0].decayLock=25;l.steps[0].toneLock=50;l.steps[0].grooveLock=75;});
    MemoryBlock state;p.getStateInformation(state);p.setStateInformation(state.getData(),(int)state.getSize());
    REQUIRE(p.getPattern().lanes[0].timingProfile==2&&p.getPattern().lanes[0].steps[0].grooveLock==75&&p.getParam(p.padId(0,"sourceMode"))==1);
    for(int mode=1;mode<=3;++mode)for(double rate:{44100.,48000.,96000.}){
      p.prepareToPlay(rate,257);p.setParam(p.padId(0,"sourceMode"),float(mode));AudioBuffer<float> b(2,257);MidiBuffer m;p.triggerPad(0);float maximum=0;
      for(int k=0;k<64;++k){b.clear();m.clear();p.processBlock(b,m);maximum=std::max(maximum,peak(b,0));for(int i=0;i<257;++i)REQUIRE(std::isfinite(b.getSample(0,i)));}
      REQUIRE(maximum>.005f&&maximum<.95f);
    }
    // Guard: pattern-only lock must not implicitly hold stock sound; sound lock holds pad across randomization.
    p.applyKit(0);p.togglePadLock(0);auto held=p.getPad(0).sample;p.setSamplePool(0);p.randomKit();REQUIRE(p.getPad(0).sample==held);
    std::cout<<"XL hybrid analytic source and lock recall verified at 44.1/48/96 kHz; sound guard retains exact sample."<<std::endl;
  }
  return 0;
}
static int aliasProof(){
 BetongProcessor p;if constexpr(kIsXL)BetongTestAccess::unlock(p);
 int tunnel=-1;
 for(int kit=0;kit<kNumKits;++kit){
   p.applyKit(kit);std::set<std::string> seen;
   for(int pad=0;pad<kPads;++pad){auto info=p.getPad(pad);REQUIRE(info.sample&&info.alias.isNotEmpty()&&seen.insert(info.alias.toStdString()).second);if(pad<16)REQUIRE(info.sample->source=="builtin:"+String(kKits[kit].pads[pad]));}
   if(String::fromUTF8(kKits[kit].name)=="Low Tunnel")tunnel=kit;
 }
 REQUIRE(tunnel>=0);p.applyKit(tunnel);
 const auto before=p.getPad(0);REQUIRE(before.displayName()=="TUNNEL KICK 01"&&p.getPad(1).displayName()=="TUNNEL KICK 02");
 REQUIRE(p.getPad(2).displayName()=="TUNNEL CLOSED HAT 01");
 if constexpr(kIsXL)REQUIRE(p.getPad(16).displayName()=="TUNNEL KICK 03");
 auto source=before.sample->source;p.setPadRange(0,3,before.end-1);REQUIRE(p.getPad(0).alias==before.alias&&p.getPad(0).sample->source==source);
 MemoryBlock state;p.getStateInformation(state);p.setStateInformation(state.getData(),(int)state.getSize());REQUIRE(p.getPad(0).alias==before.alias&&p.getPad(0).sample->source==source);
 auto code=p.betongKod();p.laddaKod(code);REQUIRE(p.getPad(0).alias==before.alias&&p.getPad(0).sample->source==source);
 const auto root=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("BETONG-alias",".betongbank");
 struct Cleanup{File path;~Cleanup(){path.deleteRecursively();}} cleanup{root};
 REQUIRE(p.exportBank(root).wasOk()&&p.importBank(root).wasOk()&&p.getPad(0).alias==before.alias&&p.getPad(0).sample->source==source);
 BetongTestAccess::legacyAliasRoundTrip(p);REQUIRE(p.getPad(0).alias.isEmpty()&&p.getPad(0).displayName()==p.getPad(0).sample->name&&p.getPad(0).sample->source==source);
 p.applyKit(tunnel);auto replacement=p.library().get("KRG01_Core_Dry");REQUIRE(replacement&&replacement->source!=source);p.setPad(0,replacement);REQUIRE(p.getPad(0).alias.isEmpty()&&p.getPad(0).sample==replacement);
 if constexpr(kIsXL){
   p.editLane(0,[](Lane& l){l.pad=0;l.lock=true;});REQUIRE(!p.isPadLocked(0)&&p.getPattern().lanes[0].lock);
   p.setPad(0,p.library().get("K22_Grund_Techno_F"));p.setSamplePool(0);p.randomKit();
   REQUIRE(p.getPattern().lanes[0].lock&&p.getPad(0).sample->source.startsWith("builtin:KRG")&&!p.isPadLocked(0));
   p.togglePadLock(0);auto held=p.getPad(0).sample;p.randomKit();REQUIRE(p.isPadLocked(0)&&p.getPad(0).sample==held);
   p.editLane(0,[](Lane& l){l.lock=false;});REQUIRE(p.isPadLocked(0)&&!p.getPattern().lanes[0].lock);
   p.togglePadLock(0);REQUIRE(!p.isPadLocked(0));
 }
 std::cout<<"Factory aliases unique in every kit; source IDs unchanged; new, state, compact code, portable bank, legacy recall and replacing individual sample verified; XL guards independent."<<std::endl;
 return 0;
}
int main(){
 ScopedJuceInitialiser_GUI gui;REQUIRE(foundationProof()==0);REQUIRE(aliasProof()==0);REQUIRE(oversamplingProof()==0);REQUIRE(hybridLoopProof()==0);REQUIRE(factoryProof()==0);BetongProcessor p;REQUIRE(p.getBusCount(false)==(kIsXL?17:1));
 if constexpr(kIsXL){REQUIRE(!p.licenceUnlocked());REQUIRE(!p.activateXL("invalid test key"));BetongTestAccess::unlock(p);}
 REQUIRE(kPads==(kIsXL?32:16)&&kLanes==(kIsXL?16:8)&&kMaxSteps==(kIsXL?128:32)&&kScenes==(kIsXL?8:4));
 p.setRateAndBufferSizeDetails(48000,512);p.prepareToPlay(48000,512);p.setParam("mOn",0);p.setParam("crazy",0);p.setParam("tapeglue",0);p.setParam("rRet",0);p.setParam("dRet",0);p.setParam("clip",0);p.setParam("sweep",0);p.setParam("mcrush",0);
 const auto root=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("BETONG-native-test","");REQUIRE(root.createDirectory().wasOk());struct Cleanup{File d;~Cleanup(){d.deleteRecursively();}} cleanup{root};auto a=root.getChildFile("A");REQUIRE(a.createDirectory().wasOk());auto kick=a.getChildFile("kick_125bpm_01.wav");auto hat=a.getChildFile("hat_125bpm_01.wav");REQUIRE(wav(kick,48000,55)&&wav(hat,48000,440));p.addSampleFolder(root);p.setSamplePool(1);p.randomKit();REQUIRE(p.getPad(0).sample->source==kick.getFullPathName());REQUIRE(p.getPad(2).sample->source==hat.getFullPathName());p.togglePadLock(0);auto held=p.getPad(0).sample;p.randomKit();REQUIRE(p.getPad(0).sample==held);p.togglePadLock(0);REQUIRE(p.stepPad(0,1));REQUIRE(p.getPad(0).sample->source==hat.getFullPathName());REQUIRE(p.stepPad(0,-1));REQUIRE(p.getPad(0).sample->source==kick.getFullPathName());
 if constexpr(kIsXL){auto example=loadSampleFile(hat,p.formats);REQUIRE(example);p.setPadLayer(0,1,example);p.setParam(p.padId(0,"layerMode"),2);p.setPadOutput(0,1);REQUIRE(p.getPadLayer(0,1).sample==example);auto layout=p.getBusesLayout();layout.outputBuses.set(1,AudioChannelSet::stereo());REQUIRE(p.setBusesLayout(layout));p.prepareToPlay(48000,512);AudioBuffer<float> b(4,512);MidiBuffer m;auto crossings=[&]{int c=0;for(int i=280;i<512;++i)if(std::signbit(b.getSample(2,i))!=std::signbit(b.getSample(2,i-1)))++c;return c;};p.triggerPad(0);p.processBlock(b,m);REQUIRE(peak(b,2)>.001f&&peak(b,0)<.00001f);const int low=crossings();p.triggerPad(0);p.processBlock(b,m);REQUIRE(peak(b,2)>.001f&&peak(b,0)<.00001f&&crossings()>low+1);
 p.setParam(p.padId(0,"layerMode"),1);p.setParam(p.padId(0,"vlo0"),1);p.setParam(p.padId(0,"vhi0"),63);p.setParam(p.padId(0,"vlo1"),64);p.setParam(p.padId(0,"vhi1"),127);p.prepareToPlay(48000,512);m.clear();m.addEvent(MidiMessage::noteOn(1,36,.25f),0);p.processBlock(b,m);int velocityLow=crossings();m.clear();m.addEvent(MidiMessage::noteOn(1,36,.85f),0);p.processBlock(b,m);REQUIRE(crossings()>velocityLow+1);p.setParam(p.padId(0,"layerMode"),2);layout.outputBuses.set(1,AudioChannelSet::disabled());REQUIRE(p.setBusesLayout(layout));p.prepareToPlay(48000,512);AudioBuffer<float> stereo(2,512);p.triggerPad(0);p.processBlock(stereo,m);REQUIRE(peak(stereo,0)>.001f);std::cout<<"XL post-lane direct output isolated; disabled bus master fallback; layers loaded\n";}
 auto rejected=root.getChildFile("Rejected.betongbank");REQUIRE(rejected.createDirectory().wasOk());REQUIRE(rejected.getChildFile("BETONG.xml").replaceWithText("<!DOCTYPE BETONG SYSTEM \"missing.dtd\"><BETONG/>"));REQUIRE(p.importBank(rejected).failed());auto bank=root.getChildFile("Portable.betongbank");REQUIRE(p.exportBank(bank).wasOk());REQUIRE(p.exportBank(bank).failed());REQUIRE(p.importBank(bank).wasOk());REQUIRE(p.getPad(0).sample->source.startsWith(bank.getFullPathName()));if constexpr(kIsXL)REQUIRE(p.getPadLayer(0,1).sample->source.startsWith(bank.getFullPathName()));
 p.editLane(0,[](Lane& l){l.lock=true;});p.setParam(p.laneId(0,"cut"),2222);p.setParam(p.laneId(0,"sendA"),.42f);p.setRandomStyle(1);p.randomPattern();p.randomFx();REQUIRE(p.getPattern().lanes[0].lock&&std::abs(p.getParam(p.laneId(0,"cut"))-2222)<3&&std::abs(p.getParam(p.laneId(0,"sendA"))-.42f)<.01f);p.editLane(0,[](Lane& l){l.lock=false;});p.setRandomStyle(0);{p.prepareToPlay(48000,512);AudioBuffer<float> voice(2,512);MidiBuffer m;p.triggerPad(0);p.processBlock(voice,m);REQUIRE(p.loadFileToPad(0,hat));p.callTimerForTest();p.processBlock(voice,m);REQUIRE(std::isfinite(peak(voice,0)));}p.removeSampleFolder(root.getFullPathName());p.setSamplePool(0);for(int i=0;i<kNumKits;++i)if(String::fromUTF8(kKits[i].name)=="Core Room"){p.applyKit(i);break;}p.applyPattern(0);p.internalPlay.store(true);
 for(auto rate:{44100.,48000.,96000.})for(int block:{64,257,1024}){p.prepareToPlay(rate,block);AudioBuffer<float> b(2,block);MidiBuffer m;p.triggerPad(0);float maximum=0;for(int k=0;k<64;++k){p.processBlock(b,m);for(int c=0;c<2;++c)for(int i=0;i<block;++i)REQUIRE(std::isfinite(b.getSample(c,i)));maximum=std::max(maximum,peak(b,0));}REQUIRE(maximum>.00001f);}p.internalPlay.store(false);REQUIRE(loopTest(p,hat)==0);REQUIRE(muteTest(hat)==0);
 for(int i=0;i<kNumKits;++i)if(String::fromUTF8(kKits[i].name)==(kIsXL?"Deep Chamber":"Low Tunnel")){p.applyKit(i);break;}
 for(int i=0;i<kNumPatterns;++i)if(String::fromUTF8(kPatterns[i].name)==(kIsXL?"Echo Transit":"Tunnel Air")){p.applyPattern(i);break;}
 p.selectedLane=0;p.selectedPad=0;
 auto editor=std::unique_ptr<AudioProcessorEditor>(p.createEditor());REQUIRE(editor&&editor->isResizable());auto* bounds=editor->getConstrainer();REQUIRE(bounds);int normal=editor->getWidth();for(int pass=0;pass<2;++pass){sprak::sattEngelska(pass==0);editor.reset(p.createEditor());bounds=editor->getConstrainer();for(int width:{bounds->getMinimumWidth(),normal,bounds->getMaximumWidth()}){int height=roundToInt(width/bounds->getFixedAspectRatio());editor->setSize(width,height);bool fitted=false;for(auto* child:editor->getChildren()){auto r=child->getBoundsInParent();if(child->isVisible()&&std::abs(r.getWidth()-width)<=3&&std::abs(r.getHeight()-height)<=3)fitted=true;}REQUIRE(fitted&&clean(*editor));auto image=editor->createComponentSnapshot(editor->getLocalBounds());REQUIRE(image.isValid());String name=String(kIsXL?"BETONG_XL":"BETONG_FREE")+(pass==0?"-EN-":"-SV-")+String(width)+".png";FileOutputStream stream(File::getCurrentWorkingDirectory().getChildFile(name));REQUIRE(stream.openedOk()&&PNGImageFormat().writeImageToStream(image,stream));std::cout<<name<<" "<<width<<"×"<<height<<std::endl;
if(width==bounds->getMaximumWidth()){
 auto* pad=dynamic_cast<TextButton*>(byID(*editor,"betong.page.pad"));auto* filter=dynamic_cast<TextButton*>(byID(*editor,"betong.page.filter"));REQUIRE(pad&&filter);pad->onClick();REQUIRE(clean(*editor));auto pimg=editor->createComponentSnapshot(editor->getLocalBounds());FileOutputStream streamPane(File::getCurrentWorkingDirectory().getChildFile(String(kIsXL?"BETONG_XL":"BETONG_FREE")+(pass==0?"-EN-PAD-":"-SV-PAD-")+String(width)+".png"));REQUIRE(streamPane.openedOk()&&PNGImageFormat().writeImageToStream(pimg,streamPane));filter->onClick();
 if constexpr(kIsXL){auto* h=dynamic_cast<TextButton*>(byID(*editor,"betong.page.hybrid"));REQUIRE(h);h->onClick();REQUIRE(clean(*editor));auto hybridImage=editor->createComponentSnapshot(editor->getLocalBounds());FileOutputStream streamHybrid(File::getCurrentWorkingDirectory().getChildFile(String("BETONG_XL")+(pass==0?"-EN-HYBRID-":"-SV-HYBRID-")+String(width)+".png"));REQUIRE(streamHybrid.openedOk()&&PNGImageFormat().writeImageToStream(hybridImage,streamHybrid));filter->onClick();}
 if constexpr(kIsXL){auto* all=dynamic_cast<TextButton*>(byID(*editor,"betong.xl.all"));REQUIRE(all);all->onClick();REQUIRE(clean(*editor));auto aimg=editor->createComponentSnapshot(editor->getLocalBounds());FileOutputStream streamAll(File::getCurrentWorkingDirectory().getChildFile(String("BETONG_XL")+(pass==0?"-EN-ALL-":"-SV-ALL-")+String(width)+".png"));REQUIRE(streamAll.openedOk()&&PNGImageFormat().writeImageToStream(aimg,streamAll));all->onClick();}
}
}}
 std::cout<<"Native editor, library, bank and DSP checks passed\n";
}

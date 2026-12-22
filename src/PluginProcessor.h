#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <deque>
#include "Dsp.h"
#include "PitchInterpolation.h"
#include "HybridDrum.h"
#include "Pattern.h"
#include "Motor.h"
#include "Library.h"
#include "Identity.h"
#include "Slapp.h"
#include "Nav.h"

// BETONG: techno-sampler med 16 pads, 8-spårs polyrytmisk sequencer,
// techno-filter, dub-delay, rumble och slump.
class BetongProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    BetongProcessor();
    ~BetongProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return BETONG_PRODUCT_NAME; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); } // aldrig sövas av DAW:en (Bitwig)

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    // ---- BETONG 3
    // FÅNGA: de senaste takterna av det som spelas blir ett eget kit (sparas som WAV, hackas till pads)
    int fanga (int bars, int chopMode, float sensitivity);
    juce::String lastFanga;
    std::atomic<float> fangaFill { 0.0f };          // hur mycket som finns inspelat (0..1 av 4 takter)
    // NAV: skickar gung och kick till GRUND, GLAPP och KOLV
    std::atomic<bool> navLive { false };
    std::atomic<int> utbrottNu { -1 };              // vilket utbrott som pågår (för panelen)
    void callTimerForTest() { timerCallback(); }
    void setSeedForTest (juce::uint32 s) { glitchSeed = s; }

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    juce::AudioProcessorValueTreeState apvts;
    static juce::String laneId (int lane, const char* name) { return "l" + juce::String (lane + 1) + "_" + name; }
    static juce::String padId (int pad, const char* name) { return "p" + juce::String (pad + 1) + "_" + name; }
    void setParam (const juce::String& id, float realValue);
    float getParam (const juce::String& id) const;

    // Mönster. GUI:t ändrar via editLane/setPattern, ljudtråden kopierar en gång per block.
    betong::Pattern getPattern() const;
    void setPattern (const betong::Pattern& p);
    template <typename Fn> void editLane (int lane, Fn&& fn)
    {
        const juce::SpinLock::ScopedLockType sl (patternLock);
        auto& l = scenes[(size_t) scene.load()].lanes[(size_t) lane];
        fn (l);
        if (l.euclid) betong::applyEuclid (l);
    }

    // Scener A-D. Byte sker på nästa takt när det spelar, direkt annars.
    int getScene() const { return scene.load(); }
    int getQueuedScene() const { return queuedScene.load(); }
    void queueScene (int s);
    void copySceneTo (int target);
    betong::Pattern getScenePattern (int s) const;
    void breedScenes (int partner, int target);   // avla scenen som spelar med partner, barnet hamnar i target

    // MIDI-export och AI kopiera-klistra
    int midiExportBars (int choice) const;        // 0 = hela formen (eller 64 takter utan form)
    juce::File exportMidi (int bars);
    juce::String aiPrompt() const;
    // BETONG-KOD: hela beatet som en kort text att dela (kit, effekt, tempo, motor och de 8 spåren)
    juce::String betongKod() const;
    juce::String laddaKod (const juce::String& text);   // svar att visa i panelen
    juce::String applyAiAnswer (const juce::String& text);   // tom sträng = klart, annars felet
    std::atomic<bool> fillHeld { false };

    std::array<std::atomic<int>, betong::kLanes> laneStep {};
    std::array<std::atomic<int>, betong::kPads> padHits {};
    // FRIKTION till VÄVEN: senaste släpet per spår, och räknare för spökslag, duck och studs
    std::array<std::atomic<float>, betong::kLanes> uiDragMs {};
    std::array<std::atomic<int>, betong::kLanes> uiGhost {}, uiDuck {}, uiStut {}, uiLaneHits {};
    std::atomic<float> uiGlue { 0.0f };
    void dicePocket();      // DICE // POCKET: nytt släp och polyrytmiska längder som svänger
    void polyLengths();     // POLY: 16, 15, 13, 11 per roll

    // Pads
    struct PadInfo {
        betong::SamplePtr sample; int start=0,end=0;juce::String missing,alias;
        juce::String displayName() const {return sample?(alias.isNotEmpty()?alias:sample->name):juce::String();}
    };
    PadInfo getPad (int pad) const;
    void setPad (int pad, betong::SamplePtr s, int start = -1, int end = -1);
    void setPadRange (int pad, int start, int end);
    void setPadAlias(int pad,const juce::String& name,int layer=0);
    PadInfo getPadLayer(int pad,int layer) const;
    void setPadLayer(int pad,int layer,betong::SamplePtr sample,int start=-1,int end=-1);
    int editLayer=0; // UI-only selected layer
    int layerMode(int pad) const {return betong::kIsXL?(int)getParam(padId(pad,"layerMode")):0;}

    bool stepPad (int pad, int direction);
    bool isPadLocked (int pad) const;
    void togglePadLock (int pad);
    void toggleSampleFavourite (int pad);
    bool isSampleFavourite (int pad) const;
    static constexpr int kDirectOutputs = betong::kIsXL ? 16 : 0;
    int getPadOutput(int pad) const { return (int)getParam(padId(pad,"output")); }
    void setPadOutput(int pad,int out) { if(betong::kIsXL)setParam(padId(pad,"output"),(float)juce::jlimit(0,kDirectOutputs,out)); }

    void setSamplePool (int pool) { samplePool = juce::jlimit (0, 2, pool); }
    int getSamplePool() const { return samplePool; }
    int getRandomStyle()const{return randomStyle;}
    void setRandomStyle(int st){randomStyle=juce::jlimit(0,betong::kIsXL?5:4,st);++stateVersion;}
    juce::Result exportBank (const juce::File& dir);
    juce::Result importBank (const juce::File& dir);

    bool loadFileToPad (int pad, const juce::File& file);
    void loadBuiltInToPad (int pad, const juce::String& name);
    int chopToPads (int sourcePad, int mode, float sensitivity); // returnerar antal bitar
    // BETONG 3: SLÄPP IN. En loop blir kit + mönster + groove. Returnerar en rad att visa i panelen.
    juce::String slappIn (betong::SamplePtr loop, int from = 0, int to = -1);
    juce::String slappInFile (const juce::File& file);
    juce::String slappInPad (int pad);
    juce::String lastSlapp;
    void triggerPad (int pad);                                    // från GUI:t
    void triggerPadPitched (int pad, int semi);                   // provlyssna en ton
    int laneForPad (int pad) const;
    static int padForMidi (int note, int channel, int map, float& semi);
    std::atomic<bool> midiInMode { false };

    // Presets och slump
    void applyKit (int index);
    void applyPattern (int index);
    void applyFx (int index);
    void randomKit();
    void randomPattern();
    void randomFx();
    void randomAll();
    bool undoRandom();
    bool canUndo() const { return ! undoStack.empty(); }
    juce::String currentKit, currentPatternName, currentFx;
    std::atomic<int> stateVersion { 0 }; // ökar när något stort ändras, så GUI:t ritar om

    int selectedPad = 0, selectedLane = 0;
    int laneBank=0, stepBank=0, padBank=0;bool showAllXL=false;
    bool licenceUnlocked()const{return !betong::kIsXL || xlUnlocked.load();}
    bool activateXL(const juce::String& key);
    void forgetXL();


    // Egna sample-mappar (sparas globalt för alla projekt)
    juce::StringArray getSampleFolders() const;
    void addSampleFolder (const juce::File& folder);
    void removeSampleFolder (const juce::String& path);
    juce::Array<juce::File> scanSampleFolders() const;
    static constexpr const char* audioWildcard = "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.ogg";

    betong::BuiltInLibrary& library() { return *builtIn; }
    juce::AudioFormatManager formats;

    // MOTOR: läget som GUI:t visar (skrivs av ljudtråden en gång per block)
    betong::motor::Settings motorSettings() const;
    void newMotorSeed();
    std::atomic<bool> motorRunning { false };
    std::atomic<bool> seqRunning { false };
    std::atomic<float> motorEnergy { 0.0f };
    std::atomic<double> motorBar { 0.0 };
    std::atomic<int> motorSection { 0 };
    std::atomic<int> motorLaneMask { (1<<betong::kLanes)-1 };   // bit per spår: spelar enligt motorn

    std::atomic<bool> internalPlay { false };
    std::atomic<bool> hostPlaying { false };
    std::atomic<double> currentBpm { 130.0 };

private:
    friend struct BetongTestAccess;
    std::atomic<bool> xlUnlocked{false};
    void timerCallback() override;
    void pushUndo();
    juce::ValueTree buildState();
    void restoreState (const juce::ValueTree& tree);

    // ljudtråden
    struct Voice
    {
        const betong::Sample* s = nullptr;
        betong::HybridDrum hybrid;
        double pos = 0, inc = 1;
        int start = 0, end = 0, delay = 0, lane = 0, pad = 0, route = 0, pitchBand = -1;
        float gain = 1, gl = 1, gr = 1, amp = 1, decayCoef = 1, fade = 1, fadeStep = 0;
        bool releasing = false;
        int64_t samplesLeft = 0;
        float dark = 0.0f, lpC = 0.0f, lpL = 0.0f, lpR = 0.0f;   // FRIKTION: mörkare spökslag
        float att = 1.0f, attStep = 1.0f;   // mjuk start när en slice börjar mitt i ett ljud
        double edge = 1.0;                  // mjukt slut (i källsamplar) innan slicens gräns
    };
    // flags: 1 = spela baklänges (växlar padens läge), 2 = kort slag (glitch)
    void startVoice (int pad, int lane, float gain, int offset, bool chokeLane, float semi = 0.0f, int flags = 0,
                     float decayMul = 1.0f, float dark = 0.0f);
    // FRIKTION
    struct FricKnobs
    {
        float pocket = 0, troghet = 0, humanMs = 0, interlock = 0, mratchet = 0, vdecay = 0, maxMs = 0;
        std::array<float, betong::kLanes> laneDrag {};
        bool any = false;
    };
    struct FricHit { double shiftMs = 0.0; float gain = 1.0f, decay = 1.0f, dark = 0.0f; bool ghost = false, ducked = false; int stutter = 0; };
    FricKnobs readFric() const;
    void renderVoices (int numSamples);
    void runSequencer (int numSamples, double ppqStart, double bpm);
    struct SeqState;
    int rollLaneOf (const SeqState& q) const;
    bool motorStep (const SeqState&, int lane, juce::int64 n, int spb, betong::Step& st, bool& throwHit) const;
    betong::Step effectiveStep (const SeqState&, int lane, juce::int64 n, int depth) const;   // steget som faktiskt spelas
    const betong::Lane& liveLane (const SeqState&, int lane, juce::int64 bar) const;         // spåret som det låter i takten
    int motorMask (const SeqState&, juce::int64 bar) const;                                  // spår som spelar enligt motorn
    void motorEvents (const SeqState&, juce::int64 bar, int& roll, int& thrown) const;       // rullning och dub-kast i takten
    float hash01 (juce::int64 n, int lane, juce::uint32 salt) const;
    FricHit friktionHit (const SeqState&, int lane, juce::int64 n, int spb, betong::motor::Role role,
                         const betong::Step& st, const FricKnobs& fk) const;

    juce::SharedResourcePointer<betong::BuiltInLibrary> builtIn;
    betong::SamplePtr hybridSilence;
    std::array<std::array<std::atomic<float>*,6>,betong::kPads> hybridParams{};
    std::unique_ptr<juce::PropertiesFile> settings;

    mutable juce::SpinLock patternLock;
    std::array<betong::Pattern, betong::kScenes> scenes;
    // Allt sequencern behöver för att räkna fram vad som spelas. Ljudtråden har sitt eget,
    // och MIDI-exporten bygger ett eget så att den aldrig rör ljudtrådens cacher.
    struct SeqState
    {
        betong::Pattern pattern;
        std::array<betong::Pattern, betong::kScenes> scenes;
        betong::motor::Settings ms;
        bool motorOn = false;
        float morphAmt = 0.0f;
        int morphScene = 1;
        mutable std::array<betong::Lane, betong::kLanes> evoLanes {};
        mutable std::array<juce::int64, betong::kLanes> evoBars {};
        mutable juce::int64 maskBar = 0, eventBar = 0;
        mutable int maskCache = (1<<betong::kLanes)-1, rollCache = -1, throwCache = -1;
        void resetCaches()
        {
            evoBars.fill (std::numeric_limits<juce::int64>::min());
            maskBar = eventBar = std::numeric_limits<juce::int64>::min();
        }
    };
    SeqState seq;
    betong::Pattern& audioPattern = seq.pattern;
    std::array<betong::Pattern, betong::kScenes>& audioScenes = seq.scenes;
    std::atomic<int> scene { 0 }, queuedScene { -1 };

    // Coherent descriptors are copied under a nonblocking audio-side try-lock.
    // Owners stay on the control thread, retired samples live until neither the
    // block snapshot nor any active voice references them (even if DAW suspends).
    struct RawPad { const betong::Sample* sample = nullptr; int start = 0, end = 0; };
    mutable juce::SpinLock padLock;
    std::array<PadInfo, betong::kPads> padOwners {};
    std::array<RawPad, betong::kPads> audioPads {};
    std::array<std::array<PadInfo,3>,betong::kIsXL?betong::kPads:0> extraLayers {};
    std::array<std::array<RawPad,3>,betong::kIsXL?betong::kPads:0> audioLayers {};
    std::array<unsigned,betong::kPads> roundRobin {};
    std::array<std::atomic<float>*,betong::kPads> layerModes {};
    std::array<std::array<std::atomic<float>*,4>,betong::kPads> layerLo{},layerHi{};
    std::array<std::atomic<const betong::Sample*>, 48> voiceUses {};
    std::vector<betong::SamplePtr> graveyard;
    std::array<bool, betong::kPads> padLocks {};
    int randomStyle=0;
    std::atomic<juce::uint32> diceCounter{0};
    juce::int64 nextDiceSeed(juce::uint32 salt) noexcept;
    int samplePool = 2; // factory / user / mixed; defaults to factory if no imports
    juce::StringArray sampleFavourites;
    std::atomic<bool> modernQuality { true };
    std::array<Voice, 48> voices;
    betong::PitchTable pitchTable;
    std::array<juce::AudioBuffer<float>,betong::kIsXL?betong::kPads:0> directBufs;
    std::array<betong::LaneChain,betong::kIsXL?betong::kPads:0> directChains;
    std::array<bool,betong::kPads> directHit {};
    // Audio-thread-only mute/solo snapshot and click-free output gates.
    std::array<bool,betong::kLanes+1> laneAudible {};
    std::array<bool,betong::kPads> padAudible {};
    std::array<float,betong::kLanes+1> laneMuteGain {};
    std::array<float,betong::kPads> directMuteGain {};
    float masterMuteGain = 1.0f;
    bool muteGatesPrimed = false;
    bool anyAudibleLane = true;
    void updateMuteGates();
    void applyMuteGain(juce::AudioBuffer<float>&, int start, int count, float& gain, bool enabled);
    std::array<int,betong::kPads> directRoute {};
    std::array<bool,kDirectOutputs> directEnabled {};
    std::array<std::atomic<float>*,betong::kPads> padOutputParam {};
    juce::AbstractFifo padFifo { 64 };
    std::array<int, 64> padFifoData {};

    static constexpr int kBuses = betong::kLanes + 1; // 8 spår + 1 direkt
    std::array<juce::AudioBuffer<float>, kBuses> laneBufs;
    std::array<betong::LaneChain, betong::kLanes> chains;
    std::array<bool, betong::kLanes> laneTriggered {};
    std::array<float, betong::kLanes> laneTrigAmount {};
    juce::AudioBuffer<float> sendA, sendB, delayOut, rumbleOut;
    betong::DubDelay delay;
    betong::Rumble rumble;
    betong::Stutter stutter;
    // BETONG 3: FÅNGA-bandet, LIV, UTBROTT och NAV
    juce::AudioBuffer<float> fangaRing; int fangaPos = 0; juce::int64 fangaWritten = 0; double fangaBeatSec = 0.5;
    std::array<float, betong::kLanes> livOct {}, livSend {}, livDrive {}, livTgtOct {}, livTgtSend {}, livTgtDrive {};
    juce::int64 livBar = std::numeric_limits<juce::int64>::min();
    juce::int64 ubK16 = std::numeric_limits<juce::int64>::min();
    int ubLeft = 0, ubLen = 1, ubType = 0, ubLane = 1; float ubDepth = 0.0f;
    mh::Nav nav; bool navTried = false; std::atomic<bool> navReady { false }; double navLastKick = -1.0; float navKickEnv = 0.0f;
    std::atomic<float>* pLiv = nullptr; std::atomic<float>* pUtbrott = nullptr; std::atomic<float>* pNav = nullptr;
    betong::Svf masterSvf[2];
    betong::SmoothSaturation masterClip[2], masterGlue[2];
    betong::StageMatch glueMatch;
    betong::OnePole sideLp;
    float mHoldL = 0, mHoldR = 0, mHoldCount = 0;
    juce::Random audioRng;
    double sr = 44100.0;
    int maxBlock = 512;
    double internalPpq = 0;
    double expectedHostPpq = 0.0, hostLoopStart = 0.0, hostLoopEnd = 0.0;
    bool expectedHostValid = false, hostLoopActive = false;
    bool wasInternal = false;
    std::atomic<float> sweepSmoothed { 0 };

    // parameter-pekare
    std::atomic<float>* pSwing = nullptr; std::atomic<float>* pBpm = nullptr;
    std::atomic<float>* pSweep = nullptr; std::atomic<float>* pClip = nullptr; std::atomic<float>* pMCrush = nullptr;
    std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pDTime = nullptr; std::atomic<float>* pDFb = nullptr; std::atomic<float>* pDTone = nullptr;
    std::atomic<float>* pDWob = nullptr; std::atomic<float>* pDFreeze = nullptr; std::atomic<float>* pDRet = nullptr;
    std::atomic<float>* pRSize = nullptr; std::atomic<float>* pRDrive = nullptr; std::atomic<float>* pRCut = nullptr;
    std::atomic<float>* pRDuck = nullptr; std::atomic<float>* pRRet = nullptr;
    std::atomic<float>* pStutter = nullptr; std::atomic<float>* pStutLen = nullptr; std::atomic<float>* pFill = nullptr;
    std::atomic<float>* pSvaj = nullptr; std::atomic<float>* pGlitch = nullptr; std::atomic<float>* pDens = nullptr;
    std::atomic<float>* pHammer = nullptr; std::atomic<float>* pGlow = nullptr;
    std::atomic<float>* pGrid = nullptr;
    std::atomic<float>* pPocket = nullptr; std::atomic<float>* pTroghet = nullptr; std::atomic<float>* pHuman = nullptr;
    std::atomic<float>* pInterlock = nullptr; std::atomic<float>* pMRatchet = nullptr; std::atomic<float>* pVDecay = nullptr;
    std::atomic<float>* pGlue = nullptr;
    std::atomic<float>* pSeqMode = nullptr;
    std::atomic<float>* pMidiMap = nullptr;
    // MIDI UT: sekvenserns slag skickas ut som noter (0 av, 1 spår -> kanal 1-8, 2 BETONG-karta kanal 1)
    std::atomic<float>* pMidiOut = nullptr;
    struct MidiEv { int ch = 1, note = 36; juce::uint8 vel = 0; int t = 0; };   // vel 0 = note off
    std::array<MidiEv, 256> midiQueue {};
    int midiQueueN = 0;
    juce::MidiBuffer midiOutBuf;
    bool midiEmit = false;     // sant medan sekvensern kör, så att bara dess slag skickas ut
    int midiEmitBase = 0;      // var i blocket det aktuella delblocket börjar
    int midiNoteLen = 1000;    // notlängd i samplar (en halv 16-del)
    void emitMidi (int pad, int lane, float gain, int offset, float semi);
    void flushMidi (juce::MidiBuffer& out, int total, bool allOff);
    std::array<std::atomic<float>*, betong::kLanes> pLaneDrag {};
    float gluePump = 0.0f, glueLp[2] {};
    bool glueRising = false;
    juce::uint32 glitchSeed = 0x5eed;
    std::atomic<float>* pMOn = nullptr; std::atomic<float>* pMMove = nullptr; std::atomic<float>* pMDepth = nullptr;
    std::atomic<float>* pMChaos = nullptr; std::atomic<float>* pMFilt = nullptr; std::atomic<float>* pMDub = nullptr;
    std::atomic<float>* pMPump = nullptr; std::atomic<float>* pMFeel = nullptr; std::atomic<float>* pMForm = nullptr;
    std::atomic<float>* pMSeed = nullptr; std::atomic<float>* pMPlan = nullptr; std::atomic<float>* pMVari = nullptr;
    std::atomic<float>* pMorph = nullptr; std::atomic<float>* pMorphTo = nullptr;
    float& morphAmt = seq.morphAmt;
    int& morphScene = seq.morphScene;

    // motorn i ljudtråden. Cacharna gäller ett block i taget, eftersom mönstret kan ändras mellan blocken.
    betong::motor::Settings& ms = seq.ms;
    bool& motorOn = seq.motorOn;
    std::array<float, betong::kLanes> throwEnv {};
    float pumpEnv = 0.0f;
    bool pumpRising = false;
    int kickHitAt = -1;                 // sampel i blocket där kicken slog (för pumpen)
    std::vector<float> pumpBuf, glueBuf;
    struct LaneParams { std::atomic<float>* type; std::atomic<float>* cut; std::atomic<float>* res; std::atomic<float>* drive;
                        std::atomic<float>* env; std::atomic<float>* dec; std::atomic<float>* crush;
                        std::atomic<float>* sendA; std::atomic<float>* sendB; std::atomic<float>* vol; std::atomic<float>* pan;
                        std::atomic<float>* swing; };
    std::array<LaneParams, betong::kLanes> lp {};
    struct PadParams { std::atomic<float>* pitch; std::atomic<float>* decay; std::atomic<float>* rev;
                       std::atomic<float>* vol; std::atomic<float>* pan; };
    std::array<PadParams, betong::kPads> pp {};

    std::deque<juce::String> undoStack;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BetongProcessor)
};

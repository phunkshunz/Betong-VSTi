#include "PluginProcessor.h"
#include "Rytmbank.h"
#include "PluginEditor.h"
#include "Presets.h"
#if BETONG_XL
#include <juce_cryptography/juce_cryptography.h>
#include "BundleEntitlement.h"
#endif
#include <cstring>

using namespace betong;

namespace
{
const juce::StringArray kFilterTypes { "LP 24", "LP 12", "HP", "BP", "Notch", "Av" };
const juce::StringArray kDelayTimes { "1/8", "1/8 punkt", "3/16", "1/8T", "5/16", "1/4" };
constexpr double kDelayBeats[] = { 0.5, 0.75, 0.75, 1.0 / 3.0, 1.25, 1.0 };
const juce::StringArray kStutterLens { "1/4", "1/8", "1/16", "1/32" };
constexpr double kStutterBeats[] = { 1.0, 0.5, 0.25, 0.125 };

juce::NormalisableRange<float> freqRange (float lo, float hi)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (std::sqrt (lo * hi));
    return r;
}

int rateFromCode (const juce::String& c)
{
    if (c == "8") return 1;
    if (c == "16T") return 2;
    if (c == "32") return 3;
    if (c == "5") return 4;
    if (c == "7") return 5;
    return 0;
}

float digit (const char* s, int i) { return (s != nullptr && i < (int) std::strlen (s)) ? (float) (s[i] - '0') / 9.0f : 0.0f; }

// Standardpad per spår när ett mönster inte anger något
constexpr int kDefaultLanePads[16] = { 0,2,3,4,6,8,12,13,16,18,19,20,22,24,28,29 };
} // namespace

//==============================================================================
enum class Unit { Pct, Hz, Ms, Db, Semi, Bpm, Pan, Sweep, Swing, LaneSwing, Dens, Ms1, Fac };

static juce::String formatValue (Unit u, float v)
{
    using juce::String;
    switch (u)
    {
        case Unit::Pct:   return String (juce::roundToInt (v * 100.0f)) + " %";
        case Unit::Hz:    return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (juce::roundToInt (v)) + " Hz";
        case Unit::Ms:    return String (juce::roundToInt (v)) + " ms";
        case Unit::Db:    return (v > 0 ? "+" : "") + String (v, 1) + " dB";
        case Unit::Semi:  return (v > 0 ? "+" : "") + (std::abs (v - std::round (v)) < 0.005f ? String (juce::roundToInt (v)) : String (v, 2)) + " st";
        case Unit::Bpm:   return String (v, 1);
        case Unit::Pan:   return std::abs (v) < 0.02f ? String ("C") : (v < 0 ? "V " : "H ") + String (juce::roundToInt (std::abs (v) * 100.0f));
        case Unit::Sweep: return std::abs (v) < 0.02f ? String::fromUTF8 ("Av") : (v < 0 ? "LP " : "HP ") + String (juce::roundToInt (std::abs (v) * 100.0f)) + " %";
        case Unit::Swing: return String (juce::roundToInt (50.0f + v * 50.0f)) + " %";
        case Unit::Dens: return std::abs (v) < 0.02f ? String ("0") : (v > 0 ? "+" : "-") + String (juce::roundToInt (std::abs (v) * 100.0f)) + " %";
        case Unit::Ms1:   return String::fromUTF8 ("± ") + String (v, 1) + " ms";
        case Unit::Fac:   return String::fromUTF8 ("× ") + String (v, 2);
        case Unit::LaneSwing: return v < 0.0f ? String ("Global") : String (juce::roundToInt (50.0f + v * 50.0f)) + " %";
    }
    return String (v, 2);
}

static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto f = [&] (const String& id, const String& name, NormalisableRange<float> r, float def, Unit unit = Unit::Pct)
    {
        auto attrs = AudioParameterFloatAttributes()
                         .withStringFromValueFunction ([unit] (float v, int) { return formatValue (unit, v); })
                         .withValueFromStringFunction ([] (const String& t) { return t.retainCharacters ("-0123456789.").getFloatValue(); });
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, attrs));
    };
    auto c = [&] (const String& id, const String& name, const StringArray& choices, int def)
    { layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, choices, def)); };
    auto b = [&] (const String& id, const String& name, bool def)
    { layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };

    f ("swing", "Swing", { 0.0f, 0.75f }, 0.1f, Unit::Swing);
    f ("crazy", "Galenskap", { 0.0f, 1.0f }, 0.4f);
    f ("bpm", "Internt tempo", { 60.0f, 200.0f, 0.1f }, 130.0f, Unit::Bpm);
    f ("sweep", "Master-svep", { -1.0f, 1.0f }, 0.0f, Unit::Sweep);
    f ("clip", "Clipper", { 0.0f, 1.0f }, 0.35f);
    f ("mcrush", "Master-grus", { 0.0f, 1.0f }, 0.0f);
    f ("out", "Utnivå", { -24.0f, 6.0f }, 0.0f, Unit::Db);
    c ("dTime", "Delay-tid", kDelayTimes, 2);
    f ("dFb", "Delay-återkoppling", { 0.0f, 0.95f }, 0.55f);
    f ("dTone", "Delay-ton", { 0.0f, 1.0f }, 0.45f);
    f ("dWob", "Delay-wobble", { 0.0f, 1.0f }, 0.2f);
    b ("dFreeze", "Delay-freeze", false);
    f ("dRet", "Delay-nivå", { 0.0f, 1.0f }, 0.4f);
    f ("rSize", "Rumble-storlek", { 0.0f, 1.0f }, 0.8f);
    f ("rDrive", "Rumble-drive", { 0.0f, 1.0f }, 0.55f);
    f ("rCut", "Rumble-cutoff", freqRange (40.0f, 300.0f), 100.0f, Unit::Hz);
    f ("rDuck", "Rumble-duck", { 0.0f, 1.0f }, 0.9f);
    f ("rRet", "Rumble-nivå", { 0.0f, 1.0f }, 0.7f);
    b ("stutter", "Stutter", false);
    c ("stutLen", "Stutter-längd", kStutterLens, 2);
    b ("fill", "Fill", false);
    f ("svaj", "Svaj", { 0.0f, 1.0f }, 0.0f);
    f ("glitch", "Glitch", { 0.0f, 1.0f }, 0.0f);
    f ("dens", "Densitet", { -1.0f, 1.0f }, 0.0f, Unit::Dens);
    f ("hammer", "Hammare", { 0.0f, 1.0f }, 0.0f);   // SMIDET: tätare, hårdare, fler skurar
    f ("glow", "Glöd", { 0.0f, 1.0f }, 0.0f);        // SMIDET: resonans, drive och mer rumble
    // FRIKTION: mikrotiming, hocketing och tejp. Allt på noll = rakt rutnät som förut.
    f ("pocket", "Pocket / släp", { 0.0f, 45.0f }, 0.0f, Unit::Ms);
    // GRID: allt rakt på rutnätet. Inget släp, ingen mikrotiming, ingen drivande swing. Bara SWING-ratten svänger.
    b ("grid", "GRID", false);
    f ("troghet", String::fromUTF8 ("Tröghet"), { 0.0f, 1.0f }, 0.0f);
    f ("humanize", "Humanize", { 0.0f, 3.0f }, 0.0f, Unit::Ms1);
    f ("interlock", "Interlock", { 0.0f, 1.0f }, 0.0f);
    f ("mratchet", "Mikro-ratchet", { 0.0f, 1.0f }, 0.0f);
    f ("vdecay", "Velocity till decay", { 0.0f, 1.0f }, 0.0f);
    f ("tapeglue", "Tape glue / pump", { 0.0f, 1.0f }, 0.0f);
    // MIDI IN: stäng av BETONGS sekvenser och låt DAW:en, GLAPP eller KOLV spela padsen
    c ("seqMode", "Sekvenser", StringArray { "INTERN", String::fromUTF8 ("MIDI IN (sekvensern av)") }, 0);
    c ("midiMap", "MIDI-karta", StringArray { "BETONG (C1 = pad 1)", String::fromUTF8 ("GM-trummor"), String::fromUTF8 ("GM, bara kanal 10") }, 0);

    for (int l = 0; l < kLanes; ++l)
    {
        const String n = "Spår " + String (l + 1) + " ";
        c (BetongProcessor::laneId (l, "type"), n + "filtertyp", kFilterTypes, 5);
        f (BetongProcessor::laneId (l, "cut"), n + "cutoff", freqRange (30.0f, 18000.0f), 18000.0f, Unit::Hz);
        f (BetongProcessor::laneId (l, "res"), n + "resonans", { 0.0f, 1.0f }, 0.15f);
        f (BetongProcessor::laneId (l, "drive"), n + "drive", { 0.0f, 1.0f }, 0.0f);
        f (BetongProcessor::laneId (l, "env"), n + "envelope", { 0.0f, 1.0f }, 0.0f);
        f (BetongProcessor::laneId (l, "dec"), n + "env-decay", freqRange (5.0f, 1500.0f), 150.0f, Unit::Ms);
        f (BetongProcessor::laneId (l, "crush"), n + "crush", { 0.0f, 1.0f }, 0.0f);
        f (BetongProcessor::laneId (l, "sendA"), n + "sänd delay", { 0.0f, 1.0f }, 0.0f);
        f (BetongProcessor::laneId (l, "sendB"), n + "sänd rumble", { 0.0f, 1.0f }, l == 0 ? 0.9f : 0.0f);
        f (BetongProcessor::laneId (l, "vol"), n + "volym", { 0.0f, 1.5f }, 1.0f);
        f (BetongProcessor::laneId (l, "pan"), n + "panorering", { -1.0f, 1.0f }, 0.0f, Unit::Pan);
        f (BetongProcessor::laneId (l, "swing"), n + "swing", { -0.05f, 0.75f }, -0.05f, Unit::LaneSwing);
        f (BetongProcessor::laneId (l, "drag"), n + String::fromUTF8 ("släp"), { 0.0f, 2.0f }, 1.0f, Unit::Fac);
    }
    for (int p = 0; p < kPads; ++p)
    {
        const String n = "Pad " + String (p + 1) + " ";
        f (BetongProcessor::padId (p, "pitch"), n + "pitch", { -24.0f, 24.0f, 0.01f }, 0.0f, Unit::Semi);
        f (BetongProcessor::padId (p, "decay"), n + "decay", { 0.0f, 1.0f }, 1.0f);
        b (BetongProcessor::padId (p, "rev"), n + "baklänges", false);
        f (BetongProcessor::padId (p, "vol"), n + "volym", { -30.0f, 6.0f, 0.1f }, 0.0f, Unit::Db);
        f (BetongProcessor::padId (p, "pan"), n + "panorering", { -1.0f, 1.0f }, 0.0f, Unit::Pan);
        if constexpr(kIsXL){c(BetongProcessor::padId(p,"layerMode"),n+"layer mode",{"Single","Velocity","Round robin"},0);for(int l=0;l<4;++l){layout.add(std::make_unique<AudioParameterInt>(ParameterID{BetongProcessor::padId(p,("vlo"+String(l)).toRawUTF8()),1},n+"velocity min "+String(l+1),1,127,1+l*32));layout.add(std::make_unique<AudioParameterInt>(ParameterID{BetongProcessor::padId(p,("vhi"+String(l)).toRawUTF8()),1},n+"velocity max "+String(l+1),1,127,juce::jmin(127,(l+1)*32)));}StringArray outputs{"Master"};for(int i=1;i<=16;++i)outputs.add("Direct "+String(i));c(BetongProcessor::padId(p,"output"),n+"output",outputs,0);}
    }

    // MOTOR
    b ("mOn", "Motor", false);
    f ("mMove", String::fromUTF8 ("Motor rörelse"), { 0.0f, 1.0f }, 0.4f);
    f ("mDepth", "Motor djup", { 0.0f, 1.0f }, 0.4f);
    f ("mChaos", "Motor kaos", { 0.0f, 1.0f }, 0.2f);
    f ("mFilt", "Motor filter", { 0.0f, 1.0f }, 0.5f);
    f ("mDub", "Motor dub", { 0.0f, 1.0f }, 0.4f);
    f ("mPump", "Motor pump", { 0.0f, 1.0f }, 0.3f);
    f ("mFeel", String::fromUTF8 ("Motor sväng"), { 0.0f, 1.0f }, 0.35f);
    {
        StringArray forms;
        for (int i = 0; i < betong::motor::kNumForms; ++i) forms.add (String::fromUTF8 (betong::motor::formName (i)));
        c ("mForm", "Motor form", forms, betong::motor::FormLat);
    }
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "mSeed", 1 }, "Motor seed", 1, 9999, 1));

    // MORF mellan scener
    f ("morph", "Morf", { 0.0f, 1.0f }, 0.0f);
    {StringArray scenes;for(int i=0;i<kScenes;++i)scenes.add(String::charToString((juce_wchar)('A'+i)));c("morphTo","Morf mot scen",scenes,1);}
    // MIDI UT (sist i listan så att gamla projekt och automation behåller sina platser)
    c ("midiOut", "MIDI UT", StringArray { "MIDI UT: av", String::fromUTF8 ("MIDI UT: spår → kanal 1-8"), "MIDI UT: BETONG-karta, kanal 1" }, 1);
    // BETONG 3 (sist, så att gamla projekt behåller sina platser). 0 = som förut.
    f ("liv", "Liv", { 0.0f, 1.0f }, 0.0f);
    f ("utbrott", "Utbrott", { 0.0f, 1.0f }, 0.0f);
    b ("nav", "NAV", false);
    // BYGGSÄTT och VARIATION (sist). 0 = följ FORM som förut.
    {
        StringArray plans;
        for (int i = 0; i < betong::motor::kNumPlans; ++i) plans.add (String::fromUTF8 (betong::motor::planName (i)));
        c ("mPlan", String::fromUTF8 ("Motor byggsätt"), plans, 0);
    }
    f ("mVari", "Motor variation", { 0.0f, 1.0f }, 0.5f);
    {
        StringArray dr, br;
        for (int i = 0; i < betong::motor::kNumDropp; ++i) dr.add (String::fromUTF8 (betong::motor::droppName (i)));
        for (int i = 0; i < betong::motor::kNumBreak; ++i) br.add (String::fromUTF8 (betong::motor::breakName (i)));
        c ("mDropp", "Motor dropp", dr, 0);
        c ("mBreak", "Motor break", br, 0);
    }
    // Append XL-only parameters; preserve every existing host parameter ID/order.
    if constexpr(kIsXL)for(int p=0;p<kPads;++p){
        const auto n="Pad "+String(p+1)+" ";
        c(BetongProcessor::padId(p,"sourceMode"),n+"source",{"Sample","Kick synth","Metal synth","Skin synth","Sample + kick","Sample + metal","Sample + skin"},0);
        f(BetongProcessor::padId(p,"hybridMix"),n+"hybrid mix",{0.f,1.f},.5f);
        f(BetongProcessor::padId(p,"hybridBody"),n+"body",{0.f,1.f},.65f);
        f(BetongProcessor::padId(p,"hybridStrike"),n+"strike",{0.f,1.f},.4f);
        f(BetongProcessor::padId(p,"hybridColour"),n+"colour",{0.f,1.f},.5f);
        f(BetongProcessor::padId(p,"hybridDecay"),n+"synth decay",{0.f,1.f},.5f);
    }
    return layout;
}

//==============================================================================
BetongProcessor::BetongProcessor()
    : AudioProcessor ([] {auto b=BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true);if constexpr(kIsXL)for(int i=1;i<=16;++i)b=b.withOutput("Direct "+juce::String(i),juce::AudioChannelSet::stereo(),false);return b;}()),
      apvts (*this, nullptr, "BETONG", createLayout())
{
    formats.registerBasicFormats();

    juce::PropertiesFile::Options opts;
    opts.applicationName = "settings";
    opts.folderName = BETONG_PRODUCT_NAME;   // varje maskin har sina egna inställningar och mappar
    opts.filenameSuffix = ".xml";
    opts.osxLibrarySubFolder = "Application Support";
    settings = std::make_unique<juce::PropertiesFile> (opts);
    sampleFavourites.addTokens(settings->getValue("sampleFavourites"), "\n", {});
    sampleFavourites.removeEmptyStrings();
#if BETONG_XL
    // Restore legacy XL and locally saved bundle keys unchanged. A valid shared
    // bundle entitlement is read only when this machine has not explicitly been
    // forgotten locally; never remove a shared entitlement for other products.
    const auto savedXL = settings->getValue("xlEntitlement");
    xlUnlocked.store(betong::bundle::legacyValid(savedXL)
                     || betong::bundle::bundleValid(savedXL)
                     || (!settings->getBoolValue("xlIgnoreSharedBundle")
                         && betong::bundle::sharedBundleValid()));
#endif

    auto raw = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };
    if constexpr(kIsXL)for(int p=0;p<kPads;++p){padOutputParam[(size_t)p]=raw(padId(p,"output"));layerModes[(size_t)p]=raw(padId(p,"layerMode"));for(int l=0;l<4;++l){layerLo[(size_t)p][(size_t)l]=raw(padId(p,("vlo"+juce::String(l)).toRawUTF8()));layerHi[(size_t)p][(size_t)l]=raw(padId(p,("vhi"+juce::String(l)).toRawUTF8()));}}
    if constexpr(kIsXL){
        auto silence=std::make_shared<Sample>();silence->sampleRate=48000;silence->data.setSize(1,48000);silence->data.clear();hybridSilence=silence;
        static constexpr const char* ids[]={"sourceMode","hybridMix","hybridBody","hybridStrike","hybridColour","hybridDecay"};
        for(int p=0;p<kPads;++p)for(int i=0;i<6;++i)hybridParams[(size_t)p][(size_t)i]=raw(padId(p,ids[i]));
    }
    pSwing = raw ("swing"); pBpm = raw ("bpm"); pSweep = raw ("sweep"); pClip = raw ("clip");
    pMCrush = raw ("mcrush"); pOut = raw ("out");
    pDTime = raw ("dTime"); pDFb = raw ("dFb"); pDTone = raw ("dTone"); pDWob = raw ("dWob");
    pDFreeze = raw ("dFreeze"); pDRet = raw ("dRet");
    pRSize = raw ("rSize"); pRDrive = raw ("rDrive"); pRCut = raw ("rCut"); pRDuck = raw ("rDuck"); pRRet = raw ("rRet");
    pStutter = raw ("stutter"); pStutLen = raw ("stutLen"); pFill = raw ("fill");
    pSvaj = raw ("svaj"); pGlitch = raw ("glitch"); pDens = raw ("dens"); pHammer = raw ("hammer"); pGlow = raw ("glow");
    pGrid = raw ("grid"); pPocket = raw ("pocket"); pTroghet = raw ("troghet"); pHuman = raw ("humanize"); pInterlock = raw ("interlock");
    pMRatchet = raw ("mratchet"); pVDecay = raw ("vdecay"); pGlue = raw ("tapeglue");
    pLiv = raw ("liv"); pUtbrott = raw ("utbrott"); pNav = raw ("nav");
    pSeqMode = raw ("seqMode"); pMidiMap = raw ("midiMap"); pMidiOut = raw ("midiOut");
    for (int l = 0; l < kLanes; ++l) pLaneDrag[(size_t) l] = raw (laneId (l, "drag"));
    glitchSeed = (juce::uint32) juce::Random::getSystemRandom().nextInt();
    pMOn = raw ("mOn"); pMMove = raw ("mMove"); pMDepth = raw ("mDepth"); pMChaos = raw ("mChaos");
    pMFilt = raw ("mFilt"); pMDub = raw ("mDub"); pMPump = raw ("mPump"); pMFeel = raw ("mFeel");
    pMForm = raw ("mForm"); pMSeed = raw ("mSeed"); pMPlan = raw ("mPlan"); pMVari = raw ("mVari");
    pMorph = raw ("morph"); pMorphTo = raw ("morphTo");
    for (int l = 0; l < kLanes; ++l)
        lp[(size_t) l] = { raw (laneId (l, "type")), raw (laneId (l, "cut")), raw (laneId (l, "res")), raw (laneId (l, "drive")),
                           raw (laneId (l, "env")), raw (laneId (l, "dec")), raw (laneId (l, "crush")),
                           raw (laneId (l, "sendA")), raw (laneId (l, "sendB")), raw (laneId (l, "vol")), raw (laneId (l, "pan")),
                           raw (laneId (l, "swing")) };
    for (int p = 0; p < kPads; ++p)
        pp[(size_t) p] = { raw (padId (p, "pitch")), raw (padId (p, "decay")), raw (padId (p, "rev")),
                           raw (padId (p, "vol")), raw (padId (p, "pan")) };

    // Startläge: rena grundkitet, grundmönstret och fuktigt betonggolv
    auto findIndex = [] (auto& table, int count, const char* name)
    {
        for (int i = 0; i < count; ++i) if (juce::String::fromUTF8 (table[i].name) == juce::String::fromUTF8 (name)) return i;
        return 0;
    };
    // A restrained, reproducible dry factory groove. No automatic song motor/glitch.
    applyKit (findIndex(kKits,kNumKits,"Foundation Dry"));
    applyPattern (findIndex(kPatterns,kNumPatterns,"Foundation Dry"));
    applyFx (findIndex(kFx,kNumFx,"Foundation Dry"));
    setParam("mOn",0);setParam("liv",0);setParam("glitch",0);
    setParam("crazy",0.18f);setParam("out",1.0f); // existing mix bus already reserves 6 dB headroom
    // Avoid an unintended second external drum voice on a fresh instance; MIDI OUT remains available.
    setParam("midiOut",0);
    setParam("pocket",0);setParam("troghet",0);
    setParam("humanize",0);setParam("interlock",0);setParam("mratchet",0);
    setParam("vdecay",0);setParam("tapeglue",0);

    startTimerHz (1);
}

bool BetongProcessor::activateXL(const juce::String& raw){
#if BETONG_XL
    const auto key=raw.trim().toUpperCase();
    if(key.isEmpty())return false;
    const bool own=betong::bundle::legacyValid(key);
    const bool shared=betong::bundle::bundleValid(raw);
    if(!own && !shared)return false;
    // Keep the original legacy persistence contract, and only publish keys
    // accepted by the canonical bundle pool to the existing shared store.
    settings->setValue("xlEntitlement",key);
    settings->removeValue("xlIgnoreSharedBundle");
    settings->saveIfNeeded();
    if(shared)betong::bundle::rememberSharedBundle(raw);
    xlUnlocked.store(true);
    return true;
#else
    juce::ignoreUnused(raw);return false;
#endif
}
void BetongProcessor::forgetXL(){if constexpr(kIsXL){
    xlUnlocked.store(false);
    settings->removeValue("xlEntitlement");
    settings->setValue("xlIgnoreSharedBundle",true);
    settings->saveIfNeeded();
}}
BetongProcessor::~BetongProcessor() { stopTimer(); }

void BetongProcessor::setParam (const juce::String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
}

float BetongProcessor::getParam (const juce::String& id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    return 0.0f;
}

bool BetongProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if(layouts.getMainOutputChannelSet()!=juce::AudioChannelSet::stereo())return false;
    if constexpr(kIsXL)for(auto& channelSet:layouts.outputBuses)if(!channelSet.isDisabled()&&channelSet!=juce::AudioChannelSet::stereo())return false;return true;
}

//==============================================================================
void BetongProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    pitchTable.prepare();
    maxBlock = juce::jmax (32, samplesPerBlock);
    midiOutBuf.ensureSize (4096);
    midiQueueN = 0;
    expectedHostValid = false; hostLoopActive = false;
    muteGatesPrimed = false; laneMuteGain.fill(1.0f); directMuteGain.fill(1.0f); masterMuteGain=1.0f;
    for (auto& b : laneBufs) b.setSize (2, maxBlock);
    for(auto& b:directBufs)b.setSize(2,maxBlock);
    for(auto& c:directChains)c.prepare(sr,maxBlock);
    for (auto& c : chains) c.prepare (sr, maxBlock);
    sendA.setSize (2, maxBlock); sendB.setSize (1, maxBlock);
    delayOut.setSize (2, maxBlock); rumbleOut.setSize (1, maxBlock);
    delay.prepare (sr);
    rumble.prepare (sr, maxBlock);
    stutter.prepare (sr);
    fangaRing.setSize (2, (int) (sr * 20.0) + 8); fangaRing.clear(); fangaPos = 0; fangaWritten = 0;
    livOct.fill (0); livSend.fill (0); livDrive.fill (0); livBar = std::numeric_limits<juce::int64>::min();
    ubK16 = std::numeric_limits<juce::int64>::min(); ubLeft = 0;
    for (auto& s : masterSvf) s.reset();
    for(auto& x:masterClip)x.reset();for(auto& x:masterGlue)x.reset();glueMatch.prepare(sr);
    sideLp.setCutoff (120.0f, sr);
    { const juce::SpinLock::ScopedLockType guard (padLock);
      for (auto& v : voices) v.s = nullptr;
      for (auto& v : voiceUses) v.store(nullptr);
      for (auto& p : audioPads) p = {};
      for(auto& layers:audioLayers)for(auto& x:layers)x={};
      roundRobin.fill(0);
    }
    pumpBuf.assign ((size_t) maxBlock, 1.0f);
    glueBuf.assign ((size_t) maxBlock, 1.0f);
    throwEnv.fill (0.0f);
    pumpEnv = 0.0f;
    setLatencySamples (juce::roundToInt (chains[0].getLatency()));
}

//==============================================================================
// Pads och röster

BetongProcessor::PadInfo BetongProcessor::getPad (int pad) const
{
    const juce::SpinLock::ScopedLockType guard (padLock);
    return padOwners[(size_t) pad];
}

void BetongProcessor::setPad (int pad, SamplePtr s, int start, int end)
{
    if (! juce::isPositiveAndBelow (pad, kPads)) return;
    const int len = s ? s->data.getNumSamples() : 0;
    start = start < 0 ? 0 : juce::jlimit (0, juce::jmax (0, len - 1), start);
    end = end < 0 ? len : juce::jlimit (start + 1, juce::jmax (start + 1, len), end);

    const juce::SpinLock::ScopedLockType guard (padLock);
    auto& owner = padOwners[(size_t) pad];
    const auto alias=owner.sample==s?owner.alias:juce::String();
    if (owner.sample && owner.sample != s) graveyard.push_back (owner.sample);
    owner = { std::move(s), start, end, {}, alias };
    ++stateVersion;
}

BetongProcessor::PadInfo BetongProcessor::getPadLayer(int p,int layer) const {
    if constexpr(kIsXL)if(layer>0&&layer<=3){const juce::SpinLock::ScopedLockType guard(padLock);return extraLayers[(size_t)p][(size_t)(layer-1)];}return getPad(p);
}
void BetongProcessor::setPadLayer(int p,int layer,SamplePtr sample,int start,int end){
    if constexpr(kIsXL)if(layer>0&&layer<=3){const juce::SpinLock::ScopedLockType guard(padLock);auto& owner=extraLayers[(size_t)p][(size_t)(layer-1)];const auto alias=owner.sample==sample?owner.alias:juce::String();if(owner.sample&&owner.sample!=sample)graveyard.push_back(owner.sample);int n=sample?sample->data.getNumSamples():0;start=start<0?0:juce::jlimit(0,juce::jmax(0,n-1),start);end=end<0?n:juce::jlimit(start+1,juce::jmax(start+1,n),end);owner={std::move(sample),start,end,{},alias};++stateVersion;return;}setPad(p,sample,start,end);
}
void BetongProcessor::setPadAlias(int pad,const juce::String& name,int layer)
{
    if(!juce::isPositiveAndBelow(pad,kPads))return;
    const juce::SpinLock::ScopedLockType guard(padLock);
    const auto alias=name.removeCharacters("\r\n\t|;").trim().substring(0,64);
    if constexpr(kIsXL)if(layer>0&&layer<=3){extraLayers[(size_t)pad][(size_t)(layer-1)].alias=alias;++stateVersion;return;}
    padOwners[(size_t)pad].alias=alias;++stateVersion;
}
bool BetongProcessor::isPadLocked(int p) const {
    if(padLocks[(size_t)p]) return true;
    // XL has independent SOUND and PATTERN guards. FREE keeps its historic linked lock.
    if constexpr(kIsXL)return false;
    const auto pat=getPattern(); for(auto& l:pat.lanes)if(l.pad==p && l.lock)return true; return false;
}
void BetongProcessor::togglePadLock(int p){padLocks[(size_t)p]=!padLocks[(size_t)p]; ++stateVersion;}
bool BetongProcessor::stepPad(int p,int direction){
    if(isPadLocked(p))return false;
    auto info=getPadLayer(p,editLayer); const auto src=info.sample?info.sample->source:info.missing;
    if(src.startsWith("builtin:")) {const auto id=src.substring(8);auto names=builtIn->getNamesInCategory(BuiltInLibrary::categoryOf(id));if(names.isEmpty())return false; const auto i=(juce::jmax(0,names.indexOf(id))+direction+names.size())%names.size();if(auto snd=builtIn->get(names[i])){pushUndo();setPadLayer(p,editLayer,snd);return true;}return false;}
    auto files=scanSampleFolders(); if(juce::File::isAbsolutePath(src)){auto direct=juce::File(src).getParentDirectory().findChildFiles(juce::File::findFiles,false,audioWildcard);for(auto& f:direct)if(!files.contains(f)&&files.size()<5000)files.add(f);}
    if(files.isEmpty())return false;int i=files.indexOf(juce::File(src));if(i<0)i=direction>0?-1:0;for(int k=0;k<files.size();++k){i=(i+direction+files.size())%files.size();if(auto snd=loadSampleFile(files[i],formats)){pushUndo();setPadLayer(p,editLayer,snd);return true;}}return false;
}
bool BetongProcessor::isSampleFavourite(int p) const {auto a=getPad(p);return a.sample && sampleFavourites.contains(a.sample->source);}
void BetongProcessor::toggleSampleFavourite(int p){auto a=getPad(p);if(!a.sample)return;const auto src=a.sample->source;if(sampleFavourites.contains(src))sampleFavourites.removeString(src);else sampleFavourites.add(src);settings->setValue("sampleFavourites",sampleFavourites.joinIntoString("\n"));settings->saveIfNeeded();++stateVersion;}

void BetongProcessor::setPadRange (int pad, int start, int end)
{
    auto info = getPadLayer(pad,editLayer);
    if (info.sample) setPadLayer(pad,editLayer,info.sample,start,end);
}

bool BetongProcessor::loadFileToPad (int pad, const juce::File& file)
{
    auto s = loadSampleFile (file, formats);
    if (! s) return false;
    setPadLayer(pad,pad==selectedPad?editLayer:0,s);
    return true;
}

void BetongProcessor::loadBuiltInToPad (int pad, const juce::String& name)
{
    if (auto s = builtIn->get (name)) setPadLayer(pad,pad==selectedPad?editLayer:0,s);
}

int BetongProcessor::chopToPads (int sourcePad, int mode, float sensitivity)
{
    auto info = getPad (sourcePad);
    if (! info.sample) return 0;
    auto starts = findSlices (*info.sample, mode, sensitivity, kPads);
    const int len = info.sample->data.getNumSamples();
    const int n = (int) starts.size();
    for (int i = 0; i < n; ++i)
        setPad (i, info.sample, starts[(size_t) i], i + 1 < n ? starts[(size_t) i + 1] : len);
    return n;
}

//==============================================================================
// SLÄPP IN: loopen analyseras (Slapp.h), de renaste slagen blir pads, slagens platser blir mönstret
// och loopens släp och swing ställs in i FRIKTION. Hela loopen läggs på pad 16 och spår 8 (tystat).
juce::String BetongProcessor::slappInFile (const juce::File& file)
{
    auto s = loadSampleFile (file, formats);
    return s ? slappIn (s) : juce::String::fromUTF8 ("Kunde inte läsa filen");
}

juce::String BetongProcessor::slappInPad (int pad)
{
    auto info = getPad (pad);
    if (! info.sample) return juce::String::fromUTF8 ("Paden är tom");
    return slappIn (info.sample, info.start, info.end);   // padens område, så att en redan hackad loop också går
}

juce::String BetongProcessor::slappIn (SamplePtr loop, int from, int to)
{
    using namespace betong::slapp;
    if (! loop) return juce::String::fromUTF8 ("Inget ljud");
    const int full = loop->data.getNumSamples();
    from = juce::jlimit (0, juce::jmax (0, full - 1), from);
    to = to < 0 ? full : juce::jlimit (from + 1, full, to);
    auto r = [&]
    {
        if (from == 0 && to == full) return analyse (*loop, currentBpm.load());
        Sample part;                                   // bara padens område analyseras
        part.data.setSize (loop->data.getNumChannels(), to - from);
        for (int ch = 0; ch < part.data.getNumChannels(); ++ch) part.data.copyFrom (ch, 0, loop->data, ch, from, to - from);
        part.sampleRate = loop->sampleRate;
        auto res = analyse (part, currentBpm.load());
        for (auto& v : res.hits) for (auto& h : v) h.sample += from;   // tillbaka till originalets platser
        return res;
    }();
    if (! r.ok) return juce::String::fromUTF8 ("Hittade inga slag i loopen");
    pushUndo();

    const int len = to;
    const int pre = (int) (loop->sampleRate * 0.0015);           // lite förslag så att anslaget kommer med
    auto slice = [&] (int k, int idx, int pad)
    {
        if (idx < 0 || pad < 0) return;
        const auto& v = r.hits[(size_t) k];
        const int start = juce::jmax (from, v[(size_t) idx].sample - pre);
        int end = juce::jmin (len, start + r.sliceLen[(size_t) k]);
        for (const auto& h : v)                                  // nästa slag i samma grupp klipper
            if (h.sample > v[(size_t) idx].sample + pre * 4 && h.sample - pre < end) end = h.sample - pre;
        end = juce::jmax (start + (int) (loop->sampleRate * 0.025), end);
        // egen kopia med gruppens namn, så att padsen heter KICK, CLAP ... (källan är densamma, så projektet sparas som förut)
        auto named = std::make_shared<Sample> (*loop);
        named->name = juce::String::fromUTF8 (kindName (k)) + juce::String::fromUTF8 (" · ") + loop->name;
        setPad (pad, named, start, juce::jmin (len, end));
    };
    for (int k = 0; k < kKinds; ++k)
    {
        slice (k, r.best[(size_t) k], kPadFor[k]);
        slice (k, r.second[(size_t) k], kVariantPad[k]);
    }
    setPad (kLoopPad, loop, from, to);

    auto p = getPattern();
    for (int k = 0; k < kKinds; ++k)
    {
        auto& L = p.lanes[(size_t) kLaneFor[k]];
        if (L.lock) continue;
        L = laneFor (r, k, L);
        const int li = kLaneFor[k];
        // filtret öppet, så att loopens ljud hörs som det är
        setParam (laneId (li, "type"), 5.0f);
        setParam (laneId (li, "cut"), 18000.0f);
        setParam (laneId (li, "res"), 0.15f);
        setParam (laneId (li, "drive"), 0.0f);
        setParam (laneId (li, "env"), 0.0f);
        setParam (laneId (li, "crush"), 0.0f);
        setParam (laneId (li, "vol"), 1.0f);
        setParam (laneId (li, "swing"), r.swing[(size_t) k]);
        setParam (laneId (li, "drag"), r.dragFactor[(size_t) k]);
    }
    {   // hela loopen på spår 8, tystat: slå på det för att jämföra med originalet
        auto& L = p.lanes[(size_t) kLoopLane];
        if (! L.lock)
        {
            L = laneFor (r, Kick, L);
            for (auto& st : L.steps) st = Step();
            L.pad = kLoopPad;
            if (r.bars <= 2) { L.rate = 0; L.length = r.bars * 16; }
            else             { L.rate = 1; L.length = 32; }   // åttondelar: 32 steg = 4 takter
            L.steps[0].on = true;
            L.mute = true;
            setParam (laneId (kLoopLane, "type"), 5.0f);
            setParam (laneId (kLoopLane, "cut"), 18000.0f);
            setParam (laneId (kLoopLane, "env"), 0.0f);
            setParam (laneId (kLoopLane, "drag"), 0.0f);
            setParam (laneId (kLoopLane, "swing"), 0.0f);
        }
    }
    setPattern (p);
    if (r.pocketMs > 0.0f) setParam ("pocket", r.pocketMs);

    currentKit = juce::String::fromUTF8 ("SLÄPP IN: ") + loop->name;
    juce::String sum = juce::String (r.bars) + (r.bars == 1 ? " takt" : " takter");
    for (int k = 0; k < kKinds; ++k)
        if (! r.hits[(size_t) k].empty())
            sum << juce::String::fromUTF8 (" · ") << juce::String::fromUTF8 (kindName (k)) << " " << (int) r.hits[(size_t) k].size();
    if (r.pocketMs > 0.0f) sum << juce::String::fromUTF8 (" · släp ") << juce::roundToInt (r.pocketMs) << " ms";
    lastSlapp = sum;
    ++stateVersion;
    return sum;
}

void BetongProcessor::triggerPad (int pad) { triggerPadPitched (pad, 0); }

void BetongProcessor::triggerPadPitched (int pad, int semi)
{
    const int value = pad + (juce::jlimit (-24, 24, semi) + 24) * 32;
    int s1, n1, s2, n2;
    padFifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 > 0) padFifoData[(size_t) s1] = value;
    else if (n2 > 0) padFifoData[(size_t) s2] = value;
    padFifo.finishedWrite (n1 + n2);
}

// MIDI-not till pad. GM-kartan följer pad-rollerna (1 kick, 3 stängd hat, 4 öppen, 5 clap, 6 virvel,
// 7–8 toms, 9–10 perc, 11 rim, 12 shaker). Perc-toner mellan 60 och 90 spelar pad 9 och behåller melodin.
int BetongProcessor::padForMidi (int note, int channel, int map, float& semi)
{
    semi = 0.0f;
    if (map == 0) return note - 36;
    if (map == 2 && channel != 10) return -1;
    switch (note)
    {
        case 35: case 36: return 0;
        case 37: return 10;
        case 38: case 40: return 5;
        case 39: return 4;
        case 41: case 43: return 6;
        case 45: case 47: case 48: case 50: return 7;
        case 42: case 44: return 2;
        case 46: case 51: case 53: case 59: return 3;
        case 49: case 52: case 55: case 57: return 15;
        case 54: case 69: case 70: case 82: return 11;
        case 56: return 8;
        default: break;
    }
    if (note >= 60 && note <= 90) { semi = (float) juce::jlimit (-12, 12, note - 75); return 8; }
    return -1;
}

int BetongProcessor::laneForPad (int pad) const
{
    for (int l = 0; l < kLanes; ++l)
        if (audioPattern.lanes[(size_t) l].pad == pad) return l;
    return kLanes; // direktbussen
}

void BetongProcessor::emitMidi (int pad, int lane, float gain, int offset, float semi)
{
    const int mode = (int) pMidiOut->load();
    if (mode == 0 || ! juce::isPositiveAndBelow (pad, kPads)) return;
    int ch = 1, note = 36 + pad;
    if (mode == 1)
    {
        // varje spår på egen kanal. Samma noter som när mönstret dras ut som MIDI:
        // trumspår = pad-noter (C1 = pad 1), tonala spår = riktiga toner med F2 som grundton
        ch = juce::jlimit (1, 16, (lane < kLanes ? lane : kLanes) + 1);
        const int st = (int) std::lround (semi);
        if (pad >= 12 || st != 0) note = 41 + st;
    }
    note = juce::jlimit (0, 127, note);
    const auto vel = (juce::uint8) juce::jlimit (1, 127, (int) std::lround (juce::jmin (1.0f, gain) * 127.0f));
    const int t = juce::jmax (0, midiEmitBase + offset);
    if (midiQueueN + 2 > (int) midiQueue.size()) return;
    // samma not ligger kvar: släpp den först (ett note off direkt före det nya slaget)
    for (int i = 0; i < midiQueueN; ++i)
        if (midiQueue[(size_t) i].vel == 0 && midiQueue[(size_t) i].ch == ch && midiQueue[(size_t) i].note == note && midiQueue[(size_t) i].t > t)
            midiQueue[(size_t) i].t = t;
    midiQueue[(size_t) midiQueueN++] = { ch, note, vel, t };
    midiQueue[(size_t) midiQueueN++] = { ch, note, (juce::uint8) 0, t + midiNoteLen };
}

void BetongProcessor::flushMidi (juce::MidiBuffer& out, int total, bool allOff)
{
    // note off först om de ligger på samma sampel som ett nytt slag
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < midiQueueN; ++i)
        {
            const auto& e = midiQueue[(size_t) i];
            const bool off = e.vel == 0;
            if ((pass == 0) != off) continue;
            if (allOff && off) out.addEvent (juce::MidiMessage::noteOff (e.ch, e.note), 0);
            else if (! allOff && e.t < total)
                out.addEvent (off ? juce::MidiMessage::noteOff (e.ch, e.note) : juce::MidiMessage::noteOn (e.ch, e.note, e.vel), juce::jmax (0, e.t));
        }
    int k = 0;
    for (int i = 0; i < midiQueueN; ++i)
    {
        auto e = midiQueue[(size_t) i];
        if (allOff || e.t < total) continue;
        e.t -= total;
        midiQueue[(size_t) k++] = e;
    }
    midiQueueN = k;
}

// M/S applies to actual audio as well as future step triggers. Unassigned pads
// remain playable only when at least one lane is audible and no solo is active.
void BetongProcessor::updateMuteGates()
{
    bool anySolo=false;
    for (const auto& lane:audioPattern.lanes) anySolo |= lane.solo;
    anyAudibleLane=false;
    for(int li=0;li<kLanes;++li){const auto& l=audioPattern.lanes[(size_t)li];laneAudible[(size_t)li]=!l.mute&&(!anySolo||l.solo);anyAudibleLane|=laneAudible[(size_t)li];}
    laneAudible[kLanes]=anyAudibleLane&&!anySolo;
    for(int p=0;p<kPads;++p){bool assigned=false,audible=false;for(int li=0;li<kLanes;++li)if(audioPattern.lanes[(size_t)li].pad==p){assigned=true;audible|=laneAudible[(size_t)li];}padAudible[(size_t)p]=assigned?audible:laneAudible[kLanes];}
    if(!muteGatesPrimed){for(int li=0;li<=kLanes;++li)laneMuteGain[(size_t)li]=laneAudible[(size_t)li]?1.f:0.f;for(int p=0;p<kPads;++p)directMuteGain[(size_t)p]=padAudible[(size_t)p]?1.f:0.f;masterMuteGain=anyAudibleLane?1.f:0.f;muteGatesPrimed=true;}
    for(auto& v:voices)if(v.s&&!laneAudible[(size_t)v.lane]){
        if(v.delay>0)v.s=nullptr;
        else if(!v.releasing){v.releasing=true;v.fadeStep=1.f/(float)juce::jmax(1.0,.005*sr);}
    }
}
void BetongProcessor::applyMuteGain(juce::AudioBuffer<float>& b,int start,int count,float& gain,bool enabled)
{
    const float target=enabled?1.f:0.f;
    if(gain==target){if(!enabled)b.clear(start,count);return;}
    const float step=1.f/(float)juce::jmax(1.0,.005*sr);
    // Fixed-duration, sample-wise ramp: independent of DAW buffer size.
    for(int i=0;i<count;++i){gain=enabled?juce::jmin(1.f,gain+step):juce::jmax(0.f,gain-step);if(std::abs(gain-target)<step*.001f)gain=target;for(int c=0;c<b.getNumChannels();++c)b.getWritePointer(c,start)[i]*=gain;}
}

void BetongProcessor::startVoice (int pad, int lane, float gain, int offset, bool chokeLane, float semi, int flags, float decayMul, float dark)
{
    if (!laneAudible[(size_t)lane]) return;
    if (midiEmit) emitMidi (pad, lane, gain, offset, semi);
    auto slot = audioPads[(size_t)pad];
    if constexpr(kIsXL){const int mode=(int)layerModes[(size_t)pad]->load();int order[4]{0,1,2,3},n=0;for(int l=0;l<4;++l){const auto& candidate=l==0?audioPads[(size_t)pad]:audioLayers[(size_t)pad][(size_t)(l-1)];if(candidate.sample)order[n++]=l;}if(n>0&&mode>0){int i=(int)(roundRobin[(size_t)pad]++%(unsigned)n);if(mode==1){int v=juce::jlimit(1,127,juce::roundToInt(gain*127));int best=1000;for(int z=0;z<n;++z){int k=order[z],lo=(int)layerLo[(size_t)pad][(size_t)k]->load(),hi=(int)layerHi[(size_t)pad][(size_t)k]->load();if(lo>hi)std::swap(lo,hi);int dist=v<lo?lo-v:v>hi?v-hi:0;if(dist<best){best=dist;i=z;}}}int l=order[i];slot=l==0?audioPads[(size_t)pad]:audioLayers[(size_t)pad][(size_t)(l-1)];}}
    const Sample* s = slot.sample;
    int mode=0;
    if constexpr(kIsXL)mode=(int)hybridParams[(size_t)pad][0]->load();
    if(s==nullptr&&mode>0)s=hybridSilence.get();
    if (s == nullptr) return;
    const int start = s==hybridSilence.get()?0:slot.start;
    const int end = s==hybridSilence.get()?s->data.getNumSamples():juce::jmin (slot.end, s->data.getNumSamples());
    if (end - start < 4) return;

    for (auto& v : voices)
    {
        if (v.s == nullptr || v.releasing) continue;
        // ett spår är monofoniskt (snyggt för bas och acid); hats chokar varandra (pad 3 och 4)
        const bool hatChoke = pad == 2 && v.pad == 3; // stängd hat tystar öppen
        if ((chokeLane && v.lane == lane && lane < kLanes) || hatChoke || v.pad == pad)
        {
            v.releasing = true;
            v.fadeStep = 1.0f / (float) (0.004 * sr);
        }
    }

    Voice* target = nullptr;
    for (auto& v : voices) if (v.s == nullptr) { target = &v; break; }
    if (target == nullptr) // alla upptagna: ta den som hörs minst (då märks stölden minst)
    {
        target = &voices[0];
        auto hors = [] (const Voice& v) { return v.gain * v.amp * v.fade * (v.releasing ? 0.25f : 1.0f); };
        for (auto& v : voices) if (hors (v) < hors (*target)) target = &v;
    }

    const auto& prm = pp[(size_t) pad];
    const float semis = prm.pitch->load() + semi;
    const bool reverse = (prm.rev->load() > 0.5f) != ((flags & 1) != 0);
    const float decay = prm.decay->load();

    Voice v;
    if constexpr(kIsXL){auto& h=hybridParams[(size_t)pad];v.hybrid.init(mode,h[1]->load(),h[2]->load(),h[3]->load(),h[4]->load(),h[5]->load(),semis,sr,0x91f403u^(unsigned)(pad+1)*2654435761u);}
    v.s = s; v.start = start; v.end = end; v.pad = pad; v.lane = lane;
    if constexpr(kIsXL){v.route=directRoute[(size_t)pad];if(v.route>0)directHit[(size_t)pad]=true;}
    v.inc = std::exp2 (semis / 12.0) * s->sampleRate / sr * (reverse ? -1.0 : 1.0);
    v.pos = reverse ? (double) end - 1.001 : (double) start;
    if(modernQuality.load()&&std::abs(v.inc)>1.05)v.pitchBand=PitchTable::band(v.inc);
    v.gain = gain * juce::Decibels::decibelsToGain (prm.vol->load(), -30.0f);
    {
        const float pan = prm.pan->load();
        v.gl = std::cos ((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f) * 1.4142f;
        v.gr = std::sin ((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f) * 1.4142f;
    }
    v.delay = offset;
    v.amp = 1.0f; v.fade = 1.0f; v.releasing = false;
    v.decayCoef = decay >= 0.999f ? 1.0f
                                  : std::exp (-1.0f / (float) ((0.015 * std::pow (250.0, (double) decay)) * sr * decayMul));
    if (decay >= 0.999f && decayMul < 0.999f)   // FRIKTION: även ett ljud utan decay kan bli kortare (spökslag)
        v.decayCoef = std::exp (-1.0f / (float) (0.35 * decayMul * sr));
    if (flags & 2) v.decayCoef = std::exp (-1.0f / (float) (0.025 * sr)); // glitch: avhugget slag
    // FRIKTION: spökslag blir mörkare (en enkel lågpass runt 2 kHz)
    v.dark = juce::jlimit (0.0f, 1.0f, dark);
    v.lpC = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * 2000.0f / (float) sr);
    v.lpL = v.lpR = 0.0f;
    v.samplesLeft = (int64_t) (sr * 40.0);
    // börjar slicen mitt i ljudet (eller baklänges) tonas den in på 1 ms mot klick
    v.att = (start > 0 || reverse) ? 0.0f : 1.0f;
    v.attStep = 1.0f / (float) juce::jmax (1.0, 0.001 * sr);
    // och tonas ut de sista 3 ms före gränsen (viktigt baklänges: där slutar ljudet i själva slaget)
    v.edge = juce::jmax (1.0, juce::jmin (0.003 * s->sampleRate, (double) (end - start) * 0.25));
    *target = v;
    padHits[(size_t) pad].fetch_add (1);
}

void BetongProcessor::renderVoices (int numSamples)
{
    for (auto& v : voices)
    {
        if (v.s == nullptr) continue;
        const int route=directRoute[(size_t)v.pad];
        auto& out=route>0 ? directBufs[(size_t)v.pad] : laneBufs[(size_t)v.lane];
        float* oL = out.getWritePointer (0);
        float* oR = out.getWritePointer (1);
        const float* inL = v.s->data.getReadPointer (0);
        const float* inR = v.s->data.getNumChannels() > 1 ? v.s->data.getReadPointer (1) : inL;
        const int lo = v.start, hi = v.end - 1;

        if (v.delay >= numSamples) { v.delay -= numSamples; continue; } // svaj: slaget kommer i ett senare block
        for (int i = v.delay; i < numSamples; ++i)
        {
            const int idx = (int) std::floor (v.pos);
            const bool sampleValid=idx>=lo&&idx<=hi;
            const bool synthActive=kIsXL&&!v.hybrid.done()&&v.hybrid.blend>0;
            if ((!sampleValid&&!synthActive) || v.samplesLeft-- <= 0) { v.s = nullptr; break; }
            float l=0,r=0;
            if(sampleValid){
            const float fr = (float) (v.pos - idx);
            const int i0 = juce::jmax (lo, idx - 1), i2 = juce::jmin (hi, idx + 1), i3 = juce::jmin (hi, idx + 2);
            // 4-punkts Hermite: skarpt även när ljudet pitchas
            auto herm = [fr] (float y0, float y1, float y2, float y3)
            {
                const float c1 = 0.5f * (y2 - y0);
                const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
                const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
                return ((c3 * fr + c2) * fr + c1) * fr + y1;
            };
            l = herm (inL[i0], inL[idx], inL[i2], inL[i3]);
            r = herm (inR[i0], inR[idx], inR[i2], inR[i3]);
            if(v.pitchBand>=0){l=pitchTable.sample(inL,lo,hi,idx,fr,v.pitchBand);r=pitchTable.sample(inR,lo,hi,idx,fr,v.pitchBand);}
            }
            if(synthActive){
                const float y=v.hybrid.next();
                const float a=1.f-v.hybrid.blend;
                // Generated tail continues after source sample ends; taper sample edge independently.
                const float edge=sampleValid?(float)juce::jlimit(0.0,1.0,(v.inc>=0?hi-v.pos:v.pos-lo)/v.edge):0.f;
                l=l*a*edge+y*v.hybrid.blend;r=r*a*edge+y*v.hybrid.blend;
            }else if constexpr(kIsXL){if(v.hybrid.kind){l*=1-v.hybrid.blend;r*=1-v.hybrid.blend;}}
            if (v.dark > 0.0f)
            {
                v.lpL += (l - v.lpL) * v.lpC; v.lpR += (r - v.lpR) * v.lpC;
                l += (v.lpL - l) * v.dark; r += (v.lpR - r) * v.dark;
            }

            // mjuk start och mjukt slut mot klick
            float edgeG = v.att;
            if (v.att < 1.0f) v.att = juce::jmin (1.0f, v.att + v.attStep);
            {
                const double rem = v.inc >= 0.0 ? (double) hi - v.pos : v.pos - (double) lo;
                if (!synthActive && rem < v.edge) edgeG *= (float) juce::jmax (0.0, rem / v.edge);
            }
            const float g = v.gain * v.amp * v.fade * edgeG;
            oL[i] += l * g * v.gl;
            oR[i] += r * g * v.gr;

            v.pos += v.inc;
            v.amp *= v.decayCoef;
            if (v.releasing) { v.fade -= v.fadeStep; if (v.fade <= 0.0f) { v.s = nullptr; break; } }
            if (v.amp < 0.0001f) { v.s = nullptr; break; }
        }
        v.delay = 0;
    }
}

//==============================================================================
float BetongProcessor::hash01 (juce::int64 n, int lane, juce::uint32 salt) const
{
    juce::uint32 x = (juce::uint32) n * 2654435761u ^ (juce::uint32) (lane + 1) * 40503u ^ salt * 0x9E3779B9u ^ glitchSeed;
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return (float) (x & 0xFFFFFF) / 16777216.0f;
}

// Räknar fram vad spår li spelar på sitt steg n: rotation som rör sig, andning, densitet,
// euklid-lager och "fyll luckorna". Mönstret självt ändras aldrig.
Step BetongProcessor::effectiveStep (const SeqState& q, int li, juce::int64 n, int depth) const
{
    const auto& base = q.pattern.lanes[(size_t) li];
    const int spb = kRates[juce::jlimit (0, kNumRates - 1, base.rate)].stepsPerBeat;
    const int len = juce::jlimit (1, kMaxSteps, base.length);
    const double bar = (double) n / spb / 4.0;
    const auto barI = (juce::int64) std::floor (bar);
    // motorn och Game of Life ändrar bara stegen, aldrig längd eller takt
    const auto& lane = (q.motorOn || base.life > 0 || q.morphAmt > 0.001f) ? liveLane (q, li, barI) : base;
    const int rot = lane.rotEvery > 0 ? (int) ((barI / lane.rotEvery) % len) : 0;
    const int i = (int) ((((n - rot) % len) + len) % len);
    Step st = lane.steps[(size_t) i];

    const float dens = juce::jlimit (-1.0f, 1.0f, pDens->load() + pHammer->load() * 0.6f);
    const float breath = lane.breathe > 0
        ? (float) lane.breathe * (float) std::sin (juce::MathConstants<double>::twoPi * bar / juce::jmax (1, lane.breatheBars))
        : 0.0f;

    if (lane.euclid)
    {
        float h = (float) lane.hits + breath;
        if (dens < 0.0f) h *= 1.0f + dens;
        else h += dens * ((float) len - h);
        const int hits = juce::jlimit (0, len, juce::roundToInt (h));
        st.on = euclidOn (i - lane.rotate, hits, len);
    }
    else
    {
        const float d = dens + breath / (float) len;
        if (d < 0.0f && st.on && ! st.accent && li > 0 && hash01 (n, li, 77) < -d) st.on = false;
        if (d > 0.0f && ! st.on && li > 0 && hash01 (n, li, 78) < d * 0.5f)
        {
            st.on = true; st.ghost = true; st.accent = false; st.prob = 100; st.ratchet = 1;
        }
    }

    // lagren räknas på det globala steget, så att de glider mot spårets egen längd
    if (lane.accHits > 0)
    {
        const bool a = euclidOn ((int) (n % juce::jmax (1, lane.accLen)), lane.accHits, lane.accLen);
        st.accent = a;
        if (a) st.ghost = false;
    }
    if (lane.ratHits > 0 && euclidOn ((int) (n % juce::jmax (1, lane.ratLen)), lane.ratHits, lane.ratLen))
        st.ratchet = (uint8_t) juce::jmax ((int) st.ratchet, lane.ratCount);
    if (lane.toneHits > 0 && euclidOn ((int) (n % juce::jmax (1, lane.toneLen)), lane.toneHits, lane.toneLen))
        st.semi = (int8_t) juce::jlimit (-24, 24, st.semi + lane.toneSemi);

    // fyll luckorna: spela bara där målspåret är tyst
    if (depth == 0 && lane.fillOf >= 0 && lane.fillOf != li)
    {
        bool own = lane.euclid && lane.hits > 0;
        for (int k = 0; k < len && ! own; ++k) own = lane.steps[(size_t) k].on;
        if (! own) { st.on = true; st.prob = 100; }
        if (st.on)
        {
            const auto& tl = q.pattern.lanes[(size_t) lane.fillOf];
            const int tspb = kRates[juce::jlimit (0, kNumRates - 1, tl.rate)].stepsPerBeat;
            const double pos = (double) n / spb * tspb;
            const double rp = std::round (pos);
            if (std::abs (pos - rp) < 1.0e-6 && effectiveStep (q, lane.fillOf, (juce::int64) rp, 1).on)
                st.on = false;
        }
    }

    // trig-villkor: 1:4, 3:4, FILL, PRE ...
    if (st.on && st.cond != CondAlways)
    {
        const bool fillNow = fillHeld.load() || pFill->load() > 0.5f;
        auto holds = [&] (int c, juce::int64 stepN) { return condTrue (c, motor::floorDiv (stepN, len), fillNow); };
        if (st.cond == CondPre || st.cond == CondNotPre)
        {
            // PRE: slog förra villkoret på spåret in? (det närmaste steget bakåt som har ett eget villkor)
            bool res = true;
            for (int k = 1; k <= len; ++k)
            {
                const auto& ps = lane.steps[(size_t) ((((i - k) % len) + len) % len)];
                if (ps.on && ps.cond != CondAlways && ps.cond < CondPre) { res = holds (ps.cond, n - k); break; }
            }
            st.on = st.cond == CondPre ? res : ! res;
        }
        else st.on = holds (st.cond, n);
    }

    // fråga och svar: spåret har ordet varannat block
    if (st.on && callRespSilent (lane, barI)) st.on = false;
    return st;
}

// Vilket spår som rullar virveln i uppbyggnaden: första clap/snare-spåret, annars första perc.
int BetongProcessor::rollLaneOf (const SeqState& q) const
{
    int perc = -1;
    for (int li = 1; li < kLanes; ++li)
    {
        const auto r = motor::roleOf (q.pattern.lanes[(size_t) li].pad);
        if (r == motor::Clap) return li;
        if (perc < 0 && r == motor::Perc) perc = li;
    }
    return perc;
}

//==============================================================================
// MOTOR

// Motorns händelser på ett steg: false om spåret vilar, annars rullning och dub-kast.
bool BetongProcessor::motorStep (const SeqState& q, int li, juce::int64 n, int spb, Step& st, bool& throwHit) const
{
    const double beatPos = (double) n / spb;
    const auto barI = (juce::int64) std::floor (beatPos / 4.0);
    // DRAMA: tystnad före droppet, virvelrulle i uppbyggnaden, smäll på ettan
    const auto dr = motor::dramaAt (q.ms, beatPos / 4.0 + 1.0e-4);
    if (dr.silence) return false;
    const auto& laneRef = q.pattern.lanes[(size_t) li];
    if (dr.rollRate > 0 && ! laneRef.mute && li == rollLaneOf (q))
    {
        const int stepsPerHit = juce::jmax (1, (spb * 16) / dr.rollRate / 4);   // spb steg per slag, 4 slag per takt
        const bool hit = n % stepsPerHit == 0;
        if (hit || dr.rollRate == 32)
        {
            st.on = true; st.prob = 100;
            st.ghost = dr.rollAmt < 0.35f; st.accent = dr.rollAmt > 0.8f;
            if (dr.rollRate == 32) st.ratchet = (uint8_t) juce::jmax ((int) st.ratchet, 2);
            throwHit = false;
            return true;
        }
    }
    if (((motorMask (q, barI) >> li) & 1) == 0) return false;
    if (dr.slam && li == 0) { st.accent = true; st.ghost = false; }
    int roll = -1, thrown = -1;
    motorEvents (q, barI, roll, thrown);
    const double inBar = beatPos - (double) barI * 4.0;
    if (roll == li && inBar >= 3.0)
    {
        // rullning på sista taktslaget: tätare och starkare mot gränsen
        const int k = juce::jlimit (0, 3, (int) ((inBar - 3.0) * 4.0));
        st.on = true; st.prob = 100; st.ghost = k == 0; st.accent = k == 3;
        st.ratchet = (uint8_t) juce::jmax ((int) st.ratchet, 1 + k);
    }
    throwHit = thrown == li && inBar >= 3.5;
    return true;
}

motor::Settings BetongProcessor::motorSettings() const
{
    motor::Settings st;
    st.on = pMOn->load() > 0.5f;
    st.form = juce::jlimit (0, motor::kNumForms - 1, (int) pMForm->load());
    st.seed = (juce::uint32) juce::jmax (1, (int) std::lround (pMSeed->load()));
    st.move = pMMove->load(); st.depth = pMDepth->load(); st.chaos = pMChaos->load();
    st.filt = pMFilt->load(); st.dub = pMDub->load(); st.pump = pMPump->load(); st.feel = pMFeel->load();
    st.plan = juce::jlimit (0, motor::kNumPlans - 1, (int) pMPlan->load());
    st.vari = pMVari->load();
    st.dropp = juce::jlimit (0, motor::kNumDropp - 1, (int) apvts.getRawParameterValue ("mDropp")->load());
    st.brk = juce::jlimit (0, motor::kNumBreak - 1, (int) apvts.getRawParameterValue ("mBreak")->load());
    return st;
}

void BetongProcessor::newMotorSeed()
{
    setParam ("mSeed", (float) (1 + juce::Random::getSystemRandom().nextInt (9999)));
}

const Lane& BetongProcessor::liveLane (const SeqState& q, int li, juce::int64 bar) const
{
    auto& cached = q.evoLanes[(size_t) li];
    if (q.evoBars[(size_t) li] != bar)
    {
        cached = q.pattern.lanes[(size_t) li];
        makeLive (cached, li, q.ms, q.motorOn, bar, &q.scenes[(size_t) q.morphScene].lanes[(size_t) li], q.morphAmt);
        q.evoBars[(size_t) li] = bar;
    }
    return cached;
}

int BetongProcessor::motorMask (const SeqState& q, juce::int64 bar) const
{
    if (bar != q.maskBar)
    {
        q.maskBar = bar;
        q.maskCache = 0;
        for (int li = 0; li < kLanes; ++li)
        {
            const auto& l = q.pattern.lanes[(size_t) li];
            if (l.lock || motor::laneActive (q.ms, li, l.pad, (double) bar + 0.01)) q.maskCache |= 1 << li;
        }
    }
    return q.maskCache;
}

void BetongProcessor::motorEvents (const SeqState& q, juce::int64 bar, int& roll, int& thrown) const
{
    if (bar != q.eventBar)
    {
        q.eventBar = bar;
        const int mask = motorMask (q, bar);
        auto info = [&] (int li, int& pad, bool& ok)
        {
            const auto& l = q.pattern.lanes[(size_t) li];
            pad = l.pad;
            ok = ((mask >> li) & 1) != 0 && ! l.mute && ! l.lock;
        };
        q.rollCache = motor::rollLane (q.ms, (double) bar + 0.01, info);
        q.throwCache = motor::throwLane (q.ms, (double) bar + 0.01, info);
    }
    roll = q.rollCache; thrown = q.throwCache;
}

void BetongProcessor::runSequencer (int numSamples, double ppqStart, double bpm)
{
    const double samplesPerBeat = sr * 60.0 / bpm;
    const double ppqEnd = hostLoopActive ? juce::jmin(hostLoopEnd,ppqStart + numSamples / samplesPerBeat) : ppqStart + numSamples / samplesPerBeat;
    const float swing = pSwing->load();
    const bool fill = fillHeld.load() || pFill->load() > 0.5f;
    const float svaj = pSvaj->load();
    float glitch = juce::jmin (1.0f, pGlitch->load() + pHammer->load() * 0.25f);
    if (motorOn) glitch = juce::jmin (1.0f, glitch + motor::glitchBoost (ms, motor::energyAt (ms, ppqStart / 4.0)));
    const double ppqPerMs = bpm / 60000.0;
    const auto fk = readFric();
    // hur långt bakåt i tiden ett slag kan ha dragits in i det här blocket
    const double maxShiftPpq = (fk.any ? fk.maxMs * ppqPerMs + 0.125 + 0.35 : 0.0) + 0.20;

    bool anySolo = false;
    for (auto& l : audioPattern.lanes) anySolo |= l.solo;

    for (int li = 0; li < kLanes; ++li)
    {
        const auto& lane = audioPattern.lanes[(size_t) li];
        const int spb = kRates[juce::jlimit (0, kNumRates - 1, lane.rate)].stepsPerBeat;
        const int len = juce::jlimit (1, kMaxSteps, lane.length);
        {
            const auto cur = (juce::int64) std::floor (ppqStart * spb);
            const int rot = lane.rotEvery > 0 ? (int) (((juce::int64) std::floor ((double) cur / spb / 4.0) / lane.rotEvery) % len) : 0;
            laneStep[(size_t) li].store ((int) ((((cur - rot) % len) + len) % len));
        }

        if (lane.mute || (anySolo && ! lane.solo)) continue;
        const bool swingable = (spb % 2) == 0;
        const float laneSw = lp[(size_t) li].swing->load();
        float sw = laneSw >= 0.0f ? laneSw : swing;
        const bool laneMotor = motorOn && ! lane.lock;
        const bool grid = pGrid->load() > 0.5f;
        const auto role = (li == 0 && lane.pad <= 1) ? motor::Kick : motor::roleOf (lane.pad);
        if (laneMotor && ! grid) sw = juce::jlimit (0.0f, 0.75f, sw + motor::swingDrift (ms, ppqStart / 4.0));
        if constexpr(kIsXL){if(lane.timingProfile==1)sw=0;else if(lane.timingProfile==4)sw=juce::jmax(sw,.23f);}
        // Fill: clap, snare och toms (pad 5-8) rullar 1/16 med stigande styrka, övriga spår dubblar sina slag.
        const bool fillRoll = fill && li > 0 && lane.pad >= 4 && lane.pad <= 7;
        const bool fillDouble = fill && li > 0 && ! fillRoll;

        // The loop endpoints are musical phase boundaries, not engine restarts. Include shifted hits
        // from neighbouring copies, but never schedule nominal events outside the active loop.
        for (int copy=hostLoopActive?-1:0; copy<=(hostLoopActive?1:0); ++copy) {
        const double shift=hostLoopActive?copy*(hostLoopEnd-hostLoopStart):0.0;
        const auto first = (juce::int64) std::floor ((ppqStart - shift - maxShiftPpq) * spb) - 1;
        const auto last = (juce::int64) std::floor ((ppqEnd - shift) * spb) + 1;
        for (auto n = juce::jmax ((juce::int64) 0, first); n <= last; ++n)
        {
            if (hostLoopActive && ((double)n/spb < hostLoopStart-1e-8 || (double)n/spb >= hostLoopEnd-1e-8)) continue;
            Step st = effectiveStep (seq, li, n, 0);
            bool throwHit = false;
            if (laneMotor && ! motorStep (seq, li, n, spb, st, throwHit)) continue;   // motorn har tystat spåret just nu
            if (fillRoll)
            {
                const double inBar = std::fmod ((double) n / spb, 4.0) / 4.0; // 0..1 genom takten
                st.on = true; st.prob = 100; st.ghost = false; st.accent = inBar > 0.7;
                st.ratchet = (uint8_t) (inBar > 0.75 ? 2 : 1);
            }
            else if (fillDouble && st.on)
                st.ratchet = (uint8_t) juce::jmax (2, (int) st.ratchet);
            if (! st.on) continue;

            // deterministisk slump per steg, så att ratchets över blockgränser fattar samma beslut
            auto h01 = [&] (juce::uint32 salt) { return hash01 (n, li, salt); };
            int flags = 0;
            float semiF = (float) st.semi;
            int ratOverride = 0;
            if (glitch > 0.001f && ! fillRoll && h01 (1) < glitch * 0.25f * (li == 0 ? 0.2f : 1.0f))
            {
                static const float jumps[] = { -12.0f, -7.0f, -5.0f, 5.0f, 7.0f, 12.0f };
                switch ((int) (h01 (2) * 5.0f))
                {
                    case 0: ratOverride = 2 + (int) (h01 (3) * 3.0f); break;   // skur
                    case 1: flags |= 1; break;                                // baklänges
                    case 2: semiF += jumps[(int) (h01 (4) * 6.0f) % 6]; break; // tonhopp
                    case 3: flags |= 2; break;                                // avhugget
                    default: if (li > 0) continue; break;                     // tappat slag
                }
            }
            double t0 = (double) n / spb + shift;
            if (swingable && (n & 1)) t0 += sw * 0.5 / spb;
            float velMul = 1.0f;
            if (laneMotor)
            {
                if (! grid) t0 += motor::microMs (ms, li, role, n) * ppqPerMs;   // mikrotiming
                velMul = motor::velocityWave (ms, li, role, n);     // velocity-våg
            }
            // FRIKTION: släp, tröghet, humanize, interlock (duck eller spökrull), mikro-ratchet och velocity till decay
            FricHit fh;
            if (fk.any && ! fillRoll) fh = friktionHit (seq, li, n, spb, role, st, fk);
            if (! grid) t0 += fh.shiftMs * ppqPerMs;
            if constexpr(kIsXL){
                // Positive offsets bounded to 18ms, included in scheduler's 0.20 PPQ guard,
                // all copies deterministic and host-loop-safe. Kick remains anchored.
                if(!grid){
                    double extra=0;
                    if(lane.timingProfile==2)extra=8.0+5.0*h01(112);
                    else if(lane.timingProfile==3)extra=(n%3==1?13.0:2.5);
                    if(st.grooveLock>=0)extra=18.0*st.grooveLock/100.0;
                    if(li!=0)t0+=extra*ppqPerMs;
                }
                // GRID controls timing only; per-hit timbral locks still apply.
                if(st.decayLock>=0)fh.decay=.20f+.8f*st.decayLock/100.f;
                if(st.toneLock>=0)fh.dark=1.f-st.toneLock/100.f;
            }
            const int rat = ratOverride > 0 ? ratOverride : juce::jlimit (1, 4, (int) st.ratchet);
            for (int k = 0; k < rat; ++k)
            {
                // täta ratchets släpar också mer och mer
                const double tk = t0 + (double) k / (spb * rat) + (k > 0 && ! grid ? fk.troghet * 4.0 * k * ppqPerMs : 0.0);
                if (tk < ppqStart-1e-9 || tk >= ppqEnd-1e-9) continue;
                if (st.prob < 100 && audioRng.nextInt (100) >= st.prob) continue;
                int offset = juce::jlimit (0, numSamples - 1, (int) ((tk - ppqStart) * samplesPerBeat));
                float gain = stepGain (st) * (k == 0 ? 1.0f : 0.85f) * velMul * fh.gain;
                if (fillRoll) gain *= 0.45f + 0.55f * (float) (std::fmod (tk, 4.0) / 4.0);
                float semiHit = semiF;
                if (svaj > 0.001f && ! grid)
                {
                    // svaj: slaget släpar upp till 16 ms, styrkan varierar och tonen glider några cent
                    const juce::uint32 kk = (juce::uint32) k;
                    offset += (int) (h01 (10 + kk) * svaj * 0.016 * sr * (li == 0 ? 0.4 : 1.0));
                    gain *= 1.0f - svaj * 0.35f * h01 (20 + kk);
                    semiHit += (h01 (30) - 0.5f) * svaj * 0.3f;
                }
                startVoice (lane.pad, li, gain, offset, true, semiHit, flags, fh.decay, fh.dark);
                if (k == 0)
                {
                    uiDragMs[(size_t) li].store ((float) fh.shiftMs);
                    uiLaneHits[(size_t) li].fetch_add (1);
                    if (fh.ghost) uiGhost[(size_t) li].fetch_add (1);
                    if (fh.ducked) uiDuck[(size_t) li].fetch_add (1);
                }
                laneTriggered[(size_t) li] = true;
                if (throwHit) throwEnv[(size_t) li] = 1.0f;
                if (li == 0 && role == motor::Kick && k == 0) kickHitAt = kickHitAt < 0 ? offset : juce::jmin (kickHitAt, offset);
                laneTrigAmount[(size_t) li] = juce::jmax (laneTrigAmount[(size_t) li], st.accent ? 1.0f : st.ghost ? 0.35f : 0.7f);
            }
            // MIKRO-RATCHET: slaget studsar 2-3 gånger, snabbare och svagare, som en repig nål eller en sen kvintol
            if (fh.stutter > 0 && ! (st.prob < 100 && h01 (77) * 100.0f >= (float) st.prob))
            {
                double tb = t0;
                for (int b = 1; b <= fh.stutter; ++b)
                {
                    tb += 0.1 * (1.0 - 0.18 * (b - 1));   // 1/32-kvintoler som tätnar
                    if (tb < ppqStart-1e-9 || tb >= ppqEnd-1e-9) continue;
                    const int off = juce::jlimit (0, numSamples - 1, (int) ((tb - ppqStart) * samplesPerBeat));
                    startVoice (lane.pad, li, stepGain (st) * velMul * fh.gain * std::pow (0.55f, (float) b), off, true,
                                semiF, flags, 0.45f, juce::jmin (1.0f, 0.3f + 0.25f * (float) b));
                    if (b == 1) uiStut[(size_t) li].fetch_add (1);
                }
            }
        }
        }
    }
}

BetongProcessor::FricKnobs BetongProcessor::readFric() const
{
    FricKnobs f;
    f.pocket = pPocket->load();
    f.troghet = pTroghet->load();
    f.humanMs = pHuman->load();
    f.interlock = pInterlock->load();
    f.mratchet = pMRatchet->load();
    f.vdecay = pVDecay->load();
    for (int l = 0; l < kLanes; ++l) f.laneDrag[(size_t) l] = pLaneDrag[(size_t) l]->load();
    f.maxMs = f.pocket * 2.0f * 1.25f + 40.0f * f.troghet + f.humanMs;
    f.any = f.pocket > 0.01f || f.troghet > 0.001f || f.humanMs > 0.01f || f.interlock > 0.001f || f.mratchet > 0.001f || f.vdecay > 0.001f;
    return f;
}

// Spårets prioritet i INTERLOCK: lägre = starkare. Kicken och tonerna är inte med (kicken har pumpen).
static int interlockRank (motor::Role r)
{
    switch (r)
    {
        case motor::Clap: return 1;
        case motor::Perc: return 2;
        case motor::Hat: case motor::OpenHat: return 3;
        default: return -1;
    }
}

BetongProcessor::FricHit BetongProcessor::friktionHit (const SeqState& q, int li, juce::int64 n, int spb, motor::Role role,
                                                      const Step& st, const FricKnobs& fk) const
{
    FricHit h;
    if (role == motor::Kick) return h;   // ankaret: alltid på rutnätet
    auto h01 = [&] (juce::uint32 salt) { return hash01 (n, li, 9000u + salt); };
    const auto& lane = q.pattern.lanes[(size_t) li];

    // POCKET: grundsläpet, olika mycket per roll, gånger spårets egen faktor
    float roleF = 1.0f;
    switch (role)
    {
        case motor::Hat: case motor::OpenHat: roleF = 1.0f; break;
        case motor::Clap: roleF = 0.8f; break;
        case motor::Perc: roleF = 1.2f; break;
        case motor::Bass: roleF = 0.3f; break;
        case motor::Stab: roleF = 0.6f; break;
        case motor::Lead: roleF = 0.5f; break;
        default: roleF = 1.0f; break;
    }
    double ms = fk.pocket * roleF * fk.laneDrag[(size_t) li];

    // TRÖGHET: slag i rad släpar mer och mer (+8, +18, +30 ms) och släpper vid nästa paus
    if (fk.troghet > 0.001f)
    {
        int run = 0;
        for (int b = 1; b <= 3; ++b)
        {
            if (n - b < 0 || ! effectiveStep (q, li, n - b, 0).on) break;
            ++run;
        }
        const bool next = effectiveStep (q, li, n + 1, 0).on;
        if (run > 0 || next)
        {
            static const float add[4] = { 8.0f, 18.0f, 30.0f, 30.0f };
            ms += fk.troghet * add[juce::jmin (run, 3)];
        }
    }
    // HUMANIZE: ± några ms, samma varje varv (följer slumpfröet), så det andas men inte brusar
    if (fk.humanMs > 0.01f) ms += (h01 (1) * 2.0f - 1.0f) * fk.humanMs;

    // INTERLOCK: krockar slaget med ett starkare mitt- eller diskantspår?
    const int myRank = interlockRank (role);
    if (fk.interlock > 0.001f && myRank > 0)
    {
        const double t = (double) n / spb;
        bool clash = false;
        for (int lj = 0; lj < kLanes && ! clash; ++lj)
        {
            if (lj == li) continue;
            const auto& other = q.pattern.lanes[(size_t) lj];
            if (other.mute) continue;
            const int r = interlockRank (motor::roleOf (other.pad));
            if (r < 1 || r > myRank || (r == myRank && lj > li)) continue;
            const int spbj = kRates[juce::jlimit (0, kNumRates - 1, other.rate)].stepsPerBeat;
            const double m = t * spbj;
            const auto mi = (juce::int64) std::llround (m);
            if (std::abs (m - (double) mi) > 1.0e-6) continue;
            clash = effectiveStep (q, lj, mi, 0).on;
        }
        if (clash)
        {
            if (fk.interlock > 0.5f && h01 (2) < (fk.interlock - 0.5f) * 2.0f)
            {   // SPÖKRULL: flytta 1/32 eller 1/64 bakåt, tystare, kortare, mörkare
                const double beats = h01 (3) < 0.55f ? 0.125 : 0.0625;
                ms += beats * 60000.0 / currentBpm.load();
                h.gain *= 0.6f; h.decay *= 0.55f; h.dark = 0.6f; h.ghost = true;
            }
            else
            {   // DUCK/CHOKE: det starkare spåret trycker ner det svagare, både volym och svans
                const float a = juce::jmin (1.0f, fk.interlock * 2.0f);
                h.gain *= 1.0f - 0.5f * a;
                h.decay *= 1.0f - 0.6f * a;
                h.ducked = true;
            }
        }
    }

    // VELOCITY TILL DECAY: spökslag kortare och mörkare, accenter öppnar svansen
    if (fk.vdecay > 0.001f)
    {
        if (st.accent) h.decay *= 1.0f + 0.7f * fk.vdecay;
        else if (st.ghost || h.ghost) { h.decay *= 1.0f - 0.45f * fk.vdecay; h.dark = juce::jmin (1.0f, h.dark + 0.45f * fk.vdecay); }
        // ju senare slaget landar, desto mörkare (det har "tappat energi" på vägen)
        h.dark = juce::jmin (1.0f, h.dark + fk.vdecay * (float) juce::jlimit (0.0, 1.0, ms / 60.0) * 0.35f);
    }

    // MIKRO-RATCHET: chans att slaget studsar (aldrig på taktslagen)
    if (fk.mratchet > 0.001f && (n % spb) != 0 && h01 (4) < fk.mratchet * 0.25f)
        h.stutter = h01 (5) < 0.6f ? 2 : 3;

    h.shiftMs = juce::jmax (-3.0, ms);
    juce::ignoreUnused (lane);
    return h;
}

//==============================================================================
void BetongProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    buffer.clear();
    if(!licenceUnlocked()){midi.clear();return;}
    if constexpr(kIsXL){for(int i=0;i<kDirectOutputs;++i)directEnabled[(size_t)i]=getBus(false,i+1)->isEnabled();for(int p=0;p<kPads;++p){int r=(int)padOutputParam[(size_t)p]->load();directRoute[(size_t)p]=(r>0&&r<=kDirectOutputs&&directEnabled[(size_t)(r-1)])?r:0;}}
    {
        const juce::SpinLock::ScopedTryLockType guard (padLock);
        if (guard.isLocked()) for (int p=0; p<kPads; ++p) {
            const auto& owner = padOwners[(size_t)p];
            audioPads[(size_t)p] = { owner.sample.get(), owner.start, owner.end };
            if constexpr(kIsXL)for(int l=0;l<3;++l){auto& a=extraLayers[(size_t)p][(size_t)l];audioLayers[(size_t)p][(size_t)l]={a.sample.get(),a.start,a.end};}
        }
    }

    {   // senaste mönstren från GUI:t
        const juce::SpinLock::ScopedTryLockType tl (patternLock);
        if (tl.isLocked()) audioScenes = scenes;
    }

    // tempo och position
    double bpm = pBpm->load();
    bool hostIsPlaying = false, hostPpqValid = false;
    hostLoopActive = false;
    double ppq = 0.0;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            hostIsPlaying = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) { ppq = *q; hostPpqValid = std::isfinite(ppq); if(!hostPpqValid)ppq=0.0; }
            if (pos->getIsLooping()) if (auto lp = pos->getLoopPoints()) {
                hostLoopStart = lp->ppqStart; hostLoopEnd = lp->ppqEnd;
                hostLoopActive = hostPpqValid && std::isfinite(hostLoopStart) && std::isfinite(hostLoopEnd)
                    && hostLoopEnd - hostLoopStart > 0.001 && ppq >= hostLoopStart - 0.001 && ppq <= hostLoopEnd + 0.001;
            }
        }
    }
    bpm = juce::jlimit (30.0, 300.0, bpm);
    hostPlaying.store (hostIsPlaying);
    currentBpm.store (bpm);
    const bool useInternal = ! hostIsPlaying && internalPlay.load();
    if (useInternal && ! wasInternal) internalPpq = 0.0;
    wasInternal = useInternal;
    if (useInternal) ppq = internalPpq;
    const bool sequencing = hostIsPlaying || useInternal;
    const bool seqOff = pSeqMode->load() > 0.5f;
    midiInMode.store (seqOff);
    midiNoteLen = juce::jmax (1, (int) (60.0 / bpm * sr / 8.0));   // en halv 16-del
    const double beatSec = 60.0 / bpm;
    hostLoopActive = hostLoopActive && hostIsPlaying && !useInternal;
    const double bps = 1.0 / (sr * beatSec);
    const auto phase = [&](double q) {
        if (!hostLoopActive) return q;
        const double len = hostLoopEnd - hostLoopStart;
        if (std::abs(q-hostLoopEnd) < bps*0.51 || std::abs(q-hostLoopStart)<bps*0.51) return hostLoopStart;
        if (q < hostLoopStart) return q;
        return hostLoopStart + std::fmod(q-hostLoopStart,len);
    };
    ppq = phase(ppq);
    midiOutBuf.clear();
    if (hostIsPlaying && hostPpqValid && expectedHostValid) {
        const double difference = std::abs(ppq - expectedHostPpq);
        const double distance = hostLoopActive ? juce::jmin(difference,std::abs(difference-(hostLoopEnd-hostLoopStart))) : difference;
        if (distance > juce::jmax(3.0*bps,0.00001)) {
            // Deliberate seek, not an ordinary DAW loop wrap. Preserve FX tails but release old hits and MIDI.
            flushMidi(midiOutBuf,total,true);
            for (auto& v : voices) if (v.s) {
                if (v.delay > 0) v.s = nullptr;
                else { v.releasing = true; v.fadeStep = 1.0f/(float)(0.004*sr); }
            }
        }
    }
    expectedHostValid = hostIsPlaying && hostPpqValid;
    expectedHostPpq = phase(ppq + total*bps);

    // scenbyte: på nästa takt (4 taktslag) när det spelar, direkt annars
    if (const int q = queuedScene.load(); q >= 0)
    {
        bool now = ! sequencing;
        if (sequencing)
        {
            const double endPpq = ppq + (double) total / (sr * beatSec);
            const double nextBar = std::ceil (ppq / 4.0 - 1.0e-9) * 4.0;
            now = nextBar < endPpq;
        }
        if (now) { scene.store (q); queuedScene.store (-1); ++stateVersion; }
    }
    audioPattern = audioScenes[(size_t) juce::jlimit (0, kScenes - 1, scene.load())];
    updateMuteGates();

    // morf mot en annan scen (gör inget om målet är scenen som spelar)
    morphScene = juce::jlimit (0, kScenes - 1, (int) pMorphTo->load());
    morphAmt = morphScene == scene.load() ? 0.0f : pMorph->load();

    // motorn: inställningarna läses en gång per block, cacharna börjar om
    ms = motorSettings();
    motorOn = ms.on && sequencing;
    motorRunning.store (motorOn);
    seq.resetCaches();
    if (! motorOn) { throwEnv.fill (0.0f); pumpEnv = 0.0f; pumpRising = false; }

    // ---- LIV: spårens filter, drive och dub-sändning vandrar inom ramar. Nytt läge varje takt,
    // samma läge på samma plats i en loop på 8 takter (som byts var 32:a takt). Glider under ett taktslag.
    {
        const float liv = pLiv->load();
        bool any = liv > 0.001f;
        for (int li = 0; li < kLanes && ! any; ++li) any = livOct[(size_t) li] != 0.0f || livSend[(size_t) li] != 0.0f || livDrive[(size_t) li] != 0.0f;
        if (any)
        {
            const auto bar = (juce::int64) std::floor (ppq / 4.0);
            if (sequencing && bar != livBar)
            {
                livBar = bar;
                const juce::int64 key = ((bar % 8) + 8) % 8 + 8 * (juce::int64) std::floor ((double) bar / 32.0);
                for (int li = 0; li < kLanes; ++li)
                {
                    livTgtOct[(size_t) li] = (hash01 (key, li, 0x11u) * 2.0f - 1.0f) * 1.3f;
                    livTgtSend[(size_t) li] = li == 0 ? 0.0f : hash01 (key, li, 0x22u) * 0.35f;   // kicken går aldrig ner i ekot
                    livTgtDrive[(size_t) li] = hash01 (key, li, 0x33u) * 0.25f;
                }
            }
            const float a = 1.0f - std::exp (-(float) total / (float) (beatSec * sr));
            for (int li = 0; li < kLanes; ++li)
            {
                const float on = sequencing ? liv : 0.0f;
                auto glide = [&] (float& v, float t) { v += a * (t * on - v); if (on <= 0.001f && std::abs (v) < 1.0e-4f) v = 0.0f; };
                glide (livOct[(size_t) li], livTgtOct[(size_t) li]);
                glide (livSend[(size_t) li], livTgtSend[(size_t) li]);
                glide (livDrive[(size_t) li], livTgtDrive[(size_t) li]);
            }
        }
    }

    int done = 0;
    while (done < total)
    {
        const double chunkPpq = phase(ppq + done*bps);
        int n = juce::jmin (maxBlock,total-done);
        if (hostLoopActive) n = juce::jmin(n,juce::jmax(1,juce::roundToInt((hostLoopEnd-chunkPpq)/bps)));
        for (auto& b : laneBufs) b.clear (0, n);
        laneTriggered.fill (false);
        laneTrigAmount.fill (0.0f);
        kickHitAt = -1;

        // pads från GUI:t
        {
            int s1, n1, s2, n2;
            padFifo.prepareToRead (padFifo.getNumReady(), s1, n1, s2, n2);
            // värdet bär pad (0-31) och ton: pad + (ton + 24) * 32
            auto play = [this] (int v) { const int p = v % 32, semi = v / 32 - 24; if (juce::isPositiveAndBelow (p, kPads)) startVoice (p, laneForPad (p), 0.9f, 0, false, semi); };
            for (int i = 0; i < n1; ++i) play (padFifoData[(size_t) (s1 + i)]);
            for (int i = 0; i < n2; ++i) play (padFifoData[(size_t) (s2 + i)]);
            padFifo.finishedRead (n1 + n2);
        }

        // MIDI: BETONG-kartan (C1 = pad 1) eller GM-trummor. I läget MIDI IN är det enda som spelar.
        const int map = (int) pMidiMap->load();
        for (const auto m : midi)
        {
            const auto msg = m.getMessage();
            if (m.samplePosition < done || m.samplePosition >= done + n || ! msg.isNoteOn()) continue;
            float semi = 0.0f;
            const int pad = padForMidi (msg.getNoteNumber(), msg.getChannel(), map, semi);
            if (! juce::isPositiveAndBelow (pad, kPads)) continue;
            const int li = laneForPad (pad);
            if(!laneAudible[(size_t)li]) continue;
            const int off = m.samplePosition - done;
            startVoice (pad, li, msg.getFloatVelocity(), off, seqOff, semi);
            if (juce::isPositiveAndBelow (li, kLanes))
            {
                // samma bokföring som sekvensern: spårets filter-envelope, pumpen och tape glue reagerar
                laneTriggered[(size_t) li] = true;
                laneTrigAmount[(size_t) li] = juce::jmax (laneTrigAmount[(size_t) li], 0.4f + 0.6f * msg.getFloatVelocity());
                if (li == 0) kickHitAt = kickHitAt < 0 ? off : juce::jmin (kickHitAt, off);
            }
        }

        if (sequencing && ! seqOff)
        {
            midiEmit = true; midiEmitBase = done;
            runSequencer (n, chunkPpq, bpm);
            midiEmit = false;
        }

        for(auto& direct:directBufs)direct.clear(0,n);
        renderVoices(n);

        // ---- UTBROTT: korta händelser i takt. Bestäms av fröet och var i loopen vi är
        // (loopar över 4 takter, nytt var 16:e takt), helst mellan slagen så kicken får stå.
        float ubW = 0.0f;
        {
            const float ub = pUtbrott->load();
            const double cPpq = chunkPpq;
            const auto k16 = (juce::int64) std::floor (cPpq * 4.0);
            if (k16 != ubK16)
            {
                ubK16 = k16;
                if (sequencing && ub > 0.001f && ubLeft <= 0)
                {
                    const juce::int64 bar = (juce::int64) std::floor ((double) k16 / 16.0);
                    const juce::int64 key = ((bar % 4) + 4) % 4 + 4 * (juce::int64) std::floor ((double) bar / 16.0);
                    const int pos = (int) (((k16 % 16) + 16) % 16);
                    const float pr = 0.025f + 0.16f * ub * ub;
                    if (hash01 (key * 16 + pos, 9, 0xB0u) < pr * (pos % 4 == 0 ? 0.5f : 1.0f))
                    {
                        ubType = juce::jmin (3, (int) (hash01 (key * 16 + pos, 10, 0xB1u) * 4.0f));
                        static const float len16[4] = { 4.0f, 8.0f, 2.0f, 8.0f };
                        ubLen = ubLeft = juce::jmax (64, (int) (len16[ubType] * beatSec * 0.25 * sr));
                        ubDepth = (0.5f + 0.5f * hash01 (key * 16 + pos, 11, 0xB2u)) * (0.4f + 0.6f * ub);
                        ubLane = 1 + juce::jmin (kLanes - 2, (int) (hash01 (key * 16 + pos, 12, 0xB3u) * (float) (kLanes - 1)));
                    }
                }
            }
            if (ubLeft > 0)
            {
                const float t = 1.0f - (float) ubLeft / (float) ubLen;
                ubW = std::sin (juce::MathConstants<float>::pi * juce::jlimit (0.0f, 1.0f, t));
                ubLeft -= n;
            }
            utbrottNu.store (ubLeft > 0 ? ubType : -1);
        }

        // motorn: var i låten vi är, och pumpen som duckas av kicken
        motor::Where mw;
        const double chunkBar = chunkPpq / 4.0;
        if (motorOn) mw = motor::locate (ms, chunkBar);
        const bool pumping = motorOn && ms.pump > 0.001f;
        if (pumping)
        {
            const float depthP = motor::pumpDepth (ms, mw.energy);
            const float rel = std::exp (-1.0f / (0.001f * motor::pumpReleaseMs (ms) * (float) sr));
            const float att = std::exp (-1.0f / (0.003f * (float) sr)); // 3 ms in, så det inte klickar
            for (int i = 0; i < n; ++i)
            {
                if (i == kickHitAt) pumpRising = true;
                if (pumpRising) { pumpEnv = 1.0f - (1.0f - pumpEnv) * att; if (pumpEnv > 0.98f) pumpRising = false; }
                else pumpEnv *= rel;
                pumpBuf[(size_t) i] = 1.0f - depthP * pumpEnv;
            }
        }

        // TAPE GLUE / PUMP: kickens energi trycker ner rumssvansarna från resten, så maskinen andas i baktakt
        const float glue = pGlue->load();
        const bool glueOn = glue > 0.001f && (int) glueBuf.size() >= n;
        if (glueOn)
        {
            const float rel = std::exp (-1.0f / (float) (beatSec * 0.28 * sr));
            const float att = std::exp (-1.0f / (0.002f * (float) sr));
            for (int i = 0; i < n; ++i)
            {
                if (i == kickHitAt) glueRising = true;
                if (glueRising) { gluePump = 1.0f - (1.0f - gluePump) * att; if (gluePump > 0.98f) glueRising = false; }
                else gluePump *= rel;
                glueBuf[(size_t) i] = 1.0f - glue * 0.45f * gluePump;
            }
            uiGlue.store (gluePump);
        }
        else { gluePump = 0.0f; glueRising = false; }

        // spårkedjor och sändningar
        sendA.clear (0, n); sendB.clear (0, n);
        auto* outL = buffer.getWritePointer (0, done);
        auto* outR = buffer.getWritePointer (1, done);
        for (int li = 0; li < kLanes; ++li)
        {
            auto& lb = laneBufs[(size_t) li];
            const auto& prm = lp[(size_t) li];
            if (laneTriggered[(size_t) li])
            {
                chains[(size_t) li].trigger (laneTrigAmount[(size_t) li]);
                if (li == 0) rumble.kickHit();
            }
            LaneChain::Params cp;
            cp.type = (int) prm.type->load();
            cp.cutoff = prm.cut->load();
            const float hammer = pHammer->load(), glow = pGlow->load();
            cp.resonance = juce::jmin (0.97f, prm.res->load() + glow * 0.35f);
            cp.drive = juce::jmin (1.0f, prm.drive->load() + hammer * 0.35f + glow * 0.25f);
            cp.envAmount = juce::jmin (1.0f, prm.env->load() + glow * 0.3f);
            cp.envDecayMs = prm.dec->load();
            cp.crush = prm.crush->load();
            const auto& laneData = audioPattern.lanes[(size_t) li];
            const bool laneMotor = motorOn && ! laneData.lock;
            if (laneMotor)
            {
                // andningsfilter, stängning inför skiften, resonanstoppar och drive som följer energin
                const auto m = motor::laneMod (ms, li, laneData.pad, chunkBar, mw);
                if (cp.type == LaneChain::Off)
                {
                    if (m.cutOct < -0.02f) { cp.type = LaneChain::LP12; cp.cutoff = 18000.0f * std::exp2 (m.cutOct); }
                }
                else if (cp.type == LaneChain::HP12) cp.cutoff = juce::jmin (16000.0f, cp.cutoff * std::exp2 (-m.cutOct * 0.6f));
                else cp.cutoff = juce::jmax (30.0f, cp.cutoff * std::exp2 (m.cutOct));
                cp.resonance = juce::jmin (0.95f, cp.resonance + m.res);
                cp.drive = juce::jmin (1.0f, cp.drive + m.drive);
            }
            if (livOct[(size_t) li] != 0.0f || livDrive[(size_t) li] != 0.0f)
            {
                const float o = livOct[(size_t) li];
                if (cp.type == LaneChain::Off) { if (o < -0.05f) { cp.type = LaneChain::LP12; cp.cutoff = 18000.0f * std::exp2 (o); } }
                else if (cp.type == LaneChain::HP12) cp.cutoff = juce::jlimit (20.0f, 16000.0f, cp.cutoff * std::exp2 (-o * 0.5f));
                else cp.cutoff = juce::jlimit (30.0f, 18000.0f, cp.cutoff * std::exp2 (o));
                cp.drive = juce::jmin (1.0f, cp.drive + livDrive[(size_t) li]);
            }
            chains[(size_t) li].process (lb, n, cp);
            applyMuteGain(lb,0,n,laneMuteGain[(size_t)li],laneAudible[(size_t)li]);

            const float vol = prm.vol->load();
            const float pan = prm.pan->load();
            const float gl = vol * std::cos ((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f) * 1.4142f;
            const float gr = vol * std::sin ((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f) * 1.4142f;
            // XL direct outputs are isolated from the master dry mix, but retain pad processing
            // and selected lane filter, drive, crush, volume, pan and modulation. Global FX sends
            // stay on master-routed sounds; direct outs are ready for a DAW's own sends.
            if constexpr(kIsXL)for(int p=0;p<kPads;++p)if(directRoute[(size_t)p]>0 && laneForPad(p)==li){
                auto& chain=directChains[(size_t)p];auto& db=directBufs[(size_t)p];if(directHit[(size_t)p])chain.trigger(laneTrigAmount[(size_t)li]);chain.process(db,n,cp);
                applyMuteGain(db,0,n,directMuteGain[(size_t)p],padAudible[(size_t)p]);
                auto bus=getBusBuffer(buffer,false,directRoute[(size_t)p]);bus.addFrom(0,done,db,0,0,n,gl*.5f);bus.addFrom(1,done,db,1,0,n,gr*.5f);directHit[(size_t)p]=false;
            }
            float sa = prm.sendA->load();
            const float sb = prm.sendB->load();
            if (laneMotor) sa = juce::jmax (sa, throwEnv[(size_t) li] * 0.9f * ms.dub);   // dub-kast
            sa = juce::jmin (1.0f, sa + livSend[(size_t) li]);
            if (ubType == 0 && ubW > 0.0f && li == ubLane) sa = juce::jmax (sa, 0.95f * ubW);   // UTBROTT: DUBKAST
            const bool ducked = pumping && li > 0 && laneData.pad > 1;
            const float* l = lb.getReadPointer (0);
            const float* r = lb.getReadPointer (1);
            auto* aL = sendA.getWritePointer (0); auto* aR = sendA.getWritePointer (1);
            auto* bM = sendB.getWritePointer (0);
            for (int i = 0; i < n; ++i)
            {
                const float pg = (ducked ? pumpBuf[(size_t) i] : 1.0f) * (glueOn && li > 0 && laneData.pad > 1 ? glueBuf[(size_t) i] : 1.0f);
                const float L = l[i] * gl * pg, R = r[i] * gr * pg;
                outL[i] += L; outR[i] += R;
                aL[i] += L * sa; aR[i] += R * sa;
                bM[i] += 0.5f * (L + R) * sb;
            }
        }
        if constexpr(kIsXL)for(int p=0;p<kPads;++p)if(directRoute[(size_t)p]>0&&laneForPad(p)==kLanes){auto bus=getBusBuffer(buffer,false,directRoute[(size_t)p]);auto& db=directBufs[(size_t)p];applyMuteGain(db,0,n,directMuteGain[(size_t)p],padAudible[(size_t)p]);bus.addFrom(0,done,db,0,0,n,.5f);bus.addFrom(1,done,db,1,0,n,.5f);directHit[(size_t)p]=false;}
        // direktbussen (pads som inte ligger på något spår)
        applyMuteGain(laneBufs[kLanes],0,n,laneMuteGain[kLanes],laneAudible[kLanes]);
        buffer.addFrom (0, done, laneBufs[kLanes], 0, 0, n);
        buffer.addFrom (1, done, laneBufs[kLanes], 1, 0, n);

        // dub-kasten klingar av under ungefär ett taktslag och höjer återkopplingen medan de lever
        float maxThrow = 0.0f;
        if (motorOn)
        {
            const float dec = std::exp (-(float) n / (float) (beatSec * sr * 0.9));
            for (auto& t : throwEnv) { maxThrow = juce::jmax (maxThrow, t); t *= dec; }
        }
        const float dFb = juce::jmin (0.93f, pDFb->load() + 0.15f * ms.dub * maxThrow + (ubType == 0 ? 0.25f * ubDepth * ubW : 0.0f));

        // dub-delay
        const int dIdx = juce::jlimit (0, 5, (int) pDTime->load());
        delay.process (sendA.getReadPointer (0), sendA.getReadPointer (1),
                       delayOut.getWritePointer (0), delayOut.getWritePointer (1), n,
                       (float) (kDelayBeats[dIdx] * beatSec), dFb, pDTone->load(), pDWob->load(),
                       pDFreeze->load() > 0.5f);
        // rumble
        rumble.process (sendB.getReadPointer (0), rumbleOut.getWritePointer (0), n,
                        pRSize->load(), pRDrive->load(), pRCut->load(), pRDuck->load(), beatSec,modernQuality.load());

        const float glowM = pGlow->load();
        float dRet = juce::jmin (1.0f, pDRet->load() + glowM * 0.25f);
        float rRet = pRRet->load() * 0.7f * (1.0f + glowM * 0.8f); // rumblen ska ligga under kicken
        if (ubType == 3 && ubW > 0.0f) { dRet = juce::jmin (1.0f, dRet + 0.35f * ubDepth * ubW); rRet *= 1.0f + 0.8f * ubDepth * ubW; }   // UTBROTT: RUMSVÄLL
        const auto* dL = delayOut.getReadPointer (0); const auto* dR = delayOut.getReadPointer (1);
        const auto* rm = rumbleOut.getReadPointer (0);

        // master: DJ-svep, grus, bas-mono, stutter, clipper
        const float sweepTarget = juce::jlimit (-1.0f, 1.0f, pSweep->load() + (motorOn ? motor::masterSweep (ms, mw) : 0.0f)
                                                         - (ubType == 1 ? 0.55f * ubDepth * ubW : 0.0f));   // UTBROTT: FILTERDYK
        float sweep = sweepSmoothed.load();
        const float mcrush = pMCrush->load();
        const float clip = juce::jmin (1.0f, pClip->load() + pHammer->load() * 0.25f);
        const float outGain = juce::Decibels::decibelsToGain (pOut->load());
        // clipper: drive in, men nästan oförändrad nivå för svaga signaler
        const float clipG = 1.0f + clip * clip * 1.6f; // max ca +8 dB in i mättningen: rakar toppar, plattar inte till
        const float clipNorm = 0.97f; // tak strax under 0 dBFS

        // -6 dB headroom på mixbussen innan mastern, så clippern får jobba med marginal
        for (int i = 0; i < n; ++i)
        {
            outL[i] = (outL[i] + dL[i] * dRet + rm[i] * rRet) * 0.5f;
            outR[i] = (outR[i] + dR[i] * dRet + rm[i] * rRet) * 0.5f;
        }

        // TAPE GLUE: varm, asymmetrisk bandmättnad över hela mixen, toppen rundas av runt 12 kHz
        if (glueOn)
        {
            const float drive = 1.0f + glue * 4.0f, bias = 0.15f * glue;
            const float norm = 1.0f / std::pow (drive, 0.6f), offs = std::tanh (bias);
            const float c = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * 12000.0f / (float) sr);
            const float mix = juce::jmin (1.0f, glue * 1.5f);
            float* ch[2] = { outL, outR };
            if(modernQuality.load()){for(int i=0;i<n;++i){const float l=outL[i],r=outR[i];float y[2]{};for(int k=0;k<2;++k){const float x=ch[k][i];const float driven=masterGlue[k].tanhShape(x,drive,bias)*norm;glueLp[k]+=(driven-glueLp[k])*c;y[k]=x+(glueLp[k]-x)*mix;}const float gain=glueMatch.apply(l,r,y[0],y[1],true);outL[i]=y[0]*gain;outR[i]=y[1]*gain;}}
            else for (int k = 0; k < 2; ++k)
                for (int i = 0; i < n; ++i)
                {
                    const float y = (std::tanh (ch[k][i] * drive + bias) - offs) * norm;
                    glueLp[k] += (y - glueLp[k]) * c;
                    ch[k][i] += (glueLp[k] - ch[k][i]) * mix;
                }
        }

        // svep: filterkoefficienter uppdateras var 32:a sampel
        for (int i = 0; i < n; ++i)
        {
            if ((i & 31) == 0)
            {
                sweep += (sweepTarget - sweep) * 0.08f;
                if (sweep < -0.02f)
                {
                    const float cut = 20000.0f * std::pow (100.0f / 20000.0f, -sweep);
                    masterSvf[0].setParams (cut, 0.25f, sr); masterSvf[1].setParams (cut, 0.25f, sr);
                }
                else if (sweep > 0.02f)
                {
                    const float cut = 20.0f * std::pow (250.0f, sweep);
                    masterSvf[0].setParams (cut, 0.25f, sr); masterSvf[1].setParams (cut, 0.25f, sr);
                }
            }
            if (sweep < -0.02f) { outL[i] = masterSvf[0].process (outL[i], Svf::LP); outR[i] = masterSvf[1].process (outR[i], Svf::LP); }
            else if (sweep > 0.02f) { outL[i] = masterSvf[0].process (outL[i], Svf::HP); outR[i] = masterSvf[1].process (outR[i], Svf::HP); }

            // bas-mono: ta bort sidosignalen under ca 120 Hz
            const float mid = 0.5f * (outL[i] + outR[i]);
            float side = 0.5f * (outL[i] - outR[i]);
            side -= sideLp.lp (side);
            outL[i] = mid + side; outR[i] = mid - side;

            if (mcrush > 0.001f)
            {
                const float q = std::exp2 (15.0f - mcrush * 11.0f);
                const float holdLen = 1.0f + mcrush * mcrush * (float) (sr / 5000.0);
                mHoldCount += 1.0f;
                if (mHoldCount >= holdLen) { mHoldCount -= holdLen; mHoldL = outL[i]; mHoldR = outR[i]; }
                outL[i] = std::round (mHoldL * q) / q;
                outR[i] = std::round (mHoldR * q) / q;
            }
        }
        sweepSmoothed.store (sweep);

        const int stIdx = juce::jlimit (0, 3, (int) pStutLen->load());
        const bool ubStut = ubType == 2 && ubLeft > 0;   // UTBROTT: STUTTERSKUR (en 32-del i loop)
        stutter.process (outL, outR, n, pStutter->load() > 0.5f || ubStut,
                         ubStut && pStutter->load() <= 0.5f ? (int) (0.125 * beatSec * sr) : (int) (kStutterBeats[stIdx] * beatSec * sr));

        for (int i = 0; i < n; ++i)
        {
            if (modernQuality.load(std::memory_order_relaxed)) {
                // No forced hard clipping in the dry path; driven gain is slope-matched.
                auto shape=[&](float x,int ch){if(clip<=.01f){masterClip[ch].track(x);return x;}return x+(masterClip[ch].tanhShape(x,clipG)/clipG-x)*clip;};
                outL[i]=shape(outL[i],0)*outGain;outR[i]=shape(outR[i],1)*outGain;
            } else {
                outL[i]=(clip>.01f?fastTanh(outL[i]*clipG)*clipNorm:juce::jlimit(-1.f,1.f,outL[i]))*outGain;
                outR[i]=(clip>.01f?fastTanh(outR[i]*clipG)*clipNorm:juce::jlimit(-1.f,1.f,outR[i]))*outGain;
            }
        }

        // Shared delay/rumble/stutter tails may ring after an individual track mute.
        // If no lane is audible, the full master including frozen returns must
        // reach exact silence (direct outputs have independent gates above).
        auto masterBus=getBusBuffer(buffer,false,0);
        applyMuteGain(masterBus,done,n,masterMuteGain,anyAudibleLane);

        // FÅNGA: det som spelas går hela tiden in på ett band (20 s)
        if (sequencing)
        {
            const int size = fangaRing.getNumSamples();
            auto* fl = fangaRing.getWritePointer (0); auto* fr = fangaRing.getWritePointer (1);
            for (int i = 0; i < n; ++i) { fl[fangaPos] = outL[i]; fr[fangaPos] = outR[i]; if (++fangaPos >= size) fangaPos = 0; }
            fangaWritten += n;
            fangaBeatSec = beatSec;
        }

        // NAV: sväng och kick till de andra maskinerna
        if (pNav->load() > 0.5f && navReady.load())
        {
            auto* st = nav.state();
            const double cPpq = chunkPpq;
            if (kickHitAt >= 0)
            {
                navLastKick = cPpq + kickHitAt / (sr * beatSec);
                navKickEnv = 1.0f;
                const int step = (int) (((juce::int64) std::floor (navLastKick * 4.0)) % 16 + 16) % 16;
                if (step == 0) st->kickSteps = 0;
                st->kickSteps |= (1u << step);
            }
            navKickEnv *= std::exp (-(float) n / (float) (0.25 * beatSec * sr));
            st->bpm = bpm; st->ppq = cPpq; st->playing = sequencing ? 1 : 0;
            const float navPocket = pGrid->load() > 0.5f ? 0.0f : pPocket->load();   // GRID: inget släp till KOLV heller
            st->swing = pSwing->load(); st->pocketMs = navPocket;
            for (int li = 0; li < mh::Nav::kLanes && li < kLanes; ++li) st->laneOffsetMs[li] = navPocket * pLaneDrag[(size_t) li]->load();   // pocket gånger spårets släp
            // LÅTLÄGE: var i låten motorn är, så att FRÄS, FUKT, VENTIL, GRUND och GLAPP kan följa med
            st->motorOn = motorOn ? 1 : 0;
            if (motorOn)
            {
                int fas = mh::FasTopp;
                switch (mw.section)
                {
                    case motor::SecIntro:  fas = mh::FasIntro; break;
                    case motor::SecBygg:   fas = mh::FasBygg; break;
                    case motor::SecBreak:  fas = mh::FasBreak; break;
                    case motor::SecLyft:   fas = mh::FasLyft; break;
                    case motor::SecUtrull: fas = mh::FasUtrull; break;
                    default:               fas = mh::FasTopp; break;
                }
                st->fas = fas;
                st->energy = mw.energy;
                st->fasPos = mw.pos;
                st->toNextBars = (float) juce::jmin (1.0e6, mw.toNext);
            }
            st->lastKickPpq = navLastKick; st->kickEnv = navKickEnv;
            st->heartbeatMs.store (juce::Time::currentTimeMillis());
            st->seq.fetch_add (1);
        }

        done += n;
    }

    // läget till GUI:t
    if (sequencing) motorBar.store (ppq / 4.0);   // spelpositionen i takter (används även av liv och fråga/svar)
    seqRunning.store (sequencing);
    if (motorOn)
    {
        const double bar = ppq / 4.0;
        const auto w = motor::locate (ms, bar);
        motorEnergy.store (w.energy);
        motorSection.store (w.section);
        motorLaneMask.store (motorMask (seq, (juce::int64) std::floor (bar)));
    }
    else motorLaneMask.store ((1<<kLanes)-1);

    // MIDI UT: bara sekvenserns slag går ut (inkommande MIDI ekas inte). Stannar transporten släpps alla toner.
    flushMidi (midiOutBuf, total, ! sequencing);
    midi.swapWith (midiOutBuf);
    for (size_t i=0;i<voices.size();++i) voiceUses[i].store(voices[i].s, std::memory_order_release);

    if (useInternal)
        internalPpq += (double) total / (sr * beatSec);
    fangaFill.store ((float) juce::jmin (1.0, (double) fangaWritten / (16.0 * fangaBeatSec * sr)));
    navLive.store (pNav->load() > 0.5f && navReady.load());
}

//==============================================================================
// FÅNGA: de senaste takterna blir ett eget kit. Ljudet sparas som WAV (så det följer med i projektet)
// i Musik/MASKINHALLEN/BETONG FÅNGAT, läggs på sista paden och hackas ut på padsen.
int BetongProcessor::fanga (int bars, int chopMode, float sensitivity)
{
    bars = juce::jlimit (1, 4, bars);
    const double beatSec = fangaBeatSec;
    const int want = (int) (bars * 4 * beatSec * sr);
    const int size = fangaRing.getNumSamples();
    if (want <= 0 || want >= size || fangaWritten < want) return 0;
    const int end = fangaPos;   // ögonblicksbild: det som skrivits fram till nu
    juce::AudioBuffer<float> clip (2, want);
    for (int c = 0; c < 2; ++c)
    {
        const auto* src = fangaRing.getReadPointer (c);
        auto* dst = clip.getWritePointer (c);
        for (int i = 0; i < want; ++i) dst[i] = src[(end - want + i + size) % size];
    }
    // mjuka kanter, så att loopen inte klickar
    const int fade = juce::jmin (want / 8, (int) (0.003 * sr));
    for (int c = 0; c < 2; ++c) { clip.applyGainRamp (c, 0, fade, 0.0f, 1.0f); clip.applyGainRamp (c, want - fade, fade, 1.0f, 0.0f); }

    auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("MASKINHALLEN").getChildFile (juce::String::fromUTF8 ("BETONG FÅNGAT"));
    dir.createDirectory();
    const auto name = juce::String::fromUTF8 ("Fångat ") + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S") + " " + juce::String (bars) + (bars == 1 ? " takt" : " takter");
    auto file = dir.getChildFile (name + ".wav");
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> os (file.createOutputStream().release());
        if (! os) return 0;
        auto* w = wav.createWriterFor (os.get(), sr, 2, 24, {}, 0);
        if (w == nullptr) return 0;
        os.release();
        std::unique_ptr<juce::AudioFormatWriter> writer (w);
        writer->writeFromAudioSampleBuffer (clip, 0, want);
    }
    const int last = kPads - 1;
    if (! loadFileToPad (last, file)) return 0;
    lastFanga = name;
    return chopToPads (last, chopMode, sensitivity);
}

//==============================================================================
// Mönster

Pattern BetongProcessor::getPattern() const
{
    const juce::SpinLock::ScopedLockType sl (patternLock);
    return scenes[(size_t) scene.load()];
}

void BetongProcessor::setPattern (const Pattern& p)
{
    const juce::SpinLock::ScopedLockType sl (patternLock);
    auto& dst = scenes[(size_t) scene.load()];
    dst = p;
    for (auto& l : dst.lanes) if (l.euclid) applyEuclid (l);
}

void BetongProcessor::queueScene (int s)
{
    s = juce::jlimit (0, kScenes - 1, s);
    if (s == scene.load()) { queuedScene.store (-1); return; }
    queuedScene.store (s);
}

Pattern BetongProcessor::getScenePattern (int s) const
{
    const juce::SpinLock::ScopedLockType sl (patternLock);
    return scenes[(size_t) juce::jlimit (0, kScenes - 1, s)];
}

// Avla: barnet får drag från båda föräldrarna. Varje spår ärver sin grund (pad, takt, längd)
// från en av dem, stegen korsas på ett slumpat ställe och en liten mutation läggs till.
void BetongProcessor::breedScenes (int partner, int target)
{
    partner = juce::jlimit (0, kScenes - 1, partner);
    target = juce::jlimit (0, kScenes - 1, target);
    pushUndo();
    juce::Random rng;
    const float crazy = getParam ("crazy");
    std::array<Pattern, kScenes> all;
    {
        const juce::SpinLock::ScopedLockType sl (patternLock);
        all = scenes;
    }
    const auto& a = all[(size_t) scene.load()];
    const auto& b = all[(size_t) partner];
    Pattern child;
    for (int li = 0; li < kLanes; ++li)
    {
        Lane pa = a.lanes[(size_t) li], pb = b.lanes[(size_t) li];
        if (pa.lock) { child.lanes[(size_t) li] = pa; continue; }
        if (pa.euclid) applyEuclid (pa);
        if (pb.euclid) applyEuclid (pb);
        const bool fromB = rng.nextBool();
        Lane c = fromB ? pb : pa;
        const Lane& other = fromB ? pa : pb;
        c.euclid = false;
        const int len = juce::jlimit (1, kMaxSteps, c.length);
        if (li == 0 && c.pad <= 1)
        {
            // kicken: fyra på golvet från grundföräldern, bara de svaga extraslagen korsas
            for (int i = 0; i < len; ++i)
                if (i % 4 != 0 && i < other.length && rng.nextBool()) c.steps[(size_t) i] = other.steps[(size_t) i];
        }
        else
        {
            const int cut = 1 + rng.nextInt (juce::jmax (1, len - 1));
            for (int i = cut; i < len; ++i)
                c.steps[(size_t) i] = i < other.length ? other.steps[(size_t) i] : Step {};
            // mutation: ett slag till eller ett mindre, oftare när galenskapen är uppe
            if (rng.nextFloat() < 0.3f + crazy * 0.5f)
            {
                auto& s = c.steps[(size_t) rng.nextInt (len)];
                if (s.on && ! s.accent) s.on = false;
                else if (! s.on) { s = Step {}; s.on = true; s.ghost = true; }
            }
        }
        c.mute = a.lanes[(size_t) li].mute;
        c.solo = false;
        child.lanes[(size_t) li] = c;
    }
    {
        const juce::SpinLock::ScopedLockType sl (patternLock);
        scenes[(size_t) target] = child;
    }
    currentPatternName = juce::String ("Avlat ") + juce::String::charToString ((juce::juce_wchar) ('A' + scene.load()))
                       + juce::String::charToString (0xd7) + juce::String::charToString ((juce::juce_wchar) ('A' + partner));
    queueScene (target);
    ++stateVersion;
}

//==============================================================================
// MIDI-export: det som faktiskt spelas (motor, liv, villkor, morf, swing och mikrotiming)
// räknas fram från takt 1 och skrivs som en MIDI-fil med ett spår per sequencerspår.
// Trumspår blir pad-noter (C1 = pad 1), tonala spår blir toner där F2 är grundtonen.

int BetongProcessor::midiExportBars (int choice) const
{
    if (choice > 0) return choice;
    const int f = motor::formBars (juce::jlimit (0, motor::kNumForms - 1, (int) pMForm->load()));
    return f > 0 ? f : 64;
}

juce::File BetongProcessor::exportMidi (int bars)
{
    bars = juce::jlimit (1, 512, bars);
    SeqState q;
    {
        const juce::SpinLock::ScopedLockType sl (patternLock);
        q.scenes = scenes;
        q.pattern = scenes[(size_t) scene.load()];
    }
    q.ms = motorSettings();
    q.motorOn = q.ms.on;
    q.morphScene = juce::jlimit (0, kScenes - 1, (int) pMorphTo->load());
    q.morphAmt = q.morphScene == scene.load() ? 0.0f : pMorph->load();
    q.resetCaches();

    const double bpm = currentBpm.load();
    const double ppqPerMs = bpm / 60000.0;
    constexpr int ticks = 960;
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (ticks);
    {
        juce::MidiMessageSequence head;
        head.addEvent (juce::MidiMessage::textMetaEvent (3, BETONG_PRODUCT_NAME), 0);
        head.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / bpm)), 0);
        head.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);
        mf.addTrack (head);
    }

    bool anySolo = false;
    for (auto& l : q.pattern.lanes) anySolo |= l.solo;
    const float swing = pSwing->load();

    for (int li = 0; li < kLanes; ++li)
    {
        const auto& lane = q.pattern.lanes[(size_t) li];
        if (lane.mute || (anySolo && ! lane.solo)) continue;
        bool tonal = lane.pad >= 12;
        for (const auto& st : lane.steps) tonal |= st.on && st.semi != 0;
        const int spb = kRates[juce::jlimit (0, kNumRates - 1, lane.rate)].stepsPerBeat;
        const bool swingable = (spb % 2) == 0;
        const float laneSw = lp[(size_t) li].swing->load();
        const bool laneMotor = q.motorOn && ! lane.lock;
        const auto role = (li == 0 && lane.pad <= 1) ? motor::Kick : motor::roleOf (lane.pad);

        juce::MidiMessageSequence tr;
        auto info = getPad (lane.pad);
        tr.addEvent (juce::MidiMessage::textMetaEvent (3, juce::String (li + 1) + " " + (info.sample ? info.displayName() : juce::String ("Tom"))
                                                          + (tonal ? juce::String (" (F2 = grundton)") : juce::String())), 0);
        const juce::int64 total = (juce::int64) bars * 4 * spb;
        for (juce::int64 n = 0; n < total; ++n)
        {
            Step st = effectiveStep (q, li, n, 0);
            bool throwHit = false;
            if (laneMotor && ! motorStep (q, li, n, spb, st, throwHit)) continue;
            if (! st.on) continue;
            if (st.prob < 100 && hash01 (n, li, 555) * 100.0f >= (float) st.prob) continue;

            double t0 = (double) n / spb;
            float sw = laneSw >= 0.0f ? laneSw : swing;
            float velMul = 1.0f;
            if (laneMotor)
            {
                if (pGrid->load() < 0.5f)
                {
                    sw = juce::jlimit (0.0f, 0.75f, sw + motor::swingDrift (q.ms, t0 / 4.0));
                    t0 += motor::microMs (q.ms, li, role, n) * ppqPerMs;
                }
                velMul = motor::velocityWave (q.ms, li, role, n);
            }
            if (swingable && (n & 1)) t0 += sw * 0.5 / spb;
            const int rat = juce::jlimit (1, 4, (int) st.ratchet);
            const int note = juce::jlimit (0, 127, tonal ? 41 + st.semi : 36 + lane.pad);
            const int noteLen = juce::jmax (30, (int) (ticks * 0.9 / (spb * rat)));
            for (int k = 0; k < rat; ++k)
            {
                const double tk = t0 + (double) k / (spb * rat);
                const int tick = juce::jmax (0, juce::roundToInt (tk * ticks));
                const float vel = stepGain (st) * (k == 0 ? 1.0f : 0.85f) * velMul;
                tr.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) juce::jlimit (1, 127, juce::roundToInt (vel * 127.0f))), tick);
                tr.addEvent (juce::MidiMessage::noteOff (1, note), tick + noteLen);
            }
        }
        tr.sort();
        tr.updateMatchedPairs();
        mf.addTrack (tr);
    }

    auto name = currentPatternName.isEmpty() ? juce::String ("Monster") : currentPatternName;
    name = juce::File::createLegalFileName (juce::String (BETONG_PRODUCT_NAME) + " " + name + " " + juce::String (bars) + " takter.mid");
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (juce::String (BETONG_PRODUCT_NAME) + " MIDI");
    dir.createDirectory();
    auto file = dir.getChildFile (name);
    file.deleteFile();
    if (auto out = file.createOutputStream())
        mf.writeTo (*out, 1);
    return file;
}

//==============================================================================
// AI kopiera-klistra: frågan beskriver formatet, kitet och mönstret som spelas.
// Användaren klistrar in den i valfri AI-chatt och klistrar sedan tillbaka svaret.

juce::String BetongProcessor::aiPrompt() const
{
    auto pat = getPattern();
    juce::Array<juce::var> lanes;
    for (int li = 0; li < kLanes; ++li)
    {
        auto l = pat.lanes[(size_t) li];
        if (l.euclid) applyEuclid (l);
        bool any = false;
        for (int i = 0; i < l.length; ++i) any |= l.steps[(size_t) i].on;
        if (! any) continue;
        auto* o = new juce::DynamicObject();
        o->setProperty ("pad", l.pad + 1);
        o->setProperty ("rate", juce::String (kRates[juce::jlimit (0, kNumRates - 1, l.rate)].name));
        o->setProperty ("steps", stepsToString (l));
        bool tonal = false;
        juce::Array<juce::var> notes;
        for (int i = 0; i < l.length; ++i) { notes.add ((int) l.steps[(size_t) i].semi); tonal |= l.steps[(size_t) i].semi != 0; }
        if (tonal) o->setProperty ("notes", notes);
        lanes.add (juce::var (o));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty ("name", currentPatternName);
    root->setProperty ("swing", juce::roundToInt (getParam ("swing") * 100.0f));
    root->setProperty ("lanes", lanes);
    const juce::String current = juce::JSON::toString (juce::var (root), true);

    juce::String pads;
    for (int p = 0; p < kPads; ++p)
    {
        auto info = getPad (p);
        pads << "  " << (p + 1) << " = " << (info.sample ? info.displayName() : juce::String ("tom")) << "\n";
    }

    juce::String s;
    s << juce::String::fromUTF8 ("STIL: [SKRIV HÄR vad du vill ha, t.ex. \"hypnotisk minimal, torr och mörk, som 1994\" eller ett låtnamn]\n\n")
      << juce::String::fromUTF8 ("Du är en technoproducent som programmerar trummaskinen BETONG. Gör ett mönster i stilen ovan. "
                                 "Om stilen är en låt eller artist: utgå från vad som är känt om dess tempo, groove, ljud och arrangemang, "
                                 "men kopiera inte låten, gör något nytt i samma anda.\n\n")
      << juce::String::fromUTF8 ("Svara ENDAST med JSON i exakt det här formatet, ingen annan text:\n")
      << "{\n"
      << juce::String::fromUTF8 ("  \"name\": \"kort namn\",\n")
      << juce::String::fromUTF8 ("  \"swing\": 0-75,\n")
      << juce::String::fromUTF8 ("  \"lanes\": [ högst 8 st: { \"pad\": 1-16, \"rate\": \"1/16\" | \"1/8\" | \"1/16T\" | \"1/32\" | \"5-del\" | \"7-del\", "
                                 "\"steps\": \"X...x...x...x...\", \"notes\": [halvtoner per steg, valfritt], \"cond\": [villkor per steg, valfritt] } ],\n")
      << juce::String::fromUTF8 ("  \"motor\": { \"on\": true, \"form\": \"Bara liv\" | \"Fri\" | \"Kort 64\" | \"Låt 128\" | \"Afterhour 256\", "
                                 "\"move\": 0-100, \"depth\": 0-100, \"chaos\": 0-100, \"filter\": 0-100, \"dub\": 0-100, \"pump\": 0-100, \"feel\": 0-100 }\n")
      << "}\n\n"
      << juce::String::fromUTF8 ("Regler:\n"
                                 "- steps: ett tecken per steg, 1-32 steg. . = tyst, x = slag, X = starkt, g = svagt (ghost), o = 50 % chans, p = 25 % chans, 2/3/4 = ratchet. "
                                 "Olika längder på spåren (t.ex. 16, 12, 7) ger polyrytmer som glider mot varandra.\n"
                                 "- Spår 1 är kicken och bär golvet. Minimal techno: få element, små variationer, ghost-noter och offbeat-hats.\n"
                                 "- notes: halvtoner från grundtonen F (0 = F, 3 = Ab, 7 = C, 10 = Eb, 12 = F upp). Bara för bas, stabs och lead.\n"
                                 "- cond: 0 alltid, 1 = 1:2, 2 = 2:2, 3 = 1:3, 4 = 2:3, 5 = 3:3, 6 = 1:4, 7 = 2:4, 8 = 3:4, 9 = 4:4, 10 = 1:8, 11 = 8:8, "
                                 "12 = bara under fill, 13 = inte under fill, 14 = om förra villkoret slog in, 15 = om det inte gjorde det.\n"
                                 "- motor: får beatet att leva av sig självt (rörelse, djup, kaos, filterandning, dub-kast, pump, sväng).\n\n"
                                 "Ljuden på padarna just nu:\n")
      << pads << "\n"
      << juce::String::fromUTF8 ("Mönstret som spelar nu (som exempel på formatet):\n") << current << "\n";
    return s;
}

juce::String BetongProcessor::applyAiAnswer (const juce::String& text)
{
    const int a = text.indexOfChar ('{'), b = text.lastIndexOfChar ('}');
    if (a < 0 || b <= a) return juce::String::fromUTF8 ("Hittade ingen JSON. Kopiera hela svaret från AI:n och försök igen.");
    juce::var root;
    const auto res = juce::JSON::parse (text.substring (a, b + 1), root);
    if (res.failed() || ! root.isObject()) return juce::String::fromUTF8 ("Svaret gick inte att läsa som JSON: ") + res.getErrorMessage();
    const auto* arr = root["lanes"].getArray();
    if (arr == nullptr || arr->isEmpty()) return juce::String::fromUTF8 ("Svaret saknar spår (\"lanes\").");

    pushUndo();
    Pattern p = getPattern();
    std::array<float, kLanes> laneSwing;
    laneSwing.fill (-0.05f);
    for (int li = 0; li < kLanes; ++li)
    {
        auto& lane = p.lanes[(size_t) li];
        if (lane.lock) continue;
        const bool keepMute = lane.mute;
        lane = Lane {};
        lane.mute = keepMute;
        lane.pad = kDefaultLanePads[li];
        if (li >= arr->size()) continue;
        const auto& L = arr->getReference (li);
        lane.pad = juce::jlimit (0, kPads - 1, (int) L.getProperty ("pad", li + 1) - 1);
        const auto rate = L.getProperty ("rate", "1/16").toString().trim();
        for (int r = 0; r < kNumRates; ++r)
            if (rate.equalsIgnoreCase (juce::String::fromUTF8 (kRates[r].name)) || (rate == rate.retainCharacters ("0123456789") && rate.getIntValue() == kRates[r].stepsPerBeat * 4))
                lane.rate = r;
        const auto steps = L.getProperty ("steps", "").toString().retainCharacters (".xXgop234").substring (0, kMaxSteps);
        if (steps.isEmpty()) continue;
        setStepsFromString (lane, steps);
        if (const auto* notes = L.getProperty ("notes", {}).getArray())
            for (int i = 0; i < notes->size() && i < kMaxSteps; ++i)
                lane.steps[(size_t) i].semi = (int8_t) juce::jlimit (-24, 24, (int) notes->getReference (i));
        if (const auto* conds = L.getProperty ("cond", {}).getArray())
            for (int i = 0; i < conds->size() && i < kMaxSteps; ++i)
                lane.steps[(size_t) i].cond = (uint8_t) juce::jlimit (0, kNumConds - 1, (int) conds->getReference (i));
    }
    setPattern (p);
    for (int l = 0; l < kLanes; ++l)
        if (! p.lanes[(size_t) l].lock) setParam (laneId (l, "swing"), laneSwing[(size_t) l]);
    if (root.hasProperty ("swing")) setParam ("swing", juce::jlimit (0.0f, 0.75f, (float) root["swing"] / 100.0f));

    if (const auto motorV = root["motor"]; motorV.isObject())
    {
        if (motorV.hasProperty ("on")) setParam ("mOn", (bool) motorV["on"] ? 1.0f : 0.0f);
        if (motorV.hasProperty ("form"))
        {
            const auto f = motorV["form"].toString();
            int form = -1;
            for (int i = 0; i < motor::kNumForms; ++i)
                if (f.equalsIgnoreCase (juce::String::fromUTF8 (motor::formName (i)))) form = i;
            if (form < 0) // AI:n skrev formen lite annorlunda: gå på siffran eller ordet
                form = f.contains ("256") ? motor::FormAfterhour : f.contains ("128") ? motor::FormLat : f.contains ("64") ? motor::FormKort
                     : f.containsIgnoreCase ("fri") ? motor::FormFri : f.containsIgnoreCase ("liv") ? motor::FormLiv : -1;
            if (form >= 0) setParam ("mForm", (float) form);
        }
        const std::pair<const char*, const char*> keys[] = { { "move", "mMove" }, { "depth", "mDepth" }, { "chaos", "mChaos" }, { "filter", "mFilt" },
                                                             { "dub", "mDub" }, { "pump", "mPump" }, { "feel", "mFeel" } };
        for (const auto& k : keys)
            if (motorV.hasProperty (k.first)) setParam (k.second, juce::jlimit (0.0f, 1.0f, (float) motorV[k.first] / 100.0f));
        if (motorV.hasProperty ("seed")) setParam ("mSeed", (float) juce::jlimit (1, 9999, (int) motorV["seed"]));
    }
    currentPatternName = "AI: " + root.getProperty ("name", "utan namn").toString().substring (0, 40);
    ++stateVersion;
    return {};
}

void BetongProcessor::copySceneTo (int target)
{
    target = juce::jlimit (0, kScenes - 1, target);
    const juce::SpinLock::ScopedLockType sl (patternLock);
    scenes[(size_t) target] = scenes[(size_t) scene.load()];
}

//==============================================================================
// Presets

// A kit owns display labels, never audio source IDs. The same PCM can be reused
// in another kit without copying, renaming or modifying the original resource.
static juce::String factoryPadAlias(const char* kit,int pad)
{
    static constexpr struct {const char* kit;const char* prefix;} prefixes[]={
       {"Core Room","CORE"},{"Pressure Line","PRESSURE"},{"Short Circuit","SHORT"},{"Dry Floor","FLOOR"},
       {"Pocket Steel","POCKET"},{"Dust Loop","DUST"},{"Late Valve","VALVE"},{"Low Tunnel","TUNNEL"},
       {"Concrete Echo","CONCRETE"},{"Muted Hall","HALL"},{"Steel Gate","GATE"},{"Cold Spring","SPRING"},
       {"Ash and Sand","ASH"},{"Seven Teeth","SEVEN"},{"Counterweight","COUNTER"},{"Off Grid","OFF GRID"},
       {"Blue Hour","BLUE"},{"Dust Cabinet","CABINET"},{"Bent Plate","PLATE"},{"Steel Contact","CONTACT"},
       {"Deep Chamber","CHAMBER"},{"Tape Return","TAPE"},{"Round Circuit","ROUND"},{"Piston Pulse","PISTON"},
       {"Fivefold Loop","FIVEFOLD"},{"Hollow Count","HOLLOW"},{"Thread Pocket","THREAD"},{"North Line","NORTH"}};
    auto prefix=juce::String::fromUTF8(kit).toUpperCase();
    for(auto& k:prefixes)if(juce::String::fromUTF8(k.kit)==juce::String::fromUTF8(kit)){prefix=k.prefix;break;}
    static constexpr const char* role[]={"KICK","KICK","CLOSED HAT","OPEN HAT","CLAP","SNARE","TOM","TOM","PERC","PERC","RIM","SHAKER","SUB","STAB","TONE","TEXTURE"};
    const int slot=pad%16, bank=pad/16;
    int ordinal=1+bank;
    if(slot<=1||slot==6||slot==7||slot==8||slot==9)ordinal=1+slot%2+2*bank;
    return prefix+" "+role[slot]+" "+juce::String(ordinal).paddedLeft('0',2);
}

void BetongProcessor::applyKit (int index)
{
    lastSlapp = {};
    editLayer=0;
    index = juce::jlimit (0, kNumKits - 1, index);
    juce::StringArray used;
    const bool foundation = juce::String::fromUTF8(kKits[index].group?kKits[index].group:"")=="Foundation";
    // New curated kits only: preserve legacy factory gains and existing project state.
    // The synthesized samples already carry role-specific peak calibration.
    static constexpr float trimDb[16] = {0.f,-1.f,-1.5f,-3.f,-2.5f,-3.f,-3.f,-4.f,-4.f,-4.f,-3.f,-2.5f,-6.f,-5.f,-5.f,-4.f};
    for (int p = 0; p < kPads; ++p)
    {
        juce::String name;
        if(auto* original=kKits[index].pads[p])name=original;
        else if(p>=16){
            auto base=juce::String(kKits[index].pads[p%16]);
            auto names=builtIn->getNamesInCategory(BuiltInLibrary::categoryOf(base));
            const int start=juce::jmax(0,names.indexOf(base));
            for(int j=1;j<=names.size();++j){const auto candidate=names[(start+j)%names.size()];const auto n=candidate.toLowerCase();const int role=p%16;
                if(role==2&&!n.contains("closed")&&!n.contains("tick"))continue;
                if(role==3&&!n.contains("open"))continue;
                if(role==11&&!n.contains("shaker"))continue;
                if(role==4&&!n.contains("clap"))continue;
                if(role==5&&!n.contains("snare"))continue;
                if(role==10&&!n.contains("rim"))continue;
                if(!used.contains(candidate)){name=candidate;break;}
            }
            if(name.isEmpty()&&!names.isEmpty())for(auto& candidate:names)if(!used.contains(candidate)){name=candidate;break;}
        }
        if(name.isNotEmpty()){loadBuiltInToPad(p,name);setPadAlias(p,factoryPadAlias(kKits[index].name,p));used.add(name);}
        if constexpr(kIsXL){setParam(padId(p,"sourceMode"),0);setParam(padId(p,"layerMode"),0);for(int layer=1;layer<4;++layer)setPadLayer(p,layer,{});}
        setParam (padId (p, "pitch"), 0.0f);
        setParam (padId (p, "decay"), 1.0f);
        setParam (padId (p, "rev"), 0.0f);
        setParam (padId (p, "vol"), foundation ? trimDb[p%16] : 0.0f);
        setParam (padId (p, "pan"), 0.0f);
    }
    // XL polymetric factory kits also demonstrate the actual hybrid engine:
    // stock kick/body, metal top and skin accents, restrained parallel blends.
    if constexpr(kIsXL)if(juce::String::fromUTF8(kKits[index].group?kKits[index].group:"").containsIgnoreCase("Polyrhythm")||juce::String::fromUTF8(kKits[index].group?kKits[index].group:"").containsIgnoreCase("Hybrid"))for(int p=0;p<kPads;++p){
        const int role=p%16;int mode=role==0?4:role==2||role==3?5:role==8||role==9?6:0;
        if(!mode)continue;
        setParam(padId(p,"sourceMode"),float(mode));setParam(padId(p,"hybridMix"),role==0?.18f:.25f);
        setParam(padId(p,"hybridBody"),.65f);setParam(padId(p,"hybridStrike"),.45f);
        setParam(padId(p,"hybridColour"),role==0?.28f:.46f);setParam(padId(p,"hybridDecay"),role==0?.42f:.27f);
    }
    currentKit = juce::String::fromUTF8 (kKits[index].name);
    ++stateVersion;
}

void BetongProcessor::applyPattern (int index)
{
    index = juce::jlimit (0, kNumPatterns - 1, index);
    const auto& pr = kPatterns[index];
    Pattern p = getPattern();
    std::array<float, kLanes> laneSwing;
    laneSwing.fill (-0.05f); // följer global swing
    for (int l = 0; l < kLanes; ++l)
    {
        auto& lane = p.lanes[(size_t) l];
        if (lane.lock) continue;
        const bool keepMute = lane.mute;
        lane = Lane {};
        lane.mute = keepMute;
        lane.pad = kDefaultLanePads[l];
        const char* spec = pr.lanes[l];
        for (int k = 0; k < l; ++k) if (pr.lanes[k] == nullptr) spec = nullptr; // listan tog slut tidigare
        if (spec == nullptr) { lane.length = 16; continue; }

        auto parts = juce::StringArray::fromTokens (juce::String::fromUTF8 (spec), ":", {});
        if (parts.size() < 3) continue;
        lane.pad = juce::jlimit (0, kPads - 1, parts[0].getIntValue() - 1);
        lane.rate = rateFromCode (parts[1]);
        int extra = 3;
        if (parts[2] == "e" && parts.size() >= 6)
        {
            lane.euclid = true;
            lane.hits = parts[3].getIntValue();
            lane.length = juce::jlimit (1, kMaxSteps, parts[4].getIntValue());
            lane.rotate = parts[5].getIntValue();
            applyEuclid (lane);
            extra = 6;
        }
        else
        {
            setStepsFromString (lane, parts[2]);
        }
        // tillägg: "n0,0,12,3" = ton per steg, "s35" = swing för spåret i procent (0-75)
        for (int k = extra; k < parts.size(); ++k)
        {
            const auto& x = parts[k];
            if (x.startsWith ("n"))
            {
                auto v = juce::StringArray::fromTokens (x.substring (1), ",", {});
                for (int i = 0; i < v.size() && i < kMaxSteps; ++i)
                    lane.steps[(size_t) i].semi = (int8_t) juce::jlimit (-24, 24, v[i].getIntValue());
            }
            else if (x.startsWith ("s")) laneSwing[(size_t) l] = juce::jlimit (0.0f, 0.75f, x.substring (1).getFloatValue() / 100.0f);
            else if (x.startsWith ("y"))
            {
                // trig-villkor per steg, t.ex. "y0,0,6,0" (index i condName)
                auto v = juce::StringArray::fromTokens (x.substring (1), ",", {});
                for (int i = 0; i < v.size() && i < kMaxSteps; ++i)
                    lane.steps[(size_t) i].cond = (uint8_t) juce::jlimit (0, kNumConds - 1, v[i].getIntValue());
            }
            else
            {
                // euklid-magi: r4 = rotera var 4:e takt, b3/16 = andas ±3 slag över 16 takter,
                // a3/8 = accentlager, q2/8/3 = ratchetlager, t2/5/7 = tonlager, f1 = fyll luckorna i spår 1
                auto v = juce::StringArray::fromTokens (x.substring (1), "/", {});
                auto at = [&] (int i, int def) { return i < v.size() && v[i].isNotEmpty() ? v[i].getIntValue() : def; };
                const auto c = x[0];
                if (c == 'r') lane.rotEvery = juce::jlimit (0, 16, at (0, 0));
                else if (c == 'b') { lane.breathe = juce::jlimit (0, kMaxSteps, at (0, 0)); lane.breatheBars = juce::jlimit (1, 64, at (1, 16)); }
                else if (c == 'a') { lane.accHits = at (0, 0); lane.accLen = juce::jlimit (1, kMaxSteps, at (1, 8)); }
                else if (c == 'q') { lane.ratHits = at (0, 0); lane.ratLen = juce::jlimit (1, kMaxSteps, at (1, 8)); lane.ratCount = juce::jlimit (2, 4, at (2, 2)); }
                else if (c == 't') { lane.toneHits = at (0, 0); lane.toneLen = juce::jlimit (1, kMaxSteps, at (1, 5)); lane.toneSemi = juce::jlimit (-24, 24, at (2, 12)); }
                else if (c == 'f') lane.fillOf = juce::jlimit (-1, kLanes - 1, at (0, 0) - 1);
                // L2 = Game of Life (1 puls, 2 kaos, 3 liv), v2/4 = svar i block om 4 takter
                else if (c == 'L') lane.life = juce::jlimit (0, kNumLife - 1, at (0, 0));
                else if (c == 'v') { lane.callResp = juce::jlimit (0, 2, at (0, 0)); lane.crBars = juce::jlimit (1, 16, at (1, 2)); }
            }
        }
    }
    if constexpr(kIsXL)if(juce::String::fromUTF8(pr.group?pr.group:"").containsIgnoreCase("Polyrhythm")||juce::String::fromUTF8(pr.group?pr.group:"").containsIgnoreCase("Romanian")){
        for(int li=1;li<kLanes;++li){auto& lane=p.lanes[(size_t)li];if(lane.lock)continue;
            lane.timingProfile=li%3+2;
            for(int step=0;step<lane.length;++step)if(lane.steps[(size_t)step].on&&step%3==1){auto& st=lane.steps[(size_t)step];st.toneLock=65;st.decayLock=82;st.grooveLock=35;}
        }
    }
    setPattern (p);
    setParam ("swing", pr.swing);
    for (int l = 0; l < kLanes; ++l)
        if (! p.lanes[(size_t) l].lock) setParam (laneId (l, "swing"), laneSwing[(size_t) l]);
    currentPatternName = juce::String::fromUTF8 (pr.name);
    ++stateVersion;
}

void BetongProcessor::applyFx (int index)
{
    index = juce::jlimit (0, kNumFx - 1, index);
    const auto& f = kFx[index];
    setParam ("dTime", (float) f.delayTime);
    setParam ("dFb", f.delayFb); setParam ("dTone", f.delayTone); setParam ("dWob", f.delayWobble);
    setParam ("dRet", f.delayReturn); setParam ("dFreeze", 0.0f);
    setParam ("rSize", f.rumbleSize); setParam ("rDrive", f.rumbleDrive); setParam ("rCut", f.rumbleCut);
    setParam ("rDuck", f.rumbleDuck); setParam ("rRet", f.rumbleReturn);
    setParam ("clip", f.clip); setParam ("mcrush", f.crushMaster);
    for (int l = 0; l < kLanes; ++l)
    {
        setParam (laneId (l, "sendA"), digit (f.sendA, l));
        setParam (laneId (l, "sendB"), digit (f.sendB, l));
        setParam (laneId (l, "crush"), digit (f.crush, l) * 0.85f);
        setParam (laneId (l, "drive"), digit (f.drive, l));
        const float res = digit (f.reso, l);
        if (res > 0.0f)
        {
            setParam (laneId (l, "type"), 0.0f);           // LP 24
            setParam (laneId (l, "res"), 0.35f + res * 0.6f);
            setParam (laneId (l, "cut"), 500.0f + 1500.0f * (1.0f - res));
            setParam (laneId (l, "env"), 0.55f);
            setParam (laneId (l, "dec"), 180.0f);
        }
        else
        {
            setParam (laneId (l, "type"), 5.0f);           // av
            setParam (laneId (l, "env"), 0.0f);
        }
    }
    currentFx = juce::String::fromUTF8 (f.name);
    ++stateVersion;
}

//==============================================================================
// Slump

void BetongProcessor::pushUndo()
{
    juce::MemoryBlock mb;
    getStateInformation (mb);
    undoStack.push_back (mb.toBase64Encoding());
    while (undoStack.size() > 20) undoStack.pop_front();
}

bool BetongProcessor::undoRandom()
{
    if (undoStack.empty()) return false;
    juce::MemoryBlock mb;
    mb.fromBase64Encoding (undoStack.back());
    undoStack.pop_back();
    setStateInformation (mb.getData(), (int) mb.getSize());
    return true;
}

juce::int64 BetongProcessor::nextDiceSeed(juce::uint32 salt) noexcept
{
    // Same saved seed + roll counter gives the same stock result, including undo/recall.
    // Different roll type has separate salt; every deliberate click advances the counter.
    auto x=(diceCounter.fetch_add(1,std::memory_order_relaxed)+1)*0x9e3779b9u ^ (juce::uint32)(pMSeed?pMSeed->load():1)*0x85ebca6bu ^ salt;
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
    return (juce::int64)x;
}

void BetongProcessor::randomKit()
{
    pushUndo();editLayer=0;
    juce::Random rng(nextDiceSeed(0x4b4954u));
    static constexpr const char* styles[]={"AUTO","CIRCUIT","MINIMAL","DUB","INDUSTRIAL","POLY"};
    const auto aliasKit="RND "+juce::String(styles[juce::jlimit(0,5,randomStyle)]);

    const float crazy = getParam ("crazy");
    static const char* betongCats[16] = { "K", "K", "H", "H", "C", "C", "P", "P", "P", "P", "C", "H", "B", "S", "L", "T" };
    static const char* smidetCats[16] = { "K", "K", "H", "H", "C", "C", "F", "F", "F", "F", "F", "F", "B", "F", "F", "F" };
    const char* const* roleCats = kIsSmidet ? smidetCats : betongCats;
    static const char* wild[] = { "P", "X", "V", "S", "L", "T", "H" };
    const auto pat = getPattern();
    const auto userFiles = samplePool!=0 ? scanSampleFolders() : juce::Array<juce::File>();
    juce::StringArray used;
    for (int p=0;p<kPads;++p) if(isPadLocked(p)) { auto info=getPad(p); if(info.sample) used.add(info.sample->source); }
    auto userRole=[](juce::String n)->juce::String {
        n=n.toLowerCase(); auto has=[&](std::initializer_list<const char*> names){for(auto* x:names)if(n.contains(x))return true;return false;};
        if(has({"kick","bassdrum","bass drum","bd_"}))return "K";
        if(has({"snare","clap","rim","sd_"}))return "C";
        if(has({"hihat","hat","cymbal","ride"}))return "H";
        if(has({"bongo","conga","perc","tom","shaker","tamb","wood"}))return "P";
        if(has({"bass","sub","808"}))return "B";
        if(has({"stab","chord","pad"}))return "S";
        if(has({"lead","arp","acid","synth"}))return "L";
        if(has({"vox","voice","vocal"}))return "V";
        if(has({"texture","drone","noise","ambient"}))return "T";
        if(has({"fx","effect","riser","sweep"}))return "X";
        return {};
    };
    const double bpm=currentBpm.load();
    auto nearTempo=[&](juce::String n){ n=n.toLowerCase(); for(int i=0;i<n.length();++i) if(juce::CharacterFunctions::isDigit(n[i])) { int j=i;while(j<n.length()&&juce::CharacterFunctions::isDigit(n[j]))++j;const int v=n.substring(i,j).getIntValue();if(v>=80&&v<=190&&n.substring(j).trimStart().startsWith("bpm"))return std::abs(v-bpm)<=bpm*.07; i=j-1; } return true;};
    for (int p = 0; p < kPads; ++p)
    {
        bool locked = false;
        if constexpr(!kIsXL)for (auto& l : pat.lanes) if (l.lock && l.pad == p) locked = true;
        locked |= padLocks[(size_t)p];
        if (locked) continue;

        juce::String cat = roleCats[p%16];

        juce::StringArray pool;
        auto weighted=[&](juce::String path){pool.add(path);if(sampleFavourites.contains(path)){pool.add(path);pool.add(path);}auto n=path.toLowerCase();auto has=[&](std::initializer_list<const char*> words){for(auto* x:words)if(n.contains(x))return true;return false;};bool style=randomStyle==1?has({"909","808","clean","tight","classic"}):randomStyle==2?has({"minimal","dry","short","click","rim","tight"}):randomStyle==3?has({"dub","rumble","deep","tape","echo"}):randomStyle==4?has({"metal","industrial","hard","dist","rost"}):false;if(style){pool.add(path);pool.add(path);}};
        if(samplePool!=1) for(auto& n:builtIn->getNamesInCategory(cat)) {
            const auto lower=n.toLowerCase();const int role=p%16;
            if(role==2&&!lower.contains("closed")&&!lower.contains("tick"))continue;
            if(role==3&&!lower.contains("open"))continue;
            if(role==11&&!lower.contains("shaker"))continue;
            if(role==4&&!lower.contains("clap"))continue;
            if(role==5&&!lower.contains("snare"))continue;
            if(role==10&&!lower.contains("rim"))continue;
            if(!used.contains("builtin:"+n))weighted("builtin:"+n);
        }
        if(samplePool!=0) for(auto& f:userFiles) if(userRole(f.getFullPathName())==cat && nearTempo(f.getFileNameWithoutExtension()) && !used.contains(f.getFullPathName())) {
           const auto path=f.getFullPathName(); weighted(path);
        }
        // If a user-only role has no candidate, keep its existing sound instead of substituting an unrelated sample.
        bool loaded=false;
        while(!pool.isEmpty()) { const auto chosen=pool[rng.nextInt(pool.size())]; pool.removeString(chosen); if(chosen.startsWith("builtin:")){if(auto snd=builtIn->get(chosen.substring(8))){setPad(p,snd);setPadAlias(p,factoryPadAlias(aliasKit.toRawUTF8(),p));loaded=true;}} else loaded=loadFileToPad(p,juce::File(chosen));if(loaded){used.add(chosen);break;} }
        if(!loaded)continue;
        if constexpr(kIsXL)setParam(padId(p,"sourceMode"),0);

        float pitch = 0.0f;
        if (p >= 6 && p%16<11 && rng.nextFloat() < crazy * 0.25f)
            pitch = (float) juce::roundToInt ((rng.nextFloat() * 2.0f - 1.0f) * crazy * 7.0f);
        if(randomStyle>0&&(cat=="B"||cat=="S"||cat=="L")){static constexpr int notes[]{-7,-5,-2,0,3,5,7,10};float best=100;int pick=0;for(int sem:notes)if(std::abs(pitch-sem)<best){best=std::abs(pitch-sem);pick=sem;}pitch=(float)pick;}
        setParam (padId (p, "pitch"), pitch);
        setParam (padId (p, "rev"), 0.0f);
        setParam (padId (p, "decay"), (p%16 >= 6 && rng.nextFloat() < crazy * 0.18f) ? 0.70f + rng.nextFloat() * 0.3f : 1.0f);
    }
    currentKit = aliasKit;
    ++stateVersion;
}

// Smart slump: varje spår får en roll efter sin pad (kick, hats, klapp/perc, bas,
// stab, röst). Mönstren väljs ur rytmbanken (analyserade minimal/techno-arketyper)
// eller räknas fram euklidiskt med polymeter när GALENSKAP är hög, och kontrolleras
// mot reglerna för rollen. Det som skulle låta knas förkastas och slumpas om.
static mh::Role roleForPad (int pad)
{
    switch (pad%16)
    {
        case 0: case 1:   return mh::Role::Kick;
        case 2: case 3: case 11: return mh::Role::Tick;
        case 12:          return mh::Role::Bas;
        case 13: case 14: return mh::Role::Ton;
        case 15:          return mh::Role::Rost;
        default:          return mh::Role::Klick;   // clap, snare, toms, perc, rim
    }
}

static float roleDensity (mh::Role r, int pad, mh::Rng& rng)
{
    switch (r)
    {
        case mh::Role::Tick:  return pad == 3 ? 0.18f + 0.1f * rng.uni() : 0.3f + 0.35f * rng.uni();   // öppen hat glesare
        case mh::Role::Klick: return pad == 4 || pad == 5 ? 0.12f + 0.08f * rng.uni() : 0.15f + 0.2f * rng.uni();
        case mh::Role::Bas:   return 0.2f + 0.2f * rng.uni();
        case mh::Role::Ton:   return 0.1f + 0.15f * rng.uni();
        case mh::Role::Rost:  return 0.08f + 0.12f * rng.uni();
        case mh::Role::Luft: case mh::Role::Spoke: case mh::Role::Kick: default: return 0.25f;
    }
}

void BetongProcessor::randomPattern()
{
    pushUndo();
    juce::Random jr(nextDiceSeed(0x504154u));
    mh::Rng rng ((uint32_t) jr.nextInt());
    {
        juce::Array<int> choices;
        for(int i=0;i<kNumPatterns;++i){
            auto g=juce::String::fromUTF8(kPatterns[i].group?kPatterns[i].group:"").toLowerCase();
            const bool match=randomStyle==0 || (randomStyle==1?g.contains("classic circuits"):randomStyle==2?g.contains("minimal")||g.contains("hypnot"):randomStyle==3?g.contains("dub"):randomStyle==4?g.contains("industrial"):g.contains("polyrhythm"));
            if(match&&currentPatternName!=juce::String::fromUTF8(kPatterns[i].name))choices.add(i);
        }
        if(!choices.isEmpty()&&getParam("crazy")<0.7f){
            applyPattern(choices[jr.nextInt(choices.size())]);return;
        }
    }
    const float crazy = getParam ("crazy");
    Pattern p = getPattern();

    static const int lanePads[8][3] = { { 0, 0, 0 }, { 2, 2, 11 }, { 4, 5, 10 }, { 8, 9, 10 },
                                             { 6, 7, 8 }, { 3, 3, 11 }, { 12, 12, 12 }, { 13, 14, 15 } };

    for (int li = 0; li < kLanes; ++li)
    {
        auto& lane = p.lanes[(size_t) li];
        if (lane.lock) continue;
        const bool keepMute = lane.mute;
        lane = Lane {};
        lane.mute = keepMute;
        lane.pad = lanePads[li%8][rng.below(3)]+(li>=8?16:0);
        const mh::Role role = roleForPad (lane.pad);

        if (role == mh::Role::Kick)   // kicken håller golvet
        {
            if(li>=8){setStepsFromString(lane,"..............g.");lane.steps[14].prob=45;continue;}
            setStepsFromString (lane, "X...x...x...x...");
            if (rng.chance (crazy * 0.35f)) { auto& s = lane.steps[(size_t) (rng.chance (0.5f) ? 14 : 11)]; s.on = true; s.ghost = true; s.prob = 50; }
            continue;
        }

        const float target = roleDensity (role, lane.pad, rng);
        const bool poly = rng.chance (crazy * 0.7f) && role != mh::Role::Bas;
        bool hits[kMaxSteps] {}, ghosts[kMaxSteps] {}, accents[kMaxSteps] {};
        int len = 16;
        for (int attempt = 0; attempt < 16; ++attempt)
        {
            std::fill (std::begin (hits), std::end (hits), false);
            std::fill (std::begin (ghosts), std::end (ghosts), false);
            std::fill (std::begin (accents), std::end (accents), false);
            const auto& lib = mh::libraryFor (role);
            if (! poly && ! lib.empty())
            {
                int best = 0; float bestScore = 1e9f;
                for (size_t k = 0; k < lib.size(); ++k)
                {
                    const float sc = std::fabs (lib[k].density - target) + rng.uni() * 0.15f;
                    if (sc < bestScore) { bestScore = sc; best = (int) k; }
                }
                const char* str = lib[(size_t) best].steps;
                len = std::min ((int) std::strlen (str), 32);
                for (int k = 0; k < len; ++k)
                {
                    hits[k] = str[k] != '.';
                    ghosts[k] = str[k] == 'g';
                    accents[k] = str[k] == 'X';
                }
            }
            else
            {
                len = mh::goodCycle (role == mh::Role::Tick ? mh::Role::Spoke : role, rng);
                if (role == mh::Role::Tick && ! rng.chance (crazy)) len = 16;
                const int h = std::clamp ((int) std::lround (target * len), 1, std::max (1, len - 1));
                mh::euclid (h, len, rng.below (len), hits);
                if (role == mh::Role::Tick && hits[0])   // hats undviker ettan: offbeat-känsla
                {
                    bool tmp[kMaxSteps] {};
                    for (int k = 0; k < len; ++k) tmp[(k + 2) % len] = hits[k];
                    std::copy (tmp, tmp + len, hits);
                }
                for (int k = 0; k < len; ++k) if (hits[k] && rng.chance (0.2f)) ghosts[k] = true;
            }
            if (role == mh::Role::Bas)   // bas på kicken blir spökslag
                for (int k = 0; k < len; k += 4) if (hits[k]) ghosts[k] = true;
            if (mh::rhythmIsMusical (role, hits, ghosts, len)) break;
        }

        lane.length = len;
        // ljud i moll: få toner, mest grundtonen
        static const int bassNotes[] = { 0, 0, 0, 0, 0, 12, 7, 10, 3, -2 };
        static const int stabNotes[] = { 0, 0, 3, 7, 7, 10, 12, -5 };
        for (int k = 0; k < len; ++k)
        {
            auto& st = lane.steps[(size_t) k];
            st.on = hits[k];
            if (! st.on) continue;
            st.accent = accents[k] || (! ghosts[k] && rng.chance (0.12f));
            st.ghost = ghosts[k];
            if (role == mh::Role::Bas) st.semi = (int8_t) bassNotes[rng.below (10)];
            else if (role == mh::Role::Ton) st.semi = (int8_t) stabNotes[rng.below (8)];
            // galenskap: sannolikhet och ratchets, men aldrig på basen och aldrig på mer än ett par steg
            if (role != mh::Role::Bas && rng.chance (crazy * 0.25f)) st.prob = (uint8_t) (rng.chance (0.5f) ? 50 : 75);
            if ((role == mh::Role::Tick || role == mh::Role::Klick) && rng.chance (crazy * 0.08f)) st.ratchet = (uint8_t) (2 + rng.below (2));
        }
        // ibland långsammare takt på texturer (aldrig på bas och hats)
        if ((role == mh::Role::Ton || role == mh::Role::Rost) && rng.chance (crazy * 0.25f)) lane.rate = 2;
    }
    setPattern (p);

    // svängen från ett slumpat groove-DNA (udda 16-delarnas förskjutning -> swing)
    const int dnaIdx = rng.below (mh::kNumDna - 1);
    const auto& dna = mh::dnaTable (dnaIdx);
    float odd = 0.0f;
    for (int k = 1; k < 16; k += 2) odd += dna.offset[k];
    odd /= 8.0f;
    setParam ("swing", juce::jlimit (0.0f, 0.75f, 2.0f * odd + rng.uni() * 0.06f));
    for (int li = 0; li < kLanes; ++li)
        if (! p.lanes[(size_t) li].lock)
        {
            const auto r = roleForPad (p.lanes[(size_t) li].pad);
            // hats och perc får ibland lite mer sväng än resten, som en människa på en MPC
            const bool extra = (r == mh::Role::Tick || r == mh::Role::Klick) && rng.chance (0.25f + crazy * 0.3f);
            setParam (laneId (li, "swing"), extra ? juce::jlimit (0.0f, 0.75f, 2.0f * odd + 0.12f + rng.uni() * 0.15f) : -0.05f);
        }
    currentPatternName = juce::String::fromUTF8 ("Slump: ") + juce::String (dna.name);
    ++stateVersion;
}

void BetongProcessor::randomFx()
{
    pushUndo();
    juce::Random rng(nextDiceSeed(0x4658u));
    const float crazy = getParam ("crazy");
    auto pat=getPattern();std::vector<std::pair<juce::String,float>> held;
    for(int l=0;l<kLanes;++l)if(pat.lanes[(size_t)l].lock||(kIsXL&&isPadLocked(pat.lanes[(size_t)l].pad)))for(auto* field:{"sendA","sendB","crush","drive","reso","type","res","cut","env","dec"}){auto id=laneId(l,field);if(apvts.getParameter(id))held.emplace_back(id,getParam(id));}
    juce::Array<int> choices;
    if(randomStyle>0)for(int i=0;i<kNumFx;++i){auto group=juce::String::fromUTF8(kFx[i].group?kFx[i].group:"").toLowerCase();bool match=randomStyle==3?group.contains("dub"):randomStyle==4?group.contains("industrial")||group.contains("rumble"):group.contains("minimal")||group.contains("dub")||group.contains("rumble");if(match)choices.add(i);}
    applyFx(choices.isEmpty()?rng.nextInt(kNumFx):choices[rng.nextInt(choices.size())]);
    for(auto& param:held)setParam(param.first,param.second);
    auto wiggle = [&] (const char* id, float lo, float hi)
    {
        const float v = getParam (id) + (rng.nextFloat() * 2.0f - 1.0f) * crazy * 0.3f * (hi - lo);
        setParam (id, juce::jlimit (lo, hi, v));
    };
    if(crazy<.7f){++stateVersion;return;}
    wiggle ("dFb", 0.0f, 0.9f); wiggle ("dTone", 0.0f, 1.0f); wiggle ("dWob", 0.0f, 1.0f);
    wiggle ("rSize", 0.0f, 1.0f); wiggle ("rDrive", 0.0f, 1.0f); wiggle ("clip", 0.0f, 1.0f);
    if (rng.nextFloat() < crazy * 0.5f) setParam ("dTime", (float) rng.nextInt (6));
    for (int l = 1; l < kLanes; ++l)
        if (!pat.lanes[(size_t)l].lock && rng.nextFloat() < crazy * 0.3f)
            setParam (laneId (l, "sendA"), rng.nextFloat() * 0.8f);
    currentFx = juce::String::fromUTF8 ("Slump-effekter");
    ++stateVersion;
}

void BetongProcessor::randomAll()
{
    pushUndo();
    const auto keep = undoStack;
    randomKit(); randomPattern(); randomFx();
    undoStack = keep; // ett enda ångra-steg för hela slumpen
}

//==============================================================================
// Egna mappar

juce::StringArray BetongProcessor::getSampleFolders() const
{
    settings->reload();
    juce::StringArray folders;
    folders.addTokens (settings->getValue ("sampleFolders"), "\n", {});
    folders.removeEmptyStrings();
    return folders;
}

void BetongProcessor::addSampleFolder (const juce::File& folder)
{
    auto folders = getSampleFolders();
    folders.addIfNotAlreadyThere (folder.getFullPathName());
    settings->setValue ("sampleFolders", folders.joinIntoString ("\n"));
    settings->saveIfNeeded();
}

void BetongProcessor::removeSampleFolder (const juce::String& path)
{
    auto folders = getSampleFolders();
    folders.removeString (path);
    settings->setValue ("sampleFolders", folders.joinIntoString ("\n"));
    settings->saveIfNeeded();
}

juce::Array<juce::File> BetongProcessor::scanSampleFolders() const
{
    juce::Array<juce::File> result;
    for (const auto& path : getSampleFolders())
    {
        const juce::File folder (path);
        if (! folder.isDirectory()) continue;
        for (const auto& entry : juce::RangedDirectoryIterator (folder, true, audioWildcard, juce::File::findFiles, juce::File::FollowSymlinks::no))
        {
            if (!result.contains(entry.getFile())) result.add (entry.getFile());
            if (result.size() >= 5000) return result;
        }
    }
    struct ByName
    {
        static int compareElements (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()); }
    } sorter;
    result.sort (sorter);
    return result;
}

//==============================================================================
// Spara och läs in

juce::ValueTree BetongProcessor::buildState()
{
    auto tree = apvts.copyState();
    tree.removeChild (tree.getChildWithName ("PADS"), nullptr);
    tree.removeChild (tree.getChildWithName ("PATTERN"), nullptr);

    juce::ValueTree pads ("PADS");
    for (int p = 0; p < kPads; ++p)
    {
        auto info = getPad (p);
        juce::ValueTree pad ("PAD");
        pad.setProperty ("source", info.sample ? info.sample->source : info.missing, nullptr);
        if(info.alias.isNotEmpty())pad.setProperty("alias",info.alias,nullptr);
        pad.setProperty ("locked", padLocks[(size_t)p], nullptr);
        pad.setProperty ("start", info.start, nullptr);
        pad.setProperty ("end", info.end, nullptr);
        if constexpr(kIsXL)for(int layer=1;layer<=3;++layer){auto a=getPadLayer(p,layer);juce::ValueTree l("LAYER");l.setProperty("source",a.sample?a.sample->source:a.missing,nullptr);if(a.alias.isNotEmpty())l.setProperty("alias",a.alias,nullptr);l.setProperty("start",a.start,nullptr);l.setProperty("end",a.end,nullptr);pad.appendChild(l,nullptr);}
        pads.appendChild (pad, nullptr);
    }
    tree.appendChild (pads, nullptr);

    std::array<Pattern, kScenes> all;
    {
        const juce::SpinLock::ScopedLockType sl (patternLock);
        all = scenes;
    }
    juce::ValueTree pat ("PATTERN");   // aktiv scen (bakåtkompatibelt)
    for (int l = 0; l < kLanes; ++l)
    {
        juce::ValueTree lane ("LANE");
        lane.setProperty ("data", laneToString (all[(size_t) scene.load()].lanes[(size_t) l]), nullptr);
        pat.appendChild (lane, nullptr);
    }
    tree.appendChild (pat, nullptr);
    juce::ValueTree sc ("SCENES");
    sc.setProperty ("active", scene.load(), nullptr);
    for (int i = 0; i < kScenes; ++i)
    {
        juce::ValueTree one ("SCENE");
        for (int l = 0; l < kLanes; ++l)
        {
            juce::ValueTree lane ("LANE");
            lane.setProperty ("data", laneToString (all[(size_t) i].lanes[(size_t) l]), nullptr);
            one.appendChild (lane, nullptr);
        }
        sc.appendChild (one, nullptr);
    }
    tree.removeChild (tree.getChildWithName ("SCENES"), nullptr);
    tree.appendChild (sc, nullptr);
    tree.setProperty ("kit", currentKit, nullptr);
    tree.setProperty ("patternName", currentPatternName, nullptr);
    tree.setProperty ("fx", currentFx, nullptr);
    tree.setProperty ("version", 3, nullptr);
    tree.setProperty ("modernQuality", modernQuality.load(), nullptr);
    tree.setProperty ("samplePool", samplePool, nullptr);
    tree.setProperty("randomStyle",randomStyle,nullptr);
    tree.setProperty("diceCounter",(juce::int64)diceCounter.load(std::memory_order_relaxed),nullptr);
    return tree;
}

void BetongProcessor::restoreState (const juce::ValueTree& tree)
{
    if (! tree.hasType (apvts.state.getType())) return;

    modernQuality.store((bool)tree.getProperty("modernQuality",false));
    samplePool=juce::jlimit(0,2,(int)tree.getProperty("samplePool",2));
    randomStyle=juce::jlimit(0,kIsXL?5:4,(int)tree.getProperty("randomStyle",0));
    diceCounter.store((juce::uint32)(juce::int64)tree.getProperty("diceCounter",0),std::memory_order_relaxed);
    auto paramsOnly = tree.createCopy();
    paramsOnly.removeChild (paramsOnly.getChildWithName ("PADS"), nullptr);
    paramsOnly.removeChild (paramsOnly.getChildWithName ("PATTERN"), nullptr);
    paramsOnly.removeChild (paramsOnly.getChildWithName ("SCENES"), nullptr);
    std::vector<juce::String> missing;
    for (auto id : { "pocket", "troghet", "humanize", "interlock", "mratchet", "vdecay", "tapeglue", "midiOut", "out" })
        if (! paramsOnly.getChildWithProperty ("id", id).isValid()) missing.push_back (id);
    if constexpr(kIsXL)for(int p=0;p<kPads;++p)for(auto* id:{"sourceMode","hybridMix","hybridBody","hybridStrike","hybridColour","hybridDecay"}){auto name=padId(p,id);if(!paramsOnly.getChildWithProperty("id",name).isValid())missing.push_back(name);}
    apvts.replaceState (paramsOnly);
    // projekt från före FRIKTION: allt på noll, så de låter exakt som när de sparades
    for (auto& id : missing)
        if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->getDefaultValue());

    auto pads = tree.getChildWithName ("PADS");
    for (int p = 0; p < kPads && p < pads.getNumChildren(); ++p)
    {
        auto pad = pads.getChild (p);
        const juce::String src = pad.getProperty ("source");
        const int start = pad.getProperty ("start", 0);
        const int end = pad.getProperty ("end", -1);
        SamplePtr s;
        if (src.startsWith ("builtin:")) s = builtIn->get (src.fromFirstOccurrenceOf ("builtin:", false, false));
        else if (src.isNotEmpty() && juce::File (src).existsAsFile()) s = loadSampleFile (juce::File (src), formats);
        padLocks[(size_t)p]=(bool)pad.getProperty("locked",false);
        setPad(p,s,start,end);
        setPadAlias(p,pad.getProperty("alias").toString());
        if (!s && src.isNotEmpty()) { const juce::SpinLock::ScopedLockType guard(padLock); padOwners[(size_t)p].missing=src; padOwners[(size_t)p].start=start; padOwners[(size_t)p].end=end; }
        if constexpr(kIsXL)for(int layer=1;layer<=3;++layer){auto n=pad.getChild(layer-1);auto source=n.getProperty("source").toString();SamplePtr ls;if(source.startsWith("builtin:"))ls=builtIn->get(source.substring(8));else if(juce::File::isAbsolutePath(source))ls=loadSampleFile(juce::File(source),formats);setPadLayer(p,layer,ls,(int)n.getProperty("start",0),(int)n.getProperty("end",-1));setPadAlias(p,n.getProperty("alias").toString(),layer);if(!ls&&source.isNotEmpty()){const juce::SpinLock::ScopedLockType guard(padLock);extraLayers[(size_t)p][(size_t)(layer-1)].missing=source;}}
    }

    auto sc = tree.getChildWithName ("SCENES");
    auto pat = tree.getChildWithName ("PATTERN");
    if (sc.isValid())
    {
        std::array<Pattern, kScenes> all;
        for (int i = 0; i < kScenes && i < sc.getNumChildren(); ++i)
            for (int l = 0; l < kLanes && l < sc.getChild (i).getNumChildren(); ++l)
                laneFromString (all[(size_t) i].lanes[(size_t) l], sc.getChild (i).getChild (l).getProperty ("data").toString());
        {
            const juce::SpinLock::ScopedLockType sl (patternLock);
            scenes = all;
        }
        scene.store (juce::jlimit (0, kScenes - 1, (int) sc.getProperty ("active", 0)));
        queuedScene.store (-1);
    }
    else if (pat.isValid())
    {
        Pattern p;
        for (int l = 0; l < kLanes && l < pat.getNumChildren(); ++l)
            laneFromString (p.lanes[(size_t) l], pat.getChild (l).getProperty ("data").toString());
        scene.store (0);
        setPattern (p);
    }
    currentKit = tree.getProperty ("kit").toString();
    currentPatternName = tree.getProperty ("patternName").toString();
    currentFx = tree.getProperty ("fx").toString();
    ++stateVersion;
}

//==============================================================================
// BETONG-KOD. Raderna: K kit, F effekt, B tempo, S sväng, M motor, L1..L8 spåren. Packas med gzip och base64.
// Allt som inte hör till ett spår eller en pad (effekter, motor, friktion, tempo ...): id=värde
static bool kodGlobal (const juce::String& id)
{
    return ! (id.length() > 2 && (id[0] == 'l' || id[0] == 'p') && juce::CharacterFunctions::isDigit (id[1]))
           && id != "midiOut" && id != "midiMap" && id != "seqMode";
}

juce::String BetongProcessor::betongKod() const
{
    juce::StringArray r;
    r.add ("K" + currentKit);
    r.add ("F" + currentFx);
    juce::String pv = "P";
    for (auto* prm : getParameters())
        if (auto* wp = dynamic_cast<juce::AudioProcessorParameterWithID*> (prm); wp != nullptr && kodGlobal (wp->paramID))
            pv << wp->paramID << "=" << juce::String (getParam (wp->paramID), 3).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") << ",";
    r.add (pv);
    // laneparametrar (filter, drive, volym ...)
    juce::String lv = "Q";
    for (auto* prm : getParameters())
        if (auto* wp = dynamic_cast<juce::AudioProcessorParameterWithID*> (prm); wp != nullptr && wp->paramID.startsWith ("l") && juce::CharacterFunctions::isDigit (wp->paramID[1]))
            if (std::abs (prm->getValue() - prm->getDefaultValue()) > 1.0e-4f)
                lv << wp->paramID << "=" << juce::String (getParam (wp->paramID), 3).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") << ",";
    r.add (lv);
    // padsen: inbyggt ljud (eller tomt om det är ditt eget) och padens rattar
    juce::String pads = "D";
    for (int p = 0; p < kPads; ++p)
    {
        const auto info = getPad (p);
        const auto src = info.sample != nullptr ? info.sample->source : juce::String();
        pads << (src.startsWith ("builtin:") ? src.substring (8) : juce::String()) << "|"
             << juce::String (getParam (padId (p, "pitch")), 2) << "|" << juce::String (getParam (padId (p, "decay")), 2) << "|"
             << (int) getParam (padId (p, "rev")) << "|" << juce::String (getParam (padId (p, "vol")), 1) << "|" << juce::String (getParam (padId (p, "pan")), 2);
        if constexpr(kIsXL)for(auto* id:{"sourceMode","hybridMix","hybridBody","hybridStrike","hybridColour","hybridDecay"})pads<<"|"<<juce::String(getParam(padId(p,id)),3);
        if(info.alias.isNotEmpty())pads<<"|A="<<info.alias;
        pads<<";";
    }
    r.add (pads);
    const auto pat = getPattern();
    for (int l = 0; l < kLanes; ++l) r.add ("L" + laneToString (pat.lanes[(size_t) l]));
    juce::MemoryOutputStream mo;
    {
        juce::GZIPCompressorOutputStream gz (mo, 9);
        const auto txt = r.joinIntoString ("\n");
        gz.write (txt.toRawUTF8(), txt.getNumBytesAsUTF8());
    }
    auto b64 = juce::Base64::toBase64 (mo.getData(), mo.getDataSize());
    return (kIsSmidet ? "SMIDET:" : "BETONG:") + b64.replaceCharacter ('+', '-').replaceCharacter ('/', '_').trimCharactersAtEnd ("=");
}

juce::String BetongProcessor::laddaKod (const juce::String& text)
{
    auto t = text.removeCharacters (" \t\r\n");
    const juce::String pre = kIsSmidet ? "SMIDET:" : "BETONG:";
    const int at = t.indexOf (pre);
    if (at < 0) return juce::String::fromUTF8 ("Ingen kod hittades. Den börjar med ") + pre;
    t = t.substring (at + pre.length()).upToFirstOccurrenceOf ("BETONG:", false, false).upToFirstOccurrenceOf ("SMIDET:", false, false);
    t = t.replaceCharacter ('-', '+').replaceCharacter ('_', '/');
    while (t.length() % 4 != 0) t << "=";
    juce::MemoryOutputStream raw;
    if (! juce::Base64::convertFromBase64 (raw, t) || raw.getDataSize() < 10) return juce::String::fromUTF8 ("Koden är trasig");
    juce::MemoryInputStream mi (raw.getData(), raw.getDataSize(), false);
    juce::GZIPDecompressorInputStream gz (mi);
    const auto txt = gz.readEntireStreamAsString();
    juce::StringArray r; r.addLines (txt);
    if (r.size() < 5 + kLanes) return juce::String::fromUTF8 ("Koden är trasig");

    pushUndo();
    juce::String svar;
    const auto kit = r[0].substring (1), fx = r[1].substring (1);
    int ki = -1, fi = -1;
    for (int i = 0; i < kNumKits; ++i) if (juce::String::fromUTF8 (kKits[i].name) == kit) ki = i;
    for (int i = 0; i < kNumFx; ++i) if (juce::String::fromUTF8 (kFx[i].name) == fx) fi = i;
    if (ki >= 0) applyKit (ki);
    else for(int i=0;i<kNumLegacyKits;++i)if(juce::String::fromUTF8(legacyKits[i].name)==kit){
        // Existing compact codes used the old kit as fallback for custom pad slots.
        // Explicit stored builtin IDs below always take precedence.
        for(int p=0;p<kPads;++p)if(auto* n=legacyKits[i].pads[p])loadBuiltInToPad(p,n);
        currentKit=kit;break;
    }
    int egna = 0;
    {
        const auto pads = juce::StringArray::fromTokens (r[4].substring (1), ";", "");
        for (int p = 0; p < kPads && p < pads.size(); ++p)
        {
            const auto f = juce::StringArray::fromTokens (pads[p], "|", "");
            if (f.size() < 6) continue;
            if (f[0].isNotEmpty() && builtIn->get (f[0]) != nullptr) loadBuiltInToPad (p, f[0]);
            else if (ki < 0) ++egna;
            setParam (padId (p, "pitch"), f[1].getFloatValue()); setParam (padId (p, "decay"), f[2].getFloatValue());
            setParam (padId (p, "rev"), (float) f[3].getIntValue()); setParam (padId (p, "vol"), f[4].getFloatValue());
            setParam (padId (p, "pan"), f[5].getFloatValue());
            if constexpr(kIsXL){int j=6;for(auto* id:{"sourceMode","hybridMix","hybridBody","hybridStrike","hybridColour","hybridDecay"}){const auto pid=padId(p,id);if(j<f.size())setParam(pid,f[j].getFloatValue());else if(auto* param=apvts.getParameter(pid))param->setValueNotifyingHost(param->getDefaultValue());++j;}}
            for(int j=6;j<f.size();++j)if(f[j].startsWith("A=")){setPadAlias(p,f[j].substring(2));break;}


        }
    }
    if (egna > 0) svar = juce::String::fromUTF8 (" (") + juce::String (egna) + juce::String::fromUTF8 (" egna ljud fanns inte, dina behålls)");
    if (fi >= 0) applyFx (fi);
    else for(int i=0;i<kNumLegacyFx;++i)if(juce::String::fromUTF8(legacyFx[i].name)==fx){currentFx=fx;break;}
    for (int line : { 2, 3 })
    {
        if (line == 3)   // spårens rattar: först grundläge, sedan det som står i koden
            for (auto* prm : getParameters())
                if (auto* wp = dynamic_cast<juce::AudioProcessorParameterWithID*> (prm); wp != nullptr && wp->paramID.startsWith ("l") && juce::CharacterFunctions::isDigit (wp->paramID[1]))
                    prm->setValueNotifyingHost (prm->getDefaultValue());
        for (auto& kv : juce::StringArray::fromTokens (r[line].substring (1), ",", ""))
        {
            const auto id = kv.upToFirstOccurrenceOf ("=", false, false);
            if (id.isNotEmpty() && kv.containsChar ('=') && apvts.getParameter (id) != nullptr) setParam (id, kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
        }
    }
    betong::Pattern p;
    for (int l = 0; l < kLanes; ++l) laneFromString (p.lanes[(size_t) l], r[5 + l].substring (1));
    setPattern (p);
    currentKit = ki >= 0 ? kit : juce::String::fromUTF8 ("Från kod");
    currentFx = fi >= 0 ? fx : juce::String::fromUTF8 ("Från kod");
    currentPatternName = juce::String::fromUTF8 ("Från kod");
    ++stateVersion;
    return juce::String::fromUTF8 ("Koden är laddad") + svar;
}

juce::Result BetongProcessor::exportBank(const juce::File& dir) {
    if(dir.exists())return juce::Result::fail("Choose a new bank folder; existing folders are never overwritten.");
    if(!dir.createDirectory().wasOk())return juce::Result::fail("Cannot create bank folder.");
    auto assets=dir.getChildFile("Samples"); if(!assets.createDirectory().wasOk())return juce::Result::fail("Cannot create Samples.");
    auto tree=buildState();auto pads=tree.getChildWithName("PADS");
    for(int p=0;p<pads.getNumChildren();++p){auto pad=pads.getChild(p);for(int layer=0;layer<=pad.getNumChildren();++layer){auto node=layer==0?pad:pad.getChild(layer-1);auto source=node.getProperty("source").toString();
        if(source.isEmpty()||source.startsWith("builtin:"))continue;
        if(!juce::File::isAbsolutePath(source))return juce::Result::fail("Missing source: "+source);
        juce::File original(source); if(!original.existsAsFile())return juce::Result::fail("Missing source: "+original.getFileName());
        auto dest=assets.getChildFile(juce::String(p+1)+"-"+juce::String(layer+1)+original.getFileExtension());if(dest.exists()||!original.copyFileTo(dest))return juce::Result::fail("Cannot copy sample.");
        node.setProperty("source","bank:"+dest.getFileName(),nullptr);
    }}
    auto xml=tree.createXml();if(!xml||!xml->writeTo(dir.getChildFile("BETONG.xml")))return juce::Result::fail("Cannot write preset bank.");
    return juce::Result::ok();
}
juce::Result BetongProcessor::importBank(const juce::File& dir) {
    auto manifest=dir.getChildFile("BETONG.xml");if(!manifest.existsAsFile()||manifest.isSymbolicLink()||manifest.getSize()>2*1024*1024)return juce::Result::fail("Invalid bank manifest.");
    const auto manifestText=manifest.loadFileAsString();
    // Portable banks are untrusted XML. Never resolve a DTD or external entity
    // (JUCE XmlDocument(File) can resolve SYSTEM references from a FileInputSource).
    if(manifestText.getNumBytesAsUTF8()>2*1024*1024||manifestText.containsIgnoreCase("<!DOCTYPE")||manifestText.containsIgnoreCase("<!ENTITY"))return juce::Result::fail("External XML definitions are not permitted in BETONG banks.");
    auto xml=juce::XmlDocument::parse(manifestText);if(!xml)return juce::Result::fail("Invalid XML.");auto tree=juce::ValueTree::fromXml(*xml);
    if(!tree.hasType(apvts.state.getType())||tree.getChildWithName("PADS").getNumChildren()>kPads||tree.getChildWithName("PADS").getNumChildren()<16)return juce::Result::fail("Incorrect BETONG bank.");
    auto assets=dir.getChildFile("Samples");if(assets.isSymbolicLink())return juce::Result::fail("Invalid sample folder.");
    auto pads=tree.getChildWithName("PADS");for(int p=0;p<pads.getNumChildren();++p){auto pad=pads.getChild(p);if(pad.getNumChildren()>(kIsXL?3:0))return juce::Result::fail("Unsupported bank layers.");for(int layer=0;layer<=pad.getNumChildren();++layer){auto node=layer==0?pad:pad.getChild(layer-1);auto src=node.getProperty("source").toString();if(src.isEmpty())continue;
        if(src.startsWith("builtin:")){if(!builtIn->hasName(src.substring(8)))return juce::Result::fail("Unknown factory sample.");continue;}
        if(!src.startsWith("bank:"))return juce::Result::fail("Nonportable sample path.");const auto n=src.substring(5);
        if(n.isEmpty()||n.containsAnyOf("/\\:")||n=="."||n=="..")return juce::Result::fail("Invalid relative sample path.");
        auto f=assets.getChildFile(n);if(!f.existsAsFile()||f.isSymbolicLink()||!f.isAChildOf(assets)||f.getSize()>100*1024*1024||!loadSampleFile(f,formats))return juce::Result::fail("Missing or invalid bank sample.");
        node.setProperty("source",f.getFullPathName(),nullptr);
    }}
    pushUndo();restoreState(tree);return juce::Result::ok();
}

void BetongProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = buildState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BetongProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        restoreState (juce::ValueTree::fromXml (*xml));
}

void BetongProcessor::timerCallback()
{
    { const juce::SpinLock::ScopedLockType guard (padLock);
      graveyard.erase(std::remove_if(graveyard.begin(),graveyard.end(),[this](const SamplePtr& p){
        for (auto& slot : audioPads) if (slot.sample == p.get()) return false;
        for(auto& layers:audioLayers)for(auto& slot:layers)if(slot.sample==p.get())return false;
        for (auto& v : voiceUses) if (v.load(std::memory_order_acquire) == p.get()) return false;
        return true;
      }),graveyard.end()); }
    // NAV öppnas här (aldrig i ljudtråden), bara när knappen är på
    if (pNav->load() > 0.5f && ! nav.isOpen() && ! navTried) { navTried = true; navReady.store (nav.open()); }
    if (pNav->load() < 0.5f) navTried = false;
}

//==============================================================================
// POLY: varje trumspår får sin egen längd efter roll. Kicken 16, hats 15, clap/rim 13, perc 11 och 13 ...
// Spåren glider isär och möts igen först efter hundratals takter, men kicken håller golvet.
void BetongProcessor::polyLengths()
{
    pushUndo();
    int percCount = 0;
    for (int li = 0; li < kLanes; ++li)
    {
        const auto pad = getPattern().lanes[(size_t) li].pad;
        const auto role = (li == 0 && pad <= 1) ? motor::Kick : motor::roleOf (pad);
        int len = 16;
        switch (role)
        {
            case motor::Hat: case motor::OpenHat: len = 15; break;
            case motor::Clap: len = 13; break;
            case motor::Perc: len = (percCount++ % 2) == 0 ? 11 : 13; break;
            default: len = 16; break;
        }
        editLane (li, [len] (Lane& l) { if (! l.lock) l.length = len; });
    }
    ++stateVersion;
}

// DICE // POCKET: nytt släp, tröghet och interlock, egna släp-faktorer per spår och nya
// polyrytmiska längder. Alltid inom ramar som svänger, aldrig så det spårar ur. Ångra tar tillbaka.
void BetongProcessor::dicePocket()
{
    pushUndo();
    juce::Random rng;
    auto range = [&] (float lo, float hi) { return lo + (hi - lo) * rng.nextFloat(); };
    setParam ("pocket", range (6.0f, 24.0f));
    setParam ("troghet", range (0.3f, 0.85f));
    setParam ("humanize", range (0.6f, 2.2f));
    setParam ("interlock", range (0.2f, 0.8f));
    setParam ("mratchet", rng.nextFloat() < 0.6f ? range (0.04f, 0.25f) : 0.0f);
    setParam ("vdecay", range (0.3f, 0.85f));
    setParam ("tapeglue", range (0.1f, 0.55f));
    for (int l = 0; l < kLanes; ++l) setParam (laneId (l, "drag"), range (0.5f, 1.6f));

    static const int sets[][4] = { { 15, 13, 11, 16 }, { 16, 15, 13, 11 }, { 15, 11, 13, 16 }, { 13, 15, 11, 16 } };
    const auto& pick = sets[rng.nextInt (4)];
    int perc = 0, elevens = 0;
    for (int li = 0; li < kLanes; ++li)
    {
        const auto pad = getPattern().lanes[(size_t) li].pad;
        const auto role = (li == 0 && pad <= 1) ? motor::Kick : motor::roleOf (pad);
        if (role == motor::Kick || motor::isTonal (role) || role == motor::Fx) continue;
        int len = role == motor::Hat || role == motor::OpenHat ? pick[0] : role == motor::Clap ? pick[1] : pick[2 + (perc++ % 2)];
        if (len == 11 && ++elevens > 1) len = 13;   // högst ett spår på 11
        const int rot = rng.nextInt (len);
        editLane (li, [len, rot] (Lane& l)
        {
            if (l.lock) return;
            l.length = len;
            if (l.euclid) l.rotate = rot;
        });
    }
    ++stateVersion;
}

juce::AudioProcessorEditor* BetongProcessor::createEditor() { return new BetongEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BetongProcessor(); }

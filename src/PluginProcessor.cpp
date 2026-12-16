#include "PluginProcessor.h"
#include "Rytmbank.h"
#include "PluginEditor.h"
#include "Presets.h"
#include <cstring>
#if BETONG_XL
 #include "Licens.h"
#endif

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
constexpr int kDefaultLanePads[kLanes] = { 0, 2, 3, 4, 6, 8, 12, 13 };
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
    c ("morphTo", "Morf mot scen", { "A", "B", "C", "D" }, 1);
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
   #if BETONG_XL
    // BETONG XL: syntrösten per pad (sist, så att allt annat har samma plats som i BETONG)
    {
        StringArray engines;
        for (int e = 0; e < betong::xl::kNumEngines; ++e) engines.add (String::fromUTF8 (betong::xl::engineName (e)));
        for (int p = 0; p < kPads; ++p)
        {
            const String n = "Pad " + String (p + 1) + " ";
            c (BetongProcessor::padId (p, "eng"), n + "syntmotor", engines, betong::xl::kDefaultEngine[p]);
            f (BetongProcessor::padId (p, "blend"), n + "blend", { 0.0f, 1.0f }, 0.0f);
            f (BetongProcessor::padId (p, "ton"), n + "ton", { -12.0f, 12.0f, 0.01f }, betong::xl::kDefaultTon[p], Unit::Semi);
            f (BetongProcessor::padId (p, "kar"), n + String::fromUTF8 ("karaktär"), { 0.0f, 1.0f }, 0.5f);
            f (BetongProcessor::padId (p, "len"), n + String::fromUTF8 ("längd"), { 0.0f, 1.0f }, 0.5f);
            c (BetongProcessor::padId (p, "smode"), n + String::fromUTF8 ("sampelläge"),
               StringArray { "KLASSISK", "FAS-WARP", "KLONARE", "KORN" }, 0);
            f (BetongProcessor::padId (p, "sdjup"), n + "sampel djup", { 0.0f, 1.0f }, 0.5f);
            f (BetongProcessor::padId (p, "sstorl"), n + "sampel storlek", { 0.0f, 1.0f }, 0.5f);
        }
    }
    // TID + KRYP (samma motor som KUGGE)
    for (int i = 0; i < 16; ++i) f ("tidsteg" + String (i), "TID " + String (i + 1), { 0.0f, 1.0f }, 0.5f);
    b ("tidpa", String::fromUTF8 ("TID PÅ"), false);
    // EGNA UTGÅNGAR: spåren går till sina egna bussar bara när den här är på. Många DAW:ar slår på alla
    // bussar själva när pluginet laddas, och då försvann ljudet ur huvudutgången.
    b ("egnaut", String::fromUTF8 ("EGNA UTGÅNGAR"), false);
    f ("kryp", "KRYP", { 0.0f, 1.0f }, 0.0f);
   #endif
    lab::add(layout);
    return layout;
}

//==============================================================================
BetongProcessor::BetongProcessor()
    : AudioProcessor (makeBuses()),
      apvts (*this, nullptr, "BETONG", createLayout())
{
    rack.bind(apvts);
   #if BETONG_XL
    #if BETONG_TEST_UNLOCKED
    licens::upplast().store (true);   // bara testverktygen
    #else
    licens::kontrollera();            // BETONG XL kräver en nyckel: finns en giltig sparad?
    #endif
   #endif
    formats.registerBasicFormats();

    juce::PropertiesFile::Options opts;
    opts.applicationName = "settings";
    opts.folderName = BETONG_PRODUCT_NAME;   // varje maskin har sina egna inställningar och mappar
    opts.filenameSuffix = ".xml";
    opts.osxLibrarySubFolder = "Application Support";
    settings = std::make_unique<juce::PropertiesFile> (opts);

    auto raw = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };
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
   #if BETONG_XL
    for (int p = 0; p < kPads; ++p)
        xp[(size_t) p] = { raw (padId (p, "eng")), raw (padId (p, "blend")), raw (padId (p, "ton")),
                           raw (padId (p, "kar")), raw (padId (p, "len")),
                           raw (padId (p, "smode")), raw (padId (p, "sdjup")), raw (padId (p, "sstorl")) };
    for (int i = 0; i < 16; ++i) pTidSteg[(size_t) i] = raw ("tidsteg" + juce::String (i));
    pTidPa = raw ("tidpa"); pKryp = raw ("kryp"); pEgnaUt = raw ("egnaut");
   #endif

    // Startläge: rena grundkitet, grundmönstret och fuktigt betonggolv
    auto findIndex = [] (auto& table, int count, const char* name)
    {
        for (int i = 0; i < count; ++i) if (juce::String::fromUTF8 (table[i].name) == juce::String::fromUTF8 (name)) return i;
        return 0;
    };
    // BETONG ska låta fett från första sekunden: ett mörkt, rullande kit och motorn igång.
    applyKit (findIndex (kKits, kNumKits, kIsSmidet ? "Smedjan" : (kIsXl ? "XL Hybridtunnel" : "Rullande Tunnel")));
    applyPattern (findIndex (kPatterns, kNumPatterns, kIsSmidet ? BETONG_DEFAULT_PATTERN : "Rullande Tunnel"));
    applyFx (findIndex (kFx, kNumFx, kIsSmidet ? "Smedjeglöd" : "Tunnelpump"));
    if (! kIsSmidet)
    {
        const auto& pr = betong::motor::kPresets[1];   // Plastik-drift: fri form, ändlösa vågor
        setParam ("mForm", (float) pr.form);
        setParam ("mMove", pr.move); setParam ("mDepth", pr.depth); setParam ("mChaos", pr.chaos);
        setParam ("mFilt", pr.filt); setParam ("mDub", pr.dub); setParam ("mPump", pr.pump); setParam ("mFeel", pr.feel);
        setParam ("mOn", 1.0f);
        setParam ("liv", 0.3f);
        // ett byggsätt som börjar starkt, olika för varje ny BETONG
        static const int starka[] = { betong::motor::PlanPendel, betong::motor::PlanHartDirekt, betong::motor::PlanBrandvagg, betong::motor::PlanHypnos };
        setParam ("mPlan", (float) starka[juce::Random::getSystemRandom().nextInt (4)]);
        setParam ("mVari", 0.55f);
    }
    // en ny maskin svänger direkt: lagom släp, tröghet och interlock. Sparade projekt ersätter detta.
    for (auto [id, v] : { std::pair<const char*, float> { "pocket", 14.0f }, { "troghet", 0.55f }, { "humanize", 1.5f },
                          { "interlock", 0.4f }, { "mratchet", 0.08f }, { "vdecay", 0.5f }, { "tapeglue", 0.3f } })
        setParam (id, v);

    startTimerHz (1);
}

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

juce::AudioProcessor::BusesProperties BetongProcessor::makeBuses()
{
    auto b = BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true);
   #if BETONG_XL
    // XL: EGNA UTGÅNGAR, en stereobuss per spår. Av från början; slås på i DAW:n.
    for (int i = 0; i < betong::kLanes; ++i)
        b = b.withOutput (juce::String::fromUTF8 ("Spår ") + juce::String (i + 1), juce::AudioChannelSet::stereo(), false);
   #endif
    return b;
}

bool BetongProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
   #if BETONG_XL
    for (int b = 1; b < layouts.outputBuses.size(); ++b)
    {
        const auto& set = layouts.outputBuses.getReference (b);
        if (! set.isDisabled() && set != juce::AudioChannelSet::stereo()) return false;
    }
   #endif
    return true;
}

//==============================================================================
void BetongProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = juce::jmax (32, samplesPerBlock);
    midiOutBuf.ensureSize (4096);
    midiQueueN = 0;
    colourBus.prepare(sr,maxBlock);
    align.setSize(2*kLanes,colourBus.latency+1);align.clear();alignAt=0;
    hits.setSize(kBuses,maxBlock); padTriggers.setSize(kPads,maxBlock);
    std::fill_n(alternation,16,0u);
    drums={}; sweepClock=0; temperature=0;
    for (auto& b : laneBufs) b.setSize (2, maxBlock);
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
    sideLp.setCutoff (120.0f, sr);
    for (auto& v : voices) v.s = nullptr;
   #if BETONG_XL
    for (auto& v : xlVoices) v.active = false;
    brakeRing.setSize (2, (int) (sr * 4.0) + 8); brakeRing.clear(); brakeW = 0; braking = false; brakeMix = 0.0f;
    loopLenActive = 0; perfDive = 0.0f; rollTicks.fill (0);
   #endif
    pumpBuf.assign ((size_t) maxBlock, 1.0f);
    glueBuf.assign ((size_t) maxBlock, 1.0f);
    throwEnv.fill (0.0f);
    pumpEnv = 0.0f;
    setLatencySamples (colourBus.latency + juce::roundToInt (chains[0].getLatency()));
}

//==============================================================================
// Pads och röster

BetongProcessor::PadInfo BetongProcessor::getPad (int pad) const
{
    PadInfo info;
    info.sample = padOwners[(size_t) pad];
    info.start = padSlots[(size_t) pad].start.load();
    info.end = padSlots[(size_t) pad].end.load();
    return info;
}

void BetongProcessor::setPad (int pad, SamplePtr s, int start, int end)
{
    if (! juce::isPositiveAndBelow (pad, kPads)) return;
    const int len = s ? s->data.getNumSamples() : 0;
    start = start < 0 ? 0 : juce::jlimit (0, juce::jmax (0, len - 1), start);
    end = end < 0 ? len : juce::jlimit (start + 1, juce::jmax (start + 1, len), end);

    auto& slot = padSlots[(size_t) pad];
    // ordningen spelar roll: först område, sedan pekaren (ljudtråden läser pekaren först)
    slot.sample.store (nullptr);
    slot.start.store (start);
    slot.end.store (end);
    slot.sample.store (s.get());

    if (padOwners[(size_t) pad] && padOwners[(size_t) pad] != s)
        graveyard.push_back ({ padOwners[(size_t) pad], juce::Time::getMillisecondCounter() });
    padOwners[(size_t) pad] = std::move (s);
    ++stateVersion;
}

void BetongProcessor::setPadRange (int pad, int start, int end)
{
    auto info = getPad (pad);
    if (info.sample) setPad (pad, info.sample, start, end);
}

bool BetongProcessor::loadFileToPad (int pad, const juce::File& file)
{
    auto s = loadSampleFile (file, formats);
    if (! s) return false;
    setPad (pad, s);
    return true;
}

void BetongProcessor::loadBuiltInToPad (int pad, const juce::String& name)
{
    if (auto s = builtIn->get (name)) setPad (pad, s);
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

void BetongProcessor::startVoice (int pad, int lane, float gain, int offset, bool chokeLane, float semi, int flags, float decayMul, float dark,const betong::Step* locks)
{
    if (midiEmit) emitMidi (pad, lane, gain, offset, semi);
    int swapMode=(int)rack[110+pad*2];
    if((swapMode==1 && (alternation[pad]++&1u)) || (swapMode==2 && gain<.6f) || (swapMode==3 && gain>.85f)){
        int partner=(int)rack[111+pad*2];
        if(padSlots[(size_t)partner].sample.load())pad=partner;
    }
    auto& slot = padSlots[(size_t) pad];
    const Sample* s = slot.sample.load();
   #if BETONG_XL
    // XL: BLEND fördelar slaget mellan sampel och synt (equal power). En tom pad spelar bara synten.
    const int start = s != nullptr ? slot.start.load() : 0;
    const int end = s != nullptr ? juce::jmin (slot.end.load(), s->data.getNumSamples()) : 0;
    const bool hasSample = s != nullptr && end - start >= 4;
    const int hold = perfHold.load();
    const float blend = (hold & HoldSynt) ? 1.0f : (hold & HoldSampel) ? 0.0f : juce::jlimit (0.0f, 1.0f, xp[(size_t) pad].blend->load());
    const bool doSample = hasSample && blend < 0.999f;
    const bool doSynth = blend > 0.001f || ! hasSample;
   #else
    if (s == nullptr) return;
    const int start = slot.start.load();
    const int end = juce::jmin (slot.end.load(), s->data.getNumSamples());
    if (end - start < 4) return;
   #endif

    for (auto& v : voices)
    {
        if (v.s == nullptr || v.releasing) continue;
        // ett spår är monofoniskt (snyggt för bas och acid); hats chokar varandra (pad 3 och 4)
        const bool hatChoke = pad == 2 && v.pad == 3; // stängd hat tystar öppen
        if ((chokeLane && v.lane == lane && lane < kLanes) || hatChoke || v.pad == pad)
        {
            v.releasing = true;
            v.releaseAt=offset;
            v.fadeStep = 1.0f / (float) (0.004 * sr);
        }
    }
   #if BETONG_XL
    for (auto& v : xlVoices)
    {
        if (! v.active || v.releasing) continue;
        const bool hatChoke = pad == 2 && v.pad == 3;
        if ((chokeLane && v.lane == lane && lane < kLanes) || hatChoke || v.pad == pad)
        {
            v.releasing = true;
            v.releaseAt=offset;
            v.fadeStep = 1.0f / (float) (0.004 * sr);
        }
    }
    if (doSynth)
    {
        const float sg = hasSample ? std::sin (blend * juce::MathConstants<float>::halfPi) : 1.0f;
        startSynthVoice (pad, lane, gain * sg, offset, semi, decayMul, (flags & 2) ? juce::jmax (dark, 0.0f) : dark,locks);
    }
    if (! doSample)
    {
        padHits[(size_t) pad].fetch_add (1);
        return;
    }
    gain *= std::cos (blend * juce::MathConstants<float>::halfPi);
   #endif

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
    v.s = s; v.start = start; v.end = end; v.pad = pad; v.lane = lane;
    v.inc = std::exp2 (semis / 12.0) * s->sampleRate / sr * (reverse ? -1.0 : 1.0);
    v.pos = reverse ? (double) end - 1.001 : (double) start;
    v.gain = gain * juce::Decibels::decibelsToGain (prm.vol->load(), -30.0f);
    {
        const float pan = prm.pan->load();
        v.gl = std::cos ((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f) * 1.4142f;
        v.gr = std::sin ((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f) * 1.4142f;
    }
    v.delay = juce::jmax(0,offset);
    v.hit=juce::jlimit(.05f,1.f,gain);
    v.dac=(int)rack[30+5*pad];
    v.converter.prepare(v.dac,(float)sr);
    const double tolerance=std::sin(13.547*(pad+1));
    v.inc*=std::exp2(rack[3]*(.045*tolerance+.035*std::sin(temperature+pad))/12);
    v.gain*=(float)(1+.042*rack[3]*tolerance);
    v.amp = 1.0f; v.fade = 1.0f; v.releasing = false;
    v.decayCoef = decay >= 0.999f ? 1.0f
                                  : std::exp (-1.0f / (float) ((0.015 * std::pow (250.0, (double) decay)) * sr * decayMul));
    if (decay >= 0.999f && decayMul < 0.999f)   // FRIKTION: även ett ljud utan decay kan bli kortare (spökslag)
        v.decayCoef = std::exp (-1.0f / (float) (0.35 * decayMul * sr));
    if (flags & 2) v.decayCoef = std::exp (-1.0f / (float) (0.025 * sr)); // glitch: avhugget slag
    // FRIKTION: spökslag blir mörkare (en enkel lågpass runt 2 kHz)
    v.dark = juce::jlimit (0.0f, 1.0f, dark);
    v.lpC = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * 2000.0f / (float) sr);
    if(locks){
        constexpr float times[]{0,30,80,180,450}, tones[]{0,400,1200,3000,8000}, boosts[]{1,1.413f,2,4,8};
        if(locks->decayLock)v.decayCoef=std::exp(-1000.f/((float)sr*times[locks->decayLock]));
        if(locks->toneLock){v.dark=1;v.lpC=metal::coeff(tones[locks->toneLock],(float)sr);}
        v.boost=boosts[locks->driveLock];
    }
    v.lpL = v.lpR = 0.0f;
    v.samplesLeft = (int64_t) (sr * 40.0);
    // börjar slicen mitt i ljudet (eller baklänges) tonas den in på 1 ms mot klick
    v.att = (start > 0 || reverse) ? 0.0f : 1.0f;
    v.attStep = 1.0f / (float) juce::jmax (1.0, 0.001 * sr);
    // och tonas ut de sista 3 ms före gränsen (viktigt baklänges: där slutar ljudet i själva slaget)
    v.edge = juce::jmax (1.0, juce::jmin (0.003 * s->sampleRate, (double) (end - start) * 0.25));
   #if BETONG_XL
    {
        const auto& x = xp[(size_t) pad];
        v.smode = juce::jlimit (0, 3, (int) x.smode->load());
        const double depth = juce::jlimit (0.0f, 1.0f, x.sdjup->load());
        const double size = juce::jlimit (0.0f, 1.0f, x.sstorl->load());
        const double srcSr = s->sampleRate, len = (double) (end - start);
        if (v.smode == 1)        // FAS-WARP: läshuvudet svajar i ljudfrekvens, ger metalliskt grus
        {
            const double fw = 2000.0 * std::pow (25.0 / 2000.0, size);   // STORLEK: 2 kHz ner till 25 Hz
            v.wInc = juce::MathConstants<double>::twoPi * fw / sr;
            v.wDepth = depth * depth * 90.0 * srcSr / 48000.0 * std::sqrt (std::abs (v.inc));
            v.wPh = 0.0;
        }
        else if (v.smode == 2)   // KLONARE: början av ljudet upprepas 2-8 gånger, sedan spelar resten
        {
            v.cSeg = juce::jmin (len * 0.5, (0.008 + std::pow (size, 1.5) * 0.15) * srcSr);
            v.cLeft = 1 + juce::roundToInt (depth * 7.0);
            v.cBase = v.pos; v.cOff = 0.0; v.cFirst = true;
            v.cFade = juce::jmax (1.0, juce::jmin (0.0015 * srcSr, v.cSeg * 0.2));
        }
        else if (v.smode == 3)   // KORN: korn som sträcker ut ljudet utan att ändra tonhöjden
        {
            v.gLen = juce::jmax (32.0, juce::jmin (len, (0.012 + std::pow (size, 1.5) * 0.2) * srcSr));
            v.gSpeed = v.inc * (1.0 - 0.97 * depth);
            v.gSpray = depth * 0.5 * v.gLen;
            v.gSrc = v.pos;
            v.gPh[0] = 0.0; v.gPh[1] = 0.0; v.gStart[0] = v.pos; v.gStart[1] = v.pos;
            v.gOn[0] = true; v.gOn[1] = false; v.gFirst = true;
            v.gRng = xlSeed = xlSeed * 1664525u + 1013904223u;
        }
    }
   #endif
    *target = v;
    padHits[(size_t) pad].fetch_add (1);
}

void BetongProcessor::renderVoices (int numSamples)
{
    hits.clear(); padTriggers.clear();
    temperature=std::fmod(temperature+.45*numSamples/sr,6.28318530718);
    for (auto& v : voices)
    {
        if (v.s == nullptr) continue;
        int release=v.releaseAt;
        v.releaseAt=std::max(0,v.releaseAt-numSamples);
        auto& out = laneBufs[(size_t) v.lane];
        float* oL = out.getWritePointer (0);
        float* oR = out.getWritePointer (1);
        const float* inL = v.s->data.getReadPointer (0);
        const float* inR = v.s->data.getNumChannels() > 1 ? v.s->data.getReadPointer (1) : inL;
        const int lo = v.start, hi = v.end - 1;

        if (v.delay >= numSamples) { v.delay -= numSamples; continue; } // svaj: slaget kommer i ett senare block
       #if BETONG_XL
        if(v.fresh){
            v.fresh=false;
            auto& trigger=hits.getWritePointer(v.lane)[v.delay];
            trigger=std::max(trigger,v.hit);
            padTriggers.setSample(v.pad,v.delay,v.gain);
            routes[(size_t)v.pad]=v.lane;
        }
        if (v.smode != 0) { renderModeVoice (v, oL, oR, numSamples,release); v.delay = 0; continue; }
       #endif
        for (int i = v.delay; i < numSamples; ++i)
        {
            const int idx = (int) std::floor (v.pos);
            if (idx < lo || idx > hi || v.samplesLeft-- <= 0) { v.s = nullptr; break; }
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
            float l = herm (inL[i0], inL[idx], inL[i2], inL[i3]);
            float r = herm (inR[i0], inR[idx], inR[i2], inR[i3]);
            if(v.dac==1 && std::abs(v.inc)>1.001){
                double limit=.95/std::abs(v.inc), sum=0, left=0,right=0;
                for(int j=-11;j<=12;++j){
                    double x=j-fr, angle=3.14159265359*x;
                    double w=(std::abs(x)<1.e-7?limit:std::sin(angle*limit)/angle)*(.5+.5*std::cos(angle/12));
                    int at=juce::jlimit(lo,hi,idx+j);
                    sum+=w; left+=inL[at]*w; right+=inR[at]*w;
                }
                l=(float)(left/sum); r=(float)(right/sum);
            } else if(v.dac>=2) v.converter.tick(l,r);
            if (v.dark > 0.0f)
            {
                v.lpL += (l - v.lpL) * v.lpC; v.lpR += (r - v.lpR) * v.lpC;
                l += (v.lpL - l) * v.dark; r += (v.lpR - r) * v.dark;
            }

            if(v.boost>1){
                l=fastTanh(l*v.boost)/std::sqrt(v.boost);
                r=fastTanh(r*v.boost)/std::sqrt(v.boost);
            }
            // mjuk start och mjukt slut mot klick
            float edgeG = v.att;
            if (v.att < 1.0f) v.att = juce::jmin (1.0f, v.att + v.attStep);
            {
                const double rem = v.inc >= 0.0 ? (double) hi - v.pos : v.pos - (double) lo;
                if (rem < v.edge) edgeG *= (float) juce::jmax (0.0, rem / v.edge);
            }
            const float g = v.gain * v.amp * v.fade * edgeG;
            oL[i] += l * g * v.gl;
            oR[i] += r * g * v.gr;

            v.pos += v.inc;
            v.amp *= v.decayCoef;
            if (v.releasing && i>=release) { v.fade -= v.fadeStep; if (v.fade <= 0.0f) { v.s = nullptr; break; } }
            if (v.amp < 0.0001f) { v.s = nullptr; break; }
        }
        v.delay = 0;
    }
   #if BETONG_XL
    renderSynthVoices (numSamples);
   #endif
    for(int p=0;p<kPads;++p){
        auto& drum=drums[(size_t)p];
        if(!drum.type && rack[31+5*p]<.5f)continue;
        auto& dest=laneBufs[(size_t)routes[(size_t)p]];
        auto* trig=padTriggers.getReadPointer(p);
        for(int i=0;i<numSamples;++i){
            if(trig[i]>0)drum.hit(p,trig[i],(float)sr,rack);
            float y=drum.tick();
            dest.addSample(0,i,y);dest.addSample(1,i,y);
        }
    }
}

#if BETONG_XL
void BetongProcessor::startSynthVoice (int pad, int lane, float gain, int offset, float semi, float decayMul, float dark,const betong::Step* locks)
{
    xl::SynthVoice* target = nullptr;
    for (auto& v : xlVoices) if (! v.active) { target = &v; break; }
    if (target == nullptr)   // alla upptagna: ta den svagaste
    {
        target = &xlVoices[0];
        for (auto& v : xlVoices) if (v.amp * v.gain * v.fade < target->amp * target->gain * target->fade) target = &v;
    }
    const auto& prm = pp[(size_t) pad];
    const auto& x = xp[(size_t) pad];
    // FRIKTION: kortare och mörkare spökslag gäller synten också (kortare längd, lite mörkare via KARAKTÄR)
    float len = x.len->load();
    if (decayMul < 0.999f) len = juce::jmax (0.0f, len + std::log2 (juce::jmax (0.05f, decayMul)) * 0.25f);
    // padens DECAY (sampelns decay-ratt) kortar synten på samma sätt
    const float padDecay = prm.decay->load();
    if (padDecay < 0.999f) len = juce::jmax (0.0f, len - (1.0f - padDecay) * 0.5f);
    const float kar = juce::jlimit (0.0f, 1.0f, x.kar->load() - dark * 0.3f);
    xlSeed = xlSeed * 1664525u + 1013904223u;
    float wear=rack[3];
    semi+=wear*(.043f*std::sin(12.537f*pad)+.03f*(float)std::sin(temperature+pad));
    len=juce::jlimit(0.f,1.f,len+wear*.018f*std::cos(pad*3.47f));
    target->start ((int) x.eng->load(), (float) sr, prm.pitch->load() + semi, x.ton->load(), kar, len, xlSeed);
    target->pad = pad; target->lane = lane; target->delay = std::max(0,offset);
    target->fresh=true;target->releaseAt=0;
    target->lockEnv=target->lockCoef=target->lockCut=target->lockBoost=1;
    target->prev=target->load=target->lockTone=0;
    target->loadK=metal::coeff(21,(float)sr);target->colour=wear;
    if(locks){
        constexpr float times[]{0,30,80,180,450}, tones[]{0,400,1200,3000,8000}, boosts[]{1,1.413f,2,4,8};
        if(locks->decayLock)target->lockCoef=std::exp(-1000.f/((float)sr*times[locks->decayLock]));
        if(locks->toneLock)target->lockCut=metal::coeff(tones[locks->toneLock],(float)sr);
        target->lockBoost=boosts[locks->driveLock];
    }
    target->gain = gain * 0.8f * juce::Decibels::decibelsToGain (prm.vol->load(), -30.0f);   // 0.8: synten i nivå med samplen
    const float pan = prm.pan->load();
    target->gl = std::cos ((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f) * 1.4142f;
    target->gr = std::sin ((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f) * 1.4142f;
}

// Sampellägena FAS-WARP, KLONARE och KORN. Samma decay, release, mjuka kanter och mörka spökslag
// som det klassiska läget; bara var läshuvudet läser skiljer.
void BetongProcessor::renderModeVoice (Voice& v, float* oL, float* oR, int numSamples,int release)
{
    const float* inL = v.s->data.getReadPointer (0);
    const float* inR = v.s->data.getNumChannels() > 1 ? v.s->data.getReadPointer (1) : inL;
    const int lo = v.start, hi = v.end - 1;
    const double dir = v.inc >= 0.0 ? 1.0 : -1.0;
    auto read = [&] (double p, float& l, float& r)
    {
        p = juce::jlimit ((double) lo, (double) hi, p);
        const int idx = (int) std::floor (p);
        const float fr = (float) (p - idx);
        const int i0 = juce::jmax (lo, idx - 1), i2 = juce::jmin (hi, idx + 1), i3 = juce::jmin (hi, idx + 2);
        auto herm = [fr] (float y0, float y1, float y2, float y3)
        {
            const float c1 = 0.5f * (y2 - y0);
            const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
            const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            return ((c3 * fr + c2) * fr + c1) * fr + y1;
        };
        l = herm (inL[i0], inL[idx], inL[i2], inL[i3]);
        r = herm (inR[i0], inR[idx], inR[i2], inR[i3]);
    };
    auto rnd = [&v]() { v.gRng = v.gRng * 1664525u + 1013904223u; return (double) (v.gRng >> 8) / 8388608.0 - 1.0; };

    for (int i = v.delay; i < numSamples; ++i)
    {
        if (v.pos < lo || v.pos > hi || v.samplesLeft-- <= 0) { v.s = nullptr; break; }
        float l = 0.0f, r = 0.0f;
        if (v.smode == 1)
        {
            read (v.pos + v.wDepth * std::sin (v.wPh), l, r);
            v.wPh += v.wInc; if (v.wPh > juce::MathConstants<double>::twoPi) v.wPh -= juce::MathConstants<double>::twoPi;
            v.pos += v.inc;
        }
        else if (v.smode == 2)
        {
            if (v.cLeft > 0)
            {
                read (v.cBase + v.cOff, l, r);
                const double a = std::abs (v.cOff);
                // korta toningar i varje klons kanter mot klick (inte i allra första anslaget)
                float w = (float) juce::jmin (1.0, (v.cSeg - a) / v.cFade);
                if (! v.cFirst) w = juce::jmin (w, (float) (a / v.cFade));
                l *= w; r *= w;
                v.cOff += v.inc;
                if (std::abs (v.cOff) >= v.cSeg)
                {
                    v.cOff = 0.0; v.cFirst = false;
                    if (--v.cLeft == 0) { v.pos = v.cBase + dir * v.cSeg; v.att = 0.0f; }   // klart: resten av ljudet spelar, tonas in
                }
            }
            else
            {
                read (v.pos, l, r);
                v.pos += v.inc;
            }
        }
        else
        {
            for (int k = 0; k < 2; ++k)
            {
                if (! v.gOn[k]) continue;
                float gl = 0.0f, gr = 0.0f;
                read (v.gStart[k] + dir * v.gPh[k] * v.gLen, gl, gr);
                const double ph = v.gPh[k];
                // första kornet börjar fullt, så att anslaget finns kvar
                const float w = (v.gFirst && k == 0 && ph < 0.5) ? 1.0f : (float) juce::square (std::sin (juce::MathConstants<double>::pi * ph));
                l += gl * w; r += gr * w;
                v.gPh[k] += std::abs (v.inc) / v.gLen;
                if (k == 0 && v.gFirst && ph < 0.5 && v.gPh[0] >= 0.5)
                {
                    v.gOn[1] = true; v.gPh[1] = 0.0; v.gStart[1] = v.gSrc + rnd() * v.gSpray;
                }
                if (v.gPh[k] >= 1.0)
                {
                    v.gPh[k] -= 1.0;
                    if (k == 0) v.gFirst = false;
                    v.gStart[k] = v.gSrc + rnd() * v.gSpray;
                }
            }
            v.gSrc += v.gSpeed;
            v.pos = v.gSrc;
        }

        if(v.dac>=2)v.converter.tick(l,r);
        if(v.boost>1){l=fastTanh(l*v.boost)/std::sqrt(v.boost);r=fastTanh(r*v.boost)/std::sqrt(v.boost);}
        if (v.dark > 0.0f)
        {
            v.lpL += (l - v.lpL) * v.lpC; v.lpR += (r - v.lpR) * v.lpC;
            l += (v.lpL - l) * v.dark; r += (v.lpR - r) * v.dark;
        }
        float edgeG = v.att;
        if (v.att < 1.0f) v.att = juce::jmin (1.0f, v.att + v.attStep);
        if (v.smode != 2 || v.cLeft == 0)
        {
            const double rem = v.inc >= 0.0 ? (double) hi - v.pos : v.pos - (double) lo;
            if (rem < v.edge) edgeG *= (float) juce::jmax (0.0, rem / v.edge);
        }
        const float g = v.gain * v.amp * v.fade * edgeG;
        oL[i] += l * g * v.gl;
        oR[i] += r * g * v.gr;
        v.amp *= v.decayCoef;
        if (v.releasing && i>=release) { v.fade -= v.fadeStep; if (v.fade <= 0.0f) { v.s = nullptr; break; } }
        if (v.amp < 0.0001f) { v.s = nullptr; break; }
    }
}

void BetongProcessor::renderSynthVoices (int numSamples)
{
    for (auto& v : xlVoices)
    {
        if (! v.active) continue;
        int release=v.releaseAt;v.releaseAt=std::max(0,v.releaseAt-numSamples);
        if (v.delay >= numSamples) { v.delay -= numSamples; continue; }
        if(v.fresh){
            v.fresh=false;
            auto& trigger=hits.getWritePointer(v.lane)[v.delay];
            trigger=std::max(trigger,std::min(1.f,v.gain));
            auto& amount=padTriggers.getWritePointer(v.pad)[v.delay];
            amount=std::max(amount,v.gain);routes[(size_t)v.pad]=v.lane;
        }
        auto& out = laneBufs[(size_t) v.lane];
        float* oL = out.getWritePointer (0);
        float* oR = out.getWritePointer (1);
        for (int i = v.delay; i < numSamples; ++i)
        {
            float x=v.tick();
            v.lockTone+=v.lockCut*(x-v.lockTone);
            x=v.lockTone;
            if(v.lockBoost>1)x=fastTanh(x*v.lockBoost)/std::sqrt(v.lockBoost);
            // The XL VCA sags with recent voice energy. Two evaluations soften fast edges.
            if(v.colour>0){
                v.load+=v.loadK*(std::abs(x)-v.load);
                float drive=(1+1.6f*v.colour)/(1+.65f*v.load);
                float bias=.09f*v.colour;
                float y0=fastTanh(.5f*(v.prev+x)*drive+bias);
                float y1=fastTanh(x*drive+bias);
                v.prev=x;
                x+=v.colour*((.5f*(y0+y1)-fastTanh(bias))*.82f-x);
            }
            const float y=x*v.gain*v.fade*v.lockEnv;
            v.lockEnv*=v.lockCoef;
            oL[i] += y * v.gl;
            oR[i] += y * v.gr;
            if (v.releasing && i>=release) { v.fade -= v.fadeStep; if (v.fade <= 0.0f) { v.active = false; break; } }
            if (! v.active) break;
        }
        v.delay = 0;
    }
}

void BetongProcessor::randomHybrid (int pad)
{
    auto& rng = juce::Random::getSystemRandom();
    setParam (padId (pad, "eng"), (float) xl::randomEngineForPad (pad, rng.nextFloat()));
    // oftast en blandning, ibland ren synt, ibland nästan bara sampel
    const float r = rng.nextFloat();
    setParam (padId (pad, "blend"), r < 0.2f ? 1.0f : (r < 0.35f ? 0.15f : 0.3f + rng.nextFloat() * 0.5f));
    setParam (padId (pad, "ton"), (float) (rng.nextInt (13) - 6));
    setParam (padId (pad, "kar"), rng.nextFloat());
    setParam (padId (pad, "len"), 0.25f + rng.nextFloat() * 0.5f);
    // ibland ett sampelläge, oftast klassiskt
    const float m = rng.nextFloat();
    setParam (padId (pad, "smode"), m < 0.6f ? 0.0f : (float) (1 + rng.nextInt (3)));
    setParam (padId (pad, "sdjup"), 0.2f + rng.nextFloat() * 0.6f);
    setParam (padId (pad, "sstorl"), rng.nextFloat());
}

void BetongProcessor::randomHybridAll()
{
    pushUndo();
    for (int p = 0; p < kPads; ++p) randomHybrid (p);
    stateVersion.fetch_add (1);
}
#endif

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
    const double ppqEnd = ppqStart + numSamples / samplesPerBeat;
    const float swing = pSwing->load();
    const bool fill = fillHeld.load() || pFill->load() > 0.5f;
    const float svaj = pSvaj->load();
    float glitch = juce::jmin (1.0f, pGlitch->load() + pHammer->load() * 0.25f);
    if (motorOn) glitch = juce::jmin (1.0f, glitch + motor::glitchBoost (ms, motor::energyAt (ms, ppqStart / 4.0)));
    const double ppqPerMs = bpm / 60000.0;
    const auto fk = readFric();
    uiPpq.store (ppqStart);
   #if BETONG_XL
    betong::tid::Cfg tc;
    for (int i = 0; i < 16; ++i) tc.steg[i] = pTidSteg[(size_t) i]->load();
    tc.pa = pTidPa->load() > 0.5f; tc.kryp = pKryp->load(); tc.fran = krypFran.load (std::memory_order_relaxed);
    const double tidMarg = tc.pa ? 1.6 : 0.0;   // TID kan flytta ett slag drygt en kvartsnot inom takten
   #else
    const double tidMarg = 0.0;
   #endif
    // hur långt bakåt i tiden ett slag kan ha dragits in i det här blocket
    const double maxShiftPpq = fk.any ? fk.maxMs * ppqPerMs + 0.125 + 0.35 : 0.0;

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
       #if BETONG_XL
        if ((perfRoll.load() >> li) & 1) continue;   // PERFORMANCE: rullningen tar över spåret
       #endif
        const bool swingable = (spb % 2) == 0;
        const float laneSw = lp[(size_t) li].swing->load();
        float sw = laneSw >= 0.0f ? laneSw : swing;
        const bool laneMotor = motorOn && ! lane.lock;
        const bool grid = pGrid->load() > 0.5f;
        const auto role = (li == 0 && lane.pad <= 1) ? motor::Kick : motor::roleOf (lane.pad);
        if (laneMotor && ! grid) sw = juce::jlimit (0.0f, 0.75f, sw + motor::swingDrift (ms, ppqStart / 4.0));
        // Fill: clap, snare och toms (pad 5-8) rullar 1/16 med stigande styrka, övriga spår dubblar sina slag.
        const bool fillRoll = fill && li > 0 && lane.pad >= 4 && lane.pad <= 7;
        const bool fillDouble = fill && li > 0 && ! fillRoll;

        const auto first = (juce::int64) std::floor ((ppqStart - maxShiftPpq - tidMarg - (tidMarg > 0 ? 0.02 : 0.0)) * spb) - 1;
        const auto last = (juce::int64) std::floor ((ppqEnd + tidMarg) * spb) + 1; // +1: mikrotiming kan dra nästa slag hit
        for (auto n = juce::jmax ((juce::int64) 0, first); n <= last; ++n)
        {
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
            double t0 = (double) n / spb;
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
            if (! grid) t0 += fh.shiftMs * ppqPerMs;   // GRID: friktionen får forma ljudet men aldrig flytta slaget
           #if BETONG_XL
            // KRYP: spårets timing kryper långsamt (aldrig kicken, inte i GRID)
            if (! grid && role != motor::Kick) t0 += betong::tid::krypMs (tc, li, (juce::int64) std::floor ((double) n / spb / 4.0)) * ppqPerMs;
            const double nom = (double) n / spb, extra = t0 - nom;   // TID flyttar rutnätet, släp och swing följer med
           #endif
            const int rat = ratOverride > 0 ? ratOverride : juce::jlimit (1, 4, (int) st.ratchet);
            for (int k = 0; k < rat; ++k)
            {
                // täta ratchets släpar också mer och mer
               #if BETONG_XL
                const double tk = (tc.pa ? betong::tid::pos (tc, nom + (double) k / (spb * rat)) + extra : t0 + (double) k / (spb * rat))
                                  + (k > 0 && ! grid ? fk.troghet * 4.0 * k * ppqPerMs : 0.0);
               #else
                const double tk = t0 + (double) k / (spb * rat) + (k > 0 && ! grid ? fk.troghet * 4.0 * k * ppqPerMs : 0.0);
               #endif
                if (tk < ppqStart || tk >= ppqEnd) continue;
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
                startVoice (lane.pad, li, gain, offset, true, semiHit, flags, fh.decay, fh.dark,&st);
                if (k == 0)
                {
                    uiDragMs[(size_t) li].store ((float) fh.shiftMs);
                    uiLaneHits[(size_t) li].fetch_add (1);
                    if (fh.ghost) uiGhost[(size_t) li].fetch_add (1);
                    if (fh.ducked) uiDuck[(size_t) li].fetch_add (1);
                }
                if (throwHit) throwEnv[(size_t) li] = 1.0f;
                if (li == 0 && role == motor::Kick && k == 0) kickHitAt = kickHitAt < 0 ? offset : juce::jmin (kickHitAt, offset);
            }
            // MIKRO-RATCHET: slaget studsar 2-3 gånger, snabbare och svagare, som en repig nål eller en sen kvintol
            if (fh.stutter > 0 && ! (st.prob < 100 && h01 (77) * 100.0f >= (float) st.prob))
            {
               #if BETONG_XL
                double tb = tc.pa ? betong::tid::pos (tc, nom) + extra : t0;
               #else
                double tb = t0;
               #endif
                for (int b = 1; b <= fh.stutter; ++b)
                {
                    tb += 0.1 * (1.0 - 0.18 * (b - 1));   // 1/32-kvintoler som tätnar
                    if (tb < ppqStart || tb >= ppqEnd) continue;
                    const int off = juce::jlimit (0, numSamples - 1, (int) ((tb - ppqStart) * samplesPerBeat));
                    startVoice (lane.pad, li, stepGain (st) * velMul * fh.gain * std::pow (0.55f, (float) b), off, true,
                                semiF, flags, 0.45f, juce::jmin (1.0f, 0.3f + 0.25f * (float) b),&st);
                    if (b == 1) uiStut[(size_t) li].fetch_add (1);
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
   #if BETONG_XL
    // utan giltig nyckel är XL tyst (rutan i panelen ber om nyckeln)
    if (! licens::upplast().load (std::memory_order_relaxed)) { midi.clear(); return; }
   #endif

    {   // senaste mönstren från GUI:t
        const juce::SpinLock::ScopedTryLockType tl (patternLock);
        if (tl.isLocked()) audioScenes = scenes;
    }

    // tempo och position
    double bpm = pBpm->load();
    bool hostIsPlaying = false;
    double ppq = 0.0;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            hostIsPlaying = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) ppq = *q;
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

   #if BETONG_XL
    const int perfHoldNow = perfHold.load();
   #endif
    int done = 0;
    while (done < total)
    {
       #if BETONG_XL
        int n = juce::jmin (maxBlock, total - done);
        // PERFORMANCE: LOOPA. Sekvensern läser en loop på 1, 2 eller 4 slag; tiden går vidare under,
        // så när loopen släpps fortsätter låten där den skulle ha varit.
        const double realPpq = ppq + (double) done / (sr * beatSec);
        {
            const int want = sequencing ? perfLoop.load() : 0;
            if (want != loopLenActive)
            {
                if (want > 0)
                {
                    const double pos = loopMap (realPpq);
                    loopStart = std::floor (pos / want + 1.0e-9) * want;
                    loopAnchor = realPpq - (pos - loopStart);
                }
                loopLenActive = want;
            }
            if (loopLenActive > 0)
            {
                double r = std::fmod (realPpq - loopAnchor, (double) loopLenActive); if (r < 0.0) r += loopLenActive;
                const int toEnd = (int) std::ceil (((double) loopLenActive - r) * sr * beatSec);
                if (toEnd > 0 && toEnd < n) n = toEnd;   // blocket delas precis där loopen börjar om
            }
        }
       #else
        const int n = juce::jmin (maxBlock, total - done);
       #endif
        for (auto& b : laneBufs) b.clear (0, n);
        if(rack.panic.exchange(false)){
            for(auto& v:voices)v.s=nullptr;
            for(auto& v:xlVoices)v.active=false;
            drums={};delay.clear();rumble.clear();internalPlay.store(false);
        }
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
            const int off = m.samplePosition - done;
            startVoice (pad, li, msg.getFloatVelocity(), off, seqOff, semi);
            if (juce::isPositiveAndBelow (li, kLanes))
            {
                // samma bokföring som sekvensern: spårets filter-envelope, pumpen och tape glue reagerar
                if (li == 0) kickHitAt = kickHitAt < 0 ? off : juce::jmin (kickHitAt, off);
            }
        }

        if (sequencing && ! seqOff)
        {
           #if BETONG_XL
            const double chunkPpq = loopMap (realPpq);
           #else
            const double chunkPpq = ppq + (double) done / (sr * beatSec);
           #endif
            midiEmit = true; midiEmitBase = done;
            runSequencer (n, chunkPpq, bpm);
            midiEmit = false;
        }

       #if BETONG_XL
        // PERFORMANCE: RULLA. Hållna spår slår i vald takt, i rutnätet, med stigande eller fallande styrka.
        {
            const int mask = perfRoll.load();
            const double beats = (double) n / (sr * beatSec);
            const double rp = sequencing ? realPpq : rollFreePpq;
            rollFreePpq = sequencing ? realPpq + beats : rollFreePpq + beats;
            if (mask != 0)
            {
                static const double rates[4] = { 2.0, 4.0, 8.0, 6.0 };
                const double rt = rates[juce::jlimit (0, 3, perfRate.load())];
                const float ramp = perfRamp.load();
                for (auto t = (juce::int64) std::ceil (rp * rt - 1.0e-9); (double) t < (rp + beats) * rt; ++t)
                {
                    const int off = juce::jlimit (0, n - 1, (int) (((double) t / rt - rp) * sr * beatSec));
                    for (int li = 0; li < kLanes; ++li)
                    {
                        if (! ((mask >> li) & 1)) continue;
                        const float f = juce::jmin (1.0f, (float) rollTicks[(size_t) li] * std::abs (ramp) / 16.0f);
                        const float g = ramp > 0.01f ? 0.3f + 0.7f * f : (ramp < -0.01f ? 1.0f - 0.8f * f : 0.85f);
                        ++rollTicks[(size_t) li];
                        const int pad = audioPattern.lanes[(size_t) li].pad;
                        startVoice (pad, li, g, off, true);
                        if (li == 0) kickHitAt = kickHitAt < 0 ? off : juce::jmin (kickHitAt, off);
                    }
                }
            }
            for (int li = 0; li < kLanes; ++li) if (! ((mask >> li) & 1)) rollTicks[(size_t) li] = 0;
        }
       #endif

        renderVoices (n);
        auto* impulses=hits.getReadPointer(0);
        kickHitAt=-1;
        for(int i=0;i<n;++i)if(impulses[i]>0){kickHitAt=i;break;}

        // ---- UTBROTT: korta händelser i takt. Bestäms av fröet och var i loopen vi är
        // (loopar över 4 takter, nytt var 16:e takt), helst mellan slagen så kicken får stå.
        float ubW = 0.0f;
        {
            const float ub = pUtbrott->load();
            const double cPpq = ppq + (double) done / (sr * beatSec);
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
        const double chunkBar = (ppq + (double) done / (sr * beatSec)) / 4.0;
        if (motorOn) mw = motor::locate (ms, chunkBar);
        const bool pumping = motorOn && ms.pump > 0.001f;
        if (pumping)
        {
            const float depthP = motor::pumpDepth (ms, mw.energy);
            const float rel = std::exp (-1.0f / (0.001f * motor::pumpReleaseMs (ms) * (float) sr));
            const float att = std::exp (-1.0f / (0.003f * (float) sr)); // 3 ms in, så det inte klickar
            for (int i = 0; i < n; ++i)
            {
                if (impulses[i]>0) pumpRising = true;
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
                if (impulses[i]>0) glueRising = true;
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
           #if BETONG_XL
            // EGNA UTGÅNGAR: är spårets buss påslagen i DAW:n går spåret dit (efter filter, volym och panorering)
            // i stället för till huvudutgången. Sändningarna till delay och rumble går som vanligt.
            float* busL = nullptr; float* busR = nullptr;
            if (auto* bus = getBus (false, li + 1))
                if (pEgnaUt->load() > 0.5f && bus->isEnabled() && bus->getNumberOfChannels() >= 2)
                {
                    auto bb = getBusBuffer (buffer, false, li + 1);
                    busL = bb.getWritePointer (0, done); busR = bb.getWritePointer (1, done);
                }
           #endif
            const auto& prm = lp[(size_t) li];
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
            cp.hits=hits.getReadPointer(li); cp.model=(int)rack[5];
            cp.envAmount=juce::jlimit(-1.f,1.f,cp.envAmount+rack[6]);
            cp.bass=rack[7]; cp.after=rack[8]>.5f;
            cp.cutoff*=(float)std::exp2(.075*rack[3]*std::sin(temperature+li*13.47));
            cp.envDecayMs*=1+.08f*rack[3]*std::cos((float)li*4.12f);
            chains[(size_t) li].process (lb, n, cp);

            const float vol = prm.vol->load();
            const float pan = prm.pan->load();
            const float gl = vol * std::cos ((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f) * 1.4142f;
            const float gr = vol * std::sin ((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f) * 1.4142f;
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
            float lanePeak=0;
            for (int i = 0; i < n; ++i)
            {
                const float pg = (ducked ? pumpBuf[(size_t) i] : 1.0f) * (glueOn && li > 0 && laneData.pad > 1 ? glueBuf[(size_t) i] : 1.0f);
                const float L = l[i] * gl * pg, R = r[i] * gr * pg;
               #if BETONG_XL
                if (busL != nullptr) { busL[i] += L; busR[i] += R; }
                else
               #endif
                { outL[i] += L; outR[i] += R; }
                aL[i] += L * sa; aR[i] += R * sa;
                bM[i] += 0.5f * (L + R) * sb;
                lanePeak=std::max(lanePeak,std::max(std::abs(L),std::abs(R)));
            }
            rack.velocity[li].store(std::max(lanePeak,rack.velocity[li].load()*std::exp(-8.f*n/(float)sr)));
            if(busL && colourBus.latency>0){
                int pos=alignAt;
                auto* left=align.getWritePointer(li*2);auto* right=align.getWritePointer(li*2+1);
                for(int i=0;i<n;++i){
                    std::swap(left[pos],busL[i]);std::swap(right[pos],busR[i]);
                    if(++pos>=colourBus.latency)pos=0;
                }
            }
        }
        if(colourBus.latency)alignAt=(alignAt+n)%colourBus.latency;
        // direktbussen (pads som inte ligger på något spår)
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
                       pDFreeze->load() > 0.5f,(int)rack[24],rack[25],rack[26],rack[27],rack[28]);
        // rumble
        rumble.process (sendB.getReadPointer (0), rumbleOut.getWritePointer (0), n,
                        pRSize->load(), pRDrive->load(), pRCut->load(), pRDuck->load(), beatSec,impulses,(int)rack[18],rack[19],rack[20],rack[21],rack[22]>.5f);

        const float glowM = pGlow->load();
        float dRet = juce::jmin (1.0f, pDRet->load() + glowM * 0.25f);
        float rRet = pRRet->load() * 0.7f * (1.0f + glowM * 0.8f); // rumblen ska ligga under kicken
        if (ubType == 3 && ubW > 0.0f) { dRet = juce::jmin (1.0f, dRet + 0.35f * ubDepth * ubW); rRet *= 1.0f + 0.8f * ubDepth * ubW; }   // UTBROTT: RUMSVÄLL
        const auto* dL = delayOut.getReadPointer (0); const auto* dR = delayOut.getReadPointer (1);
        const auto* rm = rumbleOut.getReadPointer (0);

        // master: DJ-svep, grus, bas-mono, stutter, clipper
       #if BETONG_XL
        // PERFORMANCE: DYK drar ner master-filtret under ett taktslag, släpps snabbt tillbaka
        {
            const float target = (perfHoldNow & HoldDyk) ? 1.0f : 0.0f;
            const float k = 1.0f - std::exp (-(float) n / (float) (sr * beatSec * (target > perfDive ? 0.6 : 0.15)));
            perfDive += (target - perfDive) * k;
            if (perfDive < 1.0e-4f) perfDive = 0.0f;
        }
        const float xlDive = perfDive * 0.92f;
       #else
        constexpr float xlDive = 0.0f;
       #endif
        const float sweepTarget = juce::jlimit (-1.0f, 1.0f, pSweep->load() + (motorOn ? motor::masterSweep (ms, mw) : 0.0f)
                                                         - (ubType == 1 ? 0.55f * ubDepth * ubW : 0.0f) - xlDive);   // UTBROTT: FILTERDYK
        float sweep = sweepSmoothed.load();
        const float mcrush = pMCrush->load();
        const float clip = juce::jmin (1.0f, pClip->load() + pHammer->load() * 0.25f);
        const float outGain = juce::Decibels::decibelsToGain (pOut->load());
        // clipper: drive in, men nästan oförändrad nivå för svaga signaler
        const float clipG = 1.0f + clip * clip * 1.6f; // max ca +8 dB in i mättningen: rakar toppar, plattar inte till

        // -6 dB headroom på mixbussen innan mastern, så clippern får jobba med marginal
        for (int i = 0; i < n; ++i)
        {
            outL[i] = (outL[i] + dL[i] * dRet + rm[i] * rRet) * 0.5f;
            outR[i] = (outR[i] + dR[i] * dRet + rm[i] * rRet) * 0.5f;
        }

        if(rack[23]>.5f) for(int i=0;i<n;++i)outL[i]=outR[i]=rm[i]*.5f;
        sideLp.setCutoff(rack[29],sr);
        const float slew=(float)(1-std::pow(.92,48000./sr));
        // svep: filterkoefficienter uppdateras var 32:a sampel
        for (int i = 0; i < n; ++i)
        {
            if ((sweepClock++ & 31u) == 0)
            {
                sweep += (sweepTarget - sweep) * slew;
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

       #if BETONG_XL
        // PERFORMANCE: BROMS. Bandstopp: mixen spelas ur ett band som saktar in till stillastående.
        {
            const int size = brakeRing.getNumSamples();
            auto* bl = brakeRing.getWritePointer (0); auto* br = brakeRing.getWritePointer (1);
            const bool want = (perfHoldNow & HoldBroms) != 0;
            if (want && ! braking) { braking = true; brakePos = (double) brakeW; brakeRate = 1.0; }
            const double k = std::exp (-1.0 / (0.45 * beatSec * sr));     // farten halveras ungefär var tredjedels slag
            const float mixStep = 1.0f / (float) (0.008 * sr);
            for (int i = 0; i < n; ++i)
            {
                bl[brakeW] = outL[i]; br[brakeW] = outR[i];
                if (++brakeW >= size) brakeW = 0;
                if (braking || brakeMix > 0.0f)
                {
                    if (braking) { brakeRate *= k; brakePos += brakeRate; if (brakePos >= size) brakePos -= size; }
                    const int i0 = (int) brakePos, i1 = (i0 + 1) % size;
                    const float fr = (float) (brakePos - i0);
                    const float fade = (float) juce::jmin (1.0, brakeRate * 6.0);   // tyst när bandet står
                    const float yl = (bl[i0] + (bl[i1] - bl[i0]) * fr) * fade, yr = (br[i0] + (br[i1] - br[i0]) * fr) * fade;
                    brakeMix = want ? juce::jmin (1.0f, brakeMix + mixStep) : juce::jmax (0.0f, brakeMix - mixStep);
                    outL[i] += (yl - outL[i]) * brakeMix; outR[i] += (yr - outR[i]) * brakeMix;
                }
            }
            if (! want && braking && brakeMix <= 0.0f) braking = false;
            if (! want) braking = braking && brakeMix > 0.0f;
        }
       #endif
        colourBus.process(outL,outR,n,rack,glueOn?glue:0,clip>.01f?clipG:1.f);
        for(int i=0;i<n;++i){
            outL[i]=juce::jlimit(-1.f,1.f,outL[i]*outGain);
            outR[i]=juce::jlimit(-1.f,1.f,outR[i]*outGain);
        }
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
            auto* st = bus().state();
            const double cPpq = ppq + (double) done / (sr * beatSec);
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
    else motorLaneMask.store (0xFF);

    // MIDI UT: bara sekvenserns slag går ut (inkommande MIDI ekas inte). Stannar transporten släpps alla toner.
    midiOutBuf.clear();
    flushMidi (midiOutBuf, total, ! sequencing);
    midi.swapWith (midiOutBuf);

    if (useInternal)
        internalPpq += (double) total / (sr * beatSec);
    fangaFill.store ((float) juce::jmin (1.0, (double) fangaWritten / (16.0 * fangaBeatSec * sr)));
    navLive.store (pNav->load() > 0.5f && navReady.load());
}

//==============================================================================
// FÅNGA: de senaste takterna blir ett eget kit. Ljudet sparas som WAV (så det följer med i projektet)
// i Musik/MASKINHALLEN/BETONG XL TEST FÅNGAT, läggs på sista paden och hackas ut på padsen.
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

    auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("MASKINHALLEN").getChildFile (juce::String::fromUTF8 ("BETONG XL TEST FÅNGAT"));
    dir.createDirectory();
    const auto name = juce::String::fromUTF8 ("Fångat ") + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S") + " " + juce::String (bars) + (bars == 1 ? " takt" : " takter");
    auto file = dir.getNonexistentChildFile(name,".wav");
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
        tr.addEvent (juce::MidiMessage::textMetaEvent (3, juce::String (li + 1) + " " + (info.sample ? info.sample->name : juce::String ("Tom"))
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
        pads << "  " << (p + 1) << " = " << (info.sample ? info.sample->name : juce::String ("tom")) << "\n";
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

void BetongProcessor::applyKit (int index)
{
    lastSlapp = {};
    index = juce::jlimit (0, kNumKits - 1, index);
    for (int p = 0; p < kPads; ++p)
    {
        loadBuiltInToPad (p, kKits[index].pads[p]);
        setParam (padId (p, "pitch"), 0.0f);
        setParam (padId (p, "decay"), 1.0f);
        setParam (padId (p, "rev"), 0.0f);
        setParam (padId (p, "vol"), 0.0f);
        setParam (padId (p, "pan"), 0.0f);
    }
    currentKit = juce::String::fromUTF8 (kKits[index].name);
   #if BETONG_XL
    // XL-kit: syntröster och sampellägen enligt tabellen. Andra kit: bara sampel, som i BETONG.
    {
        const xl::HybridKit* hk = nullptr;
        for (int i = 0; i < xl::kNumHybridKits; ++i)
            if (std::strcmp (xl::kHybridKits[i].name, kKits[index].name) == 0) hk = &xl::kHybridKits[i];
        for (int p = 0; p < kPads; ++p)
        {
            if (hk != nullptr)
            {
                const auto& h = hk->pads[p];
                setParam (padId (p, "eng"), (float) h.eng);
                setParam (padId (p, "blend"), h.blend);
                setParam (padId (p, "ton"), h.ton);
                setParam (padId (p, "kar"), h.kar);
                setParam (padId (p, "len"), h.len);
                setParam (padId (p, "smode"), (float) h.smode);
                setParam (padId (p, "sdjup"), h.djup);
                setParam (padId (p, "sstorl"), h.storlek);
            }
            else
            {
                setParam (padId (p, "blend"), 0.0f);
                setParam (padId (p, "smode"), 0.0f);
            }
        }
    }
   #endif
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

void BetongProcessor::randomKit()
{
    pushUndo();
    juce::Random rng;
    const float crazy = getParam ("crazy");
    static const char* betongCats[kPads] = { "K", "K", "H", "H", "C", "C", "P", "P", "P", "P", "P", "P", "B", "S", "L", "X" };
    static const char* smidetCats[kPads] = { "K", "K", "H", "H", "C", "C", "F", "F", "F", "F", "F", "F", "B", "F", "F", "F" };
    const char* const* roleCats = kIsSmidet ? smidetCats : betongCats;
    static const char* wild[] = { "P", "X", "V", "S", "L", "T", "H" };
    const auto pat = getPattern();
    for (int p = 0; p < kPads; ++p)
    {
        bool locked = false;
        for (auto& l : pat.lanes) if (l.lock && l.pad == p) locked = true;
        if (locked) continue;

        juce::String cat = roleCats[p];
        if (p == 14 && rng.nextBool()) cat = "T";
        if (p == 15 && rng.nextBool()) cat = "V";
        if (p >= 2 && rng.nextFloat() < crazy * 0.35f) cat = wild[rng.nextInt (7)];
        auto names = builtIn->getNamesInCategory (cat);
        if (names.isEmpty()) continue;
        loadBuiltInToPad (p, names[rng.nextInt (names.size())]);

        float pitch = 0.0f;
        if (p >= 2 && rng.nextFloat() < crazy * 0.4f)
            pitch = (float) juce::roundToInt ((rng.nextFloat() * 2.0f - 1.0f) * crazy * 7.0f);
        setParam (padId (p, "pitch"), pitch);
        setParam (padId (p, "rev"), (p >= 2 && rng.nextFloat() < crazy * 0.12f) ? 1.0f : 0.0f);
        setParam (padId (p, "decay"), (p >= 2 && rng.nextFloat() < crazy * 0.3f) ? 0.3f + rng.nextFloat() * 0.5f : 1.0f);
       #if BETONG_XL
        // XL: ungefär varannan pad får en syntröst under eller i stället för samplet
        if (rng.nextFloat() < 0.35f + crazy * 0.3f) randomHybrid (p);
        else setParam (padId (p, "blend"), 0.0f);
       #endif
    }
    currentKit = juce::String::fromUTF8 ("Slump-kit");
    ++stateVersion;
}

// Smart slump: varje spår får en roll efter sin pad (kick, hats, klapp/perc, bas,
// stab, röst). Mönstren väljs ur rytmbanken (analyserade minimal/techno-arketyper)
// eller räknas fram euklidiskt med polymeter när GALENSKAP är hög, och kontrolleras
// mot reglerna för rollen. Det som skulle låta knas förkastas och slumpas om.
static mh::Role roleForPad (int pad)
{
    switch (pad)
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
    juce::Random jr;
    mh::Rng rng ((uint32_t) jr.nextInt());
    const float crazy = getParam ("crazy");
    Pattern p = getPattern();

    static const int lanePads[kLanes][3] = { { 0, 0, 0 }, { 2, 2, 11 }, { 4, 5, 10 }, { 8, 9, 10 },
                                             { 6, 7, 8 }, { 3, 3, 11 }, { 12, 12, 12 }, { 13, 14, 15 } };

    for (int li = 0; li < kLanes; ++li)
    {
        auto& lane = p.lanes[(size_t) li];
        if (lane.lock) continue;
        const bool keepMute = lane.mute;
        lane = Lane {};
        lane.mute = keepMute;
        lane.pad = lanePads[li][rng.below (3)];
        const mh::Role role = roleForPad (lane.pad);

        if (role == mh::Role::Kick)   // kicken håller golvet
        {
            setStepsFromString (lane, "X...x...x...x...");
            if (rng.chance (crazy * 0.35f)) { auto& s = lane.steps[(size_t) (rng.chance (0.5f) ? 14 : 11)]; s.on = true; s.ghost = true; s.prob = 50; }
            continue;
        }

        const float target = roleDensity (role, lane.pad, rng);
        const bool poly = rng.chance (crazy * 0.7f) && role != mh::Role::Bas;
        bool hits[32] {}, ghosts[32] {}, accents[32] {};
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
                    bool tmp[32] {};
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
    juce::Random rng;
    const float crazy = getParam ("crazy");
    applyFx (rng.nextInt (kNumFx));
    auto wiggle = [&] (const char* id, float lo, float hi)
    {
        const float v = getParam (id) + (rng.nextFloat() * 2.0f - 1.0f) * crazy * 0.3f * (hi - lo);
        setParam (id, juce::jlimit (lo, hi, v));
    };
    wiggle ("dFb", 0.0f, 0.9f); wiggle ("dTone", 0.0f, 1.0f); wiggle ("dWob", 0.0f, 1.0f);
    wiggle ("rSize", 0.0f, 1.0f); wiggle ("rDrive", 0.0f, 1.0f); wiggle ("clip", 0.0f, 1.0f);
    if (rng.nextFloat() < crazy * 0.5f) setParam ("dTime", (float) rng.nextInt (6));
    for (int l = 1; l < kLanes; ++l)
        if (rng.nextFloat() < crazy * 0.3f)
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
        for (const auto& entry : juce::RangedDirectoryIterator (folder, true, audioWildcard, juce::File::findFiles))
        {
            result.add (entry.getFile());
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
        pad.setProperty ("source", info.sample ? info.sample->source : juce::String(), nullptr);
        pad.setProperty ("start", info.start, nullptr);
        pad.setProperty ("end", info.end, nullptr);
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
    tree.setProperty ("version", 2, nullptr);
    return tree;
}

void BetongProcessor::restoreState (const juce::ValueTree& tree)
{
    if (! tree.hasType (apvts.state.getType())) return;

    auto paramsOnly = tree.createCopy();
    paramsOnly.removeChild (paramsOnly.getChildWithName ("PADS"), nullptr);
    paramsOnly.removeChild (paramsOnly.getChildWithName ("PATTERN"), nullptr);
    paramsOnly.removeChild (paramsOnly.getChildWithName ("SCENES"), nullptr);
    std::vector<juce::String> missing;
    for (auto id : { "pocket", "troghet", "humanize", "interlock", "mratchet", "vdecay", "tapeglue" })
        if (! paramsOnly.getChildWithProperty ("id", id).isValid()) missing.push_back (id);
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
        if (! s) s = builtIn->get (kKits[0].pads[p]); // filen finns inte längre: fyll med standardljud
        if (s) setPad (p, s, start, end);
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
             << (int) getParam (padId (p, "rev")) << "|" << juce::String (getParam (padId (p, "vol")), 1) << "|" << juce::String (getParam (padId (p, "pan")), 2) << ";";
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
        }
    }
    if (egna > 0) svar = juce::String::fromUTF8 (" (") + juce::String (egna) + juce::String::fromUTF8 (" egna ljud fanns inte, dina behålls)");
    if (fi >= 0) applyFx (fi);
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
    // släpp gamla ljud när inga röster längre kan spela dem (röster lever max 40 s)
    const auto now = juce::Time::getMillisecondCounter();
    graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end(),
                                     [now] (auto& g) { return now - g.second > 45000; }),
                     graveyard.end());
    // NAV öppnas här (aldrig i ljudtråden), bara när knappen är på
    if (pNav->load() > 0.5f && ! navTried) { navTried = true; bool ok=true; for(int i=0;i<4;++i) ok=groups[(size_t)i].open(i) && ok; navReady.store(ok); }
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

#if BETONG_XL
// TID: SLUMP ger de flesta 16-delar raka och några korta eller långa. Ettan i takten rörs inte.
void BetongProcessor::slumpaTid()
{
    auto& r = juce::Random::getSystemRandom();
    setParam ("tidsteg0", 0.5f);
    for (int i = 1; i < 16; ++i)
        setParam ("tidsteg" + juce::String (i), r.nextFloat() < 0.55f ? 0.5f : (r.nextBool() ? 0.2f + 0.2f * r.nextFloat() : 0.62f + 0.3f * r.nextFloat()));
    setParam ("tidpa", 1.0f);
}
void BetongProcessor::rakTid() { for (int i = 0; i < 16; ++i) setParam ("tidsteg" + juce::String (i), 0.5f); }
void BetongProcessor::krypHem() { krypFran.store ((juce::int64) std::floor (uiPpq.load() / 4.0 + 1e-9), std::memory_order_relaxed); }
#endif

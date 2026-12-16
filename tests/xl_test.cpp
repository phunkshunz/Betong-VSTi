// BETONG XL: låter syntrösterna, och ritar panelen.  (mål BetongXlTest)
//   BetongXlTest ljud ut.wav       16 takter: sampel, sedan blend, sedan ren synt
//   BetongXlTest panel ut.png [flik]
#include "../src/PluginEditor.h"
#include "../src/PluginProcessor.h"
#include "../src/Licens.h"
#include <cstdio>
using namespace juce;

struct PH : AudioPlayHead { int64 s = 0; Optional<PositionInfo> getPosition() const override
    { PositionInfo p; p.setIsPlaying (true); p.setBpm (130); p.setPpqPosition (s / 48000.0 * 130 / 60.0); return p; } };

static int panel (const char* path, int tab)
{
    sprak::laddaOm(); sprak::sattEngelska (false);   // svenska fliknamn, så att klicket hittar rätt flik
    BetongProcessor p; p.setRateAndBufferSizeDetails (48000, 512); p.prepareToPlay (48000, 512);
    std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
    ed->setSize (BetongContent::W, BetongContent::H + 40);
    ed->resized();
    static const char* tabs[] = { "FRIKTION", "EFFEKTER", "SPELA", "LEVANDE", "HYBRID", "PERFORMANCE", "TID" };
    if (tab == 6)
    {
        const float td[16] = { 0.5f, 0.5f, 0.78f, 0.3f, 0.5f, 0.5f, 0.62f, 0.5f, 0.5f, 0.25f, 0.85f, 0.5f, 0.5f, 0.5f, 0.7f, 0.4f };
        for (int i = 0; i < 16; ++i) p.setParam ("tidsteg" + String (i), td[i]);
        p.setParam ("tidpa", 1.0f); p.setParam ("kryp", 0.35f);
    }
    if (tab >= 0 && tab < 7)
    {
        std::function<void (Component&)> walk = [&] (Component& c)
        {
            for (auto* ch : c.getChildren())
            {
                if (auto* b = dynamic_cast<TextButton*> (ch))
                    if (b->getButtonText() == String::fromUTF8 (tabs[tab]) && b->onClick) b->onClick();
                walk (*ch);
            }
        };
        walk (*ed);
    }
    if(tab>=7)for(auto* child:ed->getChildren())if(auto* rp=dynamic_cast<lab::RackPanel*>(child)){
        for(auto* c:rp->getChildren())if(auto* b=dynamic_cast<TextButton*>(c);b && b->getButtonText().contains("ANALOG")){b->onClick();break;}
        for(auto* c:rp->getChildren())if(auto* cb=dynamic_cast<ComboBox*>(c); cb && cb->getNumItems()==4){
            cb->setSelectedId(tab-6,sendNotificationSync);break;
        }
        break;
    }
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    File f (File::getCurrentWorkingDirectory().getChildFile (path));
    f.deleteFile(); FileOutputStream out (f); PNGImageFormat().writeImageToStream (img, out);
    std::printf ("skrev %s (%dx%d)\n", f.getFullPathName().toRawUTF8(), ed->getWidth(), ed->getHeight());
    return 0;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const String mode = argc > 1 ? argv[1] : "ljud";
    if (mode == "panel") return panel (argc > 2 ? argv[2] : "xl.png", argc > 3 ? atoi (argv[3]) : -1);

    if (mode == "licens")
    {
        // nyckelkontrollen: XL-nyckel ja, påhittad nej
        for (int i = 2; i < argc; ++i) std::printf ("%s -> %s\n", argv[i], licens::giltig (argv[i]) ? "GILTIG" : "nej");
        return 0;
    }
    if (mode == "multi" || mode == "multiav")
    {
        const bool egna = mode == "multi";   // multiav: DAW:n slår på alla bussar men EGNA UTGÅNGAR är av -> allt i huvudutgången
        // EGNA UTGÅNGAR: alla 8 spårbussar på; spåren ska hamna där och inte i huvudutgången
        PH ph2; BetongProcessor q; q.setPlayHead (&ph2);
        auto layout = q.getBusesLayout();
        for (int b = 1; b < layout.outputBuses.size(); ++b) layout.outputBuses.getReference (b) = AudioChannelSet::stereo();
        const bool ok = q.setBusesLayout (layout);
        const int ch = q.getTotalNumOutputChannels();
        q.setRateAndBufferSizeDetails (48000, 512); q.prepareToPlay (48000, 512);
        q.setParam ("mOn", 0.0f);
        q.setParam ("egnaut", egna ? 1.0f : 0.0f);   // EGNA UTGÅNGAR i pluginet
        AudioBuffer<float> bb (ch, 512); MidiBuffer m;
        std::vector<double> e ((size_t) ch, 0.0);
        for (int k = 0; k < 400; ++k)
        {
            q.processBlock (bb, m); ph2.s += 512;
            for (int c = 0; c < ch; ++c) for (int i = 0; i < 512; ++i) e[(size_t) c] += bb.getSample (c, i) * bb.getSample (c, i);
        }
        std::printf ("layout ok=%d  kanaler=%d  bussar=%d\n", (int) ok, ch, q.getBusCount (false));
        for (int c = 0; c < ch; c += 2) std::printf ("  buss %d: energi %.2f\n", c / 2, e[(size_t) c]);
        if (! egna)
        {
            double ovriga = 0; for (int c = 2; c < ch; ++c) ovriga += e[(size_t) c];
            std::printf ("EGNA UTGÅNGAR av: huvudutgång %.2f, spårbussar %.2f -> %s\n", e[0], ovriga, (e[0] > 1.0 && ovriga < 1e-6) ? "OK" : "FEL");
            return (e[0] > 1.0 && ovriga < 1e-6) ? 0 : 1;
        }
        return 0;
    }
    if (mode == "pad")
    {
        // en pad i taget, utan sekvenser: sampel mot synt
        BetongProcessor q; q.setRateAndBufferSizeDetails (48000, 512); q.prepareToPlay (48000, 512);
        for (int pad : { 0, 2, 4, 8 })
            for (float bl : { 0.0f, 1.0f })
            {
                q.setParam (BetongProcessor::padId (pad, "blend"), bl);
                AudioBuffer<float> bb (2, 512); MidiBuffer m;
                for (int k = 0; k < 40; ++k) q.processBlock (bb, m);   // tyst först
                q.triggerPad (pad);
                double e = 0, c = 0, zc = 0; float prev = 0;
                for (int k = 0; k < 60; ++k) { q.processBlock (bb, m); for (int i = 0; i < 512; ++i) { float x = bb.getSample (0, i); e += x * x; if ((x > 0) != (prev > 0)) ++zc; prev = x; } }
                std::printf ("pad %d blend %.0f  energi %.2f  nollgenomgångar %.0f\n", pad + 1, bl, e, zc);
                (void) c;
            }
        // sampellägena på kicken och perc
        for (int pad : { 0, 8 })
            for (int sm = 0; sm < 4; ++sm)
            {
                q.setParam (BetongProcessor::padId (pad, "blend"), 0.0f);
                q.setParam (BetongProcessor::padId (pad, "smode"), (float) sm);
                q.setParam (BetongProcessor::padId (pad, "sdjup"), 0.7f);
                AudioBuffer<float> bb (2, 512); MidiBuffer m;
                for (int k = 0; k < 200; ++k) q.processBlock (bb, m);
                q.triggerPad (pad);
                double e = 0; int last = 0; float pk = 0; bool nan = false;
                for (int k = 0; k < 400; ++k) { q.processBlock (bb, m); for (int i = 0; i < 512; ++i) { float x = bb.getSample (0, i); nan |= ! std::isfinite (x); e += x * x; pk = std::max (pk, std::abs (x)); if (std::abs (x) > 0.001f) last = k * 512 + i; } }
                std::printf ("pad %d läge %d  energi %.2f  topp %.2f  hörs %d ms%s\n", pad + 1, sm, e, pk, last / 48, nan ? " NAN" : "");
            }
        return 0;
    }
    PH ph; BetongProcessor p; p.setPlayHead (&ph);
    p.setRateAndBufferSizeDetails (48000, 512); p.prepareToPlay (48000, 512);
    p.setParam ("mOn", 0.0f);   // samma mönster hela tiden, så att skillnaden hörs
    std::printf ("läge %s\n", mode.toRawUTF8());
    const int perBar = (int) (4 * 60.0 / 130 * 48000);
    const int bars = 24;
    AudioBuffer<float> b (2, 512), all (2, perBar * bars); all.clear();
    int64 n = 0; int bar = 0; bool nan = false; double s2 = 0; float pk = 0;
    auto setAll = [&] (float blend)
    {
        for (int i = 0; i < betong::kPads; ++i) p.setParam (BetongProcessor::padId (i, "blend"), blend);
    };
    const bool perf = mode == "perf";
    int setBar = -1;
    while (bar < bars)
    {
        if (bar != setBar)   // en gång per takt (blocken går inte jämnt upp i takterna)
        {
            setBar = bar;
            if (! perf)
            {
                if (bar == 0) setAll (0.0f);          // 0-7: som BETONG
                if (bar == 8) setAll (0.5f);          // 8-15: sampel + synt
                if (bar == 16) setAll (1.0f);         // 16-23: ren synt
            }
            else
            {
                // PERFORMANCE: rulla, loopa, broms och dyk
                p.perfRoll.store (bar == 4 ? 0b100 : (bar == 5 ? 0b110 : 0));
                p.perfRamp.store (0.8f);
                p.perfLoop.store (bar >= 8 && bar < 11 ? 1 : (bar == 11 ? 2 : 0));
                p.perfHold.store (bar == 14 ? BetongProcessor::HoldBroms : bar == 17 ? BetongProcessor::HoldDyk : bar == 20 ? BetongProcessor::HoldSynt : 0);
            }
        }
        MidiBuffer m; p.processBlock (b, m); ph.s += 512;
        for (int i = 0; i < 512 && n < all.getNumSamples(); ++i, ++n)
        {
            const float x = b.getSample (0, i); nan |= ! std::isfinite (x); s2 += x * x; pk = std::max (pk, std::abs (x));
            all.setSample (0, (int) n, x); all.setSample (1, (int) n, b.getSample (1, i));
            if ((n + 1) % perBar == 0)
            {
                if (perf || bar % 4 == 3) std::printf ("takt %2d  rms %.3f  topp %.2f\n", bar, std::sqrt (s2 / (perBar * (perf ? 1 : 4))), pk), s2 = 0, pk = 0;
                ++bar;
            }
        }
    }
    std::printf ("nan=%d\n", (int) nan);
    // tom pad: ren synt även utan sampel
    p.randomHybridAll();
    std::printf ("slump: pad 1 motor %s blend %.2f\n", betong::xl::engineName ((int) p.getParam ("p1_eng")), p.getParam ("p1_blend"));
    if (argc > 2)
    {
        File f (argv[2]); f.deleteFile();
        std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (new FileOutputStream (f), 48000, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (all, 0, all.getNumSamples());
    }
    return nan ? 1 : 0;
}

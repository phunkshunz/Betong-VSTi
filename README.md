# BETONG

Techno-sampler som VST3 och AU för macOS. Den hackar upp ljud och gör skeva, polyrytmiska beats. Allt ska låta som ett fuktigt betonggolv.

SMIDET har flyttat till ett eget plugin: https://github.com/phunkshunz/Smidet-VSTi

Ett plugin från **MASKINHALLEN**. Klicka på loggan uppe till vänster i pluginet för att läsa om båtvarvet Docklands, där allt började.

## Nytt i 1.11

- **GRID** (fliken FRIKTION): allt slår rakt på rutnätet. Inget släp, ingen tröghet, humanize, mikrotiming eller drivande swing från motorn. Bara SWING-ratten svänger. Släpet till KOLV via NAV stängs också av.

## Nytt i 1.6 (BETONG 3)

- **Kompakt panel** 1100 × 714 (förut 1280 × 944). Den nedre delen ligger i flikar: FRIKTION, EFFEKTER, SPELA och LEVANDE.
- **LIV**: spårens filter, drive och dub-sändning vandrar själva inom ramar. Nytt läge varje takt, i en loop på 8 takter.
- **UTBROTT**: korta händelser i takt: dubkast, filterdyk, stutterskur och rumsvall. Samma ställe i loopen varje varv.
- **FÅNGA**: de senaste 1, 2 eller 4 takterna blir ett eget kit. Ljudet sparas som WAV i Musik/MASKINHALLEN/BETONG FÅNGAT och hackas ut på padsen.
- **NAV**: BETONG skickar sitt gung och sin kick till GRUND, GLAPP och KOLV (de lyssnar när de får sin mottagare).
- LIV och UTBROTT står på 0 från början: gamla låtar låter som förut.

## Ladda ner

Ladda ner den senaste versionen här:
https://github.com/phunkshunz/Betong-VSTi/releases/latest/download/BETONG-macOS.zip

Dubbelklicka på zip-filen i Hämtade filer. Då får du en mapp som heter **BETONG**.

Ladda inte ner via den gröna knappen **Code**. Den ger bara källkoden, inte pluginet.

## Installera på Mac

Öppna Terminal och kör:

```
bash ~/Downloads/BETONG/installera.command
```

Hamnade mappen någon annanstans? Skriv `bash ` och dra in filen `installera.command` i Terminal-fönstret, och tryck sedan Enter.

Starta om Bitwig, eller tryck **Rescan** under Settings › Locations › Plug-ins. Sök på BETONG.

## Windows

Ladda ner Windows-versionen här:
https://github.com/phunkshunz/Betong-VSTi/releases/latest/download/BETONG-Windows.zip

1. Högerklicka på zip-filen och välj **Extrahera alla**. Du får en mapp som heter **BETONG**.
2. Dubbelklicka på **installera.bat** i mappen. Svara **Ja** när Windows frågar om administratör.
3. Om Windows säger "Windows skyddade datorn": klicka **Mer info** och sedan **Kör ändå**. Det beror på att pluginet inte är signerat än.
4. Starta om din DAW, eller kör en ny plugin-sökning. BETONG ligger i `C:\Program Files\Common Files\VST3`.

I mappen finns också **BETONG.exe**, som är den fristående appen. Den kan du starta direkt utan DAW.

Kräver 64-bitars Windows 10 eller 11.

## Manual

Den engelska manualen ligger i zippen som **BETONG-Manual.pdf**. Källan finns i `manual/manual.html`. GitHub gör PDF:en automatiskt vid varje bygge.

## Så funkar den

**Starta:** tryck Play i Bitwig. Sequencern följer DAW:ens tempo. Utan DAW, eller i den fristående appen, trycker du **SPELA** nere till höger.

**Uppe i fönstret**
- **Kit, Mönster och Effekter:** 44 kit, 183 mönster och 55 effekt-presets, sorterade i genremappar (Techno, Peak time, Hardgroove, Tech house, Tribal, Minimal, Dub, Polyrytm, Euklid-magi, Smide med flera). Börja med kiten under **Rena grundkit**.
- **Tärningarna:** slumpar kit, effekter, mönster eller allt. **Galenskap** styr hur vilt det blir.
- **Ångra:** backar de senaste 20 slumpningarna.
- **Lås** på ett spår gör att slumpen låter det spåret vara.

**SLÄPP IN (nytt i 1.4): en loop blir kit, mönster och groove**
- Tryck **SLÄPP IN** och välj en trumloop (eller högerklicka på en pad och välj SLÄPP IN).
- BETONG lyssnar i tre band och hittar kick, clap/virvel, stängda och öppna hats och två sorters perc, även när de slår samtidigt.
- Det renaste slaget i varje grupp blir padens ljud (pad 1, 5, 3, 4, 7 och 8, näst bästa slaget på pad 2, 6, 9 och 10), och var slagen landar blir mönstret på spår 1-6.
- Loopens groove följer med: hur sent hats och perc ligger blir FRIKTIONENS släp, och udda 16-delar som ligger efter blir spårets swing.
- Hela loopen ligger på pad 16 och spår 8, tystat. Slå på det för att jämföra med originalet.
- Tryck sedan **MOTOR**, så utvecklas loopen till en hel låt. **Ångra** tar tillbaka.

**Sampling och pads**
- **Klick på en pad:** spelar den och väljer den.
- **Högerklick på en pad:** välj ett av de 235 inbyggda ljuden eller en egen fil.
- **Dra in filer** på en pad, eller dra flera filer på en gång.
- **Hacka till pads:** delar ljudet på vald pad i bitar och lägger dem på pad 1–16. Läget **Anslag** hittar slagen automatiskt.
- **Dra i de orange kanterna** i vågformen för att flytta start och slut.
- **Bibliotek:** alla inbyggda ljud plus **+ Lägg till mapp** för dina egna sample-mappar. Mapparna sparas till alla projekt.

**Sequencern (8 spår)**
- Varje spår har egen **pad**, **längd** (1–32 steg) och **takt** (1/16, 1/8, trioler, 1/32, 5-del och 7-del). Olika längder och takter glider mot varandra och blir polyrytmer.
- **E** = euklidiskt läge. Du väljer antal slag och rotation.
- **Klick** slår på och av ett steg, och du kan dra för att måla.
- **Shift-klick** = stark, svag (ghost) eller normal.
- **Rulla** över ett steg = ton i halvtoner (för basgångar). Högerklick har också en Ton-meny.
- **Alt-klick** = sannolikhet.
- **Cmd-klick** (Ctrl-klick på Windows) = ratchet.
- **Högerklick** = meny med allt.
- **M / S / Lås** = mute, solo och lås mot slump.
- **Scener A–D:** fyra mönster att växla mellan live. Bytet sker på nästa takt. **Kopiera till...** kopierar scenen.
- **FILL:** håll inne för en virvel på clap, snare och toms.
- **SVAJ:** slagen släpar lite, styrkan varierar och tonen glider, som en gammal maskin som driver.
- **GLITCH:** slumpvisa skurar, baklängesslag, tonhopp och tappade slag. Varken svaj eller glitch ändrar mönstret.
- **Swing per spår** i panelen till höger, till exempel shuffle på shakern medan kicken går rak.
- **DENSITET:** vrid upp för fler slag, ner för glesare. Euklidiska spår fyller på eller glesar ut jämnt fördelat.
- **RING:** visar spåren som euklidiska ringar. Dra runt en ring för att rotera, dra upp/ner eller rulla för antal slag, dubbelklicka för euklid på/av.

**Euklid-magi (fliken EUKLID för valt spår)**
- **Rotera själv:** mönstret flyttar sig ett steg var 1:a–16:e takt och glider hypnotiskt runt.
- **Andas:** antalet slag sveper upp och ner över 4–32 takter, så uppbyggnader och breaks kommer av sig själva.
- **Accent-, ratchet- och tonlager:** egna euklidiska mönster med egen längd ovanpå slagen. De landar olika varje varv, så basgångar trasslar ihop sig och reder ut sig igen.
- **Fyll luckorna i:** spåret spelar bara där ett annat spår är tyst, för låsta afrikanska mönster.
- Mönstermappen **Euklid-magi** har 14 färdiga exempel. Inget av detta ändrar själva mönstret.

**MOTOR (beatet lever av sig självt)**
- Tryck **MOTOR** i sequencern eller öppna fliken **MOTOR**. Ditt mönster ändras aldrig. Motorn räknar fram en levande kopia medan det spelar.
- **Formen** följer låtens position i DAW:en: intro, bygg, topp, break, lyft, topp 2 och utrull över 64, 128 eller 256 takter. **Fri** ger ändlösa vågor med break ibland. **Bara liv** låter allt spela och gör bara små förändringar.
- **Energikurvan** visar var i låten du är. Spår kommer in och går ut på frasgränser när energin stiger och sjunker. Kicken går ut i breaken och kommer tillbaka på droppen.
- **RÖRELSE:** hur ofta saker ändras. **DJUP:** hur stora ändringarna blir. Ett slag läggs till, tas bort, flyttas eller byter styrka per fras. Efter fyra steg kommer grundmönstret tillbaka, och ibland kommer ett gammalt motiv tillbaka lite förändrat.
- **KAOS:** drar i allt på en gång.
- **FILTER:** filtren andas, stängs inför skiften och öppnar när det nya kommer in. Resonanstoppar när det är hett, mörkare master i breaken och ett HP-svep i lyftet.
- **DUB:** ett slag kastas in i delayen på slutet av frasen. **PUMP:** sidechain från kicken och drive som växer med energin. **SVÄNG:** velocity-vågor, mikrotiming och swing som driver långsamt.
- **Seed:** samma seed låter alltid likadant. **NY SEED** ger en ny utveckling av samma mönster.
- I sequencern syns motorns ändringar live: kall ram = tillagt slag, överstruket = borttaget, prick = ändrad styrka eller ton. Spår som vilar blir mörka.
- **Lås** på ett spår gör att motorn låter det vara. Tomma spår förblir tomma.
- **LÄGE:** färdiga motorlägen, till exempel Hypnotisk minimal, Plastik-drift, Afterhour, Dub-rum och Kaos-maskin.
- **Kartan:** klicka på energikurvan så visas utvecklingskartan, en rad per spår och en kolumn per takt.

**Villkor, liv, avla och morf**
- **Villkor:** högerklicka på ett steg och välj Villkor. 1:4 spelar första varvet av fyra, 3:4 det tredje, FILL bara när FILL hålls inne, PRE om förra villkoret slog in.
- **Game of Life:** högerklicka på spårets namn. Stegen blir celler som föds och dör varje takt (Puls, Kaos eller Liv). Var 16:e takt börjar livet om från det du ritat.
- **Fråga och svar:** högerklicka på spårets namn. Ett spår frågar och ett annat svarar, i block om 1-8 takter.
- **AVLA:** parar scenen som spelar med en annan scen. Barnet hamnar i en tredje scen och startar på nästa takt.
- **MORF:** stegen glider över mot en annan scen, steg för steg. Högerklick väljer scen. Automatisera den för långa övergångar.
- Mönstermappen **Motor och liv** har exempel på allt detta.

**MIDI och AI (i MOTOR-fliken)**
- **MIDI:** dra knappen till DAW:en. Det som spelas, med motor och liv, blir en MIDI-fil med ett spår per sequencerspår. Trummor blir pad-noter (C1 = pad 1), bas och melodi blir toner med F2 som grundton. Klicka för längd eller för att spara filen.
- **AI:** välj Kopiera AI-fråga och klistra in den i valfri AI-chatt (Gemini, ChatGPT, Claude). Skriv stil, låt eller artist överst, kopiera svaret och välj Klistra in AI-svar. Inga konton eller nycklar behövs.

**Techno-filtret (valt spår)**
- LP 24, LP 12, HP, BP och Notch.
- Resonans som får dista, drive, envelope som öppnar filtret vid varje slag, och crush ner till 4 bit.
- Sändningar till delay och rumble.

**Effekter**
- **Dub-delay:** ping-pong med filter i ekot, tejp-wobble och **Freeze**.
- **Rumble:** reverb, distorsion och lowpass, duckad av kicken (spår 1).
- **Master:** DJ-svep (vänster = LP, höger = HP), grus, clipper och bas-mono under 120 Hz.
- **Stutter:** håll inne knappen för att loopa en bit av ljudet.

**FRIKTION** (raden ovanför effekterna): mikrotiming och hocketing i Rominimal- och Perlon-anda. Kicken är ankaret och står alltid still.
- **POCKET:** grundsläpet, 0–45 ms bakom rutnätet. Varje spår har en egen faktor, **SLÄP SPÅR**, i spårpanelen.
- **TRÖGHET:** slag i rad släpar mer och mer (+8, +18, +30 ms) och släpper vid nästa paus.
- **HUMANIZE:** ± upp till 3 ms analogt fladder per slag.
- **INTERLOCK:** clap/rim före perc före hats. Upp till 50 % duckas krockande slag i volym och svans. Över 50 % flyttas det svagare slaget 1/32 eller 1/64 bakåt som ett spökslag, så trummorna svarar varandra.
- **MIKRO-RATCHET:** chans att ett slag studsar 2–3 gånger, snabbare och svagare.
- **VEL → DECAY:** spökslag och sena slag blir kortare och mörkare, accenter öppnar sin svans.
- **TAPE GLUE:** kicken trycker ner svansarna från resten, och allt går genom en varm bandmättnad.
- **VÄVEN** visar var varje slag landar. **DICE // POCKET** slumpar allt detta plus nya längder (11, 13, 15, 16). **POLY** ger trumspåren 16, 15, 13 och 11 steg. Ångra tar tillbaka.
- Gamla projekt öppnas med FRIKTION på noll och låter som förut.

**MIDI:** C1 och uppåt (not 36–51) spelar pad 1–16.

## MIDI IN: spela BETONG från Bitwig, GLAPP eller KOLV

Tryck **MIDI IN** i panelen PERFORMANCE. Då är BETONGS egen sekvenser av, och padsen spelar bara när det kommer MIDI. Inget kaosar runt varandra.

Välj karta i rutan bredvid:

| Karta | Använd när |
|---|---|
| **BETONG (C1 = pad 1)** | GLAPP, eller egna MIDI-klipp: C1 = pad 1, C#1 = pad 2 och så vidare. |
| **GM-trummor** | Vanliga trumnoter (kick 36, hat 42/46, clap 39, rim 37 ...), till exempel KOLV med BETONG i racket. |
| **GM, bara kanal 10** | KOLV på ett eget spår med MIDI UT och **KANALER = GM**: trummorna kommer på kanal 10, och basen och stabben på kanal 1–2 ignoreras. |

Med GM-kartan spelar perc-toner (60–90) pad 9 och behåller melodin. Spårens filter-envelope, pumpen och tape glue reagerar på MIDI-slagen precis som på sekvensern.

## Ljuden

235 egna ljud i 24-bit, syntade från grunden i `tools/make_library.py`. Grunden är en kärna av rena, feta trummaskinstrummor (kickar, hats, clap, snare, rim, toms och ride) som alla ligger på jämna nivåer. De är fria att använda i egna låtar.

- Kickar, hats, clap, perc
- Tech house och tribal: bongos, congas, djembe, timbales, tamburin, log drums, agogo, orgelbas och marimba
- Rå och hård ångvälts-techno: distade kickar, rumble, smutsiga hats och smällande clap. Kiten Ångvälten, Hardgroove 97, Rostfabriken, Valsverk 140, Lagerlokal och Stålpressen.
- Bas, stabs, leads
- Texturer och drönare
- Röster och FX
- Skeva loopar i 5, 7 och 11 steg
- Smedjan: städ, hammare, kedjor, klockor, rör och gnistor

Allt tonalt ligger i F-moll.

## Bygga själv

Pluginet byggs automatiskt av GitHub Actions och läggs upp som release. Det blir en universell binär för Intel och Apple Silicon och kräver macOS 11 Big Sur eller nyare. Windows-versionen byggs bara när man startar bygget för hand under Actions.

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```


### 1.12.1 — mute/solo audio routing

M and S affect the sounding voices, incoming MIDI / pad audition, lane processing and direct outputs, not just future sequencer hits. All muted (or all selected solos muted) fades all outputs including frozen shared FX to silence in about 5 ms. An individual muted track stops feeding the shared FX; existing shared delay/rumble/stutter tails can continue while another lane is audible. Unassigned pads are available when at least one lane is audible and no solo is active.

### BETONG 1.13 — Real Grooves

The visible factory library is an entirely new original PCM24 palette, generated off-line at 96 kHz and downsampled to 48 kHz. Kick, metallic tops, clap/rim, skin and modal percussion are calibrated by musical role rather than normalized to the same peak. Old embedded IDs remain resolvable for saved projects and portable banks, but are no longer offered in the new factory browser or kit dice. New instances start with a dry, stable minimal groove and the song motor off; the original motor and performance controls remain available.

The Free edition has 108 original sounds, 8 curated kits, 29 patterns and 8 restrained FX recipes. XL adds 32 original material sounds (140 total), 28 kits, 41 distinct patterns including longer 64–128-step forms, and 12 FX recipes. Both use the same approved core audio. XL additionally has a **SYNTH** inspector: choose Sample, Kick/Metal/Skin synthesis, or parallel sample+synth; adjust Blend, Body, Strike, Colour and Decay. Set individual track timing profiles and separate Sound/Pattern/Both guards. Right-click a grid step for per-hit Decay, Tone (dark/bright), and Groove locks; GRID keeps timing straight but does not disable timbral locks. XL’s polymetric and hybrid factory kits demonstrates subtle hybrid blends and microtiming; the nonlinear lane stage runs at 4× oversampling. Existing direct outputs, sample layering, scene editing and mute behavior stay intact.

### 1.13.1 — Kit labels and independent XL guards

Factory pads now use meaningful per-kit display aliases (for example **TUNNEL KICK 01**, **TUNNEL CLOSED HAT 01**) throughout the pad grid, lane name, sample inspector and MIDI track labels. The actual PCM identifiers and files are unchanged: no duplicates, renamed source paths, or changes to the approved audio. Aliases are stored as optional metadata in projects, portable banks and compact BETONG codes. Replacing a sound clears its previous alias; old projects without labels retain the original sample name. Stock dice also label generated kits by style while user-imported sample filenames stay intact.

XL sound-only and pattern-only guards now reflect their separate underlying states consistently in both controls and generation. Free keeps its established linked lock.

// Original 1.13 factory bank; legacy arrays remain for old project state.
constexpr KitPreset kKits[] = {
    { "Core Room", { "KRG01_Core_Dry", "KRG02_Deep_Pressure", "HRG01_Closed_Dry", "HRG05_Open_Dark", "CRG01_Clap_Dry", "CRG05_Snare_Dry", "PRG01_Skin_Low", "PRG02_Skin_Mid", "PRG09_Wood_Tick", "PRG13_Valve_Dry", "CRG09_Rim_Dry", "HRG13_Shaker_Dark", "BRG01_Sub_Soft", "SRG01_Dub_Minor", "LRG01_Tuned_Tap", "TRG01_Dust_Dark" }, "Classic Circuits" },
#if BETONG_XL
    { "Pressure Line", { "KRG02_Deep_Pressure", "KRG04_Round_Warm", "HRG02_Closed_Silk", "HRG06_Open_Air", "CRG02_Clap_Soft", "CRG06_Snare_Tight", "PRG03_Skin_High", "PRG04_Rubber_Tom", "PRG10_Wood_Clack", "PRG14_Valve_Late", "CRG10_Rim_Metal", "HRG14_Shaker_Dry", "BRG02_Sub_Roll", "SRG02_Dub_Fifth", "LRG02_Hollow_Ring", "TRG02_Air_Dry" }, "Classic Circuits" },
#endif
#if BETONG_XL
    { "Short Circuit", { "KRG03_Tight_Impact", "KRG07_Short_Rubber", "HRG04_Closed_Tight", "HRG05_Open_Dark", "CRG01_Clap_Dry", "CRG06_Snare_Tight", "PRG01_Skin_Low", "PRG03_Skin_High", "PRG09_Wood_Tick", "PRG21_Pebble", "CRG12_Rim_Short", "HRG16_Shaker_Tight", "BRG03_Muted_Pulse", "SRG05_Chord_Dry", "LRG05_Soft_Pluck", "TRG03_Room_Soft" }, "Classic Circuits" },
#endif
    { "Dry Floor", { "KRG07_Short_Rubber", "KRG01_Core_Dry", "HRG01_Closed_Dry", "HRG08_Open_Soft", "CRG02_Clap_Soft", "CRG06_Snare_Tight", "PRG04_Rubber_Tom", "PRG01_Skin_Low", "PRG10_Wood_Clack", "PRG22_Spring", "CRG12_Rim_Short", "HRG14_Shaker_Dry", "BRG03_Muted_Pulse", "SRG05_Chord_Dry", "LRG06_Dark_Pluck", "TRG01_Dust_Dark" }, "Hypnotic minimal" },
    { "Pocket Steel", { "KRG04_Round_Warm", "KRG07_Short_Rubber", "HRG04_Closed_Tight", "HRG05_Open_Dark", "CRG01_Clap_Dry", "CRG07_Snare_Dark", "PRG05_Pipe_Low", "PRG06_Pipe_Mid", "PRG11_Metal_Tick", "PRG13_Valve_Dry", "CRG10_Rim_Metal", "HRG15_Shaker_Air", "BRG04_Low_Rubber", "SRG06_Chord_Dark", "LRG03_Filtered_Pulse", "TRG02_Air_Dry" }, "Hypnotic minimal" },
    { "Dust Loop", { "KRG01_Core_Dry", "KRG03_Tight_Impact", "HRG09_Tick_Dry", "HRG06_Open_Air", "CRG02_Clap_Soft", "CRG05_Snare_Dry", "PRG01_Skin_Low", "PRG07_Pipe_High", "PRG09_Wood_Tick", "PRG19_Brush_Dry", "CRG11_Rim_Wood", "HRG13_Shaker_Dark", "BRG05_Short_Warm", "SRG05_Chord_Dry", "LRG01_Tuned_Tap", "TRG07_Sand_Dark" }, "Hypnotic minimal" },
#if BETONG_XL
    { "Late Valve", { "KRG08_Weighted_Pulse", "KRG04_Round_Warm", "HRG10_Tick_Paper", "HRG08_Open_Soft", "CRG03_Clap_Wide", "CRG07_Snare_Dark", "PRG03_Skin_High", "PRG08_Steel_Short", "PRG14_Valve_Late", "PRG15_Valve_Dark", "CRG11_Rim_Wood", "HRG16_Shaker_Tight", "BRG08_Dry_Push", "SRG08_Chord_Tight", "LRG05_Soft_Pluck", "TRG08_Air_Warm" }, "Hypnotic minimal" },
#endif
    { "Low Tunnel", { "KRG05_Sub_Dub", "KRG02_Deep_Pressure", "HRG02_Closed_Silk", "HRG05_Open_Dark", "CRG03_Clap_Wide", "CRG07_Snare_Dark", "PRG04_Rubber_Tom", "PRG01_Skin_Low", "PRG13_Valve_Dry", "PRG16_Valve_Soft", "CRG09_Rim_Dry", "HRG13_Shaker_Dark", "BRG06_Low_Dub", "SRG01_Dub_Minor", "LRG02_Hollow_Ring", "TRG06_Tunnel_Soft" }, "Dub drift" },
#if BETONG_XL
    { "Concrete Echo", { "KRG02_Deep_Pressure", "KRG05_Sub_Dub", "HRG01_Closed_Dry", "HRG08_Open_Soft", "CRG02_Clap_Soft", "CRG08_Snare_Room", "PRG02_Skin_Mid", "PRG04_Rubber_Tom", "PRG15_Valve_Dark", "PRG22_Spring", "CRG11_Rim_Wood", "HRG16_Shaker_Tight", "BRG01_Sub_Soft", "SRG03_Dub_Sus", "LRG06_Dark_Pluck", "TRG01_Dust_Dark" }, "Dub drift" },
#endif
#if BETONG_XL
    { "Muted Hall", { "KRG04_Round_Warm", "KRG08_Weighted_Pulse", "HRG04_Closed_Tight", "HRG06_Open_Air", "CRG03_Clap_Wide", "CRG05_Snare_Dry", "PRG04_Rubber_Tom", "PRG06_Pipe_Mid", "PRG10_Wood_Clack", "PRG23_Hollow_Tap", "CRG12_Rim_Short", "HRG13_Shaker_Dark", "BRG07_Bodied_Tap", "SRG02_Dub_Fifth", "LRG08_Muted_Interval", "TRG04_Motor_Texture" }, "Dub drift" },
#endif
    { "Steel Gate", { "KRG06_Steel_Thump", "KRG01_Core_Dry", "HRG03_Closed_Metal", "HRG07_Open_Steel", "CRG04_Clap_Industrial", "CRG06_Snare_Tight", "PRG05_Pipe_Low", "PRG08_Steel_Short", "PRG11_Metal_Tick", "PRG12_Metal_Ring", "CRG10_Rim_Metal", "HRG15_Shaker_Air", "BRG04_Low_Rubber", "SRG06_Chord_Dark", "LRG04_Tuned_Metal", "TRG05_Filtered_Rush" }, "Industrial" },
#if BETONG_XL
    { "Cold Spring", { "KRG03_Tight_Impact", "KRG06_Steel_Thump", "HRG11_Tick_Metal", "HRG07_Open_Steel", "CRG04_Clap_Industrial", "CRG08_Snare_Room", "PRG07_Pipe_High", "PRG04_Rubber_Tom", "PRG22_Spring", "PRG24_Rubber_Tap", "CRG10_Rim_Metal", "HRG16_Shaker_Tight", "BRG07_Bodied_Tap", "SRG07_Chord_Warm", "LRG07_Dry_Interval", "TRG06_Tunnel_Soft" }, "Industrial" },
#endif
#if BETONG_XL
    { "Ash and Sand", { "KRG08_Weighted_Pulse", "KRG03_Tight_Impact", "HRG12_Tick_Late", "HRG06_Open_Air", "CRG02_Clap_Soft", "CRG06_Snare_Tight", "PRG04_Rubber_Tom", "PRG05_Pipe_Low", "PRG18_Sand_Shake", "PRG20_Chain_Short", "CRG11_Rim_Wood", "HRG14_Shaker_Dry", "BRG02_Sub_Roll", "SRG08_Chord_Tight", "LRG03_Filtered_Pulse", "TRG07_Sand_Dark" }, "Industrial" },
#endif
    { "Seven Teeth", { "KRG01_Core_Dry", "KRG07_Short_Rubber", "HRG04_Closed_Tight", "HRG08_Open_Soft", "CRG01_Clap_Dry", "CRG05_Snare_Dry", "PRG01_Skin_Low", "PRG02_Skin_Mid", "PRG09_Wood_Tick", "PRG15_Valve_Dark", "CRG12_Rim_Short", "HRG16_Shaker_Tight", "BRG05_Short_Warm", "SRG03_Dub_Sus", "LRG05_Soft_Pluck", "TRG01_Dust_Dark" }, "Polyrhythm" },
    { "Counterweight", { "KRG02_Deep_Pressure", "KRG08_Weighted_Pulse", "HRG01_Closed_Dry", "HRG05_Open_Dark", "CRG02_Clap_Soft", "CRG07_Snare_Dark", "PRG06_Pipe_Mid", "PRG05_Pipe_Low", "PRG13_Valve_Dry", "PRG24_Rubber_Tap", "CRG10_Rim_Metal", "HRG15_Shaker_Air", "BRG06_Low_Dub", "SRG04_Dub_Third", "LRG08_Muted_Interval", "TRG04_Motor_Texture" }, "Polyrhythm" },
#if BETONG_XL
    { "Off Grid", { "KRG07_Short_Rubber", "KRG04_Round_Warm", "HRG09_Tick_Dry", "HRG06_Open_Air", "CRG03_Clap_Wide", "CRG06_Snare_Tight", "PRG03_Skin_High", "PRG08_Steel_Short", "PRG21_Pebble", "PRG14_Valve_Late", "CRG09_Rim_Dry", "HRG14_Shaker_Dry", "BRG03_Muted_Pulse", "SRG06_Chord_Dark", "LRG07_Dry_Interval", "TRG02_Air_Dry" }, "Polyrhythm" },
#endif
#if BETONG_XL
    { "Blue Hour", { "KRGX02_Short_Piston", "KRG01_Core_Dry", "HRGX02_Closed_Soft_Bronze", "HRGX05_Open_Filtered", "CRGX02_Clap_Soft_Room", "CRG06_Snare_Tight", "PRGX01_Skin_Damped", "PRG01_Skin_Low", "PRGX10_Valve_Soft", "PRGX09_Reed_Hollow", "CRGX03_Rim_Bent", "HRGX08_Shaker_Cloth", "BRG03_Muted_Pulse", "SRG05_Chord_Dry", "LRG06_Dark_Pluck", "TRG01_Dust_Dark" }, "Romanian minimal" },
    { "Dust Cabinet", { "KRGX04_Low_Rubber", "KRG03_Tight_Impact", "HRGX04_Closed_Dry_Dust", "HRGX05_Open_Filtered", "CRG02_Clap_Soft", "CRGX04_Snare_Wood", "PRG01_Skin_Low", "PRGX03_Rubber_Body", "PRGX08_Snap_Tight", "PRGX12_Brush_Cloth", "CRG11_Rim_Wood", "HRGX08_Shaker_Cloth", "BRG05_Short_Warm", "SRGX01_Muted_Suspended", "LRG01_Tuned_Tap", "TRG07_Sand_Dark" }, "Romanian minimal Hybrid" },
    { "Bent Plate", { "KRGX03_Heavy_Impact", "KRG01_Core_Dry", "HRGX03_Closed_Hollow_Lid", "HRGX06_Open_Chain", "CRGX01_Clap_Dry_Wire", "CRG06_Snare_Tight", "PRG05_Pipe_Low", "PRG08_Steel_Short", "PRGX05_Pipe_Resonance", "PRGX11_Metal_Tick", "CRGX03_Rim_Bent", "HRG15_Shaker_Air", "BRG04_Low_Rubber", "SRG06_Chord_Dark", "LRGX01_Tuned_Modal", "TRG05_Filtered_Rush" }, "Industrial Hybrid" },
    { "Steel Contact", { "KRGX02_Short_Piston", "KRG06_Steel_Thump", "HRGX01_Closed_Thin_Plate", "HRGX06_Open_Chain", "CRG04_Clap_Industrial", "CRG08_Snare_Room", "PRGX04_Hollow_Cylinder", "PRGX06_Shell_Short", "PRGX07_Spring_Dry", "PRGX11_Metal_Tick", "CRG10_Rim_Metal", "HRGX07_Shaker_Glass", "BRG07_Bodied_Tap", "SRG07_Chord_Warm", "LRG07_Dry_Interval", "TRG06_Tunnel_Soft" }, "Industrial" },
    { "Deep Chamber", { "KRGX01_Deep_Plunger", "KRG02_Deep_Pressure", "HRGX02_Closed_Soft_Bronze", "HRGX05_Open_Filtered", "CRGX02_Clap_Soft_Room", "CRG07_Snare_Dark", "PRG04_Rubber_Tom", "PRGX02_Skin_Warm", "PRGX09_Reed_Hollow", "PRGX10_Valve_Soft", "CRG09_Rim_Dry", "HRG13_Shaker_Dark", "BRG06_Low_Dub", "SRGX02_Deep_Dub_Fifth", "LRGX02_Soft_Resonant", "TRG06_Tunnel_Soft" }, "Dub drift Hybrid" },
    { "Tape Return", { "KRGX04_Low_Rubber", "KRG05_Sub_Dub", "HRGX04_Closed_Dry_Dust", "HRG08_Open_Soft", "CRG02_Clap_Soft", "CRG08_Snare_Room", "PRGX03_Rubber_Body", "PRG04_Rubber_Tom", "PRGX02_Skin_Warm", "PRGX12_Brush_Cloth", "CRGX03_Rim_Bent", "HRG16_Shaker_Tight", "BRG01_Sub_Soft", "SRGX01_Muted_Suspended", "LRG06_Dark_Pluck", "TRG01_Dust_Dark" }, "Dub drift" },
    { "Round Circuit", { "KRGX04_Low_Rubber", "KRG02_Deep_Pressure", "HRGX01_Closed_Thin_Plate", "HRG05_Open_Dark", "CRGX02_Clap_Soft_Room", "CRGX04_Snare_Wood", "PRG01_Skin_Low", "PRGX02_Skin_Warm", "PRGX08_Snap_Tight", "PRG13_Valve_Dry", "CRG09_Rim_Dry", "HRGX07_Shaker_Glass", "BRG01_Sub_Soft", "SRG01_Dub_Minor", "LRG01_Tuned_Tap", "TRG01_Dust_Dark" }, "Classic Circuits" },
    { "Piston Pulse", { "KRGX02_Short_Piston", "KRG07_Short_Rubber", "HRGX04_Closed_Dry_Dust", "HRGX05_Open_Filtered", "CRGX01_Clap_Dry_Wire", "CRG06_Snare_Tight", "PRGX01_Skin_Damped", "PRG03_Skin_High", "PRGX04_Hollow_Cylinder", "PRGX10_Valve_Soft", "CRGX03_Rim_Bent", "HRG16_Shaker_Tight", "BRG03_Muted_Pulse", "SRG05_Chord_Dry", "LRG05_Soft_Pluck", "TRG03_Room_Soft" }, "Classic Circuits Hybrid" },
    { "Fivefold Loop", { "KRGX01_Deep_Plunger", "KRG07_Short_Rubber", "HRGX03_Closed_Hollow_Lid", "HRGX06_Open_Chain", "CRG01_Clap_Dry", "CRGX04_Snare_Wood", "PRGX01_Skin_Damped", "PRG02_Skin_Mid", "PRGX05_Pipe_Resonance", "PRGX08_Snap_Tight", "CRG12_Rim_Short", "HRGX07_Shaker_Glass", "BRG05_Short_Warm", "SRG03_Dub_Sus", "LRGX01_Tuned_Modal", "TRG01_Dust_Dark" }, "Polyrhythm Hybrid" },
    { "Hollow Count", { "KRGX04_Low_Rubber", "KRG08_Weighted_Pulse", "HRGX02_Closed_Soft_Bronze", "HRGX05_Open_Filtered", "CRG02_Clap_Soft", "CRG07_Snare_Dark", "PRG06_Pipe_Mid", "PRGX04_Hollow_Cylinder", "PRGX09_Reed_Hollow", "PRGX11_Metal_Tick", "CRGX03_Rim_Bent", "HRG15_Shaker_Air", "BRG06_Low_Dub", "SRGX01_Muted_Suspended", "LRG08_Muted_Interval", "TRG04_Motor_Texture" }, "Polyrhythm Hybrid" },
    { "Thread Pocket", { "KRGX02_Short_Piston", "KRG07_Short_Rubber", "HRGX04_Closed_Dry_Dust", "HRGX05_Open_Filtered", "CRGX02_Clap_Soft_Room", "CRG07_Snare_Dark", "PRG05_Pipe_Low", "PRGX03_Rubber_Body", "PRGX07_Spring_Dry", "PRGX10_Valve_Soft", "CRG10_Rim_Metal", "HRGX08_Shaker_Cloth", "BRG04_Low_Rubber", "SRG06_Chord_Dark", "LRG03_Filtered_Pulse", "TRG02_Air_Dry" }, "Hypnotic minimal Hybrid" },
    { "North Line", { "KRGX01_Deep_Plunger", "KRG04_Round_Warm", "HRGX01_Closed_Thin_Plate", "HRGX06_Open_Chain", "CRG03_Clap_Wide", "CRGX04_Snare_Wood", "PRGX02_Skin_Warm", "PRG08_Steel_Short", "PRGX06_Shell_Short", "PRGX12_Brush_Cloth", "CRG11_Rim_Wood", "HRG16_Shaker_Tight", "BRG08_Dry_Push", "SRG08_Chord_Tight", "LRGX02_Soft_Resonant", "TRG08_Air_Warm" }, "Hypnotic minimal" },
#endif
    { "Foundation Dry", { "KRG01_Core_Dry", "KRG04_Round_Warm", "HRG01_Closed_Dry", "HRG08_Open_Soft", "CRG02_Clap_Soft", "CRG06_Snare_Tight", "PRG04_Rubber_Tom", "PRG01_Skin_Low", "PRG10_Wood_Clack", "PRG22_Spring", "CRG12_Rim_Short", "HRG14_Shaker_Dry", "BRG01_Sub_Soft", "SRG01_Dub_Minor", "LRG01_Tuned_Tap", "TRG01_Dust_Dark" }, "Foundation" },
    { "Foundation Deep", { "KRG02_Deep_Pressure", "KRG04_Round_Warm", "HRG02_Closed_Silk", "HRG08_Open_Soft", "CRG02_Clap_Soft", "CRG06_Snare_Tight", "PRG04_Rubber_Tom", "PRG01_Skin_Low", "PRG13_Valve_Dry", "PRG22_Spring", "CRG12_Rim_Short", "HRG14_Shaker_Dry", "BRG01_Sub_Soft", "SRG01_Dub_Minor", "LRG01_Tuned_Tap", "TRG01_Dust_Dark" }, "Foundation" },
    { "Foundation Steel", { "KRG03_Tight_Impact", "KRG04_Round_Warm", "HRG03_Closed_Metal", "HRG08_Open_Soft", "CRG02_Clap_Soft", "CRG06_Snare_Tight", "PRG08_Steel_Short", "PRG01_Skin_Low", "PRG10_Wood_Clack", "PRG22_Spring", "CRG10_Rim_Metal", "HRG14_Shaker_Dry", "BRG01_Sub_Soft", "SRG01_Dub_Minor", "LRG01_Tuned_Tap", "TRG01_Dust_Dark" }, "Foundation" },
    { "Foundation Air", { "KRG04_Round_Warm", "KRG04_Round_Warm", "HRG04_Closed_Tight", "HRG06_Open_Air", "CRG02_Clap_Soft", "CRG06_Snare_Tight", "PRG04_Rubber_Tom", "PRG01_Skin_Low", "PRG10_Wood_Clack", "PRG22_Spring", "CRG12_Rim_Short", "HRG15_Shaker_Air", "BRG01_Sub_Soft", "SRG01_Dub_Minor", "LRG01_Tuned_Tap", "TRG01_Dust_Dark" }, "Foundation" },
};
constexpr int kNumKits=sizeof(kKits)/sizeof(kKits[0]);
constexpr PatternPreset kPatterns[] = {
    { "Dry Floor", .07f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "11:16:...x...g...x....", "9:16:.....x......x..", "4:16:..............x...............x.", nullptr }, "Hypnotic minimal" },
    { "Pocket Line", .11f, { "1:16:X...x...x...x...", "3:16:..x..gx...x..gx.", "5:16:............x...............x...", "9:16:...x.....x...", "12:16:.......x.......x", nullptr }, "Hypnotic minimal" },
    { "Rail Pulse", .04f, { "1:16:X...x...x...x...", "3:16:.x....x..x....x.", "10:16:..x....x...", "11:16:.......x.......x", "4:16:..........x...............x.....", nullptr }, "Hypnotic minimal" },
    { "Quiet Relay", .14f, { "1:16:X...x...x...x...", "3:16:..x...x..gx...x.", "9:16:...x.......x...x.", "12:16:.....x.....x", "5:16:............................x...", nullptr }, "Hypnotic minimal" },
    { "Core Circuit", .03f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "5:16:....x.......x...", "4:16:......x.......x.", "11:16:.......x...........x............", nullptr }, "Classic Circuits" },
    { "Dry Machine", .09f, { "1:16:X...x...x...x...", "3:16:.xx...x..xx...x.", "5:16:....x.......x...", "7:16:.......x.......x", "12:16:...x......x....", nullptr }, "Classic Circuits" },
    { "Rubber Clock", .08f, { "1:16:X...x...x...x...", "3:16:..x..x....x..x..", "6:16:............x...............x...", "9:16:...x...x......x.", "4:16:......x...............x.........", nullptr }, "Classic Circuits" },
    { "Tunnel Air", .08f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "9:16:...x.......x....", "14:16:.......x...............x........", "11:16:....x....x...", nullptr }, "Dub drift" },
    { "Muted Echo", .12f, { "1:16:X...x...x...x...", "3:16:..x..g....x...x.", "5:16:............x.............x.....", "14:16:.......x.........x......", "12:16:......x.....x..", nullptr }, "Dub drift" },
    { "Deep Return", .06f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "7:16:.......x.....x..", "14:16:...x...............x............", "4:16:..........x...................x.", nullptr }, "Dub drift" },
    { "Steel Tension", .06f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "9:16:..x.....x....", "11:16:...x.......x...x", "6:16:............x...............x...", nullptr }, "Industrial" },
    { "Valve Sequence", .10f, { "1:16:X...x...x...x...", "3:16:..x..x....x...x.", "10:16:...x......x....x.", "12:16:..x.....x..", "5:16:....................x...........", nullptr }, "Industrial" },
    { "Ash Groove", .08f, { "1:16:X...x...x...x...", "3:16:.x....x..x....x.", "7:16:...x.........x..", "11:16:.....x......x..", "4:16:..............x.......x.........", nullptr }, "Industrial" },
    { "Three Against Four", .09f, { "1:16:X...x...x...x...", "3:16:..x...x...x.", "9:16:....x.....x..x.", "11:16:...x....x..", "5:16:............x...............x...", nullptr }, "Polyrhythm" },
    { "Five Steps Late", .13f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "10:16:..x..", "7:16:.....x.....x.", "12:16:...x.....x......x..", nullptr }, "Polyrhythm" },
    { "Counterweight", .07f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x", "9:16:...x....x..", "11:16:....x.......x....", "4:16:......x.......................x.", nullptr }, "Polyrhythm" },
    { "Long Turn", .10f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "10:16:....x......x.....x.", "7:16:.......x......x......x.", "12:16:.....x.....x.", nullptr }, "Polyrhythm" },
    { "Iron Pocket", .05f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "11:16:...x...g...x...x", "9:16:.....x.......x..", "5:16:............x...................", nullptr }, "Hypnotic minimal" },
    { "Late Pocket", .08f, { "1:16:X...x...x...x...", "3:16:..x...X...x...g.", "9:16:....g.X.x..x....", "11:16:...x....g......x", "4:16:..............x.................", nullptr }, "Hypnotic minimal" },
    { "Rail Counter", .10f, { "1:16:X...x...x...x...", "3:16:..x.x.......x.x.", "12:16:...g...x.....g..", "10:16:..x....x....x", "5:16:............x...................", nullptr }, "Hypnotic minimal" },
    { "Recessed Roll", .09f, { "1:16:X...x...x...x...", "3:16:.x....g..X.x....", "9:16:......x....x...", "11:16:...x...........", "4:16:..g...............x.............", nullptr }, "Hypnotic minimal" },
    { "After Midnight", .12f, { "1:16:X...x...x...x...", "3:16:...g..x.....X...", "9:16:..x....g..X....", "5:16:........x.......................", "12:16:x..g..x..g..x..", nullptr }, "Hypnotic minimal" },
    { "Offset Six", .07f, { "1:16:X...x...x...x...", "3:16:..x...X...x...g.", "10:16:x....g....x..", "11:16:...x.....g..x..", "12:16:..x...g....", nullptr }, "Polyrhythm" },
    { "Fifteen Gears", .11f, { "1:16:X...x...x...x...", "3:16:..x...g...x...g", "9:16:....X....x...", "11:16:...x.................", "4:16:......x.......g..............x..", nullptr }, "Polyrhythm" },
    { "Afterhours Cloth", .17f, { "1:16:X...x...x...x...", "3:16:..g...x...g...x.", "11:16:...x......g....x", "12:16:....x.....g..", "9:16:.......x..............g.........", nullptr }, "Romanian minimal" },
    { "Soft Steps", .15f, { "1:16:X...x...x...x...", "3:16:.g....x..g....x.", "9:16:...x........g..", "12:16:..g.....x..", "5:16:............................g...", nullptr }, "Romanian minimal" },
    { "Quiet Interlock", .13f, { "1:16:X...x...x...x...", "3:16:..x...g...x...g", "11:16:.....x.....g.", "10:16:...x........x.......", "4:16:..............g...............x.", nullptr }, "Romanian minimal" },
    { "Late Room", .16f, { "1:16:X...x...x...x...", "3:16:...g..x.....X...", "9:16:..x.....g.......x", "12:16:..g...x.....g", "11:16:...........x....................", nullptr }, "Romanian minimal" },
    { "Three Gears", .085f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x", "9:16:...x.....x...", "11:16:...x...", "12:16:.......x...............x........", nullptr }, "Polyrhythm" },
#if BETONG_XL
    { "Thread Motif", .11f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x...x...x...x...x...x...x...x...x...x...x...x....g", "9:16:...x.......x.......x.......x....", "11:16:...x.......x...", "4:16:..............x...............x...............x...............x.", "12:16:.......x...............x...............x........", nullptr }, "XL hypnotic minimal" },
    { "Blue Hour Drift", .16f, { "1:16:X...x...x...x...", "3:16:..x...g...x...x...x...x.......x...x...g...x.......x...x...x...x.", "11:16:....x.....x..", "9:16:.....x.......x........x......x..", "12:16:.......x...........x...............g............", "5:16:............................x...............................x...", nullptr }, "XL Romanian minimal" },
    { "Soft Room Cycle", .18f, { "1:16:X...x...x...x...", "3:16:.x....x..g....x...x...x...x...x.", "9:16:.....x......x..", "12:16:....x....x.", "11:16:.......x..........x................x...........x...............x", "4:16:..............x..............x..................", nullptr }, "XL Romanian minimal" },
    { "Fivefold Return", .10f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x", "9:16:...x.....x...", "11:16:...x...", "10:16:.......x..............x.........", "12:16:...........x...............x..............x.....", nullptr }, "XL Polyrhythm" },
    { "Long Gear Mesh", .08f, { "1:16:X...x...x...x...", "3:16:..x...x...x..", "9:16:....x.......x....", "11:16:...x....x....x.", "4:16:..............x...............x...............x...............x.", "5:16:............................x...............................x...............................x...............................x...", nullptr }, "XL Polyrhythm" },
    { "Tunnel Offset", .15f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "9:16:....x.......x....x.", "10:16:..x....", "12:16:......x......x......x..", "11:16:...........x...............x...............x...............x...............x...............x....", nullptr }, "XL Polyrhythm" },
    { "Echo Transit", .07f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "9:16:.....x.......x.", "14:16:.......x...............x...............x...............x........", "11:16:...x...............x........x...", "4:16:..............x...............x...............x...............x.", nullptr }, "XL Dub drift" },
    { "Deep Chamber Turn", .09f, { "1:16:X...x...x...x...", "3:16:..x...x..g....x...x...x...x...x.", "7:16:......x.......x..", "14:16:.......x...............x.....................x.........................x...............x........", "12:16:....x.....x..", "5:16:............................x...............................x...", nullptr }, "XL Dub drift" },
    { "Steel Tread", .05f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "9:16:..x.....x....", "11:16:...x.......x...x...x.......x....", "6:16:............x...............x...............x...............x...", "10:16:.....x...............x.................x........", nullptr }, "XL Industrial" },
    { "Iron Arc", .08f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x...x...x...x...x.", "10:16:...x......x....x.", "7:16:....x.........x....", "11:16:.......x...............x...............x...............x........", "5:16:............x...............x...", nullptr }, "XL Industrial" },
    { "Dry Circuit Long", .06f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x...x...x...x...x.", "5:16:....x.......x.......x.......x.......x.......x.......x.......x...", "4:16:......x.......x.......x.......x.", "11:16:...x........x..", "9:16:.......x...............x...............x........", nullptr }, "XL Classic Circuits" },
    { "Night Pocket Eight", .12f, { "1:16:X...x...x...x...", "3:16:..x...x..gx...x.", "9:16:.....x......x..", "11:16:.......x...............x...............x...............x...............x...............x...............x...............x........", "4:16:..............x...............................x.................", "5:16:............................x...............................x...............................x...", nullptr }, "XL Hypnotic minimal" },
#endif
    { "Foundation Dry", 0.025f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "11:16:.......x.......x", "9:16:.....x.......x..", nullptr }, "Foundation" },
    { "Foundation Pocket", 0.055f, { "1:16:X...x...x...x...", "3:16:..x...g...x...x.", "5:16:....x.......x...", "7:16:...x.......x....", nullptr }, "Foundation" },
    { "Foundation Sparse", 0.020f, { "1:16:X...x...x...x...", "3:16:..x.......x...x.", "11:16:...............x", "12:16:......x......x..", nullptr }, "Foundation" },
    { "Foundation Dub Space", 0.060f, { "1:16:X...x...x...x...", "3:16:..x...x...x.....", "11:16:.......x.......x", "15:16:......x.......x.", nullptr }, "Foundation" },
    { "Foundation Rail", 0.045f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "11:16:...g.......x....", "9:16:.....x.....x...", nullptr }, "Foundation" },
    { "Foundation Night", 0.070f, { "1:16:X...x...x...x...", "3:16:..x....g..x...x.", "5:16:............x...", "12:16:...x.....x.....x", nullptr }, "Foundation" },
    { "Foundation Pressure", 0.035f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "5:16:....x.......x...", "8:16:.......x.......x", "11:16:.....g..........", nullptr }, "Foundation" },
    { "Foundation Air", 0.060f, { "1:16:X...x...x...x...", "3:16:..x.......x...x.", "4:16:......x.........", "9:16:.......x.......x", nullptr }, "Foundation" },
#if BETONG_XL
    { "Foundation XL Counterline", 0.040f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "11:16:............x...", "9:16:...x......x....", "12:16:.....x.", nullptr }, "Foundation" },
    { "Foundation XL Deep Pulse", 0.035f, { "1:16:X...x...x...x...", "3:16:..x.......x...x.", "11:16:.......x.......x", "8:16:.....x.....x.", nullptr }, "Foundation" },
    { "Foundation XL Offset Room", 0.060f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "5:16:............x...", "15:16:...x....x..", nullptr }, "Foundation" },
    { "Foundation XL Low Motion", 0.025f, { "1:16:X...x...x...x...", "3:16:..x.......x.....", "12:16:.......x.......x", "9:16:.....x......x..", nullptr }, "Foundation" },
    { "Foundation XL Silt", 0.045f, { "1:16:X...x...x...x...", "3:16:......x.......x.", "11:16:...x.......x....", "7:16:.....x...", nullptr }, "Foundation" },
    { "Foundation XL Tension", 0.040f, { "1:16:X...x...x...x...", "3:16:..x...x...x...x.", "11:16:.......x........", "8:16:...x.....x...", nullptr }, "Foundation" },
    { "Foundation XL Soft Steel", 0.065f, { "1:16:X...x...x...x...", "3:16:..x.......x...x.", "5:16:............x...", "9:16:....x.......x..", "12:16:.............g..", nullptr }, "Foundation" },
    { "Foundation XL Open Space", 0.060f, { "1:16:X...x...x...x...", "3:16:..x...x.......x.", "11:16:.......x.......x", "15:16:...........x....", nullptr }, "Foundation" },
#endif
};
constexpr int kNumPatterns=sizeof(kPatterns)/sizeof(kPatterns[0]);
constexpr FxPreset kFx[] = {
    { "Dry Reference", 2, 0.24f, 0.55f, 0.0f, 0.0f, 0.4f, 0.1f, 90.0f, 0.9f, 0.0f, 0.0f, 0.0f, "00000000", "00000000", "00000000", "00000000", "00000000", "Minimal" },
    { "Pocket Echo", 2, 0.32f, 0.49f, 0.04f, 0.16f, 0.4f, 0.1f, 90.0f, 0.9f, 0.0f, 0.0f, 0.0f, "00030000", "00000000", "00000000", "00000000", "00000000", "Minimal" },
    { "Soft Repeat", 3, 0.5f, 0.38f, 0.08f, 0.23f, 0.5f, 0.12f, 95.0f, 0.9f, 0.0f, 0.0f, 0.0f, "00050000", "00000000", "00000000", "00000000", "00000000", "Dub" },
    { "Dark Return", 1, 0.57f, 0.29f, 0.12f, 0.27f, 0.54f, 0.12f, 95.0f, 0.9f, 0.0f, 0.0f, 0.0f, "00060000", "00000000", "00000000", "00000000", "00000000", "Dub" },
    { "Side Tap", 4, 0.42f, 0.55f, 0.04f, 0.18f, 0.4f, 0.1f, 90.0f, 0.9f, 0.0f, 0.0f, 0.0f, "00340000", "00000000", "00000000", "00000000", "00000000", "Dub" },
    { "Sub Pressure", 2, 0.24f, 0.5f, 0.0f, 0.0f, 0.55f, 0.14f, 93.0f, 0.96f, 0.14f, 0.0f, 0.0f, "00000000", "40000000", "00000000", "00000000", "00000000", "Rumble" },
    { "Tight Room", 2, 0.24f, 0.55f, 0.02f, 0.1f, 0.4f, 0.1f, 90.0f, 0.9f, 0.0f, 0.0f, 0.0f, "00030000", "00000000", "00000000", "00000000", "00000000", "Industrial" },
    { "Steel Air", 1, 0.42f, 0.38f, 0.05f, 0.17f, 0.4f, 0.1f, 90.0f, 0.9f, 0.0f, 0.0f, 0.0f, "00040000", "00000000", "00000000", "00000000", "00000000", "Industrial" },
#if BETONG_XL
    { "Damped Plate", 2, .30f, .43f, .03f, .13f, .4f, .1f, 90.f, .9f, 0.f, 0.f, 0.f, "00003000", "00000000", "00000000", "00000000", "00000000", "Industrial" },
    { "Dub Chamber", 3, .51f, .32f, .08f, .22f, .4f, .1f, 90.f, .9f, 0.f, 0.f, 0.f, "00050000", "00000000", "00000000", "00000000", "00000000", "Dub" },
    { "Quiet Tail", 4, .38f, .46f, .04f, .16f, .4f, .1f, 90.f, .9f, 0.f, 0.f, 0.f, "00040000", "00000000", "00000000", "00000000", "00000000", "Minimal" },
    { "Rumble Underlay", 2, .25f, .42f, .04f, .08f, .56f, .12f, 92.f, .98f, .14f, 0.f, 0.f, "00030000", "40000000", "00000000", "00000000", "00000000", "Rumble" },
#endif
    { "Foundation Dry", 2, 0.24f, 0.55f, 0.0f, 0.0f, 0.4f, 0.1f, 90.0f, 0.9f, 0.0f, 0.0f, 0.0f, "00000000", "00000000", "00000000", "00000000", "00000000", "Foundation" },
};
constexpr int kNumFx=sizeof(kFx)/sizeof(kFx[0]);

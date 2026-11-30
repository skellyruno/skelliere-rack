#pragma once
#include "Modules.h"
#include <vector>
#include <utility>
#include <array>

namespace skl {
struct FSlot { int type; std::vector<std::pair<int, float>> set; bool on=true; };   // knob index -> real value
struct FPreset { const char* name; std::vector<FSlot> slots; };

inline const std::vector<FPreset>& factory() {
    static const std::vector<FPreset> list = {
        { "Silk Lead", {
            { Tune, {{0, 25.f}} },
            { Eq, {{0, 90.f}, {2, -2.f}, {3, 1.5f}, {4, 1.f}} },
            { Comp, {{0, -26.f}, {1, 3.5f}, {2, 12.f}, {3, 140.f}, {4, 5.f}} },
            { DeEss, {} },
            { Sat, {{0, 5.f}, {2, 0.35f}} },
            { Air, {{0, 3.5f}} },
            { Limiter, {} } } },
        { "Warm Vocal", {
            { Comp, {{0, -22.f}, {1, 2.5f}, {2, 20.f}, {3, 200.f}, {4, 3.f}} },
            { Sat, {{0, 9.f}, {1, 8000.f}, {2, 0.5f}} },
            { DeEss, {} },
            { Chorus, {{2, 0.18f}} },
            { Delay, {{3, 0.18f}} },
            { skl::Reverb, {{3, 0.22f}} } } },
        { "Glue Bus", {
            { Trim, {{0, -2.f}} },
            { Eq, {{0, 30.f}, {1, 1.f}, {4, 1.5f}} },
            { Sat, {{0, 4.f}, {2, 0.4f}} },
            { Comp, {{0, -18.f}, {1, 2.f}, {2, 30.f}, {3, 250.f}, {4, 2.f}} },
            { Limiter, {{0, 2.f}} } } },
        { "Empty rack", {} },
        { "Velvet Lead", {
            {NoiseGateUnified,{{0,-52.f},{1,24.f},{2,95.f},{3,145.f}}},
            {LevelUnified,{{2,-23.f},{3,4.f},{4,300.f},{5,1.f}}},
            {DualFilter,{{0,75.f},{1,18000.f}}},
            {FastComp,{{0,4.f},{1,0.f},{2,.45f},{3,180.f},{4,-1.f},{5,1.f}}},
            {DeEsserUnified,{{0,7000.f},{1,-28.f},{2,4.f},{3,90.f},{5,1.f}}},
            {SkellRubyQ,{{0,-1.f},{1,120.f},{2,-1.5f},{3,550.f},{4,1.2f},{5,10000.f}}},
            {DriveUnified,{{0,4.f},{1,14000.f},{2,.16f},{3,0.f}}},
            {Limiter,{{0,0.f},{1,-1.5f}}} } },
        { "Front Row", {
            {DualFilter,{{0,85.f},{1,19000.f}}},
            {FastComp,{{0,6.f},{1,1.f},{2,.35f},{3,110.f},{4,0.f},{5,0.f}}},
            {ProgramOpto,{{0,-24.f},{1,2.f},{2,25.f},{3,280.f},{4,100.f},{5,1.f}}},
            {DeEsserUnified,{{0,7500.f},{1,-30.f},{2,5.f},{3,80.f},{5,1.f}}},
            {SkellRubyQ,{{0,-1.f},{1,140.f},{2,1.f},{3,2000.f},{4,1.5f},{5,11000.f}}},
            {AirUnified,{{0,.1f},{1,.12f},{2,1.f},{3,-1.f}}},
            {EchoUnified,{{0,95.f},{1,0.f},{2,6500.f},{3,.12f},{4,.3f},{5,2.f}}},
            {Limiter,{{0,0.f},{1,-1.5f}}} } },
        { "Analog Bus", {
            {LevelUnified,{{0,-3.f}}},
            {SkellRubyQ,{{0,.5f},{1,100.f},{2,-.5f},{3,350.f},{4,.8f},{5,10000.f}}},
            {BusComp,{{0,-18.f},{1,2.f},{2,30.f},{3,250.f},{4,0.f}}},
            {SkellMixHead,{{0,0.f},{1,.15f},{2,0.f},{3,-1.f},{4,1.f},{5,0.f}}},
            {StereoUnified,{{0,1.f},{1,100.f},{2,0.f}}},
            {ClipUnified,{{0,0.f},{1,-1.f},{2,.35f},{3,2.f}}},
            {Limiter,{{0,0.f},{1,-1.5f}}} } }
,
        // Recording and companion adlib collection; IDs 0-13 remain in place.
        { "Record - Clean Studio", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.7f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,115.00f},{1,-3.20f},{2,-4.85f},{3,3.25f},{4,5.90f}}},
            {LevelUnified,{{0,0.0f},{1,0.0f},{2,-18.0f},{3,3.0f},{4,310.0f},{5,1.0f}}},
            {FastComp,{{0,-5.0f},{1,0.0f},{2,0.7f},{3,65.0f},{4,9.0f},{5,1.0f}}},
            {ProgramOpto,{{0,-21.0f},{1,1.9f},{2,24.0f},{3,100.0f},{4,100.0f},{5,7.0f}}},
            {DeEsserUnified,{{0,6800.0f},{1,-32.0f},{2,2.50f},{3,95.0f},{4,0.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-1.5f},{1,130.f},{2,-1.0f},{3,350.f},{4,6.0f},{5,6500.f}}},
            {Limiter,{{0,3.0f},{1,-2.5f},{2,35.0f}}} } },
        { "Record - Forward Rap", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.7f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,140.00f},{1,-3.80f},{2,-6.60f},{3,5.70f},{4,6.10f}}},
            {LevelUnified,{{0,0.0f},{1,0.0f},{2,-18.0f},{3,3.0f},{4,170.0f},{5,1.0f}}},
            {FastComp,{{0,-2.0f},{1,0.0f},{2,0.4f},{3,65.0f},{4,9.0f},{5,0.0f}}},
            {ProgramOpto,{{0,-21.0f},{1,1.9f},{2,11.0f},{3,100.0f},{4,110.0f},{5,7.0f}}},
            {DriveUnified,{{0,3.f},{1,14000.f},{2,.08f},{3,0.f}}},
            {DeEsserUnified,{{0,6800.0f},{1,-32.0f},{2,4.00f},{3,65.0f},{4,0.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-1.5f},{1,130.f},{2,-1.0f},{3,350.f},{4,4.0f},{5,6500.f}}},
            {Limiter,{{0,3.0f},{1,-2.5f},{2,35.0f}}} } },
        { "Record - Bright Pop", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.7f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,130.00f},{1,-3.80f},{2,-5.90f},{3,4.50f},{4,8.80f}}},
            {ProgramOpto,{{0,-21.0f},{1,1.9f},{2,15.0f},{3,100.0f},{4,100.0f},{5,10.0f}}},
            {LevelUnified,{{0,0.f},{1,0.f},{2,-18.0f},{3,3.0f},{4,280.f},{5,1.f}}},
            {AirUnified,{{0,0.11f},{1,0.23f},{2,1.0f},{3,-0.5f},{4,12000.0f},{5,1.0f}}},
            {DeEsserUnified,{{0,7300.0f},{1,-33.0f},{2,4.50f},{3,100.0f},{4,0.0f},{5,1.0f}}},
            {RoomUnified,{{0,1.05f},{1,30.0f},{2,10500.0f},{3,0.095f},{4,0.45f},{5,0.0f}}},
            {SkellRubyQ,{{0,-1.5f},{1,130.f},{2,-1.0f},{3,350.f},{4,4.0f},{5,6500.f}}},
            {Limiter,{{0,3.0f},{1,-2.5f},{2,35.0f}}} } },
        { "Record - Velvet RnB", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.7f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,115.00f},{1,-2.15f},{2,-5.20f},{3,3.05f},{4,6.20f}}},
            {ProgramOpto,{{0,-21.0f},{1,1.9f},{2,27.0f},{3,100.0f},{4,80.0f},{5,10.0f}}},
            {DriveUnified,{{0,5.0f},{1,11000.0f},{2,0.16f},{3,0.0f}}},
            {DeEsserUnified,{{0,6400.0f},{1,-32.0f},{2,3.00f},{3,110.0f},{4,0.0f},{5,1.0f}}},
            {Chorus,{{0,.48f},{1,.18f},{2,.055f}}},
            {RoomUnified,{{0,2.45f},{1,38.0f},{2,6900.0f},{3,0.27f},{4,0.16f},{5,1.0f}}},
            {SkellRubyQ,{{0,-1.5f},{1,130.f},{2,-1.0f},{3,350.f},{4,6.0f},{5,6500.f}}},
            {Limiter,{{0,3.0f},{1,-2.5f},{2,35.0f}}} } },
        { "Record - Underground Rap", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.7f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,135.00f},{1,-3.80f},{2,-6.10f},{3,4.40f},{4,8.40f}}},
            {ProgramOpto,{{0,-21.0f},{1,1.9f},{2,12.0f},{3,100.0f},{4,100.0f},{5,10.0f}}},
            {DeEsserUnified,{{0,6900.0f},{1,-33.0f},{2,4.00f},{3,90.0f},{4,0.0f},{5,1.0f}}},
            {FlangNative,{{0,2.0f},{1,0.48f},{2,0.27f},{3,0.43f},{4,0.84f},{5,0.34f}}},
            {EchoUnified,{{0,229.0f},{1,0.43f},{2,6800.0f},{3,0.32f},{4,0.23f},{5,4.0f}}},
            {RoomUnified,{{0,0.95f},{1,24.0f},{2,7200.0f},{3,0.04f},{4,0.5f},{5,0.0f}}},
            {SkellRubyQ,{{0,-1.5f},{1,130.f},{2,-1.0f},{3,350.f},{4,6.0f},{5,6500.f}}},
            {Limiter,{{0,3.0f},{1,-2.5f},{2,35.0f}}} } },
        { "Record - Intimate Vocal", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.7f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,113.00f},{1,-2.50f},{2,-5.10f},{3,3.95f},{4,7.90f}}},
            {LevelUnified,{{0,0.0f},{1,0.0f},{2,-18.0f},{3,3.0f},{4,340.0f},{5,1.0f}}},
            {ProgramOpto,{{0,-21.0f},{1,1.9f},{2,26.0f},{3,100.0f},{4,85.0f},{5,8.0f}}},
            {DriveUnified,{{0,3.f},{1,15000.f},{2,.07f},{3,0.f}}},
            {AirUnified,{{0,0.08f},{1,0.16f},{2,1.0f},{3,-0.4f},{4,13000.0f},{5,1.0f}}},
            {DeEsserUnified,{{0,6800.0f},{1,-33.0f},{2,3.50f},{3,105.0f},{4,0.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-1.5f},{1,130.f},{2,-1.0f},{3,350.f},{4,6.0f},{5,6500.f}}},
            {Limiter,{{0,3.0f},{1,-2.5f},{2,35.0f}}} } },
        { "Record - Wide Adlibs", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.7f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,145.00f},{1,-3.90f},{2,-5.80f},{3,3.80f},{4,7.20f}}},
            {ProgramOpto,{{0,-21.0f},{1,1.9f},{2,16.0f},{3,100.0f},{4,100.0f},{5,10.0f}}},
            {DeEsserUnified,{{0,6900.0f},{1,-32.0f},{2,3.50f},{3,90.0f},{4,0.0f},{5,1.0f}}},
            {Doubler,{{0,18.0f},{1,5.0f},{2,0.4f},{3,0.78f},{4,0.19f}}},
            {EchoUnified,{{0,109.f},{1,.18f},{2,7800.f},{3,.065f},{4,.65f},{5,4.f}}},
            {RoomUnified,{{0,1.6f},{1,34.0f},{2,8400.0f},{3,0.13f},{4,0.45f},{5,0.0f}}},
            {SkellRubyQ,{{0,-1.5f},{1,130.f},{2,-1.0f},{3,350.f},{4,6.0f},{5,6500.f}}},
            {Limiter,{{0,3.0f},{1,-2.5f},{2,35.0f}}} } },
        // Recording calibration: final limiter input only, measured on three private vocals.
        // Preserve lead/adlib hierarchy, existing slots, timing and wet/dry settings.
        { "Adlib - Clean Doubles", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.7f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,120.0f},{1,-1.6f},{2,-2.3f},{3,0.4f},{4,0.4f}}},
            {ProgramOpto,{{0,-29.0f},{1,2.8f},{2,17.0f},{3,220.0f},{4,120.0f},{5,2.0f}}},
            {DeEsserUnified,{{0,6500.0f},{1,-33.0f},{2,5.0f},{3,100.0f},{4,0.0f},{5,1.0f}}},
            {Doubler,{{0,16.0f},{1,4.0f},{2,0.32f},{3,0.85f},{4,0.22f}}},
            {RoomUnified,{{0,0.8f},{1,18.0f},{2,7000.0f},{3,0.07f},{4,0.45f},{5,2.0f}}},
            {Limiter,{{0,7.0f},{1,-3.0f},{2,110.0f}}} } },
        { "Adlib - Rap Throws", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.7f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,150.0f},{1,-2.0f},{2,-3.0f},{3,2.8f},{4,0.5f}}},
            {FastComp,{{0,3.0f},{1,2.0f},{2,0.3f},{3,110.0f},{4,-2.0f},{5,0.0f}}},
            {DeEsserUnified,{{0,6700.0f},{1,-33.0f},{2,6.0f},{3,70.0f},{4,0.0f},{5,1.0f}}},
            {EchoUnified,{{0,229.0f},{1,0.42f},{2,4800.0f},{3,0.34f},{4,0.3f},{5,4.0f}}},
            {RoomUnified,{{0,0.95f},{1,15.0f},{2,5500.0f},{3,0.08f},{4,0.3f},{5,0.0f}}},
            {Limiter,{{0,7.5f},{1,-3.0f},{2,95.0f}}} } },
        { "Adlib - Pop Sparkle", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.7f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,150.0f},{1,-1.5f},{2,-2.2f},{3,1.5f},{4,4.0f}}},
            {ProgramOpto,{{0,-28.0f},{1,3.0f},{2,12.0f},{3,185.0f},{4,120.0f},{5,3.0f}}},
            {AirUnified,{{0,0.12f},{1,0.24f},{2,1.0f},{3,-1.0f},{4,11500.0f},{5,1.0f}}},
            {DeEsserUnified,{{0,7400.0f},{1,-34.0f},{2,6.0f},{3,95.0f},{4,0.0f},{5,1.0f}}},
            {Doubler,{{0,22.0f},{1,9.0f},{2,0.65f},{3,0.96f},{4,0.4f}}},
            {Limiter,{{0,7.5f},{1,-3.0f},{2,100.0f}}} } },
        { "Adlib - Velvet Harmony", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.7f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,110.0f},{1,0.0f},{2,-1.5f},{3,-0.5f},{4,0.8f}}},
            {ProgramOpto,{{0,-29.0f},{1,2.4f},{2,30.0f},{3,320.0f},{4,100.0f},{5,4.0f}}},
            {DeEsserUnified,{{0,6200.0f},{1,-32.0f},{2,5.0f},{3,125.0f},{4,0.0f},{5,1.0f}}},
            {Chorus,{{0,0.5f},{1,0.38f},{2,0.27f}}},
            {RoomUnified,{{0,3.1f},{1,35.0f},{2,5700.0f},{3,0.32f},{4,0.15f},{5,1.0f}}},
            {Limiter,{{0,6.2f},{1,-3.0f},{2,150.0f}}} } },
        { "Adlib - Underground Wraith", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.7f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,155.0f},{1,-1.8f},{2,-2.5f},{3,1.2f},{4,2.7f}}},
            {ProgramOpto,{{0,-29.0f},{1,3.0f},{2,10.0f},{3,200.0f},{4,130.0f},{5,7.5f}}},
            {DeEsserUnified,{{0,6900.0f},{1,-34.0f},{2,6.0f},{3,85.0f},{4,0.0f},{5,1.0f}}},
            {FlangNative,{{0,2.0f},{1,0.68f},{2,0.38f},{3,0.53f},{4,0.92f},{5,0.52f}}},
            {EchoUnified,{{0,478.0f},{1,0.53f},{2,5600.0f},{3,0.44f},{4,0.18f},{5,4.0f}}},
            {RoomUnified,{{0,1.6f},{1,26.0f},{2,6200.0f},{3,0.1f},{4,0.35f},{5,0.0f}}},
            {Limiter,{{0,3.5f},{1,-3.f},{2,130.f}}} } },
        { "Adlib - Intimate Whisper", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.7f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,105.0f},{1,-1.0f},{2,-1.5f},{3,0.8f},{4,3.3f}}},
            {ProgramOpto,{{0,-30.0f},{1,1.8f},{2,30.0f},{3,350.0f},{4,110.0f},{5,3.0f}}},
            {AirUnified,{{0,0.06f},{1,0.19f},{2,1.0f},{3,-0.7f},{4,13500.0f},{5,1.0f}}},
            {DeEsserUnified,{{0,7100.0f},{1,-34.0f},{2,5.0f},{3,120.0f},{4,0.0f},{5,1.0f}}},
            {RoomUnified,{{0,1.25f},{1,40.0f},{2,9200.0f},{3,0.09f},{4,0.5f},{5,0.0f}}},
            {Limiter,{{0,3.0f},{1,-3.0f},{2,130.0f}}} } },
        { "Adlib - Wide Halo", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.7f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,145.0f},{1,-1.4f},{2,-2.2f},{3,0.5f},{4,1.3f}}},
            {ProgramOpto,{{0,-30.0f},{1,2.7f},{2,15.0f},{3,260.0f},{4,120.0f},{5,7.5f}}},
            {DeEsserUnified,{{0,6700.0f},{1,-34.0f},{2,6.0f},{3,100.0f},{4,0.0f},{5,1.0f}}},
            {Doubler,{{0,29.0f},{1,12.0f},{2,0.55f},{3,1.0f},{4,0.48f}}},
            {EchoUnified,{{0,109.0f},{1,0.25f},{2,6500.0f},{3,0.2f},{4,0.32f},{5,4.0f}}},
            {RoomUnified,{{0,3.0f},{1,28.0f},{2,7800.0f},{3,0.23f},{4,0.25f},{5,1.0f}}},
            {Limiter,{{0,5.5f},{1,-3.f},{2,140.f}}} } }
    };
    return list;
}
struct ModulePreset { const char* name; std::vector<float> values; };
inline const std::vector<ModulePreset>& baseModulePresets(int type) {
    // Original real-unit starting points, not copies of vendor presets.
    static const std::vector<ModulePreset> echo={{"Vocal Slap",{115,0,7000,.22f,0,2}}, {"Wide Echo",{320,.28f,6000,.25f,.30f,1}}, {"Quarter Note",{320,.35f,5500,.24f,.40f,3}}};
    static const std::vector<ModulePreset> room={{"Short Plate",{1.2f,20,9000,.20f,.35f,0}}, {"Dark Hall",{3.2f,35,4500,.28f,.35f,1}}, {"Small Room",{.65f,8,11000,.17f,.15f,2}}};
    static const std::vector<ModulePreset> drive={{"Warm Tube",{6,12000,.45f,0}}, {"Console Edge",{9,10000,.38f,1}}, {"Air Lift",{5,16000,.25f,2}}};
    static const std::vector<ModulePreset> fast={{"Vocal Catch",{8,0,.16f,135,0,0}}, {"Black Control",{5,1,.35f,240,-1,1}}, {"Drum Slam",{12,4,.08f,90,-5,0}}};
    static const std::vector<ModulePreset> bus={{"Gentle Glue",{-18,2,30,250,0}}, {"Vocal Level",{-24,3,12,180,2}}, {"Tight Bus",{-18,4,10,120,0}}};
    static const std::vector<ModulePreset> opto={{"Gentle Level",{-24,2,25,280,100,1}}, {"Close Vocal",{-30,3,14,220,90,2}}, {"Bass Hold",{-22,3,30,350,40,0}}};
    static const std::vector<ModulePreset> ruby={{"Vocal Clarity",{-1,120,-1.5f,550,1.5f,10000}}, {"Velvet",{1,100,-.7f,1600,-1.5f,8000}}, {"Presence",{-1,180,1.5f,2500,.8f,12000}}};
    static const std::vector<ModulePreset> soothe={{"Gentle Vocal",{.25f,3,2500,4,120,.8f}}, {"Harsh Upper Mid",{.55f,6,3500,6,90,1}}, {"Low Mid Cleanup",{.4f,4,650,3,150,.9f}}};
    static const std::vector<ModulePreset> air={{"Soft Lift",{.08f,.12f,1,-.5f,12000,1}}, {"Open Vocal",{.14f,.24f,1,-1,10000,1}}, {"Static Silk",{.06f,.12f,1,-.5f,14000,0}}};
    static const std::vector<ModulePreset> mixhead={{"Nickel Tape",{0,.15f,0,-.5f,1,0}}, {"Slow Warmth",{1,.25f,-1,-1.5f,0,0}}, {"Bright Edge",{0,.3f,1,-1,1,1}}};
    static const std::vector<ModulePreset> flang={{"Velvet Chorus",{0,.32f,.4f,.42f,.6f,.23f}}, {"Slow Flange",{1,.48f,.3f,.38f,.5f,.28f}}, {"Wide Dimension",{3,.3f,.3f,.5f,.75f,.25f}}};
    static const std::vector<ModulePreset> delay={{"Short Slap",{48,.12f,.65f,0,0,.13f}}, {"Quarter Ping",{192,.3f,.65f,0,2,.2f}}, {"Dotted Echo",{144,.32f,.7f,.12f,0,.18f}}};
    static const std::vector<ModulePreset> glitch={{"Soft Gate",{1,2,.5f,.35f,0,.5f}}, {"Reverse Accent",{2,2,.65f,.3f,0,.45f}}, {"Octave Fragments",{0,1,.6f,.4f,-12,.4f}}};
    static const std::vector<ModulePreset> lookahead={{"Vocal Peak Catch",{3,-2.5f,65}}, {"Transparent Safety",{0,-1.5f,90}}, {"Dense Bus",{4,-2,120}}};
    static const std::vector<ModulePreset> limiter={{"Peak Safety",{0,-1.5f,80}}, {"Vocal Catch",{3,-2.5f,35}}};
    static const std::vector<ModulePreset> eq={{"Low Mid Cleanup",{90,-1,-3,1,1}}, {"Close Presence",{100,-1,-1.5f,2,2}}, {"Soft Air",{75,0,-1,0,3}}};
    static const std::vector<ModulePreset> vocal={{"Open Lead",{-24,2.5f,15,160,100,3}}, {"Gentle Level",{-21,1.8f,25,220,120,2}}, {"Tight Rap",{-26,3.2f,6,105,120,4}}};
    static const std::vector<ModulePreset> empty;
    switch(type){case VocalComp:return vocal;case LookaheadLimit:return lookahead;case Limiter:return limiter;case Eq:return eq;case EchoUnified:return echo;case RoomUnified:return room;case DriveUnified:return drive;case FastComp:return fast;case BusComp:return bus;case ProgramOpto:return opto;case SkellRubyQ:return ruby;case Resonance:return soothe;case AirUnified:return air;case SkellMixHead:return mixhead;case FlangNative:return flang;case DelayNative:return delay;case GlitchNative:return glitch;default:return empty;}
}
// Derive the effect versions from the exact factory chains, not duplicated recipes.
// Old effect presets remain in their original order; new entries append.
inline const std::vector<ModulePreset>& rackModulePresets(int type){
    static const auto all=[]{
        std::array<std::vector<ModulePreset>,kNumRackTypes> out;
        for(int t=1;t<kNumRackTypes;++t)out[size_t(t)]=baseModulePresets(t);
        for(size_t i=7;i<factory().size();++i)for(const auto& slot:factory()[i].slots){
            if(slot.type<=Empty||slot.type>=kNumRackTypes)continue;
            ModulePreset p{factory()[i].name,{}};
            const auto& m=info(slot.type);
            for(int k=0;k<m.numKnobs;++k)p.values.push_back(m.knobs[k].def);
            for(const auto& kv:slot.set)if(kv.first>=0&&kv.first<m.numKnobs)p.values[size_t(kv.first)]=kv.second;
            out[size_t(slot.type)].push_back(std::move(p));
        }
        return out;
    }();
    return all[size_t(std::clamp(type,0,int(kNumRackTypes)-1))];
}
} // namespace

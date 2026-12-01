#pragma once
#include "Modules.h"
#include <vector>
#include <utility>
#include <array>

namespace skl {
struct FSlot { int type; std::vector<std::pair<int, float>> set; bool on=true; };   // knob index -> real value
struct FPreset { const char* name; std::vector<FSlot> slots; };

inline const std::vector<FPreset>& factory() {
    // Factory revision: role-specific vocal/beat screening on four private takes.
    // Program indices and names are unchanged; saved projects retain explicit slot values.
    // Vocal chains use manual trim and conventional compression, never automatic riders.
    static const std::vector<FPreset> list = {
        { "Silk Lead", {
            {Tune,{{0,25.0f}}},
            {Eq,{{0,90.0f},{2,-2.70000005f},{3,1.89999998f},{4,2.79999995f},{1,-0.800000012f}}},
            {Comp,{{0,-26.0f},{1,3.5f},{2,9.60000038f},{3,140.0f},{4,3.5f}}},
            {DeEss,{}},
            {Sat,{{0,5.0f},{2,0.262499988f}}},
            {Air,{{0,3.5f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.239999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {LevelUnified,{{0,11.0f},{1,0.0f},{5,0.0f}}},
            {SkellRubyQ,{{0,-1.5f},{1,180.0f},{2,-1.0f},{3,450.0f},{4,7.0f},{5,5500.0f}}},
            {Limiter,{{0,0.0f},{1,-1.5f}}} } },
        { "Warm Vocal", {
            {Comp,{{0,-22.0f},{1,2.5f},{2,16.0f},{3,200.0f},{4,1.5f}}},
            {Sat,{{0,9.0f},{1,8000.0f},{2,0.375f}}},
            {DeEss,{}},
            {Chorus,{{2,0.0990000069f}}},
            {Delay,{{3,0.144000009f}}},
            {skl::Reverb,{{3,0.164999992f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.239999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {LevelUnified,{{0,11.0f},{1,0.0f},{5,0.0f}}},
            {SkellRubyQ,{{0,-1.5f},{1,180.0f},{2,-1.0f},{3,450.0f},{4,7.0f},{5,5500.0f}}},
            {Limiter,{{0,0.0f},{1,-1.5f},{2,90.0f}}} } },
        { "Glue Bus", {
            {Trim,{{0,0.0f}}},
            {Eq,{{0,30.0f},{1,0.0f},{4,0.5f}}},
            {Sat,{{0,4.0f},{2,0.300000012f}}},
            {Comp,{{0,-8.0f},{1,1.60000002f},{2,40.0f},{3,140.0f},{4,0.0f}}},
            {Limiter,{{0,1.0f},{1,-1.5f},{2,25.0f}}} } },
        { "Empty rack", {} },
        { "Velvet Lead", {
            {NoiseGateUnified,{{0,-52.0f},{1,24.0f},{2,95.0f},{3,145.0f}}},
            {LevelUnified,{{2,-23.0f},{3,4.0f},{4,300.0f},{5,0.0f}}},
            {DualFilter,{{0,75.0f},{1,18000.0f}}},
            {FastComp,{{0,4.0f},{1,0.0f},{2,0.449999988f},{3,180.0f},{4,-3.5f},{5,1.0f}}},
            {DeEsserUnified,{{0,7000.0f},{1,-28.0f},{2,4.0f},{3,90.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-3.0f},{1,220.0f},{2,-2.0f},{3,550.0f},{4,4.69999981f},{5,4800.0f}}},
            {DriveUnified,{{0,4.0f},{1,14000.0f},{2,0.159999996f},{3,0.0f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.239999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {LevelUnified,{{0,14.0f},{1,0.0f},{5,0.0f}}},
            {SkellRubyQ,{{0,-1.5f},{1,180.0f},{2,-1.0f},{3,450.0f},{4,7.0f},{5,5500.0f}}},
            {Trim,{{0,0.0f},{1,0.0f}}},
            {Limiter,{{0,0.0f},{1,-1.5f}}} } },
        { "Front Row", {
            {DualFilter,{{0,85.0f},{1,19000.0f}}},
            {FastComp,{{0,6.0f},{1,1.0f},{2,0.349999994f},{3,110.0f},{4,-2.5f},{5,0.0f}}},
            {ProgramOpto,{{0,-24.0f},{1,2.0f},{2,15.000001f},{3,280.0f},{4,100.0f},{5,-2.0f}}},
            {DeEsserUnified,{{0,7500.0f},{1,-30.0f},{2,5.0f},{3,80.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-3.0f},{1,220.0f},{2,0.5f},{3,2000.0f},{4,5.0f},{5,4800.0f}}},
            {AirUnified,{{0,0.100000001f},{1,0.119999997f},{2,1.0f},{3,-1.0f}}},
            {EchoUnified,{{0,95.0f},{1,0.0f},{2,6500.0f},{3,0.0960000008f},{4,0.300000012f},{5,2.0f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.239999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {LevelUnified,{{0,14.0f},{1,0.0f},{5,0.0f}}},
            {SkellRubyQ,{{0,-1.5f},{1,180.0f},{2,-1.0f},{3,450.0f},{4,7.0f},{5,5500.0f}}},
            {Limiter,{{0,0.0f},{1,-1.5f}}} } },
        { "Analog Bus", {
            {LevelUnified,{{0,0.0f}}},
            {SkellRubyQ,{{0,0.5f},{1,100.0f},{2,-0.5f},{3,350.0f},{4,0.800000012f},{5,10000.0f}}},
            {BusComp,{{0,-8.0f},{1,1.60000002f},{2,40.0f},{3,140.0f},{4,0.0f}}},
            {SkellMixHead,{{0,0.0f},{1,0.119999997f},{2,0.0f},{3,0.0f},{4,1.0f},{5,0.0f}}},
            {StereoUnified,{{0,1.0f},{1,100.0f},{2,0.0f}}},
            {ClipUnified,{{0,0.0f},{1,-1.0f},{2,0.0799999982f},{3,2.0f}}},
            {Limiter,{{0,1.0f},{1,-1.5f},{2,25.0f}}} } },
        { "Record - Clean Studio", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.699999988f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,115.0f},{1,-4.0f},{2,-5.54999971f},{3,3.6500001f},{4,7.69999981f}}},
            {LevelUnified,{{0,0.0f},{1,0.0f},{2,-18.0f},{3,3.0f},{4,310.0f},{5,0.0f}}},
            {FastComp,{{0,-5.0f},{1,0.0f},{2,0.699999988f},{3,65.0f},{4,6.5f},{5,1.0f}}},
            {ProgramOpto,{{0,-21.0f},{1,2.5f},{2,14.4000006f},{3,100.0f},{4,100.0f},{5,4.0f}}},
            {DeEsserUnified,{{0,6800.0f},{1,-32.0f},{2,2.5f},{3,95.0f},{4,0.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-3.5f},{1,220.0f},{2,-1.5f},{3,350.0f},{4,9.5f},{5,4800.0f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.239999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {Trim,{{0,8.0f},{1,0.0f}}},
            {Limiter,{{0,3.0f},{1,-1.5f},{2,35.0f}}} } },
        { "Record - Forward Rap", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.699999988f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,140.0f},{1,-4.5999999f},{2,-7.29999971f},{3,6.0999999f},{4,7.89999962f}}},
            {LevelUnified,{{0,0.0f},{1,0.0f},{2,-18.0f},{3,3.0f},{4,170.0f},{5,0.0f}}},
            {FastComp,{{0,-2.0f},{1,0.0f},{2,0.400000006f},{3,65.0f},{4,6.5f},{5,0.0f}}},
            {ProgramOpto,{{0,-25.0f},{1,1.89999998f},{2,6.60000038f},{3,100.0f},{4,110.0f},{5,4.0f}}},
            {DriveUnified,{{0,3.0f},{1,14000.0f},{2,0.0799999982f},{3,0.0f}}},
            {DeEsserUnified,{{0,6800.0f},{1,-32.0f},{2,4.0f},{3,65.0f},{4,0.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-3.5f},{1,220.0f},{2,-1.5f},{3,350.0f},{4,6.5f},{5,4800.0f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.239999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {Trim,{{0,8.0f},{1,0.0f}}},
            {Limiter,{{0,3.0f},{1,-1.5f},{2,35.0f}}} } },
        { "Record - Bright Pop", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.699999988f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,130.0f},{1,-4.27999973f},{2,-6.32000017f},{3,4.73999977f},{4,9.88000011f}}},
            {ProgramOpto,{{0,-25.0f},{1,1.89999998f},{2,10.500001f},{3,100.0f},{4,100.0f},{5,8.19999981f}}},
            {LevelUnified,{{0,0.0f},{1,0.0f},{2,-18.0f},{3,3.0f},{4,280.0f},{5,0.0f}}},
            {AirUnified,{{0,0.109999999f},{1,0.230000004f},{2,1.0f},{3,-0.5f},{4,12000.0f},{5,1.0f}}},
            {DeEsserUnified,{{0,7300.0f},{1,-33.0f},{2,4.5f},{3,100.0f},{4,0.0f},{5,1.0f}}},
            {RoomUnified,{{0,1.04999995f},{1,30.0f},{2,10500.0f},{3,0.0617499985f},{4,0.449999988f},{5,0.0f}}},
            {SkellRubyQ,{{0,-2.70000005f},{1,220.0f},{2,-1.29999995f},{3,350.0f},{4,6.10000038f},{5,4800.0f}}},
            {Trim,{{0,0.0f},{1,0.0f}}},
            {Limiter,{{0,1.79999995f},{1,-1.5f},{2,35.0f}}} } },
        { "Record - Velvet RnB", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.699999988f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,115.0f},{1,-2.95000005f},{2,-5.89999962f},{3,3.45000005f},{4,8.0f}}},
            {ProgramOpto,{{0,-21.0f},{1,1.89999998f},{2,16.2000008f},{3,100.0f},{4,80.0f},{5,7.0f}}},
            {DriveUnified,{{0,5.0f},{1,11000.0f},{2,0.159999996f},{3,0.0f}}},
            {DeEsserUnified,{{0,6400.0f},{1,-32.0f},{2,3.0f},{3,110.0f},{4,0.0f},{5,1.0f}}},
            {Chorus,{{0,0.479999989f},{1,0.180000007f},{2,0.0302499998f}}},
            {RoomUnified,{{0,2.45000005f},{1,38.0f},{2,6900.0f},{3,0.175500005f},{4,0.159999996f},{5,1.0f}}},
            {SkellRubyQ,{{0,-3.5f},{1,220.0f},{2,-1.5f},{3,350.0f},{4,9.5f},{5,4800.0f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.239999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {Limiter,{{0,3.0f},{1,-1.5f},{2,35.0f}}} } },
        { "Record - Underground Rap", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.699999988f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,135.0f},{1,-4.5999999f},{2,-6.79999971f},{3,4.80000019f},{4,10.1999998f}}},
            {ProgramOpto,{{0,-25.0f},{1,1.89999998f},{2,7.20000029f},{3,100.0f},{4,100.0f},{5,7.0f}}},
            {DeEsserUnified,{{0,6900.0f},{1,-33.0f},{2,4.0f},{3,90.0f},{4,0.0f},{5,1.0f}}},
            {FlangNative,{{0,2.0f},{1,0.479999989f},{2,0.270000011f},{3,0.430000007f},{4,0.839999974f},{5,0.119999997f}}},
            {EchoUnified,{{0,229.0f},{1,0.430000007f},{2,6800.0f},{3,0.319999993f},{4,0.230000004f},{5,4.0f}}},
            {RoomUnified,{{0,0.949999988f},{1,24.0f},{2,7200.0f},{3,0.0259999987f},{4,0.5f},{5,0.0f}}},
            {SkellRubyQ,{{0,-3.5f},{1,220.0f},{2,-1.5f},{3,350.0f},{4,8.5f},{5,4800.0f}}},
            {Trim,{{0,8.0f},{1,0.0f}}},
            {Limiter,{{0,1.0f},{1,-1.5f},{2,35.0f}}} } },
        { "Record - Intimate Vocal", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.699999988f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,113.0f},{1,-2.98000002f},{2,-5.51999998f},{3,4.19000006f},{4,8.9800005f}}},
            {LevelUnified,{{0,0.0f},{1,0.0f},{2,-18.0f},{3,3.0f},{4,340.0f},{5,0.0f}}},
            {ProgramOpto,{{0,-25.0f},{1,1.89999998f},{2,18.2000008f},{3,100.0f},{4,85.0f},{5,6.19999981f}}},
            {DriveUnified,{{0,3.0f},{1,15000.0f},{2,0.0700000003f},{3,0.0f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.159999996f},{2,1.0f},{3,-0.400000006f},{4,13000.0f},{5,1.0f}}},
            {DeEsserUnified,{{0,6800.0f},{1,-33.0f},{2,3.5f},{3,105.0f},{4,0.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-2.70000005f},{1,220.0f},{2,-1.29999995f},{3,350.0f},{4,8.10000038f},{5,4800.0f}}},
            {Trim,{{0,2.0f},{1,0.0f}}},
            {Limiter,{{0,2.79999995f},{1,-1.5f},{2,35.0f}}} } },
        { "Record - Wide Adlibs", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.699999988f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,145.0f},{1,-4.70000029f},{2,-6.5f},{3,4.19999981f},{4,8.19999981f}}},
            {ProgramOpto,{{0,-21.0f},{1,1.89999998f},{2,9.60000038f},{3,100.0f},{4,100.0f},{5,8.0f}}},
            {DeEsserUnified,{{0,6900.0f},{1,-32.0f},{2,3.5f},{3,90.0f},{4,0.0f},{5,1.0f}}},
            {Doubler,{{0,18.0f},{1,5.0f},{2,0.400000006f},{3,0.779999971f},{4,0.151999995f}}},
            {EchoUnified,{{0,109.0f},{1,0.180000007f},{2,7800.0f},{3,0.0552500002f},{4,0.649999976f},{5,4.0f}}},
            {RoomUnified,{{0,1.60000002f},{1,34.0f},{2,8400.0f},{3,0.103999995f},{4,0.449999988f},{5,0.0f}}},
            {SkellRubyQ,{{0,-3.5f},{1,180.0f},{2,-1.5f},{3,350.0f},{4,7.0f},{5,6500.0f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.129999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {Limiter,{{0,0.0f},{1,-3.0f},{2,35.0f}}} } },
        { "Adlib - Clean Doubles", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.699999988f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,120.0f},{1,-2.4000001f},{2,-3.0f},{3,0.800000012f},{4,1.39999998f}}},
            {ProgramOpto,{{0,-29.0f},{1,2.79999995f},{2,10.2000008f},{3,220.0f},{4,120.0f},{5,2.0f}}},
            {DeEsserUnified,{{0,6500.0f},{1,-33.0f},{2,5.0f},{3,100.0f},{4,0.0f},{5,1.0f}}},
            {Doubler,{{0,16.0f},{1,4.0f},{2,0.319999993f},{3,0.850000024f},{4,0.175999999f}}},
            {RoomUnified,{{0,0.800000012f},{1,18.0f},{2,7000.0f},{3,0.0560000017f},{4,0.449999988f},{5,2.0f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.129999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-1.0f},{1,180.0f},{2,-1.0f},{3,450.0f},{4,8.0f},{5,5500.0f}}},
            {Limiter,{{0,9.0f},{1,-3.0f},{2,110.0f}}} } },
        { "Adlib - Rap Throws", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.699999988f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,150.0f},{1,-2.79999995f},{2,-3.70000005f},{3,3.20000005f},{4,1.5f}}},
            {FastComp,{{0,3.0f},{1,2.0f},{2,0.300000012f},{3,110.0f},{4,-2.0f},{5,0.0f}}},
            {DeEsserUnified,{{0,6700.0f},{1,-33.0f},{2,6.0f},{3,70.0f},{4,0.0f},{5,1.0f}}},
            {EchoUnified,{{0,229.0f},{1,0.419999987f},{2,4800.0f},{3,0.289000005f},{4,0.300000012f},{5,4.0f}}},
            {RoomUnified,{{0,0.949999988f},{1,15.0f},{2,5500.0f},{3,0.064000003f},{4,0.300000012f},{5,0.0f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.129999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-1.0f},{1,180.0f},{2,-1.0f},{3,450.0f},{4,6.0f},{5,5500.0f}}},
            {Limiter,{{0,7.5f},{1,-3.0f},{2,95.0f}}} } },
        { "Adlib - Pop Sparkle", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.699999988f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,150.0f},{1,-2.29999995f},{2,-2.9000001f},{3,1.89999998f},{4,5.0f}}},
            {ProgramOpto,{{0,-28.0f},{1,3.0f},{2,7.20000029f},{3,185.0f},{4,120.0f},{5,3.0f}}},
            {AirUnified,{{0,0.119999997f},{1,0.239999995f},{2,1.0f},{3,-1.0f},{4,11500.0f},{5,1.0f}}},
            {DeEsserUnified,{{0,7400.0f},{1,-34.0f},{2,6.0f},{3,95.0f},{4,0.0f},{5,1.0f}}},
            {Doubler,{{0,22.0f},{1,9.0f},{2,0.649999976f},{3,0.959999979f},{4,0.320000023f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.129999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-1.0f},{1,180.0f},{2,-1.0f},{3,450.0f},{4,8.0f},{5,5500.0f}}},
            {Limiter,{{0,9.5f},{1,-3.0f},{2,100.0f}}} } },
        { "Adlib - Velvet Harmony", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.699999988f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,110.0f},{1,-0.800000012f},{2,-2.20000005f},{3,-0.099999994f},{4,1.79999995f}}},
            {ProgramOpto,{{0,-29.0f},{1,2.4000001f},{2,18.0f},{3,320.0f},{4,100.0f},{5,4.0f}}},
            {DeEsserUnified,{{0,6200.0f},{1,-32.0f},{2,5.0f},{3,125.0f},{4,0.0f},{5,1.0f}}},
            {Chorus,{{0,0.5f},{1,0.379999995f},{2,0.216000006f}}},
            {RoomUnified,{{0,3.0999999f},{1,35.0f},{2,5700.0f},{3,0.256000012f},{4,0.150000006f},{5,1.0f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.129999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-1.0f},{1,180.0f},{2,-1.0f},{3,450.0f},{4,8.0f},{5,5500.0f}}},
            {Limiter,{{0,8.19999981f},{1,-3.0f},{2,150.0f}}} } },
        { "Adlib - Underground Wraith", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.699999988f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,155.0f},{1,-2.5999999f},{2,-3.20000005f},{3,1.60000002f},{4,3.70000005f}}},
            {ProgramOpto,{{0,-29.0f},{1,3.0f},{2,6.0f},{3,200.0f},{4,130.0f},{5,7.5f}}},
            {DeEsserUnified,{{0,6900.0f},{1,-34.0f},{2,6.0f},{3,85.0f},{4,0.0f},{5,1.0f}}},
            {FlangNative,{{0,2.0f},{1,0.680000007f},{2,0.379999995f},{3,0.529999971f},{4,0.920000017f},{5,0.312000006f}}},
            {EchoUnified,{{0,478.0f},{1,0.529999971f},{2,5600.0f},{3,0.374000013f},{4,0.180000007f},{5,4.0f}}},
            {RoomUnified,{{0,1.60000002f},{1,26.0f},{2,6200.0f},{3,0.0800000057f},{4,0.349999994f},{5,0.0f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.129999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-1.0f},{1,180.0f},{2,-1.0f},{3,450.0f},{4,6.0f},{5,5500.0f}}},
            {Limiter,{{0,3.5f},{1,-3.0f},{2,130.0f}}} } },
        { "Adlib - Intimate Whisper", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.699999988f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,105.0f},{1,-1.79999995f},{2,-2.20000005f},{3,1.20000005f},{4,4.30000019f}}},
            {ProgramOpto,{{0,-30.0f},{1,1.79999995f},{2,18.0f},{3,350.0f},{4,110.0f},{5,3.0f}}},
            {AirUnified,{{0,0.0599999987f},{1,0.189999998f},{2,1.0f},{3,-0.699999988f},{4,13500.0f},{5,1.0f}}},
            {DeEsserUnified,{{0,7100.0f},{1,-34.0f},{2,5.0f},{3,120.0f},{4,0.0f},{5,1.0f}}},
            {RoomUnified,{{0,1.25f},{1,40.0f},{2,9200.0f},{3,0.0720000044f},{4,0.5f},{5,0.0f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.129999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-1.0f},{1,180.0f},{2,-1.0f},{3,450.0f},{4,6.0f},{5,5500.0f}}},
            {Limiter,{{0,3.0f},{1,-3.0f},{2,130.0f}}} } },
        { "Adlib - Wide Halo", {
            {NoiseGateUnified,{{0,-52.0f},{1,36.0f},{2,80.0f},{3,100.0f},{4,0.699999988f},{5,0.0f}}},
            {Tune,{{0,25.0f}},false},
            {Eq,{{0,145.0f},{1,-2.20000005f},{2,-2.9000001f},{3,0.899999976f},{4,2.29999995f}}},
            {ProgramOpto,{{0,-30.0f},{1,2.70000005f},{2,9.0f},{3,260.0f},{4,120.0f},{5,7.5f}}},
            {DeEsserUnified,{{0,6700.0f},{1,-34.0f},{2,6.0f},{3,100.0f},{4,0.0f},{5,1.0f}}},
            {Doubler,{{0,29.0f},{1,12.0f},{2,0.550000012f},{3,1.0f},{4,0.384000003f}}},
            {EchoUnified,{{0,109.0f},{1,0.25f},{2,6500.0f},{3,0.170000002f},{4,0.319999993f},{5,4.0f}}},
            {RoomUnified,{{0,3.0f},{1,28.0f},{2,7800.0f},{3,0.184f},{4,0.25f},{5,1.0f}}},
            {AirUnified,{{0,0.0799999982f},{1,0.129999995f},{2,1.0f},{3,-0.5f},{4,10000.0f},{5,1.0f}}},
            {SkellRubyQ,{{0,-1.0f},{1,180.0f},{2,-1.0f},{3,450.0f},{4,6.0f},{5,5500.0f}}},
            {Limiter,{{0,5.5f},{1,-3.0f},{2,140.0f}}} } },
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

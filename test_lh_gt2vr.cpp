/**
 * Unit & UDP Loopback Test Suite for Gran Turismo 2 VR + LibreHaptics (ABI v1.1 + Wave 6)
 * File: test_lh_gt2vr.cpp
 * License: MIT
 */

#include "VrLibreHaptics.h"

#include <arpa/inet.h>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

namespace {

int g_testsPassed = 0;

#define LH_TEST(name)                                      \
    do {                                                   \
        std::printf("[TEST] %-48s", #name);                \
        test_##name();                                     \
        g_testsPassed++;                                   \
        std::printf("PASS\n");                             \
    } while (0)

struct CaptureLog {
    std::vector<LH_EventPacket> packets;
    std::vector<size_t>         batchSizes;
};

void OnCapture(const LH_EventPacket *packets, size_t count, void *user) {
    auto *log = static_cast<CaptureLog *>(user);
    log->batchSizes.push_back(count);
    for (size_t i = 0; i < count; ++i) {
        log->packets.push_back(packets[i]);
    }
}

void AssertAllParametricInvariants(const std::vector<LH_EventPacket> &pkts) {
    for (const LH_EventPacket &p : pkts) {
        if (p.payload_type != LH_PAYLOAD_PARAMETRIC) continue;
        if ((p.flags & LH_FLAG_STOP_BY_HASH) != 0) continue;

        const bool hasPrefer = (p.flags & LH_FLAG_PREFER_EMS) != 0;
        const bool hasSuppress = (p.flags & LH_FLAG_SUPPRESS_EMS) != 0;
        assert((hasPrefer ^ hasSuppress) && "Every parametric packet must set exactly one EMS flag");
        assert(p.spread_radius >= 0.01f && p.spread_radius <= 2.50f);
        assert(p.payload.synth.energy >= 0.0f && p.payload.synth.energy <= 2.0f);
        assert(p.payload.synth.base_freq_hz >= 5.0f && p.payload.synth.base_freq_hz <= 500.0f);
        assert(p.payload.synth.decay_ms >= 1.0f);
        assert(std::isfinite(p.entry_pos[0]) && std::isfinite(p.entry_pos[1]) && std::isfinite(p.entry_pos[2]));
    }
}

std::vector<LH_EventPacket> FindByHash(const std::vector<LH_EventPacket> &pkts, uint32_t hash) {
    std::vector<LH_EventPacket> out;
    for (const LH_EventPacket &p : pkts) {
        if (p.payload_type == LH_PAYLOAD_PARAMETRIC && p.payload.synth.effect_hash == hash) {
            out.push_back(p);
        }
    }
    return out;
}

std::vector<LH_EventPacket> FindControlStops(const std::vector<LH_EventPacket> &pkts, uint32_t hash) {
    std::vector<LH_EventPacket> out;
    for (const LH_EventPacket &p : pkts) {
        if (p.payload_type == LH_PAYLOAD_CONTROL &&
            p.payload.control.control_op == LH_CONTROL_STOP_BY_HASH &&
            p.payload.control.data.stop.effect_hash == hash) {
            out.push_back(p);
        }
    }
    return out;
}

LH_GT2_TelemetryFrame MakeBaseDrivingFrame() {
    LH_GT2_TelemetryFrame f{};
    f.isDrivingActive = true;
    f.dtSec = 1.0f / 30.0f;
    f.rpm = 3500.0f;
    f.idleRpm = 900.0f;
    f.redlineRpm = 7500.0f;
    f.engineLoad = 0.45f;
    f.gear = 2;
    f.throttle = 0.50f;
    f.brake = 0.0f;
    f.speedMps = 25.0f;
    f.drivetrainClass = LH_GT2_DRIVETRAIN_FR;
    for (int i = 0; i < 4; ++i) {
        f.wheels[i].grounded = true;
        f.wheels[i].surfaceKind = LH_GT2_SURFACE_TARMAC;
        f.wheels[i].skidLevel = 0.0f;
    }
    f.countdownStep = -1;
    f.lap = 1;
    f.totalLaps = 3;
    return f;
}

void InitForCapture(CaptureLog &log, bool emsEnabled = true, float engineIntensity = 0.65f, float intensity = 1.0f) {
    LH_GT2_SetCaptureCallback(nullptr, nullptr, false);
    LH_GT2_Shutdown();
    LH_GT2_SetCaptureCallback(OnCapture, &log, false);
    LH_GT2_Config cfg;
    LH_GT2_DefaultConfig(&cfg);
    cfg.enabled = true;
    cfg.emsEnabled = emsEnabled;
    cfg.engineIntensity = engineIntensity;
    cfg.intensity = intensity;
    LH_GT2_Init(&cfg);
    log.packets.clear();
    log.batchSizes.clear();
}

void test_abi_layout_and_flags() {
    assert(sizeof(LH_EventPacket) == 64);
    assert(offsetof(LH_EventPacket, target_display_time_ns) == 0x00);
    assert(offsetof(LH_EventPacket, sequence_id) == 0x08);
    assert(offsetof(LH_EventPacket, bus_id) == 0x0C);
    assert(offsetof(LH_EventPacket, payload_type) == 0x0D);
    assert(offsetof(LH_EventPacket, zone_hint) == 0x0E);
    assert(offsetof(LH_EventPacket, reserved_byte) == 0x0F);
    assert(offsetof(LH_EventPacket, flags) == 0x10);
    assert(offsetof(LH_EventPacket, reserved_flags) == 0x12);
    assert(offsetof(LH_EventPacket, entry_pos) == 0x14);
    assert(offsetof(LH_EventPacket, spread_radius) == 0x20);
    assert(offsetof(LH_EventPacket, payload.synth.energy) == 0x24);
    assert(offsetof(LH_EventPacket, payload.synth.attack_sharpness) == 0x28);
    assert(offsetof(LH_EventPacket, payload.synth.base_freq_hz) == 0x2C);
    assert(offsetof(LH_EventPacket, payload.synth.freq_glide_hz) == 0x30);
    assert(offsetof(LH_EventPacket, payload.synth.decay_ms) == 0x34);
    assert(offsetof(LH_EventPacket, payload.synth.wave_shape) == 0x38);
    assert(offsetof(LH_EventPacket, payload.synth.effect_hash) == 0x3C);
    assert(offsetof(LH_EventPacket, payload.control.control_op) == 0x24);
    assert(offsetof(LH_EventPacket, payload.control.data.game_id) == 0x28);
    assert(offsetof(LH_EventPacket, payload.control.data.stop.effect_hash) == 0x3C);

    assert(LH_FLAG_ACTIVE_BRAKING == 0x0001u);
    assert(LH_FLAG_BYPASS_LIMITER == 0x0002u);
    assert(LH_FLAG_PENETRATION == 0x0004u);
    assert(LH_FLAG_HEADSHOT == 0x0008u);
    assert(LH_FLAG_PREFER_EMS == 0x0010u);
    assert(LH_FLAG_SUPPRESS_EMS == 0x0020u);
    assert(LH_FLAG_REPLACE_BY_HASH == 0x0040u);
    assert(LH_FLAG_STOP_BY_HASH == 0x0080u);
    assert(LH_FLAG_SUSTAINED == 0x0100u);
    assert(LH_FLAG_SUPPRESS_VIBRO == 0x0200u);
}

void test_fnv1a_parity_and_effect_hashes() {
    assert(lh_fnv1a_hash(nullptr) == 0u);
    assert(lh_fnv1a_hash("") == 0u);
    assert(lh_fnv1a_hash("Flashlight") == 0xE7060113u);
    assert(lh_fnv1a_hash("flashlight") == 0xE7060113u);
    assert(lh_fnv1a_hash("Shotgun2x") == 0x850757E7u);
    assert(lh_fnv1a_hash("SHOTGUN2X") == 0x850757E7u);

    assert(lh_fnv1a_hash("EngineRumble") == 0x4AF15A5Au);
    assert(lh_fnv1a_hash("EngineRedline") == 0xD26BA0C8u);
    assert(lh_fnv1a_hash("GearUpshift") == 0x619CE921u);
    assert(lh_fnv1a_hash("GearDownshift") == 0xF1E36286u);
    assert(lh_fnv1a_hash("TurboBlowOff") == 0x194DBB18u);
    assert(lh_fnv1a_hash("CarImpact_Front") == 0x7A999AB3u);
    assert(lh_fnv1a_hash("CarImpact_Rear") == 0x2B3B142Au);
    assert(lh_fnv1a_hash("CarImpact_Left") == 0x6B598D55u);
    assert(lh_fnv1a_hash("CarImpact_Right") == 0x336DA7EEu);
    assert(lh_fnv1a_hash("WallImpact") == 0x691F14E7u);
    assert(lh_fnv1a_hash("SteeringJolt") == 0x3D22C225u);
    assert(lh_fnv1a_hash("WallScrape_Left") == 0x6504979Bu);
    assert(lh_fnv1a_hash("WallScrape_Right") == 0x726824E4u);
    assert(lh_fnv1a_hash("Kerb_Left") == 0xC5D13953u);
    assert(lh_fnv1a_hash("Kerb_Right") == 0x8B302BDCu);
    assert(lh_fnv1a_hash("SurfaceGravel") == 0xACA1B343u);
    assert(lh_fnv1a_hash("SurfaceGrass") == 0x8F5290C6u);
    assert(lh_fnv1a_hash("SurfaceSand") == 0x115AC8FEu);
    assert(lh_fnv1a_hash("JumpLanding") == 0x76C332F4u);
    assert(lh_fnv1a_hash("BrakeLockup") == 0x7CA77922u);
    assert(lh_fnv1a_hash("TyreSkid_Left") == 0xBE3AE7FCu);
    assert(lh_fnv1a_hash("TyreSkid_Right") == 0xDC81F8C9u);
    assert(lh_fnv1a_hash("AccelPull") == 0x1ED720FCu);
    assert(lh_fnv1a_hash("RaceCountdownBeep") == 0x443BFA4Fu);
    assert(lh_fnv1a_hash("RaceStartGo") == 0xDF242322u);
    assert(lh_fnv1a_hash("LapComplete") == 0xA21E9921u);
    assert(lh_fnv1a_hash("FinalLap") == 0x6F05F1B0u);
    assert(lh_fnv1a_hash("RaceFinish") == 0x35CA8467u);
}

void test_wave6_control_packets() {
    const LH_EventPacket setGame = lh_make_set_active_game(LH_GT2_GAME_ID);
    uint8_t raw[64]{};
    std::memcpy(raw, &setGame, 64);
    assert(raw[0x0D] == 3);
    assert(raw[0x24] == 1);
    assert(std::memcmp(raw + 0x28, "standalone-GT2VR", 16) == 0);
    for (int i = 0x38; i < 0x40; ++i) {
        assert(raw[i] == 0);
    }

    const uint32_t h = lh_fnv1a_hash("EngineRumble");
    const LH_EventPacket stopCtrl = lh_make_stop_by_hash(h, true);
    std::memcpy(raw, &stopCtrl, 64);
    assert(raw[0x0D] == 3);
    assert(raw[0x24] == 2);
    assert(stopCtrl.payload.control.data.stop.effect_hash == h);

    const LH_EventPacket stopParam = lh_make_stop_by_hash(h, false);
    assert(stopParam.payload_type == LH_PAYLOAD_PARAMETRIC);
    assert((stopParam.flags & LH_FLAG_STOP_BY_HASH) != 0);
    assert(stopParam.payload.synth.effect_hash == h);
}

void test_engine_rpm_redline_and_shifts() {
    CaptureLog log;
    InitForCapture(log, true, 0.65f);

    LH_GT2_TelemetryFrame f = MakeBaseDrivingFrame();
    f.rpm = 1200.0f;
    f.engineLoad = 0.20f;
    LH_GT2_Tick(&f);
    AssertAllParametricInvariants(log.packets);

    auto engLow = FindByHash(log.packets, lh_fnv1a_hash("EngineRumble"));
    assert(engLow.size() == 1);
    assert(engLow[0].bus_id == LH_BUS_ENVIRONMENT);
    assert(engLow[0].zone_hint == LH_ZONE_TORSO);
    assert((engLow[0].flags & (LH_FLAG_SUPPRESS_EMS | LH_FLAG_REPLACE_BY_HASH | LH_FLAG_SUSTAINED)) ==
           (LH_FLAG_SUPPRESS_EMS | LH_FLAG_REPLACE_BY_HASH | LH_FLAG_SUSTAINED));
    const float freqLow = engLow[0].payload.synth.base_freq_hz;
    const float energyLow = engLow[0].payload.synth.energy;
    assert(freqLow >= 22.0f && freqLow < 40.0f);

    log.packets.clear();
    f.rpm = 7200.0f;
    f.engineLoad = 1.0f;
    f.throttle = 0.95f;
    LH_GT2_Tick(&f);
    AssertAllParametricInvariants(log.packets);

    auto engHigh = FindByHash(log.packets, lh_fnv1a_hash("EngineRumble"));
    assert(engHigh.size() == 1);
    assert(engHigh[0].payload.synth.base_freq_hz > freqLow + 60.0f);
    assert(engHigh[0].payload.synth.base_freq_hz <= 120.0f);
    assert(engHigh[0].payload.synth.energy > energyLow);

    /* Redline rate limit (65 ms) */
    log.packets.clear();
    f.revLimiterActive = true;
    LH_GT2_Tick(&f);
    assert(FindByHash(log.packets, lh_fnv1a_hash("EngineRedline")).size() == 3);
    log.packets.clear();
    LH_GT2_Tick(&f); /* +33.3 ms < 65 ms -> suppressed */
    assert(FindByHash(log.packets, lh_fnv1a_hash("EngineRedline")).empty());
    LH_GT2_Tick(&f); /* +66.7 ms >= 65 ms -> fires */
    assert(FindByHash(log.packets, lh_fnv1a_hash("EngineRedline")).size() == 3);

    /* Hard upshift (torso uses SUPPRESS_EMS + lifted decay >= 85 ms) + 140 ms debounce */
    f.revLimiterActive = false;
    log.packets.clear();
    f.gear = 3;
    LH_GT2_Tick(&f);
    AssertAllParametricInvariants(log.packets);
    auto up = FindByHash(log.packets, lh_fnv1a_hash("GearUpshift"));
    assert(up.size() == 1);
    assert((up[0].flags & LH_FLAG_SUPPRESS_EMS) != 0);
    assert(up[0].payload.synth.decay_ms >= 85.0f);

    log.packets.clear();
    f.gear = 4; /* 33 ms later -> debounced */
    LH_GT2_Tick(&f);
    assert(FindByHash(log.packets, lh_fnv1a_hash("GearUpshift")).empty());

    /* Wait past 140 ms then test neutral/reverse jitter immunity + light upshift (SUPPRESS_EMS) */
    for (int i = 0; i < 5; ++i) {
        f.gear = 0; /* Neutral jitter */
        LH_GT2_Tick(&f);
    }
    log.packets.clear();
    f.gear = 4; /* Same gear as last forward gear (4) -> no shift pulse */
    LH_GT2_Tick(&f);
    assert(FindByHash(log.packets, lh_fnv1a_hash("GearUpshift")).empty());
    assert(FindByHash(log.packets, lh_fnv1a_hash("GearDownshift")).empty());

    f.throttle = 0.40f;
    f.rpm = 3200.0f;
    f.gear = 5; /* Light upshift -> SUPPRESS_EMS */
    log.packets.clear();
    LH_GT2_Tick(&f);
    up = FindByHash(log.packets, lh_fnv1a_hash("GearUpshift"));
    assert(up.size() == 1);
    assert((up[0].flags & LH_FLAG_SUPPRESS_EMS) != 0);

    /* Downshift */
    f.gear = 4;
    f.brake = 0.80f;
    log.packets.clear();
    LH_GT2_Tick(&f);
    auto down = FindByHash(log.packets, lh_fnv1a_hash("GearDownshift"));
    assert(down.size() == 1);
    assert((down[0].flags & LH_FLAG_SUPPRESS_EMS) != 0);

    /* Turbo blow-off + 250 ms cooldown */
    f.turboBlowOffTriggered = true;
    log.packets.clear();
    LH_GT2_Tick(&f);
    auto bov = FindByHash(log.packets, lh_fnv1a_hash("TurboBlowOff"));
    assert(bov.size() == 1);
    assert(bov[0].payload.synth.freq_glide_hz < 0.0f);
    log.packets.clear();
    LH_GT2_Tick(&f);
    assert(FindByHash(log.packets, lh_fnv1a_hash("TurboBlowOff")).empty());

    /* Independent engineIntensity = 0 stops EngineRumble cleanly */
    LH_GT2_Config cfg;
    LH_GT2_GetConfig(&cfg);
    cfg.engineIntensity = 0.0f;
    LH_GT2_ApplyConfig(&cfg);
    log.packets.clear();
    f.turboBlowOffTriggered = false;
    LH_GT2_Tick(&f);
    assert(FindByHash(log.packets, lh_fnv1a_hash("EngineRumble")).empty());
    assert(FindControlStops(log.packets, lh_fnv1a_hash("EngineRumble")).size() == 1);
}

void test_four_sided_car_contacts_and_ems() {
    CaptureLog log;
    InitForCapture(log, true, 0.0f);

    const char *names[4] = {"CarImpact_Front", "CarImpact_Rear", "CarImpact_Left", "CarImpact_Right"};
    const float expX[4] = {0.0f, 0.0f, -1.0f, +1.0f};
    const float expZ[4] = {+1.0f, -1.0f, 0.0f, 0.0f};

    /* Light hits: single Torso packet per side, SUPPRESS_EMS, no SteeringJolt */
    for (int side = 0; side < 4; ++side) {
        log.packets.clear();
        LH_GT2_TelemetryFrame f = MakeBaseDrivingFrame();
        f.hasCarContact = true;
        f.carContactSide = static_cast<int8_t>(side);
        f.carContactStrength = 0.30f;
        LH_GT2_Tick(&f);
        AssertAllParametricInvariants(log.packets);

        auto imp = FindByHash(log.packets, lh_fnv1a_hash(names[side]));
        assert(imp.size() == 1 && "Must emit exactly 1 Torso packet without flank duplication");
        assert(imp[0].zone_hint == LH_ZONE_TORSO);
        assert(std::fabs(imp[0].entry_pos[0] - expX[side]) < 1e-4f);
        assert(std::fabs(imp[0].entry_pos[2] - expZ[side]) < 1e-4f);
        assert((imp[0].flags & LH_FLAG_SUPPRESS_EMS) != 0);
        assert(FindByHash(log.packets, lh_fnv1a_hash("SteeringJolt")).empty());
    }

    /* Advance > 90 ms for cooldown reset */
    LH_GT2_TelemetryFrame idle = MakeBaseDrivingFrame();
    for (int i = 0; i < 4; ++i) LH_GT2_Tick(&idle);

    /* Heavy left-flank impact: pure (-1, y, 0) single torso SUPPRESS_EMS + BYPASS_LIMITER + SteeringJolt EMS */
    log.packets.clear();
    LH_GT2_TelemetryFrame heavy = MakeBaseDrivingFrame();
    heavy.hasCarContact = true;
    heavy.carContactSide = 2;
    heavy.carContactStrength = 0.90f;
    LH_GT2_Tick(&heavy);
    AssertAllParametricInvariants(log.packets);

    auto leftHeavy = FindByHash(log.packets, lh_fnv1a_hash("CarImpact_Left"));
    assert(leftHeavy.size() == 1);
    assert(std::fabs(leftHeavy[0].entry_pos[0] + 1.0f) < 1e-4f);
    assert(std::fabs(leftHeavy[0].entry_pos[2]) < 1e-4f);
    assert((leftHeavy[0].flags & LH_FLAG_SUPPRESS_EMS) != 0);
    assert((leftHeavy[0].flags & LH_FLAG_BYPASS_LIMITER) != 0);
    auto jolt = FindByHash(log.packets, lh_fnv1a_hash("SteeringJolt"));
    assert(jolt.size() == 2);
    assert((jolt[0].flags & LH_FLAG_PREFER_EMS) != 0);

    /* With emsEnabled = false, heavy hits force SUPPRESS_EMS */
    InitForCapture(log, false, 0.0f);
    heavy.carContactSide = 3;
    LH_GT2_Tick(&heavy);
    AssertAllParametricInvariants(log.packets);
    auto rightNoEms = FindByHash(log.packets, lh_fnv1a_hash("CarImpact_Right"));
    assert(rightNoEms.size() == 1);
    assert((rightNoEms[0].flags & LH_FLAG_SUPPRESS_EMS) != 0);
    jolt = FindByHash(log.packets, lh_fnv1a_hash("SteeringJolt"));
    assert(jolt.size() == 2);
    assert((jolt[0].flags & LH_FLAG_SUPPRESS_EMS) != 0);
}

void test_walls_kerbs_surfaces_skid_and_jump() {
    CaptureLog log;
    InitForCapture(log, true, 0.0f);

    /* Wall impact unit-cylinder projection + wall scrape sustained + stop */
    LH_GT2_TelemetryFrame f = MakeBaseDrivingFrame();
    f.hasWallContact = true;
    f.wallLocalX = -3.0f;
    f.wallLocalZ = 4.0f;
    f.wallImpactStrength = 0.75f;
    f.isWallScrape = true;
    LH_GT2_Tick(&f);
    AssertAllParametricInvariants(log.packets);

    auto wall = FindByHash(log.packets, lh_fnv1a_hash("WallImpact"));
    assert(wall.size() == 1);
    const float cylLen = std::hypot(wall[0].entry_pos[0], wall[0].entry_pos[2]);
    assert(std::fabs(cylLen - 1.0f) < 1e-4f);
    assert(std::fabs(wall[0].entry_pos[0] + 0.6f) < 1e-4f);
    assert(std::fabs(wall[0].entry_pos[2] - 0.8f) < 1e-4f);
    assert((wall[0].flags & LH_FLAG_SUPPRESS_EMS) != 0);
    assert(FindByHash(log.packets, lh_fnv1a_hash("SteeringJolt")).size() == 2);
    assert(FindByHash(log.packets, lh_fnv1a_hash("WallScrape_Left")).size() == 1);

    /* Stop scraping -> StopByHash emitted for WallScrape_Left */
    log.packets.clear();
    f.hasWallContact = false;
    f.isWallScrape = false;
    LH_GT2_Tick(&f);
    assert(FindControlStops(log.packets, lh_fnv1a_hash("WallScrape_Left")).size() == 1);

    /* Independent Left vs Right kerbs */
    log.packets.clear();
    f.wheels[0].surfaceKind = LH_GT2_SURFACE_KERB;
    LH_GT2_Tick(&f);
    AssertAllParametricInvariants(log.packets);
    assert(FindByHash(log.packets, lh_fnv1a_hash("Kerb_Left")).size() == 2);
    assert(FindByHash(log.packets, lh_fnv1a_hash("Kerb_Right")).empty());

    log.packets.clear();
    f.wheels[0].surfaceKind = LH_GT2_SURFACE_TARMAC;
    f.wheels[3].surfaceKind = LH_GT2_SURFACE_KERB;
    LH_GT2_Tick(&f);
    AssertAllParametricInvariants(log.packets);
    assert(FindControlStops(log.packets, lh_fnv1a_hash("Kerb_Left")).size() == 1);
    assert(FindByHash(log.packets, lh_fnv1a_hash("Kerb_Right")).size() == 2);

    /* Gravel, Grass, Sand */
    log.packets.clear();
    f.wheels[3].surfaceKind = LH_GT2_SURFACE_TARMAC;
    f.wheels[0].surfaceKind = LH_GT2_SURFACE_GRAVEL;
    f.wheels[1].surfaceKind = LH_GT2_SURFACE_GRASS;
    f.wheels[2].surfaceKind = LH_GT2_SURFACE_SAND;
    LH_GT2_Tick(&f);
    AssertAllParametricInvariants(log.packets);
    auto grav = FindByHash(log.packets, lh_fnv1a_hash("SurfaceGravel"));
    auto grs = FindByHash(log.packets, lh_fnv1a_hash("SurfaceGrass"));
    auto snd = FindByHash(log.packets, lh_fnv1a_hash("SurfaceSand"));
    assert(grav.size() == 2 && std::fabs(grav[0].payload.synth.base_freq_hz - 58.0f) < 0.1f);
    assert(grs.size() == 2 && std::fabs(grs[0].payload.synth.base_freq_hz - 36.0f) < 0.1f);
    assert(snd.size() == 2 && std::fabs(snd[0].payload.synth.base_freq_hz - 28.0f) < 0.1f);

    /* Heavy braking + tyre skid + accel pull */
    log.packets.clear();
    for (int i = 0; i < 4; ++i) f.wheels[i].surfaceKind = LH_GT2_SURFACE_TARMAC;
    f.brake = 0.85f;
    f.longAccelMps2 = -9.0f;
    f.wheels[0].skidLevel = 0.70f;
    LH_GT2_Tick(&f);
    AssertAllParametricInvariants(log.packets);
    assert(FindByHash(log.packets, lh_fnv1a_hash("BrakeLockup")).size() == 2);
    assert(FindByHash(log.packets, lh_fnv1a_hash("TyreSkid_Left")).size() == 2);
    assert(FindByHash(log.packets, lh_fnv1a_hash("TyreSkid_Right")).empty());

    log.packets.clear();
    f.brake = 0.0f;
    f.wheels[0].skidLevel = 0.0f;
    f.throttle = 1.0f;
    f.longAccelMps2 = 8.0f;
    LH_GT2_Tick(&f);
    AssertAllParametricInvariants(log.packets);
    auto acc = FindByHash(log.packets, lh_fnv1a_hash("AccelPull"));
    assert(acc.size() == 1 && acc[0].payload.synth.energy >= 0.12f && acc[0].payload.synth.energy <= 0.281f);

    /* Short hop (< 120 ms) must NOT trigger JumpLanding */
    log.packets.clear();
    for (int i = 0; i < 4; ++i) f.wheels[i].grounded = false;
    f.verticalVelMps = -3.0f;
    LH_GT2_Tick(&f);
    LH_GT2_Tick(&f); /* 66.7 ms */
    for (int i = 0; i < 4; ++i) f.wheels[i].grounded = true;
    LH_GT2_Tick(&f);
    assert(FindByHash(log.packets, lh_fnv1a_hash("JumpLanding")).empty());

    /* Real jump (>= 120 ms airborne) MUST trigger JumpLanding */
    for (int i = 0; i < 4; ++i) f.wheels[i].grounded = false;
    for (int t = 0; t < 4; ++t) LH_GT2_Tick(&f); /* 133.3 ms */
    log.packets.clear();
    for (int i = 0; i < 4; ++i) f.wheels[i].grounded = true;
    LH_GT2_Tick(&f);
    AssertAllParametricInvariants(log.packets);
    assert(FindByHash(log.packets, lh_fnv1a_hash("JumpLanding")).size() == 2);
}

void test_race_signals_and_clean_silence() {
    CaptureLog log;
    InitForCapture(log, true, 0.65f);

    LH_GT2_TelemetryFrame f = MakeBaseDrivingFrame();
    f.speedMps = 0.0f;
    f.lap = 1;
    f.totalLaps = 3;

    /* Countdown 3 -> 2 -> 1 -> GO */
    for (int8_t step = 3; step >= 0; --step) {
        log.packets.clear();
        f.countdownStep = step;
        LH_GT2_Tick(&f);
        AssertAllParametricInvariants(log.packets);
        if (step > 0) {
            assert(FindByHash(log.packets, lh_fnv1a_hash("RaceCountdownBeep")).size() == 1);
            assert(FindByHash(log.packets, lh_fnv1a_hash("RaceStartGo")).empty());
        } else {
            assert(FindByHash(log.packets, lh_fnv1a_hash("RaceStartGo")).size() == 1);
        }
    }

    /* Lap 2 -> LapComplete, Lap 3 (totalLaps=3) -> FinalLap */
    f.countdownStep = -1;
    f.speedMps = 35.0f;
    f.wheels[0].surfaceKind = LH_GT2_SURFACE_KERB;
    log.packets.clear();
    f.lap = 2;
    LH_GT2_Tick(&f);
    assert(FindByHash(log.packets, lh_fnv1a_hash("LapComplete")).size() == 1);
    assert(FindByHash(log.packets, lh_fnv1a_hash("FinalLap")).empty());
    assert(LH_GT2_GetActiveSustainedMask() != 0u);

    log.packets.clear();
    f.lap = 3;
    LH_GT2_Tick(&f);
    assert(FindByHash(log.packets, lh_fnv1a_hash("FinalLap")).size() == 1);

    /* Finish -> emits RaceFinish AND stops all sustained channels */
    log.packets.clear();
    f.raceFinished = true;
    LH_GT2_Tick(&f);
    assert(FindByHash(log.packets, lh_fnv1a_hash("RaceFinish")).size() == 1);
    assert(LH_GT2_GetActiveSustainedMask() == 0u);
    assert(FindControlStops(log.packets, lh_fnv1a_hash("EngineRumble")).size() == 1);
    assert(FindControlStops(log.packets, lh_fnv1a_hash("Kerb_Left")).size() == 1);

    /* Driving pause / menu / replay silence */
    f.raceFinished = false;
    f.lap = 1;
    LH_GT2_ResetRaceState();
    LH_GT2_Tick(&f);
    assert(LH_GT2_GetActiveSustainedMask() != 0u);

    log.packets.clear();
    f.isDrivingActive = false;
    LH_GT2_Tick(&f);
    assert(LH_GT2_GetActiveSustainedMask() == 0u);
    assert(FindControlStops(log.packets, lh_fnv1a_hash("EngineRumble")).size() == 1);
    assert(FindControlStops(log.packets, lh_fnv1a_hash("Kerb_Left")).size() == 1);

    /* Pause API immediately clears active sustained channels */
    f.isDrivingActive = true;
    LH_GT2_Tick(&f);
    assert(LH_GT2_GetActiveSustainedMask() != 0u);
    log.packets.clear();
    LH_GT2_SetPaused(true);
    assert(LH_GT2_GetActiveSustainedMask() == 0u);
    assert(!log.packets.empty());
    log.packets.clear();
    LH_GT2_Tick(&f);
    assert(log.packets.empty());
    LH_GT2_SetPaused(false);
}

void test_config_parser_and_udp_loopback() {
    /* Temp config file test */
    char tmpPath[] = "/tmp/lh_gt2_cfg_XXXXXX";
    const int tmpFd = mkstemp(tmpPath);
    assert(tmpFd >= 0);
    const char *cfgText =
        "# comment\n"
        "units=kmh\n"
        "lh_enabled=1\n"
        "lh_intensity=1.25\n"
        "lh_engine_intensity=0.40\n"
        "lh_ems_enabled=false\n"
        "lh_udp_host=127.0.0.1\n"
        "lh_udp_port=19801\n";
    const ssize_t wr = write(tmpFd, cfgText, std::strlen(cfgText));
    assert(wr == static_cast<ssize_t>(std::strlen(cfgText)));
    close(tmpFd);

    LH_GT2_Config parsed;
    LH_GT2_DefaultConfig(&parsed);
    assert(LH_GT2_LoadConfigFromFile(tmpPath, &parsed));
    unlink(tmpPath);
    assert(parsed.enabled == true);
    assert(std::fabs(parsed.intensity - 1.25f) < 1e-4f);
    assert(std::fabs(parsed.engineIntensity - 0.40f) < 1e-4f);
    assert(parsed.emsEnabled == false);
    assert(parsed.udpPort == 19801);

    /* Env override parser test */
    setenv("LH_INTENSITY", "0.85", 1);
    setenv("LH_ENGINE_INTENSITY", "0.50", 1);
    setenv("LH_EMS_ENABLED", "true", 1);
    setenv("LH_UDP_PORT", "19802", 1);
    LH_GT2_LoadConfigFromEnv(&parsed);
    unsetenv("LH_INTENSITY");
    unsetenv("LH_ENGINE_INTENSITY");
    unsetenv("LH_EMS_ENABLED");
    unsetenv("LH_UDP_PORT");
    assert(std::fabs(parsed.intensity - 0.85f) < 1e-4f);
    assert(std::fabs(parsed.engineIntensity - 0.50f) < 1e-4f);
    assert(parsed.emsEnabled == true);
    assert(parsed.udpPort == 19802);

    /* Real UDP loopback socket on ephemeral port */
    LH_GT2_SetCaptureCallback(nullptr, nullptr, false);
    LH_GT2_Shutdown();

    const int rxSock = socket(AF_INET, SOCK_DGRAM, 0);
    assert(rxSock >= 0);
    struct sockaddr_in bindAddr{};
    bindAddr.sin_family = AF_INET;
    bindAddr.sin_port = 0;
    assert(inet_pton(AF_INET, "127.0.0.1", &bindAddr.sin_addr) == 1);
    assert(bind(rxSock, reinterpret_cast<struct sockaddr *>(&bindAddr), sizeof(bindAddr)) == 0);

    socklen_t addrLen = sizeof(bindAddr);
    assert(getsockname(rxSock, reinterpret_cast<struct sockaddr *>(&bindAddr), &addrLen) == 0);
    const uint16_t port = ntohs(bindAddr.sin_port);
    const int flags = fcntl(rxSock, F_GETFL, 0);
    if (flags >= 0) (void)fcntl(rxSock, F_SETFL, flags | O_NONBLOCK);

    LH_GT2_Config udpCfg;
    LH_GT2_DefaultConfig(&udpCfg);
    udpCfg.udpPort = port;
    udpCfg.intensity = 1.50f;
    assert(LH_GT2_Init(&udpCfg));

    /* First datagram: SetActiveGame ("standalone-GT2VR") */
    uint8_t buf[2048]{};
    ssize_t n = -1;
    for (int tries = 0; tries < 20 && n < 0; ++tries) {
        n = recvfrom(rxSock, buf, sizeof(buf), 0, nullptr, nullptr);
        if (n < 0) usleep(1000);
    }
    assert(n == 64);
    assert(buf[0x0D] == 3);
    assert(buf[0x24] == 1);
    assert(std::memcmp(buf + 0x28, "standalone-GT2VR", 16) == 0);

    /* Multi-packet tick datagram: single N*64B datagram */
    LH_GT2_TelemetryFrame f = MakeBaseDrivingFrame();
    f.wheels[0].surfaceKind = LH_GT2_SURFACE_KERB;
    LH_GT2_Tick(&f);

    n = -1;
    for (int tries = 0; tries < 20 && n < 0; ++tries) {
        n = recvfrom(rxSock, buf, sizeof(buf), 0, nullptr, nullptr);
        if (n < 0) usleep(1000);
    }
    assert(n > 0 && (n % 64) == 0);
    const size_t pktCount = static_cast<size_t>(n / 64);
    assert(pktCount == 3u); /* EngineRumble(1) + Kerb_Left(2) */

    LH_EventPacket rxPkts[8]{};
    std::memcpy(rxPkts, buf, static_cast<size_t>(n));
    assert(rxPkts[0].sequence_id > 0u);
    assert(rxPkts[0].payload.synth.effect_hash == lh_fnv1a_hash("EngineRumble"));
    assert(rxPkts[1].payload.synth.effect_hash == lh_fnv1a_hash("Kerb_Left"));

    /* Setting intensity to 0.0 must STILL emit StopByHash control frames over UDP */
    udpCfg.intensity = 0.0f;
    LH_GT2_ApplyConfig(&udpCfg);

    n = -1;
    for (int tries = 0; tries < 20 && n < 0; ++tries) {
        n = recvfrom(rxSock, buf, sizeof(buf), 0, nullptr, nullptr);
        if (n < 0) usleep(1000);
    }
    assert(n == 128); /* StopByHash for EngineRumble + Kerb_Left */
    std::memcpy(rxPkts, buf, 128);
    assert(rxPkts[0].payload_type == LH_PAYLOAD_CONTROL);
    assert(rxPkts[0].payload.control.control_op == LH_CONTROL_STOP_BY_HASH);
    assert(rxPkts[1].payload_type == LH_PAYLOAD_CONTROL);
    assert(rxPkts[1].payload.control.control_op == LH_CONTROL_STOP_BY_HASH);

    /* Direct lh_udp_send_stop_by_hash must also transmit while intensity == 0.0f */
    const uint32_t accelHash = lh_fnv1a_hash("AccelPull");
    assert(lh_udp_send_stop_by_hash(accelHash));
    n = -1;
    for (int tries = 0; tries < 20 && n < 0; ++tries) {
        n = recvfrom(rxSock, buf, sizeof(buf), 0, nullptr, nullptr);
        if (n < 0) usleep(1000);
    }
    assert(n == 64);
    std::memcpy(rxPkts, buf, 64);
    assert(rxPkts[0].payload_type == LH_PAYLOAD_CONTROL);
    assert(rxPkts[0].payload.control.control_op == LH_CONTROL_STOP_BY_HASH);
    assert(rxPkts[0].payload.control.data.stop.effect_hash == accelHash);

    LH_UdpStats stats{};
    lh_udp_get_stats(&stats);
    assert(stats.packets_sent >= 7u);
    assert(stats.send_errors == 0u);

    LH_GT2_Shutdown();
    close(rxSock);
}

void test_loom_v2_v3_tuning_cornering_and_batch_split() {
    CaptureLog log;
    InitForCapture(log, true, 0.65f);

    /* 1. Lifted backgrounds > 0.12 at default config */
    LH_GT2_TelemetryFrame f = MakeBaseDrivingFrame();
    f.rpm = 1000.0f;
    f.engineLoad = 0.05f;
    f.wheels[0].surfaceKind = LH_GT2_SURFACE_GRASS;
    f.brake = 0.70f;
    f.longAccelMps2 = -8.0f;
    f.wheels[0].skidLevel = 0.40f;
    LH_GT2_Tick(&f);
    AssertAllParametricInvariants(log.packets);

    auto eng = FindByHash(log.packets, lh_fnv1a_hash("EngineRumble"));
    assert(eng.size() == 1 && eng[0].payload.synth.energy >= 0.13f && eng[0].payload.synth.energy <= 0.34f);
    assert(eng[0].payload.synth.wave_shape == LH_WAVE_TRIANGLE);
    assert(std::fabs(eng[0].payload.synth.attack_sharpness - 0.20f) < 0.01f);

    auto grass = FindByHash(log.packets, lh_fnv1a_hash("SurfaceGrass"));
    assert(grass.size() == 2 && grass[0].payload.synth.energy >= 0.14f && grass[0].payload.synth.energy <= 0.28f);
    assert(grass[0].payload.synth.wave_shape == LH_WAVE_NOISE);

    auto brk = FindByHash(log.packets, lh_fnv1a_hash("BrakeLockup"));
    assert(brk.size() == 2 && brk[0].payload.synth.energy >= 0.18f && brk[0].payload.synth.energy <= 0.45f);
    assert(brk[0].payload.synth.wave_shape == LH_WAVE_SQUARE);

    /* Separate non-kerb skid frame + throttle AccelPull */
    log.packets.clear();
    f.wheels[0].surfaceKind = LH_GT2_SURFACE_TARMAC;
    f.wheels[0].skidLevel = 0.50f;
    f.brake = 0.0f;
    f.throttle = 0.90f;
    f.longAccelMps2 = 6.0f;
    LH_GT2_Tick(&f);
    auto skid = FindByHash(log.packets, lh_fnv1a_hash("TyreSkid_Left"));
    assert(skid.size() == 2 && skid[0].payload.synth.energy >= 0.16f && skid[0].payload.synth.energy <= 0.45f);
    assert(skid[0].payload.synth.wave_shape == LH_WAVE_NOISE);
    auto accel = FindByHash(log.packets, lh_fnv1a_hash("AccelPull"));
    assert(accel.size() == 1 && accel[0].payload.synth.energy >= 0.12f && accel[0].payload.synth.energy <= 0.28f);
    assert(std::fabs(accel[0].payload.synth.attack_sharpness - 0.20f) < 0.01f);

    /* 2. CorneringG 13th sustained channel + opposite rib projection + StopByHash */
    log.packets.clear();
    f.latAccelMps2 = +9.0f; /* Right turn -> body presses against LEFT rib (-X) */
    LH_GT2_Tick(&f);
    auto cgL = FindByHash(log.packets, lh_fnv1a_hash("CorneringG"));
    assert(cgL.size() == 1);
    assert(cgL[0].entry_pos[0] < -0.5f && std::fabs(cgL[0].entry_pos[2] - 0.25f) < 0.01f);
    assert(cgL[0].payload.synth.wave_shape == LH_WAVE_TRIANGLE);
    assert(std::fabs(cgL[0].payload.synth.attack_sharpness - 0.15f) < 0.01f);
    assert(cgL[0].payload.synth.energy >= 0.12f && cgL[0].payload.synth.energy <= 0.34f);
    assert((LH_GT2_GetActiveSustainedMask() & LH_GT2_SUSTAINED_CORNERING_G) != 0u);

    log.packets.clear();
    f.latAccelMps2 = -9.0f; /* Left turn -> RIGHT rib (+X) */
    LH_GT2_Tick(&f);
    auto cgR = FindByHash(log.packets, lh_fnv1a_hash("CorneringG"));
    assert(cgR.size() == 1 && cgR[0].entry_pos[0] > +0.5f);

    log.packets.clear();
    f.latAccelMps2 = 2.0f; /* Below 3.5 m/s^2 threshold -> StopByHash */
    LH_GT2_Tick(&f);
    assert((LH_GT2_GetActiveSustainedMask() & LH_GT2_SUSTAINED_CORNERING_G) == 0u);
    assert(FindControlStops(log.packets, lh_fnv1a_hash("CorneringG")).size() == 1);

    /* 3. Lifted one-shot decays + Redline/Countdown ACTIVE_BRAKING */
    log.packets.clear();
    f.revLimiterActive = true;
    f.countdownStep = 3;
    LH_GT2_Tick(&f);
    auto red = FindByHash(log.packets, lh_fnv1a_hash("EngineRedline"));
    assert(red.size() == 3 && red[0].payload.synth.decay_ms >= 75.0f && (red[0].flags & LH_FLAG_ACTIVE_BRAKING) != 0);
    auto cdb = FindByHash(log.packets, lh_fnv1a_hash("RaceCountdownBeep"));
    assert(cdb.size() == 1 && cdb[0].payload.synth.decay_ms >= 80.0f && (cdb[0].flags & LH_FLAG_ACTIVE_BRAKING) != 0);

    /* 4. Simultaneous heavy load splits batches strictly <= LH_UDP_MAX_BATCH_PACKETS (8) */
    log.packets.clear();
    log.batchSizes.clear();
    f.wheels[0].surfaceKind = LH_GT2_SURFACE_KERB;
    f.wheels[1].surfaceKind = LH_GT2_SURFACE_GRAVEL;
    f.wheels[2].surfaceKind = LH_GT2_SURFACE_GRASS;
    f.wheels[3].surfaceKind = LH_GT2_SURFACE_SAND;
    f.wheels[1].skidLevel = 0.6f;
    f.wheels[2].skidLevel = 0.6f;
    f.brake = 0.8f;
    f.longAccelMps2 = -9.0f;
    f.latAccelMps2 = 8.0f;
    f.isWallScrape = true;
    f.hasWallContact = true;
    f.wallImpactStrength = 0.8f;
    f.hasCarContact = true;
    f.carContactSide = 2;
    f.carContactStrength = 0.8f;
    LH_GT2_Tick(&f);
    assert(!log.batchSizes.empty());
    assert(log.packets.size() > 8u);
    for (size_t bs : log.batchSizes) {
        assert(bs >= 1u && bs <= static_cast<size_t>(LH_UDP_MAX_BATCH_PACKETS));
    }
}

} // namespace

int main() {
    std::printf("=== GT2VR LibreHaptics ABI v1.1 + Wave 6 Tests ===\n");
    LH_TEST(abi_layout_and_flags);
    LH_TEST(fnv1a_parity_and_effect_hashes);
    LH_TEST(wave6_control_packets);
    LH_TEST(engine_rpm_redline_and_shifts);
    LH_TEST(four_sided_car_contacts_and_ems);
    LH_TEST(walls_kerbs_surfaces_skid_and_jump);
    LH_TEST(race_signals_and_clean_silence);
    LH_TEST(config_parser_and_udp_loopback);
    LH_TEST(loom_v2_v3_tuning_cornering_and_batch_split);
    std::printf("All %d test suites PASSED.\n", g_testsPassed);
    return 0;
}

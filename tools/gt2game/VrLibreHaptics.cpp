/**
 * LibreHaptics Sim-Racing Telemetry Synthesizer for Gran Turismo 2 VR
 * File: VrLibreHaptics.cpp
 * License: MIT
 */

#define LH_UDP_IMPLEMENTATION
#include "VrLibreHaptics.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

constexpr float kDefaultIntensity       = 1.0f;
constexpr float kDefaultEngineIntensity = 0.65f;
constexpr int   kSustainedChannelCount  = 13;

struct SustainedChannelDef {
    uint32_t    bit;
    const char *name;
    uint32_t    hash;
};

struct EffectHashes {
    uint32_t engineRumble;
    uint32_t engineRedline;
    uint32_t gearUpshift;
    uint32_t gearDownshift;
    uint32_t turboBlowOff;
    uint32_t carImpact[4];
    uint32_t wallImpact;
    uint32_t steeringJolt;
    uint32_t wallScrapeLeft;
    uint32_t wallScrapeRight;
    uint32_t kerbLeft;
    uint32_t kerbRight;
    uint32_t surfaceGravel;
    uint32_t surfaceGrass;
    uint32_t surfaceSand;
    uint32_t jumpLanding;
    uint32_t brakeLockup;
    uint32_t tyreSkidLeft;
    uint32_t tyreSkidRight;
    uint32_t accelPull;
    uint32_t corneringG;
    uint32_t raceCountdownBeep;
    uint32_t raceStartGo;
    uint32_t lapComplete;
    uint32_t finalLap;
    uint32_t raceFinish;
    bool     initialized;
};

EffectHashes g_hashes{};
SustainedChannelDef g_sustainedDefs[kSustainedChannelCount]{};

void EnsureHashesInitialized() {
    if (g_hashes.initialized) return;

    g_hashes.engineRumble      = lh_fnv1a_hash("EngineRumble");
    g_hashes.engineRedline     = lh_fnv1a_hash("EngineRedline");
    g_hashes.gearUpshift       = lh_fnv1a_hash("GearUpshift");
    g_hashes.gearDownshift     = lh_fnv1a_hash("GearDownshift");
    g_hashes.turboBlowOff      = lh_fnv1a_hash("TurboBlowOff");
    g_hashes.carImpact[0]      = lh_fnv1a_hash("CarImpact_Front");
    g_hashes.carImpact[1]      = lh_fnv1a_hash("CarImpact_Rear");
    g_hashes.carImpact[2]      = lh_fnv1a_hash("CarImpact_Left");
    g_hashes.carImpact[3]      = lh_fnv1a_hash("CarImpact_Right");
    g_hashes.wallImpact        = lh_fnv1a_hash("WallImpact");
    g_hashes.steeringJolt      = lh_fnv1a_hash("SteeringJolt");
    g_hashes.wallScrapeLeft    = lh_fnv1a_hash("WallScrape_Left");
    g_hashes.wallScrapeRight   = lh_fnv1a_hash("WallScrape_Right");
    g_hashes.kerbLeft          = lh_fnv1a_hash("Kerb_Left");
    g_hashes.kerbRight         = lh_fnv1a_hash("Kerb_Right");
    g_hashes.surfaceGravel     = lh_fnv1a_hash("SurfaceGravel");
    g_hashes.surfaceGrass      = lh_fnv1a_hash("SurfaceGrass");
    g_hashes.surfaceSand       = lh_fnv1a_hash("SurfaceSand");
    g_hashes.jumpLanding       = lh_fnv1a_hash("JumpLanding");
    g_hashes.brakeLockup       = lh_fnv1a_hash("BrakeLockup");
    g_hashes.tyreSkidLeft      = lh_fnv1a_hash("TyreSkid_Left");
    g_hashes.tyreSkidRight     = lh_fnv1a_hash("TyreSkid_Right");
    g_hashes.accelPull         = lh_fnv1a_hash("AccelPull");
    g_hashes.corneringG        = lh_fnv1a_hash("CorneringG");
    g_hashes.raceCountdownBeep = lh_fnv1a_hash("RaceCountdownBeep");
    g_hashes.raceStartGo       = lh_fnv1a_hash("RaceStartGo");
    g_hashes.lapComplete       = lh_fnv1a_hash("LapComplete");
    g_hashes.finalLap          = lh_fnv1a_hash("FinalLap");
    g_hashes.raceFinish        = lh_fnv1a_hash("RaceFinish");

    g_sustainedDefs[0]  = {LH_GT2_SUSTAINED_ENGINE_RUMBLE,  "EngineRumble",     g_hashes.engineRumble};
    g_sustainedDefs[1]  = {LH_GT2_SUSTAINED_WALL_SCRAPE_L,  "WallScrape_Left",  g_hashes.wallScrapeLeft};
    g_sustainedDefs[2]  = {LH_GT2_SUSTAINED_WALL_SCRAPE_R,  "WallScrape_Right", g_hashes.wallScrapeRight};
    g_sustainedDefs[3]  = {LH_GT2_SUSTAINED_KERB_L,         "Kerb_Left",        g_hashes.kerbLeft};
    g_sustainedDefs[4]  = {LH_GT2_SUSTAINED_KERB_R,         "Kerb_Right",       g_hashes.kerbRight};
    g_sustainedDefs[5]  = {LH_GT2_SUSTAINED_SURFACE_GRAVEL, "SurfaceGravel",    g_hashes.surfaceGravel};
    g_sustainedDefs[6]  = {LH_GT2_SUSTAINED_SURFACE_GRASS,  "SurfaceGrass",     g_hashes.surfaceGrass};
    g_sustainedDefs[7]  = {LH_GT2_SUSTAINED_SURFACE_SAND,   "SurfaceSand",      g_hashes.surfaceSand};
    g_sustainedDefs[8]  = {LH_GT2_SUSTAINED_BRAKE_LOCKUP,   "BrakeLockup",      g_hashes.brakeLockup};
    g_sustainedDefs[9]  = {LH_GT2_SUSTAINED_TYRE_SKID_L,    "TyreSkid_Left",    g_hashes.tyreSkidLeft};
    g_sustainedDefs[10] = {LH_GT2_SUSTAINED_TYRE_SKID_R,    "TyreSkid_Right",   g_hashes.tyreSkidRight};
    g_sustainedDefs[11] = {LH_GT2_SUSTAINED_ACCEL_PULL,     "AccelPull",        g_hashes.accelPull};
    g_sustainedDefs[12] = {LH_GT2_SUSTAINED_CORNERING_G,    "CorneringG",       g_hashes.corneringG};
    g_hashes.initialized = true;
}

struct RuntimeState {
    double simTimeMs           = 0.0;
    double lastRedlineMs       = -1000.0;
    double lastUpshiftMs       = -1000.0;
    double lastDownshiftMs     = -1000.0;
    double lastBlowOffMs       = -1000.0;
    double lastCarImpactMs[4]  = {-1000.0, -1000.0, -1000.0, -1000.0};
    double lastWallImpactMs    = -1000.0;
    double lastJumpLandingMs   = -1000.0;

    int    lastForwardGear     = 0;
    int    lastLap             = 0;
    int8_t lastCountdownStep   = -1;
    bool   lastRaceFinished    = false;
    bool   wasDrivingActive    = false;
    bool   wasAirborne         = false;
    float  airborneSec         = 0.0f;
    float  maxDownwardVelMps   = 0.0f;
};

LH_GT2_Config          g_cfg{};
bool                   g_initialized = false;
RuntimeState           g_state{};
std::atomic<bool>      g_paused{false};
std::atomic<uint32_t>  g_activeSustainedMask{0u};

LH_GT2_CaptureCallback g_captureCb          = nullptr;
void                  *g_captureUser        = nullptr;
bool                   g_captureAlsoSendUdp = true;

constexpr size_t kMaxTickQueuePackets = 48;

struct PacketQueue {
    LH_EventPacket items[kMaxTickQueuePackets];
    size_t         count = 0;

    void FlushChunk() {
        if (count == 0) return;
        size_t offset = 0;
        while (offset < count) {
            const size_t chunk = std::min(count - offset, static_cast<size_t>(LH_UDP_MAX_BATCH_PACKETS));
            if (g_captureCb) {
                g_captureCb(items + offset, chunk, g_captureUser);
            }
            if (!g_captureCb || g_captureAlsoSendUdp) {
                (void)lh_udp_send_batch(items + offset, chunk);
            }
            offset += chunk;
        }
        count = 0;
    }

    void PushGroup(const LH_EventPacket *pkts, size_t n) {
        if (!pkts || n == 0) return;
        if (n > LH_UDP_MAX_BATCH_PACKETS) {
            for (size_t i = 0; i < n; ++i) {
                PushGroup(&pkts[i], 1u);
            }
            return;
        }
        if (count >= LH_UDP_MAX_BATCH_PACKETS || count + n > LH_UDP_MAX_BATCH_PACKETS) {
            FlushChunk();
        }
        for (size_t i = 0; i < n; ++i) {
            items[count++] = pkts[i];
        }
    }

    void PushOne(const LH_EventPacket &pkt) {
        PushGroup(&pkt, 1u);
    }
};

inline float ClampF(float v, float lo, float hi) {
    if (!std::isfinite(v)) return lo;
    return std::clamp(v, lo, hi);
}

inline uint16_t EmsFlag(bool preferEms) {
    return (preferEms && g_cfg.emsEnabled) ? (uint16_t)LH_FLAG_PREFER_EMS : (uint16_t)LH_FLAG_SUPPRESS_EMS;
}

void TrimInPlace(char *s) {
    if (!s) return;
    size_t len = std::strlen(s);
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' || s[len - 1] == ' ' || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
    size_t start = 0;
    while (s[start] == ' ' || s[start] == '\t') {
        start++;
    }
    if (start > 0) {
        std::memmove(s, s + start, len - start + 1);
    }
}

bool ParseBoolValue(const char *val, bool fallback) {
    if (!val || !val[0]) return fallback;
    if (val[0] == '1' && val[1] == '\0') return true;
    if (val[0] == '0' && val[1] == '\0') return false;
    char buf[16]{};
    for (size_t i = 0; i < sizeof(buf) - 1 && val[i]; ++i) {
        buf[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(val[i])));
    }
    if (std::strcmp(buf, "true") == 0 || std::strcmp(buf, "yes") == 0 || std::strcmp(buf, "on") == 0) return true;
    if (std::strcmp(buf, "false") == 0 || std::strcmp(buf, "no") == 0 || std::strcmp(buf, "off") == 0) return false;
    return fallback;
}

bool ParseFloatValue(const char *val, float lo, float hi, float *out) {
    if (!val || !val[0] || !out) return false;
    char *end = nullptr;
    float parsed = std::strtof(val, &end);
    if (end == val || !std::isfinite(parsed)) return false;
    *out = std::clamp(parsed, lo, hi);
    return true;
}

bool ParsePortValue(const char *val, uint16_t *out) {
    if (!val || !val[0] || !out) return false;
    char *end = nullptr;
    long parsed = std::strtol(val, &end, 10);
    if (end == val || parsed < 1 || parsed > 65535) return false;
    *out = static_cast<uint16_t>(parsed);
    return true;
}

void ApplyConfigKeyValue(const char *key, const char *val, LH_GT2_Config *cfg) {
    if (!key || !val || !cfg) return;
    if (std::strcmp(key, "lh_enabled") == 0) {
        cfg->enabled = ParseBoolValue(val, cfg->enabled);
    } else if (std::strcmp(key, "lh_intensity") == 0) {
        ParseFloatValue(val, 0.0f, 2.0f, &cfg->intensity);
    } else if (std::strcmp(key, "lh_engine_intensity") == 0) {
        ParseFloatValue(val, 0.0f, 2.0f, &cfg->engineIntensity);
    } else if (std::strcmp(key, "lh_ems_enabled") == 0) {
        cfg->emsEnabled = ParseBoolValue(val, cfg->emsEnabled);
    } else if (std::strcmp(key, "lh_udp_host") == 0 && val[0] != '\0') {
        std::snprintf(cfg->udpHost, sizeof(cfg->udpHost), "%s", val);
    } else if (std::strcmp(key, "lh_udp_port") == 0) {
        ParsePortValue(val, &cfg->udpPort);
    }
}

void NormalizeConfig(LH_GT2_Config *cfg) {
    if (!cfg) return;
    cfg->intensity = ClampF(cfg->intensity, 0.0f, 2.0f);
    cfg->engineIntensity = ClampF(cfg->engineIntensity, 0.0f, 2.0f);
    if (cfg->udpHost[0] == '\0') {
        std::snprintf(cfg->udpHost, sizeof(cfg->udpHost), "%s", LH_UDP_DEFAULT_HOST);
    }
    if (cfg->udpPort == 0) {
        cfg->udpPort = LH_UDP_DEFAULT_PORT;
    }
}

void EmitStopMask(uint32_t mask, PacketQueue &q) {
    if (mask == 0u) return;
    EnsureHashesInitialized();
    for (int i = 0; i < kSustainedChannelCount; ++i) {
        if ((mask & g_sustainedDefs[i].bit) != 0u) {
            q.PushOne(lh_make_stop_by_hash(g_sustainedDefs[i].hash, true));
        }
    }
}

void EmitSteeringJolt(float strength, PacketQueue &q) {
    const uint16_t flags = (uint16_t)(LH_FLAG_ACTIVE_BRAKING | EmsFlag(true));
    const float energy = 0.35f + 0.45f * ClampF(strength, 0.0f, 1.0f);
    LH_EventPacket pair[2] = {
        lh_make_parametric(LH_BUS_CRITICAL_IMPACT, LH_ZONE_ARM_LEFT, flags,
                           -1.40f, 0.35f, 0.25f, 0.30f, energy, 0.90f, 58.0f, -14.0f, 85.0f,
                           LH_WAVE_IMPULSE, g_hashes.steeringJolt),
        lh_make_parametric(LH_BUS_CRITICAL_IMPACT, LH_ZONE_ARM_RIGHT, flags,
                           +1.40f, 0.35f, 0.25f, 0.30f, energy, 0.90f, 58.0f, -14.0f, 85.0f,
                           LH_WAVE_IMPULSE, g_hashes.steeringJolt)
    };
    q.PushGroup(pair, 2u);
}

void ResetTickTrackingOnly() {
    g_state.simTimeMs = 0.0;
    g_state.lastRedlineMs = -1000.0;
    g_state.lastUpshiftMs = -1000.0;
    g_state.lastDownshiftMs = -1000.0;
    g_state.lastBlowOffMs = -1000.0;
    for (double &t : g_state.lastCarImpactMs) t = -1000.0;
    g_state.lastWallImpactMs = -1000.0;
    g_state.lastJumpLandingMs = -1000.0;
    g_state.lastForwardGear = 0;
    g_state.lastLap = 0;
    g_state.lastCountdownStep = -1;
    g_state.lastRaceFinished = false;
    g_state.wasDrivingActive = false;
    g_state.wasAirborne = false;
    g_state.airborneSec = 0.0f;
    g_state.maxDownwardVelMps = 0.0f;
}

void SynthesizeEngineAndGear(const LH_GT2_TelemetryFrame &f, PacketQueue &q, uint32_t &newMask) {
    const float idle = (f.idleRpm > 200.0f) ? f.idleRpm : 900.0f;
    const float redline = (f.redlineRpm > idle + 500.0f) ? f.redlineRpm : 7500.0f;
    const float rpmRatio = ClampF((f.rpm - idle) / (redline - idle), 0.0f, 1.0f);
    const float load = ClampF(f.engineLoad, 0.0f, 1.0f);

    if (f.rpm > 100.0f && g_cfg.engineIntensity > 0.001f) {
        float spread = 0.85f;
        float posY = -0.35f;
        if (f.drivetrainClass == LH_GT2_DRIVETRAIN_MR_RR) {
            spread = 0.80f;
            posY = -0.40f;
        } else if (f.drivetrainClass == LH_GT2_DRIVETRAIN_FF) {
            spread = 0.90f;
            posY = -0.25f;
        }
        const float rawEngine = 0.20f + 0.14f * rpmRatio + 0.18f * load;
        const float energyFloor = (g_cfg.engineIntensity >= 0.50f) ? 0.13f : 0.04f;
        const float energy = ClampF(rawEngine * g_cfg.engineIntensity, energyFloor, 0.65f);
        const float freqHz = 22.0f + 98.0f * rpmRatio;
        const uint8_t wave = (uint8_t)LH_WAVE_TRIANGLE;
        const uint16_t flags = (uint16_t)(LH_FLAG_SUPPRESS_EMS | LH_FLAG_REPLACE_BY_HASH | LH_FLAG_SUSTAINED);

        newMask |= LH_GT2_SUSTAINED_ENGINE_RUMBLE;
        q.PushOne(lh_make_parametric(LH_BUS_ENVIRONMENT, LH_ZONE_TORSO, flags,
                                     0.0f, posY, -0.95f, spread, energy, 0.20f, freqHz, 0.0f, 85.0f,
                                     wave, g_hashes.engineRumble));
    }

    if (f.revLimiterActive && (g_state.simTimeMs - g_state.lastRedlineMs) >= 65.0) {
        g_state.lastRedlineMs = g_state.simTimeMs;
        const uint16_t flags = (uint16_t)(LH_FLAG_SUPPRESS_EMS | LH_FLAG_ACTIVE_BRAKING);
        const float freqHz = 105.0f + 30.0f * rpmRatio;
        LH_EventPacket pkts[3] = {
            lh_make_parametric(LH_BUS_WEAPON_RECOIL, LH_ZONE_TORSO, flags,
                               0.0f, 0.25f, -0.95f, 0.55f, 0.38f, 0.85f, freqHz, -15.0f, 75.0f,
                               LH_WAVE_SQUARE, g_hashes.engineRedline),
            lh_make_parametric(LH_BUS_WEAPON_RECOIL, LH_ZONE_ARM_LEFT, flags,
                               -1.40f, 0.35f, 0.25f, 0.25f, 0.16f, 0.75f, freqHz, -15.0f, 45.0f,
                               LH_WAVE_SQUARE, g_hashes.engineRedline),
            lh_make_parametric(LH_BUS_WEAPON_RECOIL, LH_ZONE_ARM_RIGHT, flags,
                               +1.40f, 0.35f, 0.25f, 0.25f, 0.16f, 0.75f, freqHz, -15.0f, 45.0f,
                               LH_WAVE_SQUARE, g_hashes.engineRedline)
        };
        q.PushGroup(pkts, 3u);
    }

    if (f.gear < 0) {
        g_state.lastForwardGear = 0;
    } else if (f.gear >= 1) {
        if (g_state.lastForwardGear >= 1 && f.gear > g_state.lastForwardGear &&
            (g_state.simTimeMs - g_state.lastUpshiftMs) >= 140.0) {
            g_state.lastUpshiftMs = g_state.simTimeMs;
            const float throt = ClampF(f.throttle, 0.0f, 1.0f);
            const bool hardShift = (throt > 0.70f && rpmRatio > 0.78f);
            const uint16_t flags = (uint16_t)(LH_FLAG_ACTIVE_BRAKING | LH_FLAG_SUPPRESS_EMS);
            const float energy = 0.26f + 0.22f * throt + 0.14f * rpmRatio;
            const float freqHz = 52.0f + 26.0f * rpmRatio;
            q.PushOne(lh_make_parametric(LH_BUS_WEAPON_RECOIL, LH_ZONE_TORSO, flags,
                                         0.0f, -0.15f, -0.95f, 0.65f, energy, hardShift ? 0.90f : 0.75f,
                                         freqHz, -12.0f, 90.0f,
                                         hardShift ? LH_WAVE_IMPULSE : LH_WAVE_SINE, g_hashes.gearUpshift));
        } else if (g_state.lastForwardGear >= 2 && f.gear < g_state.lastForwardGear &&
                   (g_state.simTimeMs - g_state.lastDownshiftMs) >= 140.0) {
            g_state.lastDownshiftMs = g_state.simTimeMs;
            const float brk = ClampF(f.brake, 0.0f, 1.0f);
            const uint16_t flags = (uint16_t)(LH_FLAG_SUPPRESS_EMS | LH_FLAG_ACTIVE_BRAKING);
            const float energy = 0.24f + 0.14f * brk + 0.08f * rpmRatio;
            const float freqHz = 62.0f + 23.0f * rpmRatio;
            q.PushOne(lh_make_parametric(LH_BUS_WEAPON_RECOIL, LH_ZONE_TORSO, flags,
                                         0.0f, -0.10f, +0.90f, 0.55f, energy, 0.70f,
                                         freqHz, +12.0f, 85.0f, LH_WAVE_SINE, g_hashes.gearDownshift));
        }
        g_state.lastForwardGear = f.gear;
    }

    if (f.turboBlowOffTriggered && (g_state.simTimeMs - g_state.lastBlowOffMs) >= 250.0) {
        g_state.lastBlowOffMs = g_state.simTimeMs;
        q.PushOne(lh_make_parametric(LH_BUS_ENVIRONMENT, LH_ZONE_TORSO, LH_FLAG_SUPPRESS_EMS,
                                     0.0f, 0.55f, +0.90f, 0.50f, 0.28f, 0.65f, 155.0f, -60.0f, 95.0f,
                                     LH_WAVE_NOISE, g_hashes.turboBlowOff));
    }
}

void SynthesizeCollisions(const LH_GT2_TelemetryFrame &f, PacketQueue &q, uint32_t &newMask) {
    bool sentSteeringJolt = false;

    if (f.hasCarContact && f.carContactSide >= 0 && f.carContactSide <= 3 && f.carContactStrength > 0.05f) {
        const int side = (int)f.carContactSide;
        if ((g_state.simTimeMs - g_state.lastCarImpactMs[side]) >= 90.0) {
            g_state.lastCarImpactMs[side] = g_state.simTimeMs;
            const float s = ClampF(f.carContactStrength, 0.05f, 1.0f);
            static constexpr float kPos[4][3] = {
                { 0.0f, 0.10f, +1.0f}, /* 0: Front */
                { 0.0f, 0.05f, -1.0f}, /* 1: Rear */
                {-1.0f, 0.05f,  0.0f}, /* 2: Left flank (pure unit cylinder) */
                {+1.0f, 0.05f,  0.0f}  /* 3: Right flank (pure unit cylinder) */
            };
            const bool heavy = (s >= 0.55f);
            uint16_t flags = static_cast<uint16_t>(
                LH_FLAG_SUPPRESS_EMS |
                (heavy ? static_cast<uint16_t>(LH_FLAG_ACTIVE_BRAKING) : 0u));
            if (s >= 0.85f) flags |= (uint16_t)LH_FLAG_BYPASS_LIMITER;

            const float energy = 0.22f + 0.78f * s;
            const float freqHz = 72.0f - 34.0f * s;
            const float decayMs = 90.0f + 100.0f * s;
            const float spread = 0.55f + 0.40f * s;
            q.PushOne(lh_make_parametric(LH_BUS_CRITICAL_IMPACT, LH_ZONE_TORSO, flags,
                                         kPos[side][0], kPos[side][1], kPos[side][2],
                                         spread, energy, heavy ? 0.92f : 0.65f, freqHz, -16.0f, decayMs,
                                         heavy ? LH_WAVE_IMPULSE : LH_WAVE_SINE, g_hashes.carImpact[side]));
            if (heavy) {
                EmitSteeringJolt(s, q);
                sentSteeringJolt = true;
            }
        }
    }

    if (f.hasWallContact && f.wallImpactStrength > 0.05f &&
        (g_state.simTimeMs - g_state.lastWallImpactMs) >= 100.0) {
        g_state.lastWallImpactMs = g_state.simTimeMs;
        const float s = ClampF(f.wallImpactStrength, 0.05f, 1.0f);
        float ux = std::isfinite(f.wallLocalX) ? f.wallLocalX : 0.0f;
        float uz = std::isfinite(f.wallLocalZ) ? f.wallLocalZ : 1.0f;
        const float len = std::hypot(ux, uz);
        if (len > 1e-4f) {
            ux /= len;
            uz /= len;
        } else {
            ux = 0.0f;
            uz = 1.0f;
        }
        const bool heavy = (s >= 0.50f);
        uint16_t flags = static_cast<uint16_t>(
            LH_FLAG_SUPPRESS_EMS |
            (heavy ? static_cast<uint16_t>(LH_FLAG_ACTIVE_BRAKING) : 0u));
        if (s >= 0.85f) flags |= (uint16_t)LH_FLAG_BYPASS_LIMITER;

        const float energy = 0.25f + 0.85f * s;
        const float freqHz = 64.0f - 32.0f * s;
        const float decayMs = 110.0f + 130.0f * s;
        const float spread = 0.60f + 0.50f * s;
        q.PushOne(lh_make_parametric(LH_BUS_CRITICAL_IMPACT, LH_ZONE_TORSO, flags,
                                     ux, 0.05f, uz, spread, energy, heavy ? 0.95f : 0.72f,
                                     freqHz, -18.0f, decayMs,
                                     heavy ? LH_WAVE_IMPULSE : LH_WAVE_NOISE, g_hashes.wallImpact));
        if (heavy && !sentSteeringJolt) {
            EmitSteeringJolt(s, q);
        }
    }

    if (f.isWallScrape && f.speedMps > 4.0f) {
        const bool rightSide = (f.wallLocalX >= 0.0f);
        const float speedNorm = ClampF((f.speedMps - 4.0f) / 40.0f, 0.0f, 1.0f);
        const float energy = 0.14f + 0.26f * speedNorm;
        const uint16_t flags = (uint16_t)(LH_FLAG_SUPPRESS_EMS | LH_FLAG_REPLACE_BY_HASH | LH_FLAG_SUSTAINED);
        newMask |= rightSide ? LH_GT2_SUSTAINED_WALL_SCRAPE_R : LH_GT2_SUSTAINED_WALL_SCRAPE_L;
        q.PushOne(lh_make_parametric(LH_BUS_ENVIRONMENT, LH_ZONE_TORSO, flags,
                                     rightSide ? +1.0f : -1.0f, 0.05f, 0.0f, 0.45f,
                                     energy, 0.60f, 130.0f, 0.0f, 75.0f,
                                     LH_WAVE_NOISE, rightSide ? g_hashes.wallScrapeRight : g_hashes.wallScrapeLeft));
    }
}

void SynthesizeSurfacesAndDynamics(const LH_GT2_TelemetryFrame &f, float dtSec, PacketQueue &q, uint32_t &newMask) {
    const uint16_t sustainedFlags = (uint16_t)(LH_FLAG_SUPPRESS_EMS | LH_FLAG_REPLACE_BY_HASH | LH_FLAG_SUSTAINED);
    const float speedNorm = ClampF((f.speedMps - 2.5f) / 52.5f, 0.0f, 1.0f);

    /* Kerbs: left (FL/RL = 0,2) and right (FR/RR = 1,3) tracked independently */
    if (f.speedMps > 2.5f) {
        const bool leftKerb = (f.wheels[0].grounded && f.wheels[0].surfaceKind == LH_GT2_SURFACE_KERB) ||
                              (f.wheels[2].grounded && f.wheels[2].surfaceKind == LH_GT2_SURFACE_KERB);
        const bool rightKerb = (f.wheels[1].grounded && f.wheels[1].surfaceKind == LH_GT2_SURFACE_KERB) ||
                               (f.wheels[3].grounded && f.wheels[3].surfaceKind == LH_GT2_SURFACE_KERB);
        const float kerbFreq = 34.0f + 34.0f * speedNorm;
        const float kerbTorsoE = 0.16f + 0.30f * speedNorm;
        const float kerbArmE = 0.10f + 0.18f * speedNorm;
        const uint8_t kerbWave = (f.speedMps > 18.0f) ? (uint8_t)LH_WAVE_SQUARE : (uint8_t)LH_WAVE_TRIANGLE;

        if (leftKerb) {
            newMask |= LH_GT2_SUSTAINED_KERB_L;
            LH_EventPacket pkts[2] = {
                lh_make_parametric(LH_BUS_ENVIRONMENT, LH_ZONE_TORSO, sustainedFlags,
                                   -0.85f, -0.30f, 0.15f, 0.45f, kerbTorsoE, 0.75f, kerbFreq, 0.0f, 70.0f,
                                   kerbWave, g_hashes.kerbLeft),
                lh_make_parametric(LH_BUS_ENVIRONMENT, LH_ZONE_ARM_LEFT, sustainedFlags,
                                   -1.40f, 0.35f, 0.25f, 0.25f, kerbArmE, 0.70f, kerbFreq, 0.0f, 70.0f,
                                   kerbWave, g_hashes.kerbLeft)
            };
            q.PushGroup(pkts, 2u);
        }
        if (rightKerb) {
            newMask |= LH_GT2_SUSTAINED_KERB_R;
            LH_EventPacket pkts[2] = {
                lh_make_parametric(LH_BUS_ENVIRONMENT, LH_ZONE_TORSO, sustainedFlags,
                                   +0.85f, -0.30f, 0.15f, 0.45f, kerbTorsoE, 0.75f, kerbFreq, 0.0f, 70.0f,
                                   kerbWave, g_hashes.kerbRight),
                lh_make_parametric(LH_BUS_ENVIRONMENT, LH_ZONE_ARM_RIGHT, sustainedFlags,
                                   +1.40f, 0.35f, 0.25f, 0.25f, kerbArmE, 0.70f, kerbFreq, 0.0f, 70.0f,
                                   kerbWave, g_hashes.kerbRight)
            };
            q.PushGroup(pkts, 2u);
        }
    }

    /* Off-track loose surfaces: Gravel, Grass, Sand */
    if (f.speedMps > 2.0f) {
        int gravelCount = 0, grassCount = 0, sandCount = 0;
        for (int w = 0; w < 4; ++w) {
            if (!f.wheels[w].grounded) continue;
            if (f.wheels[w].surfaceKind == LH_GT2_SURFACE_GRAVEL) gravelCount++;
            else if (f.wheels[w].surfaceKind == LH_GT2_SURFACE_GRASS) grassCount++;
            else if (f.wheels[w].surfaceKind == LH_GT2_SURFACE_SAND) sandCount++;
        }
        const float looseSpeedNorm = ClampF((f.speedMps - 2.0f) / 40.0f, 0.0f, 1.0f);
        auto emitLoose = [&](int count, uint32_t bit, uint32_t hash, float freqHz, float baseEnergy, float floorE, float ceilE) {
            if (count <= 0) return;
            newMask |= bit;
            const float wheelFactor = 0.60f + 0.10f * static_cast<float>(count);
            const float energy = ClampF((baseEnergy + 0.14f * looseSpeedNorm) * wheelFactor, floorE, ceilE);
            LH_EventPacket pkts[2] = {
                lh_make_parametric(LH_BUS_ENVIRONMENT, LH_ZONE_TORSO, sustainedFlags,
                                   0.0f, -0.45f, -0.85f, 0.90f, energy, 0.40f, freqHz, 0.0f, 80.0f,
                                   LH_WAVE_NOISE, hash),
                lh_make_parametric(LH_BUS_ENVIRONMENT, LH_ZONE_FEET, sustainedFlags,
                                   0.0f, -1.25f, 0.0f, 0.60f, energy * 0.85f, 0.40f, freqHz, 0.0f, 80.0f,
                                   LH_WAVE_NOISE, hash)
            };
            q.PushGroup(pkts, 2u);
        };
        emitLoose(gravelCount, LH_GT2_SUSTAINED_SURFACE_GRAVEL, g_hashes.surfaceGravel, 58.0f, 0.22f, 0.16f, 0.36f);
        emitLoose(grassCount,  LH_GT2_SUSTAINED_SURFACE_GRASS,  g_hashes.surfaceGrass,  36.0f, 0.20f, 0.14f, 0.28f);
        emitLoose(sandCount,   LH_GT2_SUSTAINED_SURFACE_SAND,   g_hashes.surfaceSand,   28.0f, 0.22f, 0.16f, 0.38f);
    }

    /* Jump landing detection */
    const bool allAirborne = (!f.wheels[0].grounded && !f.wheels[1].grounded &&
                              !f.wheels[2].grounded && !f.wheels[3].grounded);
    if (allAirborne) {
        g_state.wasAirborne = true;
        g_state.airborneSec += dtSec;
        if (f.verticalVelMps < 0.0f) {
            g_state.maxDownwardVelMps = std::max(g_state.maxDownwardVelMps, -f.verticalVelMps);
        }
    } else {
        if (g_state.wasAirborne && g_state.airborneSec >= 0.12f &&
            (g_state.simTimeMs - g_state.lastJumpLandingMs) >= 200.0) {
            g_state.lastJumpLandingMs = g_state.simTimeMs;
            const float downVel = std::max(g_state.maxDownwardVelMps, (f.verticalVelMps < 0.0f) ? -f.verticalVelMps : 0.0f);
            const float s = ClampF((downVel - 0.5f) / 8.0f, 0.15f, 1.0f);
            const float freqHz = 48.0f - 14.0f * s;
            const float decayMs = 120.0f + 60.0f * s;
            const float energy = 0.28f + 0.57f * s;
            const uint16_t landFlags = (uint16_t)(LH_FLAG_SUPPRESS_EMS | LH_FLAG_ACTIVE_BRAKING);
            LH_EventPacket pkts[2] = {
                lh_make_parametric(LH_BUS_CRITICAL_IMPACT, LH_ZONE_FEET, landFlags,
                                   0.0f, -1.25f, 0.0f, 0.70f, energy, 0.85f, freqHz, -8.0f, decayMs,
                                   LH_WAVE_SINE, g_hashes.jumpLanding),
                lh_make_parametric(LH_BUS_CRITICAL_IMPACT, LH_ZONE_TORSO, landFlags,
                                   0.0f, -0.55f, -0.90f, 0.75f, energy * 0.85f, 0.80f, freqHz, -8.0f, decayMs,
                                   LH_WAVE_SINE, g_hashes.jumpLanding)
            };
            q.PushGroup(pkts, 2u);
        }
        g_state.wasAirborne = false;
        g_state.airborneSec = 0.0f;
        g_state.maxDownwardVelMps = 0.0f;
    }

    /* Heavy braking / ABS lockup */
    const float frontSkid = std::max(
        f.wheels[0].grounded ? ClampF(f.wheels[0].skidLevel, 0.0f, 1.0f) : 0.0f,
        f.wheels[1].grounded ? ClampF(f.wheels[1].skidLevel, 0.0f, 1.0f) : 0.0f);
    if (f.brake >= 0.55f && f.speedMps > 4.0f && (-f.longAccelMps2 >= 5.5f || frontSkid >= 0.25f)) {
        newMask |= LH_GT2_SUSTAINED_BRAKE_LOCKUP;
        const float decelStrength = ClampF((-f.longAccelMps2 - 5.5f) / 10.0f, 0.0f, 1.0f);
        const float lockStrength = std::max(decelStrength, frontSkid);
        const float energy = ClampF(0.18f + 0.27f * lockStrength, 0.18f, 0.45f);
        const float freqHz = 48.0f + 24.0f * lockStrength;
        LH_EventPacket pkts[2] = {
            lh_make_parametric(LH_BUS_ENVIRONMENT, LH_ZONE_TORSO, sustainedFlags,
                               0.0f, 0.25f, +0.95f, 0.65f, energy, 0.60f, freqHz, 0.0f, 80.0f,
                               LH_WAVE_SQUARE, g_hashes.brakeLockup),
            lh_make_parametric(LH_BUS_ENVIRONMENT, LH_ZONE_FEET, sustainedFlags,
                               0.0f, -1.25f, 0.25f, 0.45f, energy * 0.80f, 0.60f, freqHz, 0.0f, 80.0f,
                               LH_WAVE_SQUARE, g_hashes.brakeLockup)
        };
        q.PushGroup(pkts, 2u);
    }

    /* Tyre skid / drift: independent left vs right flanks */
    if (f.speedMps > 2.5f) {
        auto sideSkid = [&](int w0, int w1) -> float {
            float m = 0.0f;
            if (f.wheels[w0].grounded && f.wheels[w0].surfaceKind != LH_GT2_SURFACE_KERB) {
                m = std::max(m, ClampF(f.wheels[w0].skidLevel, 0.0f, 1.0f));
            }
            if (f.wheels[w1].grounded && f.wheels[w1].surfaceKind != LH_GT2_SURFACE_KERB) {
                m = std::max(m, ClampF(f.wheels[w1].skidLevel, 0.0f, 1.0f));
            }
            return m;
        };
        const float leftSkid = sideSkid(0, 2);
        const float rightSkid = sideSkid(1, 3);
        auto emitSkid = [&](float skid, float signX, uint32_t bit, uint32_t hash) {
            if (skid < 0.12f) return;
            newMask |= bit;
            const float energy = ClampF(0.16f + 0.29f * skid, 0.16f, 0.45f);
            const float freqHz = 82.0f + 43.0f * skid;
            const uint8_t wave = (uint8_t)LH_WAVE_NOISE;
            LH_EventPacket pkts[2] = {
                lh_make_parametric(LH_BUS_ENVIRONMENT, LH_ZONE_TORSO, sustainedFlags,
                                   0.90f * signX, -0.20f, 0.0f, 0.50f, energy, 0.50f, freqHz, 0.0f, 80.0f,
                                   wave, hash),
                lh_make_parametric(LH_BUS_ENVIRONMENT, (signX < 0.0f) ? LH_ZONE_ARM_LEFT : LH_ZONE_ARM_RIGHT,
                                   sustainedFlags, 1.40f * signX, 0.35f, 0.25f, 0.25f, energy * 0.65f, 0.50f,
                                   freqHz, 0.0f, 80.0f, wave, hash)
            };
            q.PushGroup(pkts, 2u);
        };
        emitSkid(leftSkid, -1.0f, LH_GT2_SUSTAINED_TYRE_SKID_L, g_hashes.tyreSkidLeft);
        emitSkid(rightSkid, +1.0f, LH_GT2_SUSTAINED_TYRE_SKID_R, g_hashes.tyreSkidRight);
    }

    /* Hard acceleration seatback push */
    if (f.throttle >= 0.65f && f.longAccelMps2 >= 3.5f && f.speedMps >= 0.5f) {
        newMask |= LH_GT2_SUSTAINED_ACCEL_PULL;
        const float accelNorm = ClampF((f.longAccelMps2 - 3.5f) / 10.0f, 0.0f, 1.0f);
        const float energy = ClampF(0.12f + 0.16f * accelNorm, 0.12f, 0.28f);
        q.PushOne(lh_make_parametric(LH_BUS_ENVIRONMENT, LH_ZONE_TORSO, sustainedFlags,
                                     0.0f, 0.0f, -0.95f, 0.80f, energy, 0.20f, 26.0f, 0.0f, 85.0f,
                                     LH_WAVE_SINE, g_hashes.accelPull));
    }

    /* Lateral cornering G-force rib pressure (> 3.5 m/s^2 -> opposite seat bolster side) */
    if (std::isfinite(f.latAccelMps2) && std::fabs(f.latAccelMps2) > 3.5f && f.speedMps > 2.5f) {
        newMask |= LH_GT2_SUSTAINED_CORNERING_G;
        const float gNorm = ClampF((std::fabs(f.latAccelMps2) - 3.5f) / 8.5f, 0.0f, 1.0f);
        const float energy = ClampF(0.12f + 0.22f * gNorm, 0.12f, 0.34f);
        const float sideX = ClampF(-f.latAccelMps2 / 12.0f, -0.80f, 0.80f);
        const float freqHz = 42.0f + 24.0f * gNorm;
        q.PushOne(lh_make_parametric(LH_BUS_ENVIRONMENT, LH_ZONE_TORSO, sustainedFlags,
                                     sideX, 0.05f, 0.25f, 0.55f, energy, 0.15f, freqHz, 0.0f, 85.0f,
                                     LH_WAVE_TRIANGLE, g_hashes.corneringG));
    }
}

void SynthesizeRaceSignals(const LH_GT2_TelemetryFrame &f, PacketQueue &q) {
    if (f.countdownStep >= 1 && f.countdownStep <= 3) {
        if (f.countdownStep != g_state.lastCountdownStep) {
            q.PushOne(lh_make_parametric(LH_BUS_UI_FEEDBACK, LH_ZONE_TORSO,
                                         (uint16_t)(LH_FLAG_SUPPRESS_EMS | LH_FLAG_ACTIVE_BRAKING),
                                         0.0f, 0.45f, +0.95f, 0.55f, 0.35f, 0.70f, 110.0f, 0.0f, 80.0f,
                                         LH_WAVE_SINE, g_hashes.raceCountdownBeep));
        }
        g_state.lastCountdownStep = f.countdownStep;
    } else if (f.countdownStep == 0) {
        if (g_state.lastCountdownStep != 0) {
            q.PushOne(lh_make_parametric(LH_BUS_UI_FEEDBACK, LH_ZONE_TORSO, LH_FLAG_SUPPRESS_EMS,
                                         0.0f, 0.45f, +0.95f, 0.55f, 0.55f, 0.85f, 165.0f, +20.0f, 115.0f,
                                         LH_WAVE_SINE, g_hashes.raceStartGo));
        }
        g_state.lastCountdownStep = 0;
    } else {
        g_state.lastCountdownStep = -1;
    }

    if (f.raceFinished && !g_state.lastRaceFinished) {
        g_state.lastRaceFinished = true;
        q.PushOne(lh_make_parametric(LH_BUS_UI_FEEDBACK, LH_ZONE_TORSO, LH_FLAG_SUPPRESS_EMS,
                                     0.0f, 0.45f, +0.95f, 0.55f, 0.60f, 0.75f, 95.0f, +35.0f, 120.0f,
                                     LH_WAVE_SINE, g_hashes.raceFinish));
    } else if (!f.raceFinished) {
        if (g_state.lastLap >= 1 && f.lap > g_state.lastLap) {
            const bool isFinal = (f.totalLaps >= 2 && f.totalLaps < 99 && f.lap == f.totalLaps);
            q.PushOne(lh_make_parametric(LH_BUS_UI_FEEDBACK, LH_ZONE_TORSO, LH_FLAG_SUPPRESS_EMS,
                                         0.0f, 0.45f, +0.95f, 0.55f, isFinal ? 0.52f : 0.40f, 0.75f,
                                         isFinal ? 145.0f : 120.0f, isFinal ? 18.0f : 10.0f,
                                         isFinal ? 105.0f : 80.0f,
                                         LH_WAVE_SINE, isFinal ? g_hashes.finalLap : g_hashes.lapComplete));
        }
        if (f.lap >= 1) {
            g_state.lastLap = f.lap;
        }
        g_state.lastRaceFinished = false;
    }
}

} // namespace

extern "C" {

LH_UDP_API void LH_GT2_DefaultConfig(LH_GT2_Config *out_cfg) {
    if (!out_cfg) return;
    std::memset(out_cfg, 0, sizeof(*out_cfg));
    out_cfg->enabled = true;
    out_cfg->intensity = kDefaultIntensity;
    out_cfg->engineIntensity = kDefaultEngineIntensity;
    out_cfg->emsEnabled = true;
    std::snprintf(out_cfg->udpHost, sizeof(out_cfg->udpHost), "%s", LH_UDP_DEFAULT_HOST);
    out_cfg->udpPort = LH_UDP_DEFAULT_PORT;
}

LH_UDP_API bool LH_GT2_LoadConfigFromFile(const char *path, LH_GT2_Config *io_cfg) {
    if (!path || !path[0] || !io_cfg) return false;
    std::FILE *fp = std::fopen(path, "r");
    if (!fp) return false;

    char line[256];
    while (std::fgets(line, sizeof(line), fp)) {
        TrimInPlace(line);
        if (line[0] == '\0' || line[0] == '#') continue;
        char *eq = std::strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = line;
        char *val = eq + 1;
        TrimInPlace(key);
        TrimInPlace(val);
        ApplyConfigKeyValue(key, val, io_cfg);
    }
    std::fclose(fp);
    NormalizeConfig(io_cfg);
    return true;
}

LH_UDP_API void LH_GT2_LoadConfigFromEnv(LH_GT2_Config *io_cfg) {
    if (!io_cfg) return;
    if (const char *v = std::getenv("LH_ENABLED"))          io_cfg->enabled = ParseBoolValue(v, io_cfg->enabled);
    if (const char *v = std::getenv("LH_INTENSITY"))        ParseFloatValue(v, 0.0f, 2.0f, &io_cfg->intensity);
    if (const char *v = std::getenv("LH_ENGINE_INTENSITY")) ParseFloatValue(v, 0.0f, 2.0f, &io_cfg->engineIntensity);
    if (const char *v = std::getenv("LH_EMS_ENABLED"))      io_cfg->emsEnabled = ParseBoolValue(v, io_cfg->emsEnabled);
    if (const char *v = std::getenv("LH_UDP_HOST")) {
        if (v[0] != '\0') std::snprintf(io_cfg->udpHost, sizeof(io_cfg->udpHost), "%s", v);
    }
    if (const char *v = std::getenv("LH_UDP_PORT"))         ParsePortValue(v, &io_cfg->udpPort);
    NormalizeConfig(io_cfg);
}

LH_UDP_API bool LH_GT2_Init(const LH_GT2_Config *cfg) {
    EnsureHashesInitialized();
    LH_GT2_DefaultConfig(&g_cfg);
    if (cfg) {
        g_cfg = *cfg;
        NormalizeConfig(&g_cfg);
    }
    ResetTickTrackingOnly();
    g_activeSustainedMask.store(0u, std::memory_order_release);
    g_paused.store(false, std::memory_order_release);

    const bool ok = lh_udp_init(g_cfg.udpHost, g_cfg.udpPort);
    lh_udp_set_intensity(g_cfg.intensity);
    lh_udp_set_enabled(g_cfg.enabled);
    g_initialized = true;

    if (g_cfg.enabled) {
        (void)LH_GT2_AnnounceActiveGame();
    }
    return ok;
}

LH_UDP_API void LH_GT2_ApplyConfig(const LH_GT2_Config *cfg) {
    if (!cfg) return;
    LH_GT2_Config next = *cfg;
    NormalizeConfig(&next);

    if (!next.enabled || next.intensity <= 0.001f) {
        LH_GT2_StopAllSustained();
    }

    const bool endpointChanged =
        (std::strcmp(next.udpHost, g_cfg.udpHost) != 0) || (next.udpPort != g_cfg.udpPort);
    const bool reEnabled = (!g_cfg.enabled && next.enabled);
    g_cfg = next;

    if (!g_initialized) {
        (void)LH_GT2_Init(&g_cfg);
        return;
    }

    if (endpointChanged) {
        (void)lh_udp_configure(g_cfg.udpHost, g_cfg.udpPort);
    }
    lh_udp_set_intensity(g_cfg.intensity);
    lh_udp_set_enabled(g_cfg.enabled);
    if ((endpointChanged || reEnabled) && g_cfg.enabled) {
        (void)LH_GT2_AnnounceActiveGame();
    }
}

LH_UDP_API void LH_GT2_GetConfig(LH_GT2_Config *out_cfg) {
    if (!out_cfg) return;
    if (!g_initialized) {
        LH_GT2_DefaultConfig(out_cfg);
        return;
    }
    *out_cfg = g_cfg;
}

LH_UDP_API void LH_GT2_Shutdown(void) {
    LH_GT2_StopAllSustained();
    ResetTickTrackingOnly();
    g_initialized = false;
    lh_udp_shutdown();
}

LH_UDP_API void LH_GT2_ResetRaceState(void) {
    LH_GT2_StopAllSustained();
    ResetTickTrackingOnly();
}

LH_UDP_API void LH_GT2_SetPaused(bool paused) {
    const bool prev = g_paused.exchange(paused, std::memory_order_acq_rel);
    if (paused) {
        LH_GT2_StopAllSustained();
    } else if (prev && g_initialized && g_cfg.enabled) {
        (void)LH_GT2_AnnounceActiveGame();
    }
}

LH_UDP_API void LH_GT2_StopAllSustained(void) {
    const uint32_t prevMask = g_activeSustainedMask.exchange(0u, std::memory_order_acq_rel);
    if (prevMask == 0u) return;

    PacketQueue q;
    EmitStopMask(prevMask, q);
    q.FlushChunk();
}

LH_UDP_API uint32_t LH_GT2_GetActiveSustainedMask(void) {
    return g_activeSustainedMask.load(std::memory_order_acquire);
}

LH_UDP_API bool LH_GT2_AnnounceActiveGame(void) {
    EnsureHashesInitialized();
    const LH_EventPacket pkt = lh_make_set_active_game(LH_GT2_GAME_ID);
    if (g_captureCb) {
        g_captureCb(&pkt, 1u, g_captureUser);
    }
    if (!g_captureCb || g_captureAlsoSendUdp) {
        return lh_udp_send_batch(&pkt, 1u);
    }
    return true;
}

LH_UDP_API void LH_GT2_SetCaptureCallback(LH_GT2_CaptureCallback cb, void *user, bool also_send_udp) {
    g_captureCb = cb;
    g_captureUser = user;
    g_captureAlsoSendUdp = also_send_udp;
}

LH_UDP_API void LH_GT2_Tick(const LH_GT2_TelemetryFrame *frame) {
    if (!frame) return;
    EnsureHashesInitialized();
    if (!g_initialized) {
        LH_GT2_Config autoCfg;
        LH_GT2_DefaultConfig(&autoCfg);
        LH_GT2_LoadConfigFromEnv(&autoCfg);
        (void)LH_GT2_Init(&autoCfg);
    }

    if (!g_cfg.enabled || g_cfg.intensity <= 0.001f ||
        g_paused.load(std::memory_order_acquire) || !frame->isDrivingActive) {
        g_state.wasDrivingActive = false;
        LH_GT2_StopAllSustained();
        return;
    }

    const float dtSec = (std::isfinite(frame->dtSec) && frame->dtSec > 0.0f)
                            ? std::min(frame->dtSec, 0.25f)
                            : (1.0f / 30.0f);
    g_state.simTimeMs += static_cast<double>(dtSec) * 1000.0;

    PacketQueue q;
    if (!g_state.wasDrivingActive) {
        g_state.wasDrivingActive = true;
        g_state.lastForwardGear = (frame->gear >= 1) ? frame->gear : 0;
        g_state.lastLap = (frame->lap >= 1) ? frame->lap : 0;
        g_state.lastRaceFinished = frame->raceFinished;
    }

    uint32_t newMask = 0u;
    SynthesizeRaceSignals(*frame, q);

    /* Keep post-finish AI cool-down laps free of continuous/driving haptics */
    if (!frame->raceFinished) {
        SynthesizeEngineAndGear(*frame, q, newMask);
        SynthesizeCollisions(*frame, q, newMask);
        SynthesizeSurfacesAndDynamics(*frame, dtSec, q, newMask);
    }

    const uint32_t prevMask = g_activeSustainedMask.exchange(newMask, std::memory_order_acq_rel);
    const uint32_t stoppedMask = prevMask & ~newMask;
    EmitStopMask(stoppedMask, q);

    q.FlushChunk();
}

} // extern "C"

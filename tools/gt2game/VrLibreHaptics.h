/**
 * LibreHaptics Sim-Racing Telemetry Synthesizer for Gran Turismo 2 VR
 * File: VrLibreHaptics.h
 * License: MIT
 */

#ifndef VR_LIBRE_HAPTICS_H
#define VR_LIBRE_HAPTICS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lh_udp_client.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LH_GT2_GAME_ID "standalone-GT2VR"

typedef enum {
    LH_GT2_SURFACE_TARMAC = 0,
    LH_GT2_SURFACE_KERB   = 1,
    LH_GT2_SURFACE_GRAVEL = 2,
    LH_GT2_SURFACE_GRASS  = 3,
    LH_GT2_SURFACE_SAND   = 4,
    LH_GT2_SURFACE_OTHER  = 5
} LH_GT2_SurfaceKind;

typedef enum {
    LH_GT2_DRIVETRAIN_FF    = 0,
    LH_GT2_DRIVETRAIN_FR    = 1,
    LH_GT2_DRIVETRAIN_MR_RR = 2,
    LH_GT2_DRIVETRAIN_AWD   = 3
} LH_GT2_DrivetrainClass;

typedef enum {
    LH_GT2_SUSTAINED_ENGINE_RUMBLE   = 1u << 0,
    LH_GT2_SUSTAINED_WALL_SCRAPE_L   = 1u << 1,
    LH_GT2_SUSTAINED_WALL_SCRAPE_R   = 1u << 2,
    LH_GT2_SUSTAINED_KERB_L          = 1u << 3,
    LH_GT2_SUSTAINED_KERB_R          = 1u << 4,
    LH_GT2_SUSTAINED_SURFACE_GRAVEL  = 1u << 5,
    LH_GT2_SUSTAINED_SURFACE_GRASS   = 1u << 6,
    LH_GT2_SUSTAINED_SURFACE_SAND    = 1u << 7,
    LH_GT2_SUSTAINED_BRAKE_LOCKUP    = 1u << 8,
    LH_GT2_SUSTAINED_TYRE_SKID_L     = 1u << 9,
    LH_GT2_SUSTAINED_TYRE_SKID_R     = 1u << 10,
    LH_GT2_SUSTAINED_ACCEL_PULL      = 1u << 11,
    LH_GT2_SUSTAINED_CORNERING_G     = 1u << 12
} LH_GT2_SustainedBit;

typedef struct {
    bool    grounded;
    uint8_t surfaceKind; /* LH_GT2_SurfaceKind */
    float   skidLevel;   /* [0.0 .. 1.0] */
} LH_GT2_WheelTelemetry;

typedef struct {
    bool    isDrivingActive;      /* True only during active player-controlled driving */
    float   dtSec;                /* Physics step duration (typically 1/30 s) */

    float   rpm;
    float   redlineRpm;
    float   idleRpm;
    float   engineLoad;           /* [0.0 .. 1.0] */
    bool    revLimiterActive;

    int     gear;                 /* -1 = R, 0 = N, 1..6+ = forward */
    float   throttle;             /* [0.0 .. 1.0] */
    float   brake;                /* [0.0 .. 1.0] */
    float   speedMps;

    float   longAccelMps2;
    float   latAccelMps2;
    float   verticalVelMps;       /* Positive = upward, negative = downward */
    uint8_t drivetrainClass;      /* LH_GT2_DrivetrainClass */
    bool    turboBlowOffTriggered;

    LH_GT2_WheelTelemetry wheels[4]; /* FL, FR, RL, RR */

    bool    hasCarContact;
    int8_t  carContactSide;       /* 0=front, 1=rear, 2=left, 3=right */
    float   carContactStrength;   /* [0.0 .. 1.0] */

    bool    hasWallContact;
    float   wallLocalX;           /* Car frame: +X right */
    float   wallLocalZ;           /* Car frame: +Z forward */
    float   wallImpactStrength;   /* [0.0 .. 1.0] */
    bool    isWallScrape;

    int8_t  countdownStep;        /* -1=none, 3/2/1=countdown light, 0=GO */
    int     lap;
    int     totalLaps;
    bool    raceFinished;
} LH_GT2_TelemetryFrame;

typedef struct {
    bool     enabled;
    float    intensity;       /* [0.0 .. 2.0], default 1.0 */
    float    engineIntensity; /* [0.0 .. 2.0], default 0.65 */
    bool     emsEnabled;
    char     udpHost[64];
    uint16_t udpPort;
} LH_GT2_Config;

typedef void (*LH_GT2_CaptureCallback)(const LH_EventPacket *packets, size_t count, void *user);

LH_UDP_API void     LH_GT2_DefaultConfig(LH_GT2_Config *out_cfg);
LH_UDP_API bool     LH_GT2_LoadConfigFromFile(const char *path, LH_GT2_Config *io_cfg);
LH_UDP_API void     LH_GT2_LoadConfigFromEnv(LH_GT2_Config *io_cfg);

LH_UDP_API bool     LH_GT2_Init(const LH_GT2_Config *cfg);
LH_UDP_API void     LH_GT2_ApplyConfig(const LH_GT2_Config *cfg);
LH_UDP_API void     LH_GT2_GetConfig(LH_GT2_Config *out_cfg);
LH_UDP_API void     LH_GT2_Shutdown(void);

LH_UDP_API void     LH_GT2_ResetRaceState(void);
LH_UDP_API void     LH_GT2_SetPaused(bool paused);
LH_UDP_API void     LH_GT2_StopAllSustained(void);
LH_UDP_API uint32_t LH_GT2_GetActiveSustainedMask(void);
LH_UDP_API bool     LH_GT2_AnnounceActiveGame(void);

LH_UDP_API void     LH_GT2_Tick(const LH_GT2_TelemetryFrame *frame);
LH_UDP_API void     LH_GT2_SetCaptureCallback(LH_GT2_CaptureCallback cb, void *user, bool also_send_udp);

#ifdef __cplusplus
}
#endif

#endif /* VR_LIBRE_HAPTICS_H */

# GT2VR + LibreHaptics (Gran Turismo 2 VR for Meta Quest)

Native **LibreHaptics (ABI v1.1 + Wave 6 + LHFX v1.1)** integration for [gt-2-pc](https://github.com/dubrovskiy-yevhen-stakelogic/gt-2-pc) (`v1.1.1`, MIT License) on Meta Quest 3 and Quest 3S (`io.github.gt2pc.quest`, `arm64-v8a`).

This mod streams 64-byte `LH_EventPacket` frames over non-blocking local UDP (`127.0.0.1:19800`) to **LibreHaptics Player Lite** (`org.librehaptics.player.quest`) and binds `:loom_service` (`BIND_AUTO_CREATE | BIND_IMPORTANT`) for Android OOM protection.

---

## Important Requirements and Save Backup Warning

> **Legally Owned Game Data Required:** This APK contains no Sony or Polyphony Digital game data, BIOS, or disc images. You must provide your own legal Gran Turismo 2 PlayStation 1 disc image.

> **BACK UP YOUR SAVES BEFORE SWITCHING FROM UPSTREAM GT2 VR:**
> Replacing the upstream GT2 VR APK with the LibreHaptics-signed APK requires uninstalling the existing app first because Android rejects updates across different signing keys. Uninstalling `io.github.gt2pc.quest` **deletes Android app-private storage**:
> - Career saves and settings: `/data/data/io.github.gt2pc.quest/files/saves`
> - Imported disc data: `/sdcard/Android/data/io.github.gt2pc.quest/files`
>
> Back up your saves with `TRANSFER_QUEST_SAVES_TO_PC.bat` (and back up any imported files under `/sdcard/Android/data/io.github.gt2pc.quest/files`) **before** uninstalling upstream GT2 VR.

---

## Supported Sim-Racing Haptics

- **Engine and Drivetrain:** Continuous RPM seatback rumble (`EngineRumble`) with drivetrain balance, rev-limiter cuts (`EngineRedline`), upshift kicks (`GearUpshift`, with EMS on high-throttle high-RPM shifts), downshift blips (`GearDownshift`), and turbo blow-off flutter (`TurboBlowOff`).
- **Collisions:** 4-sided car-to-car contacts (`CarImpact_Front`, `CarImpact_Rear`, `CarImpact_Left`, `CarImpact_Right`), directional car-frame wall impacts (`WallImpact`), heavy-crash steering kicks (`SteeringJolt`), and continuous wall scrapes (`WallScrape_Left`, `WallScrape_Right`).
- **Track Surfaces and Chassis:** Independent left and right kerbs (`Kerb_Left`, `Kerb_Right`), off-track gravel/grass/sand surfaces (`SurfaceGravel`, `SurfaceGrass`, `SurfaceSand`), jump landings (`JumpLanding`), heavy braking/ABS lockup (`BrakeLockup`), tyre skid/drift (`TyreSkid_Left`, `TyreSkid_Right`), and acceleration G-force (`AccelPull`).
- **Race Signals and Clean Stop:** Countdown lights (`RaceCountdownBeep`, `RaceStartGo`), lap completion (`LapComplete`, `FinalLap`), finish (`RaceFinish`), and automatic `StopByHash` silence in menus, pause screens, replays, attract demos, and app backgrounding.

---

## Configuration

LibreHaptics reads settings from `settings.txt` (per disc profile), `vr-settings.txt`, optional `lh_config.txt` in `/data/data/io.github.gt2pc.quest/files/saves`, and environment variables (in that precedence order):

| Setting Key | Env Override | Default | Description |
|---|---|---|---|
| `lh_enabled` | `LH_ENABLED` | `1` | Enable or disable LibreHaptics UDP telemetry (`1`/`0`, `true`/`false`) |
| `lh_intensity` | `LH_INTENSITY` | `1.0` | Master intensity multiplier (`0.0 .. 2.0`) |
| `lh_engine_intensity` | `LH_ENGINE_INTENSITY` | `0.65` | Independent multiplier for continuous `EngineRumble` (`0.0 .. 2.0`) |
| `lh_ems_enabled` | `LH_EMS_ENABLED` | `1` | Allow EMS on heavy collisions, steering jolts, and hard upshifts (`1`/`0`) |
| `lh_udp_host` | `LH_UDP_HOST` | `127.0.0.1` | Target UDP host for `UdpEventReceiver` |
| `lh_udp_port` | `LH_UDP_PORT` | `19800` | Target UDP port for `UdpEventReceiver` |

---

## Custom `.lhfx` Overrides (`effect_hash` Reference)

Every parametric packet carries a 32-bit FNV-1a lowercase ASCII `effect_hash` at byte offset `0x3C`. You can override or mute any effect in LibreHaptics Creator using these exact IDs:

| Category | Effect ID (`metadata.id`) | FNV-1a Hash (`effect_hash`) | Mode |
|---|---|---|---|
| Engine RPM | `EngineRumble` | `0x4AF15A5A` | Sustained |
| Rev Limiter | `EngineRedline` | `0xD26BA0C8` | One-shot |
| Upshift | `GearUpshift` | `0x619CE921` | One-shot |
| Downshift | `GearDownshift` | `0xF1E36286` | One-shot |
| Turbo Blow-Off | `TurboBlowOff` | `0x194DBB18` | One-shot |
| Car Hit (Front) | `CarImpact_Front` | `0x7A999AB3` | One-shot |
| Car Hit (Rear) | `CarImpact_Rear` | `0x2B3B142A` | One-shot |
| Car Hit (Left) | `CarImpact_Left` | `0x6B598D55` | One-shot |
| Car Hit (Right) | `CarImpact_Right` | `0x336DA7EE` | One-shot |
| Wall Impact | `WallImpact` | `0x691F14E7` | One-shot |
| Steering Wheel Jolt | `SteeringJolt` | `0x3D22C225` | One-shot |
| Wall Scrape (Left) | `WallScrape_Left` | `0x6504979B` | Sustained |
| Wall Scrape (Right) | `WallScrape_Right` | `0x726824E4` | Sustained |
| Kerb (Left) | `Kerb_Left` | `0xC5D13953` | Sustained |
| Kerb (Right) | `Kerb_Right` | `0x8B302BDC` | Sustained |
| Gravel Surface | `SurfaceGravel` | `0xACA1B343` | Sustained |
| Grass Surface | `SurfaceGrass` | `0x8F5290C6` | Sustained |
| Sand Surface | `SurfaceSand` | `0x115AC8FE` | Sustained |
| Jump Landing | `JumpLanding` | `0x76C332F4` | One-shot |
| Heavy Braking / ABS | `BrakeLockup` | `0x7CA77922` | Sustained |
| Tyre Skid (Left) | `TyreSkid_Left` | `0xBE3AE7FC` | Sustained |
| Tyre Skid (Right) | `TyreSkid_Right` | `0xDC81F8C9` | Sustained |
| Acceleration Pull | `AccelPull` | `0x1ED720FC` | Sustained |
| Countdown Light | `RaceCountdownBeep` | `0x443BFA4F` | One-shot |
| Race Start Green | `RaceStartGo` | `0xDF242322` | One-shot |
| Lap Complete | `LapComplete` | `0xA21E9921` | One-shot |
| Final Lap | `FinalLap` | `0x6F05F1B0` | One-shot |
| Race Finish | `RaceFinish` | `0x35CA8467` | One-shot |

---

## Building and Installing Locally

Prerequisites: JDK 21, Android SDK Platform 35, Build-Tools 35.0.0, NDK `27.2.12479018`, CMake `3.22.1`, `g++`, and `glslc`.

```bash
# Run unit + UDP loopback tests and build signed Release APK:
./build_gt2vr_lh.sh Release

# Build Debug APK:
./build_gt2vr_lh.sh Debug

# Install onto connected Meta Quest via ADB:
./install_to_quest.sh
```

To sign a release build with your own keystore, either create a gitignored `keystore.properties` (`storeFile`, `storePassword`, `keyAlias`, `keyPassword`) or pass Gradle properties:

```bash
./build_gt2vr_lh.sh Release \
  -Pkey.store=/path/to/release.keystore \
  -Pkey.store.password=... \
  -Pkey.alias=... \
  -Pkey.alias.password=...
```

If no release keystore is configured, the script signs with the local debug keystore so the APK remains installable for testing.

---

## Credits

- Upstream Gran Turismo 2 PC & VR port (MIT License): [dubrovskiy-yevhen-stakelogic/gt-2-pc](https://github.com/dubrovskiy-yevhen-stakelogic/gt-2-pc) (`v1.1.1`)
- LibreHaptics ABI v1.1 + Wave 6 + LHFX v1.1 integration (MIT License): [LibreHaptics](https://github.com/LibreHaptics)

# Hill Climb Racing

A [Talos](https://github.com/eldandelion/talos) port wrapper (see
[talos-ports](../../README.md)) that runs **Hill Climb Racing 1.37.2**
(`com.fingersoft.hillclimb`, Cocos2d-x) on 32-bit ARM Linux handhelds
(Anbernic RG351P / ArkOS + PortMaster class devices).

The game itself is not included; you need your own `HCR.apk`.

## What the wrapper adds

Stock Talos can boot the APK, but the game calls a handful of `MainActivity` Java helpers
that do not exist on Talos' JNI runtime. The wrapper links `talos::core` and supplies:

- **Game profile** (`src/hcr_profile.*`): app identity (package, activity, version 197 / `1.37.2`),
  Cocos2d-x runtime mode, library order (`libgame.so`, `libjs.so`, `libadcolony.so`),
  480x320 @ 160 dpi display defaults, and the JNI hook registration callback.
- **Java hooks** (`src/hcr_hooks.cpp`), registered through `on_register_jni`:

  | Method (static, `com/fingersoft/game/MainActivity`) | Behavior |
  |---|---|
  | `getSettingInt(String, int)` | returns the fallback `int` argument |
  | `getSettingString(String, String)` | returns the fallback `String` argument |
  | `getFirebaseSettingInt(String, int)` | returns the fallback `int` argument |
  | `getFirebaseSettingString(String, String)` | returns the fallback `String` argument |
  | `getMarketVariation()` | `0` |
  | `isTv()` | `false` |
  | `isScientificRevenueEnabled()` | `false` |
  | `getDeviceLanguage()` | `"en"` |
  | `unlockAchievement(String)` | no-op |

- **Sidecar recipe** (`config/game.ini`): `[app]` identity, `[paths] apk = "HCR.apk"`,
  `[input]` gamepad-to-touch pedal bindings, and the `[input.cursor]` virtual cursor
  (needed to tap through menus).
- **Deploy kit** (`deploy/Hill Climb Racing.sh`, `scripts/install-console.sh`) for
  PortMaster-style installation on the handheld.

## Layout

```
CMakeLists.txt                 wrapper CMake project (TalosWrapper helpers, hcr-loader)
src/main.cpp                   talos_run_cli(argc, argv, &hcr_profile)
src/hcr_profile.{hpp,cpp}      talos_game_profile_t defaults
src/hcr_hooks.{hpp,cpp}        MainActivity JNI hooks
config/game.ini                sidecar recipe (identity + controls)
deploy/Hill Climb Racing.sh    console launcher (installed to /roms/ports/)
scripts/install-console.sh     SSH/SCP deploy + launcher install
tests/test_hcr_wrapper.cpp     unit tests (profile fields + JNI hook behavior)
```

Building uses the repository-level `scripts/build-armhf.sh` (shared across ports).

## Build (Docker armhf)

From the `talos-ports` repository root, with a Talos core checkout available (default sibling
`../android-to-arm-linux`, override with `TALOS_DIR=`) and the `talos-armhf-buster` armhf
Docker image:

```sh
scripts/build-armhf.sh --test hill-climb-racing
```

The script runs CMake inside the armhf container with Talos mounted read-only at `/talos` and
this repository at `/work`, producing:

- `build-armhf/bin/hcr-loader` — the wrapper loader binary
- `build-armhf/bin/hcr-wrapper-tests` — wrapper unit tests (run by `--test`)

## Run

The recipe expects `HCR.apk` next to `game.ini` (paths in `[paths]` resolve from the INI).
From the repository root, point `--apk` at your copy of the APK:

```sh
LOADER=build-armhf/bin/hcr-loader
INI=ports/hill-climb-racing/config/game.ini

# Headless smoke test (offscreen renderer, dummy audio, 10 frames)
TALOS_OFFSCREEN=1 ./$LOADER --offscreen --audio dummy --frames 10 \
    --apk /path/to/HCR.apk --config $INI --data-dir /tmp/hcr-smoke

# Headless M2 JNI boot on the real GLES backend (preferred smoke check)
./$LOADER --m2-gl --offscreen --frames 10 --apk /path/to/HCR.apk --config $INI --data-dir /tmp/hcr-smoke

# Full desktop-class windowed run (SDL2)
./$LOADER --config $INI --apk /path/to/HCR.apk
```

Note: the legacy `--m2` (stub GL) mode can intermittently crash after ~2 frames with the
wrapper hooks installed, inside `libgame.so`'s uniform hash map (with hooks disabled the same
wrapper passes 60+ frames). The crash is heap-layout sensitive and specific to the stub-GL path;
`--m2-gl`, M5/real GL (offscreen above, and on-device) are not affected and are the supported
headless run modes. Prefer `--m2-gl --offscreen` over `--m2` for boot checks.

## Controls

| Gamepad | Action |
|---|---|
| A / L1 / L2 | Left pedal (brake / reverse) — touch at `(0.16, 0.82)` |
| B / R1 / R2 | Right pedal (gas) — touch at `(0.84, 0.82)` |
| Start | Android BACK (pause / leave) |
| Select | Toggle virtual cursor (left stick moves, A clicks, B = BACK) |

Bindings live in `config/game.ini` under `[input]` and `[input.cursor]`; edit and re-deploy
the INI to tune them without rebuilding. With `log_coords = true` the cursor prints
`[M5-CURSOR] x=... y=...` (normalized framebuffer coordinates) to the log.

Deploy from the repository root (or from an extracted release tarball, which contains the
same installer and a prebuilt loader):

```sh
HCR_APK=/path/to/HCR.apk scripts/install-console.sh --port hill-climb-racing --host console

# through a jump host, or preview without transferring
scripts/install-console.sh --port hill-climb-racing --host console \
    --proxy "ssh -o BatchMode=yes router nc 192.0.2.10 22"
scripts/install-console.sh --port hill-climb-racing --dry-run

# or into a mounted SD card instead of SSH
HCR_APK=/path/to/HCR.apk scripts/install-console.sh --port hill-climb-racing \
    --dest /Volumes/SD/roms/ports
```

`--proxy` is optional (only needed when the host cannot reach the console directly on the
LAN). The installer copies `hcr-loader`, `game.ini`, the launcher and `HCR.apk` (from
`HCR_APK=`, the port directory, or `$TALOS_DIR/Testing/hcr/HCR.apk`) into:

```
/roms/ports/Hill Climb Racing.sh        launcher (chmod +x)
/roms/ports/hill-climb-racing/
    hcr-loader
    HCR.apk
    game.ini
    savedata/                           created on first launch
    log.txt                             written on every launch
```

The launcher follows the PortMaster conventions used by the other Talos ports on the
device: `PORT_32BIT=Y`, sources PortMaster `control.txt` / `device_info.txt` / `get_controls`,
sets `SDL_VIDEODRIVER=kmsdrm`, `SDL_AUDIODRIVER=alsa`, and
`LD_LIBRARY_PATH=/usr/local/lib/arm-linux-gnueabihf:/usr/lib/arm-linux-gnueabihf:...`,
then runs `hcr-loader --m5 --fullscreen --frames 0 --apk HCR.apk --config game.ini
--data-dir savedata`. Extra arguments are forwarded to the loader.

## Known limits

Inherited from Talos core (not blocking this game): no IME/text input, accelerometer
bridge not wired into the Cocos2d-x input path, and only the plain
`Cocos2dxBitmap.createTextBitmap` variant is rendered (no ShadowStroke).

Game-specific: ads, IAP, Play Games, cloud sync and Firebase integrations are stubbed out
(see hooks above). Menu navigation relies on the virtual cursor. The `--m2` stub-GL dev
mode can crash after ~2 frames when hooks are installed (see Run note); M5 is unaffected.

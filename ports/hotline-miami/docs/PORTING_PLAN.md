# Hotline Miami Android-to-ARM-Linux Porting Plan (Talos)

> Historical record of the original port. This wrapper now lives in
> [talos-ports](../../../README.md) as `ports/hotline-miami`; workspace paths and standalone-repo
> references below describe the pre-migration layout. Current build instructions are in the
> port [README](../README.md).

## 1. Static Analysis Summary (`Hotline+Miami+ver.1.61_SDK23_with.cache (1).apk`)

| Property | Finding |
|---|---|
| **Package / Version** | `com.devolver.hlm1`, `versionCode=9`, `versionName="1.61"`, `minSdk=13`, `targetSdk=23` |
| **Engine & Entry** | Abstraction Games SilverWare (`libTestSuite.so`) via **`android.app.NativeActivity`** (`ANativeActivity_onCreate` at `0x4f2715`, `android_main` at `0x48c419`), bundled `android_native_app_glue` (NDK r9/r10 API 11+ layout) |
| **Native `.so` Load Order** | 1. `libfmodex.so` (871 KB) -> 2. `libAmazonGamesJni.so` (304 KB) -> 3. `libTestSuite.so` (6.7 MB) |
| **Graphics** | **EGL 1.4** (12 `UND` syms) + **OpenGL ES 2.0** (71 `UND` syms, direct `DT_NEEDED` on `libGLESv2.so`) |
| **Audio** | `libfmodex.so` dynamically `dlopen`s `libOpenSLES.so` (`slCreateEngine`, `SL_IID_ENGINE`, `SL_IID_ANDROIDSIMPLEBUFFERQUEUE`, `SL_IID_ANDROIDCONFIGURATION`, `SL_IID_PLAY`, `SL_IID_RECORD`). `org.fmod.FMODAudioDevice` is absent from `classes.dex` and unused. |
| **Game Data (`assets/o`)** | 180 MB ZIP archive holding `main.1.com.devolver.hlm1.obb` (202,299,524 bytes, Abstraction WAD with 1,044 entries). Also reads `loading.png`, `circle.png`, `circleshader.fsh` via `AAssetManager_open`. |
| **Storage & Paths** | `AgAndroidStorageStream` checks `/sdcard/please_dont_use_obb123456.txt`; if absent and model is `Nexus`, `ShieldPortable`, or `Shield` (`"ield"`), rewrites `.wad` opens to `/sdcard/Android/obb/com.devolver.hlm1/main.1.com.devolver.hlm1.obb`. Saves go to `/sdcard/HotlineMiami1/`. |
| **Java / JNI Surface** | `com.devolver.hlm1.TVActivity` static methods: `checkIfReady()`, `getModel()`, `getGameControllersNumber()`, `getLang()`, `getOuyaData(String)`, `storeOuyaData(String,String)`, `hideToasts()`, `terminateApp()`; plus `NativeActivity.getClassLoader()` / `ClassLoader.loadClass()`. |
| **SDK Gating** | Returning `"ShieldPortable"` from `TVActivity.getModel()` skips Amazon GameCircle (`libAmazonGamesJni.so` calls are all gated on `"AmazonTV"`/`"Stick"`) and enables twin-stick gamepad bindings. Missing `com/google/android/gms/*` classes (`gpg`) are safely ignored by `libTestSuite.so` (`FindClass == NULL` is handled without aborting). |
| **Controls (`ShieldPortable`)** | L-stick `AXIS_X`/`AXIS_Y` = move; R-stick `AXIS_Z`/`AXIS_RZ` = aim; `L1`/`AXIS_BRAKE` = pickup/throw/aim far; `R1`/`AXIS_GAS` = attack/shoot; `X`/`THUMBR` = lock-on; `A` = execute/confirm/restart; `B`/`KEYCODE_BACK` = drop shield/back; `KEYCODE_MENU` = pause (`START` remapped to `AKEYCODE_MENU (82)`, `SELECT` remapped to `AKEYCODE_BACK (4)`). |

---

## 2. Phase 1: Upstream `talos` NDK & `NativeActivity` Support
Workspace: `/Volumes/Files/Programming/android-to-arm-linux` (must stay 100% game-agnostic).

1. **Missing Bionic / POSIX / Semaphore / Math / C++ / zlib Symbols & Path Redirection**
   - Add `bionic_timespec` (8 bytes on 32-bit ARM), `abi_sem_trywait`, `abi_sem_timedwait`, `abi_remove`, `abi_chown`, `abi_fseeko`, `abi_ftello`, `abi_vasprintf`, `abi___assert2`, `abi_localtime_r`, `abi___cxa_pure_virtual`, `abi_operator_delete`, softfp `rint` / `lrintf`, and zlib (`deflate*`, `inflate*`, `crc32`, `adler32`, `compress`, `uncompress`).
   - Add generic `/sdcard/`, `/storage/emulated/0/`, `/mnt/sdcard/` fallback path redirection in `abi_translate_path()` to `<data_root>/sdcard/...` (after OBB and Android/data rules so OBB redirection takes priority).
   - Resolve per-module `__exidx_start` / `__exidx_end` from `mod->exidx_start` / `mod->exidx_count` in `so_resolve()` before `so_symbol_global()` so each `.so` unwinds its own `.ARM.exidx` table.
   - Add `abi_dlsym_lookup_external()` fallback in `so_resolve()` so direct `DT_NEEDED` `gl*`/`egl*` and `sl*`/`SL_IID_*` ELF `UND` imports resolve via M3/M4 lookup hooks, and map `libGLESv3.so` in `abi_dlopen()`.

2. **Real NDK Runtime (`ALooper`, `AInputQueue`, `AAssetManager`, `AConfiguration`, `ANativeWindow`)**
   - Replace M1 dummy stubs in `src/stubs/ndk_stubs_m1.c` (with helpers declared in `include/loader/ndk_runtime.h`):
     - `ALooper`: TLS looper with wake pipe, `poll()`-backed `ALooper_prepare`/`forThread`/`acquire`/`release`/`wake`/`addFd`/`removeFd`/`pollOnce`/`pollAll`.
     - `AInputQueue` / `AInputEvent` / `AKeyEvent` / `AMotionEvent`: thread-safe event ring buffer + wake pipe attached to `ALooper`, plus `ABI_SOFTFP` float getters including `AMotionEvent_getAxisValue`.
     - `AAssetManager` / `AAsset` / `AConfiguration`: filesystem directory + APK ZIP (`STORE` and `DEFLATE`) asset reader, plus `AConfiguration_getLanguage` (`en`) / `getCountry` (`US`).
     - `ANativeWindow`: configurable width/height/format synced with M3 display size.

3. **Engine Boot Decoupling & `talos_boot_native_activity()`**
   - Add `m2_runtime_mode_t` (`M2_RUNTIME_UNITY`, `M2_RUNTIME_NATIVE_ACTIVITY`), `assets_dir`, `on_boot_and_run`, and `on_filter_input` to `m2_config_t` and `talos_game_profile_t`.
   - Register `android/app/NativeActivity` (`JavaNativeActivity`) and allow custom subclasses via `jnivm` `baseclasses` without instantiating UnityPlayer in `M2_RUNTIME_NATIVE_ACTIVITY` mode.
   - Implement `talos_boot_native_activity()` in `src/jni/native_activity_m2.cpp` with exact NDK API 11+ `ANativeActivity` 32-bit offsets, lifecycle callbacks, main-thread M5 SDL2 poll -> `AInputQueue` pump, and clean shutdown.
   - Add `tests/test_ndk_runtime.cpp` (`talos_ndk_tests`), verify all 6 `talos` test suites + `talos-shadowgun` regression test in `shadowgun-armhf-buster` Docker.

---

## 3. Phase 2: Standalone `talos-hotline-miami` Wrapper Repo
Workspace: `/Volumes/Files/Programming/talos-hotline-miami`

1. **Repository Scaffold**
   - `LICENSE` (MIT), `.gitignore` (excluding APK/OBB/SO/WAD/build artifacts), `CMakeLists.txt` (linking `talos::core`), `README.md`, `docs/PORTING_PLAN.md`.
   - `scripts/prepare_runtime.sh`: extracts `lib/armeabi-v7a/*.so` -> `runtime/lib/`, `assets/{loading.png,circle.png,circle2.png,circleshader.fsh}` -> `runtime/assets/`, and `assets/o` -> `runtime/obb/main.1.com.devolver.hlm1.obb`.
   - `scripts/HotlineMiami.sh` & `scripts/launch_rg351p.sh` for ArkOS/PortMaster.

2. **Game Hooks (`src/hlm_hooks.{hpp,cpp}`, `src/main.cpp`)**
   - Profile: `com.devolver.hlm1`, `com/devolver/hlm1/TVActivity`, version `9` / `"1.61"`, `480x320`, GLES2, `M2_RUNTIME_NATIVE_ACTIVITY`, load order `libfmodex.so`, `libAmazonGamesJni.so`, `libTestSuite.so`.
   - Hook `TVActivity`'s 8 static JNI methods (`checkIfReady`, `getModel`, `getGameControllersNumber`, `getLang`, `getOuyaData`, `storeOuyaData`, `hideToasts`, `terminateApp`).
   - Input filter: remap `M5_KEYCODE_BUTTON_START` (108) -> `AKEYCODE_MENU` (82) and `M5_KEYCODE_BUTTON_SELECT` (109) -> `AKEYCODE_BACK` (4).

3. **Verification in Docker (`shadowgun-armhf-buster`)**
   - **M1 ELF Check**: `hotline-miami-loader --m1-only ./runtime/lib` resolves all 3 `.so`s with zero missing symbols.
   - **M5 Offscreen Integration (`tests/test_hlm_integration.cpp` + CLI)**: boots `ANativeActivity_onCreate` / `android_main`, loads APK assets & `main.1.com.devolver.hlm1.obb`, initializes FMOD OpenSL ES, renders non-blank GLES2 frames, and processes injected gamepad input.
   - **ELF ABI Audit**: `readelf -d`, `readelf -V` (max `GLIBC_2.28`), `nm -D` (zero leaked `abi_*`).

---

## 4. Phase 3: RG351P / ArkOS Deployment & Tuning (Next Step)
- Deploy `hotline-miami-loader` and runtime assets to RG351P via SSH.
- Verify live Mali-G31 KMSDRM/GBM rendering at 480x320, FMOD audio output, twin-stick aiming/controls, save persistence in `savedata/sdcard/HotlineMiami1/`, and frame pacing.

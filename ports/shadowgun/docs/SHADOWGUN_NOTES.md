# Shadowgun Port Notes

> Historical record of the original port. This wrapper now lives in
> [talos-ports](../../../README.md) as `ports/shadowgun`; current build instructions are in the
> port [README](../README.md).

Game-specific customizations layered on top of `talos` in `src/shadowgun_hooks.cpp`:

## 1. Android Identity & Unity Config

- **Package & Version:** `com.madfingergames.shadowgun` (`versionCode = 170000014`, `versionName = "1.7.0"`).
- **Activity Class:** `com/madfingergames/unityplayer/MFUnityPlayerActivity` (inherits `com/unity3d/player/UnityPlayerActivity` automatically via `talos` `libjnivm::Class::baseclasses`).
- **Unity `getSettings()` Flag:** `"1a322dc26c4c0d0ff018c6bbde9cf173" = true`.

## 2. Dynamic Umbra Occlusion Culling Patch (`--occlusion-culling`)

On 32-bit ARMv7, Unity 5.3's dynamic Umbra 64x64 Z-test mis-culls dynamic renderers, bots, and LODGroups while static Tome PVS culling (List 0) functions cleanly.

`shadowgun_on_modules_loaded` patches three branch instructions in `libunity.so` at runtime (`0x12f7b0`, `0x1627c8`, `0x16281c`) to route dynamic visibility lists and LODGroups through NEON/frustum fallback while preserving static Tome PVS culling. Pass `--occlusion-culling` to retain stock unmodified dynamic Umbra behavior.

## 3. Gamepad Right-Stick Camera Mapping

Unity 5.3's InputManager preset in Shadowgun expects `Microsoft X-Box 360 pad` and maps camera look (`HorizontalView` / `VerticalView`) to Android `MotionEvent` axes `AXIS_RX` (12) and `AXIS_RY` (13). The profile configures `M5_RSTICK_RX_RY` and `gamepad_name = "Microsoft X-Box 360 pad"`.

## 4. Madfinger Managed Plugin JNI Stubs

`shadowgun_on_register_jni` registers offline stubs for:
- `com/madfingergames/androidpermissions/PermissionsActivity` (`init`, `checkPermissions`, `requestPermissions`, `isRequestReady`, `getGrantedResults`)
- `com/madfingergames/crashreporter/CrashReporter`
- `com/madfingergames/googleplaygames/{API,Player,Google,Achievements,UnityCallbacks,UnityPlayerActivityProxy}`

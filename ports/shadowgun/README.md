# Shadowgun

Game-specific native [Talos](https://github.com/eldandelion/talos) port wrapper (see
[talos-ports](../../README.md)) for running *Shadowgun* (Android 1.7.0 Mali `armeabi-v7a`) on
32-bit ARM Linux handhelds (Anbernic RG351P / ArkOS).

## Prerequisites

You must supply your own legal copy of the game files (not included in this repository):
- `SHADOWGUN-v1+7+0+Mali.apk`
- `main.170000014.com.madfingergames.shadowgun.obb` (or extracted via `prepare_runtime.sh`)

Place the APK at `ports/shadowgun/SHADOWGUN-v1+7+0+Mali.apk` (the scripts' expected location).

## Building (`armhf` Docker)

From the repository root, with a Talos core checkout available (default sibling
`../android-to-arm-linux`, override `TALOS_DIR=`):

```sh
scripts/build-armhf.sh --test shadowgun
```

This produces `build-armhf/bin/shadowgun-loader` and runs `shadowgun_integration_tests`
(live boot cases skip when game assets are absent). If neither `-DTALOS_DIR` nor
`ports/shadowgun/third_party/talos` is provided, CMake falls back to `FetchContent`
(`TALOS_GIT_REPOSITORY` / `TALOS_GIT_TAG`).

## Running on RG351P / ArkOS

1. Place `SHADOWGUN-v1+7+0+Mali.apk` and the OBB zip in `ports/shadowgun/`, then run `ports/shadowgun/scripts/prepare_runtime.sh` to extract `lib/armeabi-v7a/*.so` and `main.170000014.com.madfingergames.shadowgun.obb`.
2. Install to the handheld with the shared installer (uploads the loader, launcher, APK, OBB and extracted libs):

   ```sh
   scripts/install-console.sh --port shadowgun --host console
   # or: scripts/install-console.sh --port shadowgun --dest /Volumes/SD/roms/ports
   # add --skip-game-files if the game data is already on the device
   ```

3. Launch via PortMaster (`Shadowgun.sh` in the device's Ports menu) or `ports/shadowgun/scripts/launch_rg351p.sh` from a repo checkout.

A prebuilt loader is attached to each
[release](https://github.com/eldandelion/talos-ports/releases) tarball, so no compiler is
needed — only the prepare step with your own APK/OBB.

## Integration Test

`scripts/build-armhf.sh --test shadowgun` already runs the suite in Docker. To run it by hand —
with game assets present under the port directory, or pointing `SHADOWGUN_ASSETS_DIR` at the
directory holding the APK, OBB, and extracted `.so` files:

```sh
docker run --rm -v "$(pwd)":/work -w /work/ports/shadowgun talos-armhf-buster \
  bash -c 'SHADOWGUN_ASSETS_DIR=. ../../build-armhf/bin/shadowgun_integration_tests'
```

## License

MIT License. See the repository [LICENSE](../../LICENSE). Notice that game binaries and data assets remain the property of their respective copyright holders.

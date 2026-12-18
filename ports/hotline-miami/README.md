# Hotline Miami

Game-specific [Talos](https://github.com/eldandelion/talos) port wrapper (see
[talos-ports](../../README.md)) for running the 32-bit Android (`armeabi-v7a`) port of
**Hotline Miami** (`com.devolver.hlm1`, v1.61) natively on ARM Linux handhelds such as the
**Anbernic RG351P (ArkOS / KMSDRM + Mali-G31 GBM)**.

> **No copyrighted game assets are included in this repository.** You must supply your own legal APK.

## Prerequisites

1. A copy of `Hotline Miami` Android APK (`com.devolver.hlm1` v1.61 `armeabi-v7a`, with bundled `assets/o` cache).
2. A local Talos core checkout (`-DTALOS_DIR=/path/to/talos`, `third_party/talos`, or automatic `FetchContent`) and the 32-bit `armhf` Debian 10 Buster Docker image (`talos-armhf-buster`, built from Talos' `Dockerfile`).

## 1. Prepare Runtime Assets

From the repository root, extract the ARMv7 shared libraries, small APK assets, and `main.1.com.devolver.hlm1.obb` into the port's `runtime/` directory:

```sh
ports/hotline-miami/scripts/prepare_runtime.sh /path/to/Hotline+Miami.apk ports/hotline-miami/runtime
```

This creates:
- `runtime/lib/{libfmodex.so,libAmazonGamesJni.so,libTestSuite.so}`
- `runtime/assets/{loading.png,circle.png,circle2.png,circleshader.fsh}`
- `runtime/obb/main.1.com.devolver.hlm1.obb`

(all relative to `ports/hotline-miami/`)

## 2. Build (`armhf` Docker)

From the repository root:

```sh
scripts/build-armhf.sh --test hotline-miami
```

This produces `build-armhf/bin/hotline-miami-loader` and runs `hlm_integration_tests`
(live boot/render cases skip when `runtime/` assets are absent).

## 3. Verify in Docker

### M1 ELF Relocation & Symbol Audit
```sh
docker run --rm -v "$(pwd)":/work -w /work talos-armhf-buster \
  ./build-armhf/bin/hotline-miami-loader --m1-only ports/hotline-miami/runtime/lib
```

### M5 Offscreen Render, Audio & Input Integration Test
```sh
docker run --rm -v "$(pwd)":/work -w /work/ports/hotline-miami talos-armhf-buster \
  ../../build-armhf/bin/hlm_integration_tests
```

(with `HLM_RUNTIME_DIR` to override the default `./runtime` asset directory)

## 4. Controls (`ShieldPortable` Profile)

- **Left Stick / D-Pad**: Move
- **Right Stick**: Aim
- **R1 / R2**: Attack / Shoot
- **L1 / L2**: Pickup / Throw / Aim Far
- **X / R3**: Lock-On
- **A**: Execute / Confirm / Restart
- **B / Select**: Drop Shield / Back
- **Start**: Pause (`AKEYCODE_MENU`)

## 5. Deploy & Launch on RG351P (ArkOS)

After step 1 (prepared `runtime/`) and step 2 (built loader), install over SSH or to a mounted
SD card with the shared installer:

```sh
scripts/install-console.sh --port hotline-miami --host console
# or: scripts/install-console.sh --port hotline-miami --dest /Volumes/SD/roms/ports
# add --skip-game-files if runtime/ is already on the device
```

This uploads `hotline-miami-loader`, `runtime/` (lib, assets, OBB) and `HotlineMiami.sh` into
`/roms/ports/hotline-miami/` plus `/roms/ports/HotlineMiami.sh`. From a repo checkout you can
also run `ports/hotline-miami/scripts/launch_rg351p.sh` directly on the device. See
[docs/PORTING_PLAN.md](docs/PORTING_PLAN.md) for architectural details.

A prebuilt loader is attached to each
[release](https://github.com/eldandelion/talos-ports/releases) tarball, so no compiler is
needed — only the `prepare_runtime.sh` step with your own APK.

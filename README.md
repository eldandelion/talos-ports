# Talos Ports

Game port wrappers for running 32-bit Android (`armeabi-v7a`) games on ARM Linux handhelds
with [Talos](https://github.com/eldandelion/talos). Each port is a self-contained directory
under `ports/`: a game profile, C++ JNI hooks, a sidecar INI recipe, handheld deploy scripts,
and tests. Shared build tooling lives in `cmake/` and `scripts/`.

> **No copyrighted game assets are stored in this repository.** Every port expects you to
> supply your own legal APK/OBB; CI rejects tracked game payloads.

## Ports

| Game | Package | Port | Loader | Status |
|---|---|---|---|---|
| Hill Climb Racing 1.37.2 (Cocos2d-x) | `com.fingersoft.hillclimb` | [ports/hill-climb-racing](ports/hill-climb-racing/README.md) | `hcr-loader` | playable on RG351P (gamepad pedals + virtual cursor) |
| Hotline Miami 1.61 | `com.devolver.hlm1` | [ports/hotline-miami](ports/hotline-miami/README.md) | `hotline-miami-loader` | ported on RG351P |
| Shadowgun 1.7.0 (Mali) | `com.madfingergames.shadowgun` | [ports/shadowgun](ports/shadowgun/README.md) | `shadowgun-loader` | ported on RG351P |

Target devices: Anbernic RG351P class handhelds (ArkOS + PortMaster, armhf KMSDRM + Mali-G31
GBM); ports also run on the desktop `armhf` Docker image for headless checks.

## Play a port (no compiler needed)

Download the port's tarball from [Releases](https://github.com/eldandelion/talos-ports/releases),
extract it, supply your own game files, and install. The console never compiles anything — the
tarball already contains the armhf loader, the PortMaster launcher and the config.

```sh
tar -xzf hill-climb-racing-armhf-v0.1.0.tar.gz
cd hill-climb-racing-armhf-v0.1.0

# over SSH to the handheld
HCR_APK=/path/to/HCR.apk ./scripts/install-console.sh --port hill-climb-racing --host console

# or into a mounted SD card (the directory that corresponds to /roms/ports)
HCR_APK=/path/to/HCR.apk ./scripts/install-console.sh --port hill-climb-racing \
    --dest /Volumes/SD/roms/ports
```

Then on the device: EmulationStation → Ports → the game. Add `--dry-run` to preview,
`--proxy "<ssh ProxyCommand>"` for a jump host, and `--skip-game-files` when the game data is
already on the device.

Ports that boot from extracted libraries/assets/OBB (Hotline Miami, Shadowgun) need one extra
local step with your own APK, using the `prepare_runtime.sh` included in the tarball; the
installer tells you exactly what is missing. See each port's README.

The loaders need only `libSDL2-2.0.so.0` plus standard glibc libs, all present on ArkOS /
PortMaster devices (EGL/GLES are opened at runtime from the device's Mesa/Mali).

## Build and test (armhf Docker)

Requires a Talos core checkout (default: sibling `../android-to-arm-linux`) and the
`talos-armhf-buster` image built from Talos' `Dockerfile` (which includes `ccache`).

```sh
scripts/build-armhf.sh --test                     # all ports, one aggregate configure
scripts/build-armhf.sh --test hill-climb-racing   # a subset of ports
scripts/build-armhf.sh --standalone shadowgun --test   # per-port CMake project
```

The default build configures the repository root once, so **Talos core is compiled a single
time** for every selected port. Artifacts land in `build-armhf/bin/` (for example
`build-armhf/bin/hcr-loader`), which is what the launchers and deploy scripts use.

Useful flags: `--clean` (wipe the build dir), `--host-build` (build inside the host bind mount
instead of a container volume), `--no-ccache`. Environment overrides: `TALOS_DIR`,
`TALOS_IMAGE`, `BUILD_TYPE`, `JOBS` (default: derived from container memory, max 4),
`BUILD_VOLUME`, `CCACHE_VOLUME`, `CCACHE_HOST_DIR`.

Performance notes (Apple Silicon host, arm/v7 containers run under QEMU):

- Build objects and the compiler cache live in named Docker volumes
  (`talos-ports-build`, `talos-ports-ccache`) to avoid slow macOS bind-mount I/O; binaries and
  the ctest log are copied back to `build-armhf/` afterwards.
- `ccache` is wired through `cmake/TalosWrapper.cmake` (`RULE_LAUNCH_COMPILE` on the image's
  CMake 3.13, `CMAKE_<LANG>_COMPILER_LAUNCHER` on 3.17+), so warm rebuilds reuse core objects.
- Leftover build containers starve the Docker VM; the script warns when other
  `talos-armhf-buster` containers are running.

Measured on an Apple Silicon host (arm/v7 under QEMU, `JOBS=2`, ~1.2 GB available): all three
ports from one aggregate configure took **1 s to configure and 122 s to build**, with all three
ctest suites passing. Building each port separately previously cost ~8–10 min per port because
Talos core was recompiled every time. With a warm ccache, a `--clean` rebuild of a single port
took **14 s** (45% cache hits) and a `--standalone` port build **12 s** (62% hits).

Talos core is resolved in this order:

1. `-DTALOS_DIR=/path/to/talos` (what `scripts/build-armhf.sh` passes),
2. `ports/<port>/third_party/talos`,
3. `FetchContent` from GitHub (`-DTALOS_GIT_REPOSITORY` / `-DTALOS_GIT_TAG`, default `main`).

## Repository layout

```
CMakeLists.txt                  aggregate project: core once + add_subdirectory(ports/<selected>)
cmake/TalosWrapper.cmake        shared helper: core resolution, ccache, loader/test targets, bin/ output
scripts/build-armhf.sh          host side: mounts, volumes, port selection, docker run
scripts/docker-build.sh         container side: configure, build, ctest guard, artifact copy-back
scripts/install-console.sh      shared installer: SSH or local dir, driven by ports/<port>/port.conf
scripts/package-release.sh      builds per-port release tarballs + SHA256SUMS into dist/
scripts/check-no-payloads.sh    CI guard: rejects tracked game payloads / oversized files
templates/wrapper/              skeleton for a new port (CMakeLists, main.cpp, game.ini, test)
ports/<game>/                   per-game wrapper: src/, config/, deploy|scripts/, tests/, port.conf, README.md
.github/workflows/ci.yml        payload guard + cached image + ccache + aggregate build/test
.github/workflows/release.yml   on v* tag (or manual): build, test, package, publish GitHub release
```

## Releases

Tagging `v*` (or running the `release` workflow manually with a version) builds and tests every
port, then attaches `<port>-armhf-<version>.tar.gz` plus `SHA256SUMS` to a GitHub release. Each
tarball is a minimal slice of this repo — the shared installer, `port.conf`, the prebuilt armhf
loader, launcher, config and any `prepare_runtime.sh` — so a player needs no compiler, Docker
or Talos checkout. Game assets are never packaged.

## Adding a port

Copy `templates/wrapper/` to `ports/<game>/`, fill in the profile and hooks, and run
`scripts/build-armhf.sh --test <game>`. See [CONTRIBUTING.md](CONTRIBUTING.md) for the full
checklist (hook discovery with `--generate-config`, PortMaster launcher conventions, payload
rules).

## Upstream and history

- Talos core (translation layer, runtime, porting guide): <https://github.com/eldandelion/talos>
- Ports were previously standalone repos (`talos-hillclimb`, `talos-hotline-miami`,
  `talos-shadowgun`); the two published ones are archived and their content now lives here.

## License

MIT — see [LICENSE](LICENSE). Game binaries and data assets remain the property of their
respective copyright holders and are never included.

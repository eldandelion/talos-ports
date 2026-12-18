# Contributing a Port

A port is a small wrapper around Talos core: it supplies the game identity, the Java/JNI hooks
Talos cannot express in an INI, a sidecar INI recipe (controls/paths), handheld deploy scripts,
and tests. Everything else stays in [Talos core](https://github.com/eldandelion/talos).

## Ground rules

- **Never commit game payloads.** No `.apk`, `.obb`, `.zip`, `.wad`, `.so`, images or audio from
  the game. `scripts/check-no-payloads.sh` (run in CI) fails on tracked payload extensions and
  files over 2 MiB. Users supply their own legal copy of the game.
- One directory per game under `ports/<kebab-case-name>/`.
- Link only against `talos::core` through the shared helper (`cmake/TalosWrapper.cmake`); do not
  fork Talos internals into a port.
- Prefer INI over C++: if `[jni.hooks]`, `[input.*]` or `[app]` can express the behavior, put it
  in the port's `config/game.ini`; C++ hooks (`on_register_jni`) are for logic an INI cannot
  express (argument passthrough variants that need code, binary patches, input filters).
- MIT license; the root [LICENSE](LICENSE) covers all ports.

## Layout of a port

```
ports/<game>/
  CMakeLists.txt              ~20 lines using the TalosWrapper helpers
  README.md                   identity, build, run, controls, known limits
  src/main.cpp                talos_run_cli(argc, argv, &profile)
  src/<game>_profile.{hpp,cpp}  talos_game_profile_t defaults (identity, libs, display, mode)
  src/<game>_hooks.{hpp,cpp}    on_register_jni hooks (if needed)
  config/game.ini             sidecar recipe ([app], [paths], [input], [input.cursor])
  deploy/ or scripts/         PortMaster launcher + optional install/deploy script
  tests/                      ctest suite (profile fields + hook behavior)
```

`templates/wrapper/` is the starting skeleton — copy it and rename.

## Workflow

1. **Discover the JNI surface** with Talos core (no wrapper code yet):

   ```sh
   ./build-armhf/talos-loader --generate-config ports/<game>/config/game.ini /path/to/game.apk
   ```

   Fill in `[jni.hooks]` from the traced probes; the generated lines hint `argN` where a
   parameter can answer the call.
2. **Move hooks to C++ only when the INI cannot express them** (register via
   `profile.on_register_jni`, like `ports/hill-climb-racing/src/hcr_hooks.cpp`).
3. **Wire controls** in `config/game.ini` (`[input]` button → `touch`/`key`/`swipe` bindings,
   `[input.cursor]` for games needing a pointer). Use `log_coords = true` to capture touch
   coordinates from the virtual cursor.
4. **Build and test in Docker armhf** (the only supported build/test runtime):

   ```sh
   scripts/build-armhf.sh --test <game>          # subset of ports, one core compile
   scripts/build-armhf.sh --standalone <game> --test   # per-port CMake project
   ```

   In the port's `CMakeLists.txt`, call `enable_testing()` at directory scope inside the
   `if(<GAME>_BUILD_TESTS)` block — the helper deliberately does not call it, because CMake
   silently ignores `enable_testing()` inside a function and ctest would then report an empty
   suite with a zero exit code. `scripts/build-armhf.sh --test` fails the run if no tests are
   discovered.

   Add/keep at least: profile-field checks and hook-behavior checks via a `jnivm::VM`
   (see `ports/hill-climb-racing/tests/test_hcr_wrapper.cpp`).
5. **Headless smoke** on a real APK: `tools/smoke_matrix.sh` in the Talos core repo, or the
   port README's offscreen commands (`--m5 --offscreen --audio dummy --frames N`).
6. **Deploy script**: follow the existing PortMaster conventions (`PORT_32BIT=Y`, sourcing
   PortMaster `control.txt`, `SDL_VIDEODRIVER=kmsdrm`, `--m5 --fullscreen --frames 0`, log to
   `log.txt`) as in `ports/hill-climb-racing/deploy/`.
7. **Update the catalog**: add a row to the Ports table in `README.md`.
8. **Declare the deploy payload** in `ports/<game>/port.conf` (`PORT_TITLE`, `REMOTE_DIR_NAME`,
   `LOADER_BIN`, `LAUNCHER_SRC`, `LAUNCHER_NAME`, optional `CONFIG_SRC`, `UPLOAD_MAP`,
   `PREPARE_HINT`) so `scripts/install-console.sh --port <game>` works, and check it with
   `--dry-run`. Release tarballs are produced by `scripts/package-release.sh` from the same
   manifest — never package game assets.

## PR checklist

- [ ] `scripts/build-armhf.sh --test <game>` passes (ctest reports a non-zero test count, all green).
- [ ] `scripts/build-armhf.sh --test` (all ports) still passes — the aggregate build compiles core once.
- [ ] `scripts/check-no-payloads.sh` passes.
- [ ] Port README documents identity, controls, and known limits.
- [ ] No game assets, device hostnames/IPs, or credentials in the diff.

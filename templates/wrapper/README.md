# My Game

Game-specific [Talos](https://github.com/eldandelion/talos) wrapper for running
**My Game** (`com.vendor.mygame`) natively on 32-bit ARM Linux handhelds.

> No copyrighted game assets are included. You must supply your own legal APK.

## Build and test

From the repository root:

```sh
TALOS_DIR=../android-to-arm-linux scripts/build-armhf.sh --test mygame
```

This produces `build-armhf/bin/mygame-loader` and runs `mygame_tests`.

## Run

```sh
./build-armhf/bin/mygame-loader --config config/game.ini --apk /path/to/game.apk
```

## Controls

Document the gamepad bindings from `config/game.ini` here.

## Known limits

List anything game-specific that is stubbed out or missing.

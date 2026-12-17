# The Android app

`make android` builds `build/OpenCiv2.apk`: the portable build's game (the
wasm module made C by wasm2c, `tools/build_port.py module c`) with the SDL
host (`src/host`), for Android 7.0 and later, arm64 phones and tablets
(`ABIS="arm64-v8a x86_64"`: an x86-64 emulator's too).  Linux x86-64 only;
the first time it downloads Google's NDK r27c, build tools 35.0.1 and
platform 34, and SDL2's source, into `tools/toolchain/android` (some 2.5 GB,
pinned and checked: `tools/fetch-toolchain.sh android`).  No Gradle:
`tools/build_android.py` runs the NDK's clang, javac and the SDK's tools
(aapt2, d8, zipalign, apksigner) itself, and signs the APK with a debug key
made in `build/android/debug.keystore` (`KEYSTORE`, `KEY_ALIAS`, `KEY_PASS`:
another key).

## How it runs

- **The game without the original's files**, as the browser version: HD
  graphics and OpenCiv2's own texts, rules, music and sounds.  The game's
  folder is the app's own storage (`FILES/GameData`: saves, `CIV.INI`);
  no permission is asked.
- **The data**: `data/native` is in the APK as assets, which are not files.
  At the first start, and after an update (its list `assets/files.txt`
  differs), `src/host/android.c` copies them to `FILES/data`, the data folder
  beside the program as on Linux (`host_base_path`): some 130 MB, half a
  minute.
- **SDL's Java activity** (`org.openciv2.game.OpenCiv2Activity`, SDL's
  `SDLActivity`) loads `libSDL2.so` and `libmain.so` and calls `SDL_main`,
  which is `port_main.c`'s `main`.
- **The screen**: full screen, sideways (landscape either way); the game's
  own menu bar, as on Linux (Android has no menu bar of the system's); the
  desktop at the screen's size by Screen scale's Automatic.
- **Touch**: the touch screens' gestures ([EXTRAS.md](EXTRAS.md#touch-screens)):
  a tap the left click, held half a second the right click, a drag the left
  button held, two fingers spread or pinched Zoom In or Out, three fingers
  the on-screen keyboard.  The system's Back is Escape.

## Testing

`tools/android_smoke.sh` installs and starts the APK on an emulator or a
device (`adb`), and checks that the data is copied, the game is running a
minute and a half later and after a tap, and that the log has no crash
(screenshots and the log in `run/android-smoke`).  An emulator needs KVM;
`.github/workflows/android.yml` builds the APK for both ABIs on GitHub, where
the runners have it, runs the test there, and keeps the APK, the screenshots
and the log as the run's artifacts.

Without KVM, Redroid (Android in a Docker container on the host's own kernel)
runs it on an x86-64 Linux machine: the kernel's binder module loaded (`sudo
modprobe binder_linux devices=binder,hwbinder,vndbinder`), `docker run -d
--privileged --name redroid -p 127.0.0.1:5555:5555
redroid/redroid:11.0.0-latest androidboot.redroid_width=1280
androidboot.redroid_height=720`, the binder devices opened to Android's
services (`docker exec redroid chmod 666 /dev/binder /dev/hwbinder
/dev/vndbinder`, where the host made them root's only), then `adb connect
127.0.0.1:5555` and `ANDROID_SERIAL=127.0.0.1:5555 sh tools/android_smoke.sh`.

## Not yet

- The app's own icon (SDL's for now).
- A release build signed with a release key, and the stores.
- The on-screen keyboard shown by itself where the game asks for a name.
- The original's files (Classic graphics, the CD's music) brought in.

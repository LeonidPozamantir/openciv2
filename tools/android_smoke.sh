#!/bin/sh
# The Android app's smoke test, on a running emulator or a device (adb):
# build/OpenCiv2.apk installed and started, its data copied out of the APK
# (src/host/android.c), the game running a minute later (a screenshot), a
# tap (src/host/touch.c: the left click) and another screenshot, and the
# game still running, without a crash in the log.  Screenshots and the log in
# OUT (default run/android-smoke).  .github/workflows/android.yml runs it.
set -e
OUT=${OUT:-run/android-smoke}
PKG=org.openciv2.game
mkdir -p "$OUT"
adb wait-for-device
adb install -r build/OpenCiv2.apk
adb logcat -c
adb shell am start -W -n $PKG/.OpenCiv2Activity
# (the first start copies some 130 MB: up to three minutes)
i=0
until adb logcat -d | grep -q "OpenCiv2: copying" || [ $i -ge 60 ]; do sleep 2; i=$((i + 1)); done
sleep 90
adb exec-out screencap -p > "$OUT/a-started.png"
size=$(adb shell wm size | sed 's/.*: //' | tr -d '\r')
w=${size%x*}; h=${size#*x}
# (the screen sideways: the longer side across)
[ "$w" -ge "$h" ] || { t=$w; w=$h; h=$t; }
adb shell input tap $((w / 2)) $((h / 2))
sleep 10
adb exec-out screencap -p > "$OUT/b-tapped.png"
adb logcat -d > "$OUT/logcat.txt"
pid=$(adb shell pidof $PKG | tr -d '\r')
fail=0
[ -n "$pid" ] || { echo "the game is not running" >&2; fail=1; }
if grep -E "FATAL EXCEPTION|Fatal signal|civ2: the game stopped" "$OUT/logcat.txt" >&2; then fail=1; fi
grep -q "OpenCiv2: copying" "$OUT/logcat.txt" || { echo "the data was not copied" >&2; fail=1; }
[ $fail = 0 ] && echo "android smoke: the game runs (pid $pid); screenshots in $OUT"
exit $fail

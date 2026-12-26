#!/usr/bin/env bash
set -euo pipefail

adb logcat -c
adb install -r build/app-debug.apk
adb shell monkey -p com.baremetal.gaterunner3d -c android.intent.category.LAUNCHER 1
sleep 8

# Verify process is alive
PID=$(adb shell pidof com.baremetal.gaterunner3d | tr -d '\r' || true)
echo "App PID: ${PID}"
if [ -z "$PID" ]; then
  echo "ERROR: App crashed on launch!"
  adb logcat -d | tail -n 120
  exit 1
fi

# Simulate touch-drag steering
adb shell input swipe 360 900 540 900 300
sleep 2
adb shell input swipe 540 900 180 900 300
sleep 2

# Capture emulator screenshot
adb exec-out screencap -p > build/emulator-screenshot.png
ls -lh build/emulator-screenshot.png

# Save logcat and check for Godot script/shader errors or fatal crashes
adb logcat -d > build/logcat.txt
if grep -E "SCRIPT ERROR|FATAL EXCEPTION|Parse Error|Shader compilation failed" build/logcat.txt; then
  echo "ERROR: Detected runtime/script/shader errors in logcat!"
  exit 1
fi

echo "Emulator verification PASSED!"

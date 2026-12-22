# Gate Runner 3D (Bare-Metal Android NDK + OpenGL ES 3.0)

A pure native C++17 3D squad-shooter gate runner for Android — zero game engines, zero Java/Kotlin code (`android:hasCode="false"`), and zero third-party dependencies.

## Features
- **Pure C++ + Android NDK (`NativeActivity`)** with direct EGL + OpenGL ES 3.0 setup.
- **Instanced 3D Renderer:** Renders the scrolling track, squad formation, bullets, enemies, bosses, shootable barrels, translucent gates, and particles in minimal draw calls.
- **Built-in 5×7 Bitmap Font:** Renders 3D gate labels (`+5`, `x2`, `-4`, `/2`, `FIRE+`, `DMG+`), barrel HP, and the 2D HUD directly in OpenGL ES 3.0.
- **Touch Controls:** Drag left/right anywhere on screen to steer your squad; tap to restart after Game Over.

## Build & Run
1. Open this folder (`gate-runner-3d`) in **Android Studio**.
2. Ensure **NDK (Side by side)** and **CMake 3.22.1+** are installed via *Settings → Languages & Frameworks → Android SDK → SDK Tools*.
3. Connect an Android device (API 24+, OpenGL ES 3.0) or start an emulator and click **Run**.

## Project Layout
- `app/src/main/cpp/math3d.h` — Minimal 3D vector & column-major matrix math.
- `app/src/main/cpp/game.h` & `game.cpp` — Platform-independent squad shooter simulation.
- `app/src/main/cpp/renderer.h` & `renderer.cpp` — Instanced OpenGL ES 3.0 3D + 2D HUD renderer.
- `app/src/main/cpp/main.cpp` — `android_native_app_glue`, EGL context, and touch input loop.

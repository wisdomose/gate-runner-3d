# Gate Runner 3D (Godot 4.3)

A 3D squad-shooter gate runner for Android built with **Godot 4.3** (Mobile PBR renderer, real-time directional shadows, ACES filmic tonemapping, HDR bloom, holographic shaders, and crisp UI).

*(The original bare-metal C++ + OpenGL ES 3.0 version is preserved on the `bare-metal-cpp` branch.)*

## Direct APK Download
Every push to `main` automatically builds and publishes a signed APK:
- **Latest APK:** https://github.com/wisdomose/gate-runner-3d/releases/download/latest/app-debug.apk

## Swapping in Custom AAA 3D Models
Because this is a standard Godot 4.3 project, you can drop any rigged `.glb` character/enemy/weapon pack (from Mixamo, Sketchfab, Quaternius, etc.) into `assets/` and swap it directly in `scripts/main.gd` or `scenes/Main.tscn`.

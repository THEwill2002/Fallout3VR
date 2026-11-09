# Building the final RC25 source

Windows 10/11 x64, Windows PowerShell 5.1, Visual Studio 2022 C++ build tools (x86/x64), and a Windows SDK are required. The game hook is **32-bit**; the OpenXR scene and launcher are **64-bit**. MinHook source is included under its own license.

1. Download the official [OpenXR Windows loader SDK 1.1.59](https://github.com/KhronosGroup/OpenXR-SDK-Source/releases/download/release-1.1.59/openxr_loader_windows-1.1.59.zip).
2. Extract it to third_party/openxr. The layout must contain include/openxr/openxr.h, Win32/lib/openxr_loader.lib, x64/lib/openxr_loader.lib, and the corresponding bin/openxr_loader.dll files. Alternatively pass -SdkRoot with the extracted SDK directory. The original SDK ZIP SHA256 is 8a0a236272869da15e95a10ab82857d20b8d98d5f0983ba3fe7fd2546694f6c2.
3. From this repository run:

~~~powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Build.ps1
~~~

The script builds Normal (512), HD (1024), UHD (2160), runs eight standalone native checks per profile, builds the launcher, copies the complete payload and writes a SHA256 manifest to dist/Fallout3VR-Alpha. It does not launch or modify the game. Compilation products live in build/. The optional -Profiles HD switch is for a partial development build; build all profiles before distributing.

To make a playable ZIP after a complete build:

~~~powershell
Compress-Archive -Path .\dist\Fallout3VR-Alpha -DestinationPath .\Fallout3VR-local-build.zip
~~~

The official final release preserves the previously tested RC25 binaries. The source was subsequently packaged with portable build paths and this build script; compiler versions and timestamps can change binary hashes in a rebuild.

## Source map

- src/render-trace.cpp: game/D3D9 hooks and controller integration.
- src/scene.cpp and probe.cpp: OpenXR scene, actions and frame delivery.
- src/game-capture.h and frame-link.h: game-to-scene image transport.
- src/draw-camera.h and shader-mvp.h: per-draw stereo transforms.
- src/shot-origin.h, two-hand.h, pistol-alignment.h: shot/weapon logic.
- src/input-release.h: input ownership and independent release safeguards.
- src/alpha-launcher.cpp and launcher/: executable front end, detection, sessions, recovery and diagnostics.
- src/test-*.cpp: standalone and capture-driven tests.

Additional GPU tests (test-resolution.exe, test-deferred-capture.exe, test-capture.exe) require a working Direct3D GPU. Many geometry/shader tests need raw captures from a legal game installation and print their required arguments; those copyrighted captures are deliberately not distributed. The historical 61-check report included such local data and is not claimed to be fully reproducible from the source ZIP alone.

The game executable, assets, private logs and personal calibrations are excluded. No other VR mod's source or binaries are included. The original project code uses MIT; OpenXR and MinHook keep their licenses.


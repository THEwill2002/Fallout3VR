# THEwill Fallout 3 VR — final RC25

This is the final official release of THEwill Fallout 3 VR. I am ending development because other modders have released more developed alternatives. The mod will remain available for anyone curious to try it or study how it works. Thank you to everyone who tested it and sent reports.

The project's own source is now available under the MIT license, including the renderer hook, OpenXR scene, controller logic, launcher, build scripts and tests. Third-party licenses remain in effect. Forks are welcome; no further official updates or support are promised.

**UHD is confirmed working by the author.** HD remains the default. See [known issues](docs/KNOWN-ISSUES.md), [final release notes](docs/FINAL-RELEASE.md) and [controls](docs/CONTROLS.md). Ctrl+U toggles the gameplay HUD.

## Start

1. Use a legally acquired Fallout 3 Steam installation. This alpha accepts only the tested 1.7.0.4 executable, SHA256 `c3f97c2255fa041a851c17cf372d69aaadd8694e2dc4230ba556001bbfbd2f3e`. Other executables are rejected without patching them.
2. Run the ordinary game once, confirm it works, then close it. Keep any compatibility patch your installation needs. No game files or Intel graphics patch are supplied. Optional patch: [Intel HD graphics Bypass package by Bren712](https://www.nexusmods.com/fallout3/mods/17209). Follow its original instructions only if needed.
3. Extract the **entire ZIP** to a writable folder. Do not run inside the ZIP or copy only the EXE. You can put the extracted folder beside Fallout3.exe or elsewhere.
4. Connect your headset through Virtual Desktop or SteamVR. Wake both controllers. Keep Steam signed in.
5. Double-click **THEwill_Fallout3_VR.exe**. The launcher detects Steam libraries, selects a runtime, waits for headset tracking, then starts **Fallout3.exe directly**. No Bethesda Start/Settings window and no F6 required.

If the game cannot be detected, choose its folder once. Installation in a protected directory may require running the launcher as administrator. The launcher and binaries are not digitally signed.

Use **Launch-HD.cmd** or **Launch-UHD.cmd** to choose a profile for one session without editing settings.json. The EXE also accepts --hd or --uhd.

## Options

Edit `settings.json` while the launcher is closed:

```json
{"GamePath":"","Runtime":"Auto","Profile":"HD"}
```

- Runtime: `Auto`, `VirtualDesktop`, or `SteamVR`. Auto prefers an already running SteamVR server, otherwise the registered supported runtime, then Virtual Desktop/SteamVR if available. It tries the next detected runtime if headset startup fails. It does not change the system's registered OpenXR runtime. A headset connection still needs to be established in the streaming app.
- Profile: `Normal` (512 pixels per eye), `HD` (1024, default), `UHD` (2160). All three allow unrestricted physical head rotation through this launcher. These are transport image dimensions, not headset panel resolution.
- GamePath: leave empty for detection, or use a JSON-escaped path, e.g. `D:\\SteamLibrary\\steamapps\\common\\Fallout 3`.

## Closing and recovery

Quit Fallout normally. The launcher closes its VR scene and restores the previous loader DLLs and the display preferences it changed (including MSAA for UHD). It refuses to overwrite a foreign dinput8.dll or externally modified loader. The graphics patch and saves are not modified. User calibration and mod settings stay in the game folder.

After a power loss or forced shutdown, launch Fallout3VR again with the game closed to recover the pending session. `THEwill_Fallout3_VR.exe --recover` performs recovery only. If restoration reports a conflict, keep the backup and error message; do not delete DLLs blindly.

Session journals, backup DLLs, preserved game logs, and startup logs are under `%LOCALAPPDATA%\Fallout3VR`. Nothing is uploaded automatically. `THEwill_Fallout3_VR.exe --check` checks detection and package integrity without launching the game; `last-error.txt` records failures. Do not share raw F8 mesh/shader captures publicly.

## Alpha limitations

- Pip-Boy housing multipass alignment has a tested correction in RC25; remaining outfit or wrist-placement differences are possible.
- Intermittent startup crashes were reported during launcher testing; their cause and complete resolution are not confirmed.

- Eyes are rendered on alternating game frames. SteamVR uses rotational reprojection; moving objects and physical translation are not depth-reprojected. Fast rotation can expose missing pixels at image edges.
- Water uses a stable material reflection fallback, not true stereo planar reflections. Water, vegetation and lighting disappearances remain known issues.
- Recognized meshes support independent hands. Clothing, hand orientation and weapons vary; a new user may need left-hand calibration. The developer's personal calibration and captured free-hand pose are deliberately not distributed.
- Captured long-gun profiles, including the BB gun and laser rifle, support two-hand grip. Ctrl+B opts a recognized weapon in or out and remembers that mesh. This does not guarantee all two-handed weapons work.
- Police baton swings trigger native attacks. No general collision-based melee or universal weapon support.
- Eight-direction movement, not analog speed. No native in-game VR settings menu.
- UHD was confirmed working in the author's subsequent test. It remains more demanding and is not guaranteed on every setup. HD remains the default.
- Sliding NPC animations, spatial audio orientation and some outfit variants remain unresolved. The captured pistol alignment also needs a headset check.

See [Controls](docs/CONTROLS.md), [French guide](docs/GUIDE-FR.md), and [third-party notices](THIRD-PARTY.md). Development and active support have ended. Existing reports remain useful to anyone maintaining a fork. Do not include saves, credentials, or full captures.








## Source and builds

The mod's own code is licensed under [MIT](LICENSE). See [BUILD.md](BUILD.md) to build all three profiles and the launcher from this source tree. OpenXR and MinHook retain their own licenses. No Fallout executable, extracted mesh, game shader, save or personal calibration is included.

[Download the final release](https://github.com/THEwill2002/Fallout3VR/releases/tag/v0.1.0-alpha.6-rc.25).

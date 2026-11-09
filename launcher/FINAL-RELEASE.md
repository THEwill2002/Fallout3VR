# Final archival release — v0.1.0-alpha.6-rc.25

This is the final official release of THEwill Fallout 3 VR. I am ending development because other modders have released more developed alternatives. The mod will remain available for anyone curious to try it or study how it works. Thank you to everyone who tested it and sent reports.

The project's own source is now available under the MIT license, including the renderer hook, OpenXR scene, controller logic, launcher, build scripts and tests. Third-party licenses remain in effect. Forks are welcome; no further official updates or support are promised.

## Included

- Latest RC25 runtime (scene 0.78 / hook 0.98), preserving the tested binaries.
- Controller tracking, recognized two-hand weapons including BB gun and laser rifle, playable BB-gun prologue, terminal exit, Pip-Boy navigation and map controls.
- RC25 pistol assembly alignment, consistent Pip-Boy lighting/depth transforms, and an independent release safeguard for stuck fire/movement.
- UHD readback scheduling and separate per-session game logs. **UHD was confirmed working in the author's subsequent test.** HD remains the default; UHD is more demanding.
- Source and portable build instructions. Existing RC25 corrections beyond UHD still have the validation limits described in the issue list.

## Important remaining issues

Water holes/flicker, lights/grass popping, NPC animation, outfit-dependent hand/body remnants, unconfirmed pistol impact alignment, incomplete weapon coverage, fast-travel validation, swimming movement, spatial audio and hands/HUD judder remain concerns. Input-release and Pip-Boy corrections have automated coverage but need broader real-world validation. This is an alpha, not a claim that all bugs are fixed.

See [all known issues](https://github.com/THEwill2002/Fallout3VR/blob/main/docs/KNOWN-ISSUES.md) and [controls](https://github.com/THEwill2002/Fallout3VR/blob/main/docs/CONTROLS.md). **Ctrl+U toggles the gameplay HUD.**

## Install

Download the attached Fallout3VR-v0.1.0-alpha.6-rc.25-final-win64.zip (not GitHub's source ZIP for playing). Extract the entire archive, connect the headset using Virtual Desktop or SteamVR, wake both controllers and double-click THEwill_Fallout3_VR.exe. Launch-UHD.cmd selects UHD. A supported legal Steam copy of Fallout 3 is required and is not included. Read the included README for compatibility and recovery.

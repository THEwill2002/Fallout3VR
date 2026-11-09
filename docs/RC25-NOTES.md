> Historical engineering notes. Final status: development ended; UHD was subsequently confirmed working by William. See FINAL-RELEASE.md and KNOWN-ISSUES.md for current status.

# RC25 — pistol, Pip-Boy, input release and UHD test candidate

Local candidate, 27 October 2026. Scene 0.78 / hook 0.98. HD remains the default. Not published.

## Changes since RC24

- **Pistol alignment:** five recorded captures show the recognized pistol's displayed barrel tilted by about 8 degrees relative to the controller shot ray. Its captured assembly is now aligned around the grip anchor. This does not add a global leftward projectile offset; the existing controller-directed ray and other weapon profiles are retained. Impacts and the assembled hand/weapon appearance still need an in-headset check.
- **Pip-Boy housing:** left-glove calibration is committed once per rendered frame. Base/depth and additive lighting passes use the same housing transform even when the glove calibration changes between them. The recorded regression fails with RC24 and passes with RC25.
- **Stuck firing/movement:** an independent input-release worker releases mod-held keys and the fire button after a stalled renderer, missing tracking or focus loss. It retries failed releases. When rendering resumes after a forced release, the input latches require neutral before rearming. A deliberate new press cancels an older release retry.
- **UHD attempt:** the 2160 profile waits for a D3D9 GPU completion query on later frames before readback, polling once without spinning. The queued pixels keep their original eye and pose metadata. Eye selection prevents one eye from starving when completion falls on the same alternating frame parity. It uses one capture slot rather than allocating a second full-resolution pair. HD/Normal keep their existing capture path.
- **Diagnostics:** render/loader/bootstrap logs are preserved per launched session, so a later HD run does not overwrite evidence from a failed UHD run. Older leftover game logs are excluded. Process memory is sampled every five seconds; a failed diagnostic sample does not abort the game. The collector includes these session logs and the correct RC25 build number.

The GPU readback still includes a CPU transfer. This is not native simultaneous stereo, a fully asynchronous GPU-to-CPU pipeline, or a claimed performance improvement.

## Verification

All three profiles compile with MSVC warnings treated as errors. 61 automated checks pass: recorded camera/shader regressions across seven F8 folders, 1,198 captured states and 53,512 comparisons; shot-ray math; five pistol captures at four controller headings; Pip-Boy moving-glove multipass consistency; input release and neutral rearming; water shader variants; and GPU capture/transport checks. Unsupported water variants remain deliberately rejected.

UHD tests preserve all 2,160 image rows in both eye textures from a 2,880 x 2,160 source. A separate GPU test checks pixel/eye/frame/pose association under irregular submissions. Exact native hook signatures match the supported Fallout3.exe. No new native hook address was introduced.

These are automated and recorded-data tests, not a headset playtest. The last reported UHD crash went black and exited with 0xCFFFFFFF; its game render log was overwritten by the following HD run. Its exact cause is therefore unconfirmed, and RC25's real-game startup fix is not yet verified.

## Local test

Keep the whole folder together. Double-click THEwill_Fallout3_VR.exe or Launch-HD.cmd. No manual DLL copy is needed.

1. HD: fire the pistol at a wall, then turn and move physically and repeat. Compare with the already working laser or another firearm.
2. HD: move the left wrist and inspect the Pip-Boy housing under lighting. Check that the base and lighting remain aligned.
3. HD: fire and walk, release the controls, open/close a menu and resume. After a forced input reset, release the trigger and return the stick to centre before trying again.
4. Close the game, then use Launch-UHD.cmd. Verify startup, loading a save and menu framing. UHD is still experimental; use HD again if it fails.

For a visible defect, press F8 and note the weapon/location/action. Close the game and run Collect-Diagnostics.cmd. Its output is local and is not uploaded automatically. Do not publicly share raw F8 meshes.

Water/light/vegetation popping, NPC animations, remaining outfit variants and spatial audio are not declared fixed by this candidate. See BUGS-CONNUS.md.

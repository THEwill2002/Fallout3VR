# Known issues — final RC25

Development has ended. This experimental alpha is preserved for users and people who want to study or fork it. No further official fixes are planned. UHD was subsequently confirmed working by the author; the older RC24 black-screen report is not its current blanket status. HD remains the default.

## Remaining reported problems

- **Water:** sections can disappear and edges flicker, especially with changes of view or position. Reflection/refraction use approximations, not complete stereo water rendering. Entering water can change its appearance. Cheats have not been demonstrated to cause this.
- **Lights and vegetation:** interior lights and grass can pop in and out depending on position or head angle, especially during quick turns. A captured low-head floating-bush variant was patched, but all variants and machines have not been confirmed fixed.
- **NPC animation:** some characters slide or animate incorrectly. Exterior NPC visibility was reported restored in RC21; this does not guarantee that every angle-dependent disappearance is eliminated.
- **Hands, outfits and Pip-Boy:** outfit-specific arm/body/glove pieces, unarmed right-hand orientation and placement can still differ between users. Trever's unarmed body-attached-to-hand case lacks a matching capture. No universal skeleton/IK body system is included.
- **Weapon alignment:** laser alignment and laser-rifle two-hand grip were confirmed working. The pistol remained offset before RC25; its RC25 mesh alignment passed geometric tests but has no subsequent confirmed impact test. Other weapons and two-hand grips have incomplete coverage, including the minigun profile.
- **Movement and swimming:** interrupted movement and an incorrect direction when entering water were reported; changes were tested in code but the affected tester has not confirmed all cases resolved.
- **Pip-Boy fast travel:** marker selection/clicking was changed (right stick, right trigger, then A), but complete fast-travel operation has not been confirmed in the headset.
- **Spatial audio:** alignment with physical head orientation is not fully validated.
- **Smoothness:** hands, HUD and moving objects may judder. Eyes are rendered on alternating game frames. Summing fresh-left and fresh-right counters is not a stereo-pair frame rate. Rotational reprojection does not provide depth-correct translation or simultaneous native stereo.
- **Startup/compatibility:** crashes and loader conflicts remain possible on some installations. Only the supported Steam 1.7.0.4 executable is accepted; FOSE/downgraded or modified executables are not supported. Controllers must be awake and tracked.

## RC25 changes that still need broader playtesting

- Independent input-release watchdog, retry and neutral rearming for firing/walking that remain held after tracking, focus or rendering problems.
- Once-per-frame Pip-Boy housing calibration to prevent mismatched depth/lighting passes.
- Recognized pistol assembly aligned to the controller shot ray without applying a global projectile offset.

Automated regression tests passed for these changes. That is not a claim that every reported gameplay symptom is resolved.

## Confirmed features and limits

- The Vault 101 BB-gun section is playable in the author's tests; reactor-wall rendering and terminal exit were also reported fixed.
- UHD works in the author's later test. It uses 2160 x 2160 eye transport from a 2880 x 2160 source canvas, not a promise of native headset resolution or sufficient performance on every PC. It remains the more demanding profile.
- Two-hand support is based on recognized weapons. Police-baton motion triggers native attacks; this is not universal physical collision melee.
- Movement uses eight digital directions, not full analog speed.
- No wrist-mounted HUD, full-body IK, native VR settings menu or simultaneous stereo renderer is included. These are limitations, not announced future work.
- Ctrl+U hides/shows the gameplay HUD. Menus and interaction screens are separate.

# Low Poly Fantasy Rune Stone

**Low Poly Fantasy Rune Stone** by **Danciu Cristian-Alexa**.

Source: https://sketchfab.com/3d-models/low-poly-fantasy-rune-stone-b78539a01fce41fea5d4ad1d1afd7b83

Licensed under **Creative Commons Attribution 4.0 International (CC BY 4.0)**: https://creativecommons.org/licenses/by/4.0/

Changes for MyBossRush: imported into Unreal Engine, uniformly resized, material rebuilt from supplied texture maps, adjustable emissive intensity, runtime texture resolution limited to 2048. Original source geometry and textures retained unmodified on D:. No endorsement by the author is implied.

Include this credit and license link in the distributed game's third-party credits. CC BY permits commercial use but requires attribution and identification of changes.

## Installation

Original files: D:/GameAssetLibrary/Licensed/Props/DanciuRuneStone (source/ and textures/ from the user-provided download). FBX SHA-256: DC16A941FA1DC43C41A31A5E50A826D51567107AA21FC6FB56D95C15AC0BFE1A.

Run BuildScripts/InstallRuneStone.py through UnrealEditor-Cmd -ExecutePythonScript. The installer replaces only the old engine primitive or courtyard pillar appearance; custom appearances and later material edits are preserved. Mesh/material destination: /Game/Environment/RuneStone. Tune MI_RuneStone's RuneGlowStrength and the Blueprint's VisualTransform in Editor. Collision, health, targeting, spawns and damage logic are unchanged.

Verification: a separate Unreal process confirmed the saved mesh assignment, spawned-actor visual, glow parameter and ground offset. Encounter suite: 18 passed, one gear-appearance configuration test failed because the preview's five gear definitions lack appearance references. Existing merchant-material and particle warnings were also observed; these are not fixed by the runestone import.

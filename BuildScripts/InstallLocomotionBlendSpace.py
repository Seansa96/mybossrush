import unreal

ok = unreal.EncounterAnimAssetBuilder.build_adventurer_locomotion_assets()
if not ok:
    raise RuntimeError("BuildAdventurerLocomotionAssets failed")

unreal.log("LOCOMOTION_BLENDSPACE_INSTALLED")

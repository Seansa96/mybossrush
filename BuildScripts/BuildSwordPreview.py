import unreal
if not unreal.EncounterAnimAssetBuilder.build_sword_preview():
    raise RuntimeError("Sword preview failed or already installed")
unreal.log("SWORD_READY")

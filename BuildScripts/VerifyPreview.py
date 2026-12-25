"""Read-only persistence probe: run in a fresh Unreal process after RefreshPreview."""
import unreal
a=unreal.EditorAssetLibrary
for name in ['Strike','Flourish','Rend','Interrupt','Dash','Defense','Poise','Rage']:
    definition=a.load_asset('/Game/Testing/DA_'+('' if name=='Dash' else 'Adventurers')+name)
    assert definition.get_editor_property('icon').get_path_name().startswith('/Game/UI/Icons/Adventurer/')
for bp, expected in [
    ('BP_EncounterVendor','/Game/Characters/Quartermaster/Merchant'),
    ('BP_ShacklesRunestone','/Game/Environment/RuneStone/rune_stone_low')]:
    cls=a.load_blueprint_class('/Game/Blueprints/Encounter/'+bp)
    cdo=unreal.get_default_object(cls)
    assert cdo.get_editor_property('visual_mesh').get_path_name().startswith(expected),bp
    actor=unreal.EditorLevelLibrary.spawn_actor_from_class(cls,unreal.Vector(10000,10000,10000))
    try:
        components=actor.get_components_by_class(unreal.StaticMeshComponent)
        assert any(c.static_mesh and c.static_mesh.get_path_name().startswith(expected) for c in components),bp
    finally:
        unreal.EditorLevelLibrary.destroy_actor(actor)
boss=unreal.get_default_object(a.load_blueprint_class('/Game/Blueprints/Encounter/BP_SevarogBoss'))
for name in ['soul_cast_effect','soul_impact_effect','cataclysm_channel_effect','cataclysm_blast_effect','shackles_pulse_effect']:
    assert boss.get_editor_property(name).get_editor_property('particle'),name
unreal.log('PREVIEW_PERSISTENCE_VERIFIED: eight icons, merchant, runestone and five spell effects')
for name in ['TrainingSword','IronSword','ChampionBlade','VanguardChest','SwiftBoots']:
    definition=a.load_asset('/Game/Testing/DA_'+name)
    assert definition.get_editor_property('icon').get_path_name().startswith('/Game/UI/Icons/Equipment/')
unreal.log('EQUIPMENT_ICON_PERSISTENCE_VERIFIED')
rune_material=a.load_asset('/Game/Environment/RuneStone/M_RuneStone')
assert rune_material
assert 'RuneGlowStrength' in [str(n) for n in unreal.MaterialEditingLibrary.get_scalar_parameter_names(rune_material)]
rune=unreal.get_default_object(a.load_blueprint_class('/Game/Blueprints/Encounter/BP_ShacklesRunestone'))
mesh=rune.get_editor_property('visual_mesh')
transform=rune.get_editor_property('visual_transform')
capsule=rune.get_component_by_class(unreal.CapsuleComponent)
bottom=unreal.MathLibrary.transform_location(transform,mesh.get_bounding_box().min).z
assert abs(bottom+capsule.get_unscaled_capsule_half_height())<.5
unreal.log('RUNE_STONE_PERSISTENCE_VERIFIED')

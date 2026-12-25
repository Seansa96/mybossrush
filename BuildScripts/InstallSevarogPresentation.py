"""Presentation-only audition. Requires existing licensed Sevarog and CC0 sound library."""
from pathlib import Path
import shutil
import unreal

assets = unreal.EditorAssetLibrary
root = Path('D:/GameAssetLibrary')
boss_path = '/Game/Blueprints/Encounter/BP_SevarogBoss'
boss = unreal.get_default_object(assets.load_blueprint_class(boss_path))
bp = assets.load_asset(boss_path)
effects_processed = bool(assets.get_metadata_tag(bp,'SevarogEffectsV1'))
particle_paths = assets.list_assets('/Game/ParagonSevarog/FX/Particles', recursive=True)
def particle(name):
    matches = [p for p in particle_paths if p.rsplit('/',1)[-1].split('.')[0] == name]
    if len(matches) != 1: raise RuntimeError('Particle not found: '+name)
    return assets.load_asset(matches[0])

for field, name, scale, lifetime in [
    ('soul_cast_effect','P_SiphonCasting',.4,1),
    ('soul_impact_effect','P_SiphonImpact',.45,.6),
    ('cataclysm_channel_effect','P_UltimateLooping',.55,1),
    ('cataclysm_blast_effect','P_Sevarog_Subjugate_Blast',1.2,.8),
    ('shackles_pulse_effect','P_SubjugateSwirls',.6,.65)]:
    style = boss.get_editor_property(field)
    if not effects_processed and not style.get_editor_property('particle'):
        style.set_editor_property('particle',particle(name))
        style.set_editor_property('scale',scale)
        style.set_editor_property('lifetime',lifetime)
        style.set_editor_property('offset',unreal.Vector(0,0,0))
        boss.set_editor_property(field,style)
assets.set_metadata_tag(bp,'SevarogEffectsV1','processed')

# Replace stock synthesized cues once; never overwrite subsequent authored choices.
tag = 'SevarogSpookyV1'
bp = assets.load_asset(boss_path)
if not assets.get_metadata_tag(bp,tag):
    sources = root / 'Licensed/Audio/UntamedPixels_GameSFX/Files/07_magic_spells'
    for field, filename in [
        ('soul_bolt_cast_sound','magic_48kHz_16bit_2.67s_08_s29.wav'),
        ('soul_bolt_impact_sound','magic_48kHz_16bit_0.7s_07_s35.wav'),
        ('cataclysm_channel_sound','spell_48kHz_16bit_2.83s_01_s35.wav'),
        ('cataclysm_blast_sound','fireball_48kHz_16bit_1.96s_01_s10.wav'),
        ('shackles_pulse_sound','magic_48kHz_16bit_1.11s_06_s09.wav')]:
        name='SFX_Spooky_'+field
        path='/Game/Audio/Combat/SpookyAudition/'+name
        if not assets.does_asset_exist(path):
            staged=Path(unreal.Paths.project_intermediate_dir())/'SpookyAudio'/(name+'.wav')
            staged.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(sources/filename,staged)
            task=unreal.AssetImportTask()
            task.filename=str(staged)
            task.destination_path='/Game/Audio/Combat/SpookyAudition'
            task.automated=True
            task.save=True
            unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
            task.get_objects()
        sound=assets.load_asset(path)
        if not sound: raise RuntimeError('Audio import failed '+path)
        current=boss.get_editor_property(field)
        if not current or current.get_path_name().startswith('/Game/Audio/Combat/SFX_'):
            boss.set_editor_property(field,sound)
    assets.set_metadata_tag(bp,tag,'processed')
assets.save_asset(boss_path)

# Use an already imported CC0 stone pillar. Collision and targeting stay on the native capsule.
stone_path='/Game/Blueprints/Encounter/BP_ShacklesRunestone'
stone=unreal.get_default_object(assets.load_blueprint_class(stone_path))
component=stone.get_component_by_class(unreal.StaticMeshComponent)
mesh=assets.load_asset('/Game/Environment/Courtyard/wall_pillar')
if mesh and component and not stone.get_editor_property('visual_mesh') and component.static_mesh.get_path_name().startswith('/Engine/BasicShapes/'):
    box=mesh.get_bounding_box()
    extent=box.max-box.min
    scale=unreal.Vector(95/max(.01,extent.x),95/max(.01,extent.y),200/max(.01,extent.z))
    component.set_static_mesh(mesh)
    component.set_relative_scale3d(scale)
    component.set_relative_location((box.min+box.max)*(-.5)*scale,False,False)
    stone.set_editor_property('visual_mesh',mesh)
    stone.set_editor_property('visual_transform',component.get_relative_transform())
    assets.save_asset(stone_path)

for name in ('MI_Quinn_01','MI_Quinn_02'):
    mat=assets.load_asset('/Game/Characters/Mannequins/Materials/Instances/Quinn/'+name)
    if mat: unreal.log('QUINN_PARAMETERS '+str(unreal.MaterialEditingLibrary.get_vector_parameter_names(mat)))
folder='/Game/Presentation/SevarogAudition'
adventurer_path='/Game/Blueprints/Encounter/BP_Adventurer'
adventurer=unreal.get_default_object(assets.load_blueprint_class(adventurer_path))
body=adventurer.get_component_by_class(unreal.SkeletalMeshComponent)
for index, color in [(0,unreal.LinearColor(.18,.35,.5,1)),(1,unreal.LinearColor(.7,.63,.4,1))]:
    original=assets.load_asset('/Game/Characters/Mannequins/Materials/Instances/Quinn/MI_Quinn_0'+str(index+1))
    name='MI_Adventurer_'+str(index)
    if not assets.does_asset_exist(folder+'/'+name):
        mat=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
        unreal.MaterialEditingLibrary.set_material_instance_parent(mat,original)
        unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mat,'Tint',color)
        assets.save_loaded_asset(mat)
    current=body.get_material(index)
    if not current or current.get_path_name().startswith('/Game/Characters/Mannequins/'):
        body.set_material(index,assets.load_asset(folder+'/'+name))
assets.save_asset(adventurer_path)
vendor_path='/Game/Blueprints/Encounter/BP_EncounterVendor'
vendor=unreal.get_default_object(assets.load_blueprint_class(vendor_path))
vendor_mesh=vendor.get_component_by_class(unreal.StaticMeshComponent)
current=vendor_mesh.get_material(0)
if not current or current.get_path_name().startswith('/Engine/'):
    vendor_mesh.set_material(0,assets.load_asset('/Game/StarterContent/Materials/M_Wood_Oak'))
    assets.save_asset(vendor_path)
unreal.log('SEVAROG_PRESENTATION_READY')

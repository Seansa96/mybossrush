"""Install the user-selected CC BY 4.0 runestone, preserving later custom appearances."""
import os
from pathlib import Path
import unreal

root=Path(os.environ.get('MYBOSSRUSH_ASSET_LIBRARY','D:/GameAssetLibrary'))
source=root/'Licensed/Props/DanciuRuneStone'
assets=unreal.EditorAssetLibrary
folder='/Game/Environment/RuneStone'
mesh_path=folder+'/rune_stone_low'
if not assets.does_asset_exist(mesh_path):
    task=unreal.AssetImportTask()
    task.filename=str(source/'source/rune_stone_low.fbx')
    task.destination_path=folder
    task.automated=True
    task.save=True
    options=unreal.FbxImportUI()
    options.import_as_skeletal=False
    options.import_materials=False
    options.import_textures=False
    options.static_mesh_import_data.combine_meshes=True
    options.static_mesh_import_data.auto_generate_collision=False
    task.options=options
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    task.get_objects()
mesh=assets.load_asset(mesh_path)
if not isinstance(mesh,unreal.StaticMesh): raise RuntimeError('Runestone FBX import failed')
textures={}
for name in ('BaseColor','Normal','Roughness','Metallic','Emissive'):
    base='rune_stone_low_DefaultMaterial_'+name
    path=folder+'/'+base
    if not assets.does_asset_exist(path):
        task=unreal.AssetImportTask()
        task.filename=str(source/'textures'/(base+'.jpg'))
        task.destination_path=folder
        task.automated=True
        task.save=True
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        task.get_objects()
        tex=assets.load_asset(path)
        if not tex: raise RuntimeError('Missing imported texture '+name)
        tex.set_editor_property('lod_group',unreal.TextureGroup.TEXTUREGROUP_WORLD)
        tex.set_editor_property('max_texture_size',2048)
        if name in ('Normal','Roughness','Metallic'): tex.set_editor_property('srgb',False)
        if name=='Normal': tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP)
        assets.save_loaded_asset(tex)
    textures[name]=assets.load_asset(path)
material_path=folder+'/M_RuneStone'
if not assets.does_asset_exist(material_path):
    mat=unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_RuneStone',folder,unreal.Material,unreal.MaterialFactoryNew())
    for name,prop in [('BaseColor',unreal.MaterialProperty.MP_BASE_COLOR),('Normal',unreal.MaterialProperty.MP_NORMAL),
                      ('Roughness',unreal.MaterialProperty.MP_ROUGHNESS),('Metallic',unreal.MaterialProperty.MP_METALLIC),
                      ('Emissive',unreal.MaterialProperty.MP_EMISSIVE_COLOR)]:
        sample=unreal.MaterialEditingLibrary.create_material_expression(mat,unreal.MaterialExpressionTextureSample)
        sample.texture=textures[name]
        if name=='Normal': sample.sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
        if name in ('Roughness','Metallic'): sample.sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
        if name=='Emissive':
            strength=unreal.MaterialEditingLibrary.create_material_expression(mat,unreal.MaterialExpressionScalarParameter)
            strength.set_editor_property('parameter_name','RuneGlowStrength')
            strength.set_editor_property('default_value',1.5)
            multiply=unreal.MaterialEditingLibrary.create_material_expression(mat,unreal.MaterialExpressionMultiply)
            unreal.MaterialEditingLibrary.connect_material_expressions(sample,'RGB',multiply,'A')
            unreal.MaterialEditingLibrary.connect_material_expressions(strength,'',multiply,'B')
            unreal.MaterialEditingLibrary.connect_material_property(multiply,'',prop)
        else:
            unreal.MaterialEditingLibrary.connect_material_property(sample,'R' if name in ('Roughness','Metallic') else 'RGB',prop)
    unreal.MaterialEditingLibrary.recompile_material(mat)
    assets.save_loaded_asset(mat)
instance_path=folder+'/MI_RuneStone'
if not assets.does_asset_exist(instance_path):
    instance=unreal.AssetToolsHelpers.get_asset_tools().create_asset('MI_RuneStone',folder,unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
    unreal.MaterialEditingLibrary.set_material_instance_parent(instance,assets.load_asset(material_path))
    assets.save_loaded_asset(instance)
if not assets.get_metadata_tag(mesh,'RuneStoneMaterialV1'):
    mesh.set_editor_property('static_materials',[unreal.StaticMaterial(material_interface=assets.load_asset(instance_path))])
    assets.set_metadata_tag(mesh,'RuneStoneMaterialV1','processed')
    assets.save_loaded_asset(mesh)
bp_path='/Game/Blueprints/Encounter/BP_ShacklesRunestone'
cdo=unreal.get_default_object(assets.load_blueprint_class(bp_path))
current=cdo.get_editor_property('visual_mesh')
bp=assets.load_asset(bp_path)
initial_rune=current and current.get_path_name().startswith(mesh_path) and not assets.get_metadata_tag(bp,'DanciuRuneStoneV1')
if not current or current.get_path_name().startswith(('/Engine/BasicShapes/','/Game/Environment/Courtyard/wall_pillar')) or initial_rune:
    box=mesh.get_bounding_box()
    scale=200./max(.01,box.max.z-box.min.z)
    center=(box.min+box.max)*.5
    capsule=cdo.get_component_by_class(unreal.CapsuleComponent)
    ground=-capsule.get_unscaled_capsule_half_height()
    transform=unreal.Transform(location=unreal.Vector(-center.x*scale,-center.y*scale,ground-box.min.z*scale),
                               scale=unreal.Vector(scale,scale,scale))
    cdo.set_editor_property('visual_mesh',mesh)
    cdo.set_editor_property('visual_transform',transform)
    assets.set_metadata_tag(bp,'DanciuRuneStoneV1','processed')
    assets.save_asset(bp_path)
unreal.log('RUNE_STONE_INSTALLED')

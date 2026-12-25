"""Run against the isolated preview first. Preserves existing custom vendor models."""
from pathlib import Path
import unreal

assets=unreal.EditorAssetLibrary
destination='/Game/Characters/Quartermaster'
path=destination+'/Merchant'
if not assets.does_asset_exist(path):
    task=unreal.AssetImportTask()
    task.filename='D:/GameAssetLibrary/Licensed/Characters/MintMerchant/Merchant.fbx'
    task.destination_path=destination
    task.automated=True
    task.save=True
    options=unreal.FbxImportUI()
    options.import_as_skeletal=False
    options.import_materials=True
    options.import_textures=True
    options.static_mesh_import_data.combine_meshes=True
    options.static_mesh_import_data.auto_generate_collision=False
    task.options=options
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    task.get_objects()
mesh=assets.load_asset(path)
if not isinstance(mesh,unreal.StaticMesh): raise RuntimeError('Merchant import failed')
textures={}
for name in ('diffuse','normal','orm'):
    texture_path=destination+'/'+name
    if not assets.does_asset_exist(texture_path):
        task=unreal.AssetImportTask()
        task.filename='D:/GameAssetLibrary/Licensed/Characters/MintMerchant/'+name+'.png'
        task.destination_path=destination
        task.automated=True
        task.save=True
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        task.get_objects()
        texture=assets.load_asset(texture_path)
        if name!='diffuse': texture.set_editor_property('srgb',False)
        if name=='normal': texture.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP)
        assets.save_loaded_asset(texture)
    textures[name]=assets.load_asset(texture_path)
mat_path=destination+'/M_Merchant'
if not assets.does_asset_exist(mat_path):
    mat=unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_Merchant',destination,unreal.Material,unreal.MaterialFactoryNew())
    for name in textures:
        sample=unreal.MaterialEditingLibrary.create_material_expression(mat,unreal.MaterialExpressionTextureSample)
        sample.texture=textures[name]
        if name=='normal': sample.sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
        if name=='diffuse': unreal.MaterialEditingLibrary.connect_material_property(sample,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
        elif name=='normal': unreal.MaterialEditingLibrary.connect_material_property(sample,'RGB',unreal.MaterialProperty.MP_NORMAL)
        else:
            unreal.MaterialEditingLibrary.connect_material_property(sample,'R',unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
            unreal.MaterialEditingLibrary.connect_material_property(sample,'G',unreal.MaterialProperty.MP_ROUGHNESS)
            unreal.MaterialEditingLibrary.connect_material_property(sample,'B',unreal.MaterialProperty.MP_METALLIC)
    unreal.MaterialEditingLibrary.recompile_material(mat)
    assets.save_loaded_asset(mat)
if not mesh.get_material(0) or mesh.get_material(0).get_path_name().startswith('/Engine/'):
    mesh.set_editor_property('static_materials',[unreal.StaticMaterial(material_interface=assets.load_asset(mat_path))])
    assets.save_loaded_asset(mesh)
bp='/Game/Blueprints/Encounter/BP_EncounterVendor'
cdo=unreal.get_default_object(assets.load_blueprint_class(bp))
component=cdo.get_editor_property('vendor_mesh')
if not cdo.get_editor_property('visual_mesh') and component.static_mesh.get_path_name().startswith('/Engine/BasicShapes/'):
    box=mesh.get_bounding_box()
    height=box.max.z-box.min.z
    if height<=0: raise RuntimeError('Invalid merchant dimensions')
    scale=180./height
    center=(box.min+box.max)*.5
    component.set_static_mesh(mesh)
    component.set_editor_property('override_materials',[])
    component.set_relative_scale3d(unreal.Vector(scale,scale,scale))
    component.set_relative_location(unreal.Vector(-center.x*scale,-center.y*scale,-90-box.min.z*scale),False,False)
    cdo.set_editor_property('visual_mesh',mesh)
    cdo.set_editor_property('visual_transform',component.get_relative_transform())
    assets.save_asset(bp)
unreal.log('MERCHANT_INSTALLED: '+str(mesh.get_material(0))+'; static model with original plinth; vendor mechanics unchanged')

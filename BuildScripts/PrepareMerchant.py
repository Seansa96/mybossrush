"""Blender background conversion; original CC0 GLB is never modified."""
from pathlib import Path
import bpy

folder=Path('D:/GameAssetLibrary/Licensed/Characters/MintMerchant')
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(folder/'Merchant.glb'))
meshes=[o for o in bpy.context.scene.objects if o.type=='MESH']
if not meshes: raise RuntimeError('No merchant geometry')
for image in bpy.data.images:
    if image.type=='IMAGE' and image.size[0]:
        image.filepath_raw=str(folder/(image.name.split('.')[0]+'.png'))
        image.file_format='PNG'
        image.save()
bpy.ops.object.select_all(action='DESELECT')
for mesh in meshes: mesh.select_set(True)
bpy.context.view_layer.objects.active=meshes[0]
bpy.ops.export_scene.fbx(filepath=str(folder/'Merchant.fbx'),use_selection=True,
    object_types={'MESH'},axis_forward='-Y',axis_up='Z',path_mode='COPY',embed_textures=True)
print('MERCHANT_CONVERTED',len(meshes))

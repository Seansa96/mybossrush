"""Import approved equipment artwork, replacing only missing or stock placeholder icons."""
import os
from pathlib import Path
import unreal

source=Path(os.environ.get('EQUIPMENT_ICONS','D:/GameAssetLibrary/OriginalArt/EquipmentIcons'))
assets=unreal.EditorAssetLibrary
folder='/Game/UI/Icons/Equipment'
items=('TrainingSword','IronSword','ChampionBlade','VanguardChest','SwiftBoots')
pending=[]
for name in items:
    definition=assets.load_asset('/Game/Testing/DA_'+name)
    if not definition: raise RuntimeError('Missing gear definition '+name)
    base='T_Gear_'+name
    path=folder+'/'+base
    if not assets.does_asset_exist(path):
        filename=source/(base+'.png')
        if not filename.is_file(): raise RuntimeError('Missing artwork '+str(filename))
        task=unreal.AssetImportTask()
        task.filename=str(filename)
        task.destination_path=folder
        task.automated=True
        task.save=True
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        task.get_objects()
        texture=assets.load_asset(path)
        if not isinstance(texture,unreal.Texture2D): raise RuntimeError('Import failed '+path)
        texture.set_editor_property('lod_group',unreal.TextureGroup.TEXTUREGROUP_UI)
        texture.set_editor_property('max_texture_size',256)
        assets.save_loaded_asset(texture,only_if_is_dirty=False)
    texture=assets.load_asset(path)
    if not isinstance(texture,unreal.Texture2D): raise RuntimeError(path)
    old=definition.get_editor_property('icon')
    if not old or old.get_path_name().startswith('/Game/UI/Icons/Ravenmore/'):
        pending.append((definition,texture))
for definition,texture in pending:
    definition.set_editor_property('icon',texture)
    if not assets.save_loaded_asset(definition,only_if_is_dirty=False): raise RuntimeError(definition.get_name())
unreal.log('EQUIPMENT_ICONS_INSTALLED: '+str(len(pending)))

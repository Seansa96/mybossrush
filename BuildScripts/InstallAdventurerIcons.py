"""Import the approved full-bleed artwork, replacing only the original placeholders."""
import os
from pathlib import Path
import unreal

source = Path(os.environ['ADVENTURER_ICONS'])
assets = unreal.EditorAssetLibrary
folder = '/Game/UI/Icons/Adventurer'
updates = []
for name in ('Strike', 'Flourish', 'Rend', 'Interrupt', 'Dash', 'Defense', 'Poise', 'Rage'):
    definition = assets.load_asset('/Game/Testing/DA_' + ('' if name == 'Dash' else 'Adventurers') + name)
    base = 'T_Adventurer_' + name
    path = folder + '/' + base
    if not assets.does_asset_exist(path):
        task = unreal.AssetImportTask()
        task.filename = str(source / (base + '.png'))
        task.destination_path = folder
        task.automated = True
        task.save = True
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        task.get_objects()
        texture = assets.load_asset(path)
        texture.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
        texture.set_editor_property('max_texture_size', 256)
        if not assets.save_loaded_asset(texture, only_if_is_dirty=False):
            raise RuntimeError(path)
    icon = assets.load_asset(path)
    if not isinstance(icon, unreal.Texture2D):
        raise RuntimeError(path)
    old = definition.get_editor_property('icon')
    if not old or old.get_path_name().startswith('/Game/UI/Icons/Ravenmore/'):
        updates.append((definition, icon))

for definition, icon in updates:
    definition.set_editor_property('icon', icon)
    if not assets.save_loaded_asset(definition, only_if_is_dirty=False):
        raise RuntimeError(definition.get_name())
unreal.log('ADVENTURER_ICONS_INSTALLED: ' + str(len(updates)))

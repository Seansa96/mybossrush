"""Import the Arcane Mage ability icons under /Game/UI/Icons/Mage and wire them to /Game/Mage/Abilities/DA_Mage_*.

Idempotent: only imports missing textures and assigns icons to Mage DataAssets that don't already have
a custom icon (i.e. missing or still using a placeholder Adventurer/Ravenmore icon).
"""
import os
from pathlib import Path
import unreal

DEFAULT_SOURCE = Path(os.environ.get('MAGE_ICONS', r'D:/GameAssetLibrary/OriginalArt/MageIcons'))
FOLDER = '/Game/UI/Icons/Mage'
ABILITIES_FOLDER = '/Game/Mage/Abilities'

ICON_NAMES = (
    'ArcaneBlast',
    'ArcaneMissiles',
    'ArcanePulse',
    'ArcaneWrath',
    'Spellsteal',
    'Blink',
    'ArcaneWard',
    'Evocation',
    'StolenSoulBolt',
    'StolenEternalRage',
    'StolenArcaneSurge',
)


def is_placeholder_icon(icon_obj) -> bool:
    if not icon_obj:
        return True
    path = icon_obj.get_path_name()
    return path.startswith('/Game/UI/Icons/Adventurer/') or path.startswith('/Game/UI/Icons/Ravenmore/')


def main():
    assets = unreal.EditorAssetLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    if not assets.does_directory_exist(FOLDER):
        assets.make_directory(FOLDER)

    updated = 0
    imported = 0
    for name in ICON_NAMES:
        da_path = f'{ABILITIES_FOLDER}/DA_Mage_{name}'
        definition = assets.load_asset(da_path)
        if not definition:
            raise RuntimeError(f'Missing Mage ability DataAsset: {da_path}')

        tex_name = f'T_Mage_{name}'
        tex_path = f'{FOLDER}/{tex_name}'
        if not assets.does_asset_exist(tex_path):
            png_path = DEFAULT_SOURCE / f'{tex_name}.png'
            if not png_path.is_file():
                raise RuntimeError(f'Missing artwork file: {png_path}')
            task = unreal.AssetImportTask()
            task.filename = str(png_path)
            task.destination_path = FOLDER
            task.automated = True
            task.save = True
            tools.import_asset_tasks([task])
            task.get_objects()
            texture = assets.load_asset(tex_path)
            if not isinstance(texture, unreal.Texture2D):
                raise RuntimeError(f'Import failed for {tex_path}')
            texture.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
            texture.set_editor_property('max_texture_size', 256)
            if not assets.save_loaded_asset(texture, only_if_is_dirty=False):
                raise RuntimeError(f'Failed to save {tex_path}')
            imported += 1

        icon = assets.load_asset(tex_path)
        if not isinstance(icon, unreal.Texture2D):
            raise RuntimeError(f'Expected Texture2D at {tex_path}')

        old_icon = definition.get_editor_property('icon')
        if is_placeholder_icon(old_icon):
            definition.set_editor_property('icon', icon)
            if not assets.save_loaded_asset(definition, only_if_is_dirty=False):
                raise RuntimeError(f'Failed to save {da_path}')
            updated += 1

    unreal.log(f'MAGE_ICONS_INSTALLED imported={imported} updated={updated} source={DEFAULT_SOURCE}')


if __name__ == '__main__':
    main()

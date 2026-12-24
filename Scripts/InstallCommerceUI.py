"""Focused, repeatable installer. Run through UnrealEditor-Cmd after compiling the C++ changes."""
import hashlib
import os
import shutil
from pathlib import Path
import unreal


assets = unreal.EditorAssetLibrary
root = Path(os.environ.get('MYBOSSRUSH_ASSET_LIBRARY', 'D:/GameAssetLibrary'))
pack = root / 'Licensed/UI/RavenmoreFantasyIcons'
if hashlib.sha256((pack / 'FantasyIcons.zip').read_bytes()).hexdigest().upper() != '17F8328420CFCB28780BB632E5D2F26C32722E31B5F7568C353544BD8A86999C':
    raise RuntimeError('Unexpected icon archive; run SetupCommerceIcons.ps1 and audit changed sources')
icons = {
    'Sword': 'sword.png', 'SwordGold': 'sword2.png', 'WoodSword': 'woodSword.png',
    'Dagger': 'dagger.png', 'Boots': 'Boots.png', 'Shield': 'shield.png',
    'Rage': 'axeDouble.png', 'Poise': 'helmet.png', 'Interrupt': 'hammer.png',
    'Armor': 'armor.png',
}
destination = '/Game/UI/Icons/Ravenmore'
tasks = []
new_icons = []
for name, filename in icons.items():
    path = destination + '/T_UI_' + name
    source = pack / 'Files/Icon Pack/128x128' / filename
    if not source.is_file():
        raise RuntimeError('Missing licensed icon ' + str(source))
    if not assets.does_asset_exist(path):
        # UE 5.2 Interchange can ignore destination_name; use a matching source basename.
        staged = Path(unreal.Paths.project_intermediate_dir()) / 'CommerceIcons' / ('T_UI_' + name + '.png')
        staged.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, staged)
        task = unreal.AssetImportTask()
        task.filename = str(staged)
        task.destination_path = destination
        task.destination_name = 'T_UI_' + name
        task.automated = True
        task.replace_existing = False
        task.save = True
        tasks.append(task)
        new_icons.append(path)
if tasks:
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for task in tasks:
        task.get_objects()  # Wait for Interchange before loading or assigning the textures.
for path in new_icons:
    texture = assets.load_asset(path)
    if not isinstance(texture, unreal.Texture2D):
        raise RuntimeError('Icon import failed ' + path)
    texture.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
    assets.save_loaded_asset(texture)

if not unreal.EncounterAnimAssetBuilder.build_commerce_ui_assets():
    raise RuntimeError('Commerce widget builder failed')

ability_icons = {
    'DA_AdventurersStrike': 'Sword', 'DA_AdventurersFlourish': 'SwordGold',
    'DA_AdventurersRend': 'Dagger', 'DA_AdventurersInterrupt': 'Interrupt',
    'DA_Dash': 'Boots', 'DA_AdventurersDefense': 'Shield',
    'DA_AdventurersPoise': 'Poise', 'DA_AdventurersRage': 'Rage',
}
gear_icons = {'DA_TrainingSword': 'WoodSword', 'DA_IronSword': 'Sword',
              'DA_ChampionBlade': 'SwordGold', 'DA_VanguardChest': 'Armor', 'DA_SwiftBoots': 'Boots'}
for name, icon in {**ability_icons, **gear_icons}.items():
    definition = assets.load_asset('/Game/Testing/' + name)
    if not definition:
        unreal.log_warning('Skipped missing authored definition ' + name)
        continue
    tag = 'CommerceUIV1_Icon'
    if not assets.get_metadata_tag(definition, tag):
        if not definition.get_editor_property('icon'):
            definition.set_editor_property('icon', assets.load_asset(destination + '/T_UI_' + icon))
        assets.set_metadata_tag(definition, tag, 'processed')
        assets.save_loaded_asset(definition, only_if_is_dirty=False)

entry_class = assets.load_blueprint_class('/Game/UI/WBP_MenuEntry')
menus = [('inventory_widget_class', 'WBP_InventoryMenu', 'WBP_InventoryMenu_Icons'),
         ('vendor_widget_class', 'WBP_VendorMenu', 'WBP_VendorMenu_Grid'),
         ('ability_tree_widget_class', 'WBP_AbilityTree', 'WBP_AbilityTree_Icons')]
hud_bp = assets.load_asset('/Game/Blueprints/Encounter/BP_EncounterHUD')
hud = unreal.get_default_object(assets.load_blueprint_class('/Game/Blueprints/Encounter/BP_EncounterHUD'))
for field, old, new in menus:
    bp = assets.load_asset('/Game/UI/' + new)
    cls = assets.load_blueprint_class('/Game/UI/' + new)
    cdo = unreal.get_default_object(cls)
    if not assets.get_metadata_tag(bp, 'CommerceUIV1_Entry'):
        if not cdo.get_editor_property('entry_widget_class'):
            cdo.set_editor_property('entry_widget_class', entry_class)
        assets.set_metadata_tag(bp, 'CommerceUIV1_Entry', 'processed')
        assets.save_loaded_asset(bp, only_if_is_dirty=False)
    current = hud.get_editor_property(field)
    tag = 'CommerceUIV1_' + field
    if not assets.get_metadata_tag(hud_bp, tag):
        if not current or current.get_path_name() == '/Game/UI/' + old + '.' + old + '_C':
            hud.set_editor_property(field, cls)
        else:
            unreal.log('Preserved custom HUD menu class: ' + field)
        assets.set_metadata_tag(hud_bp, tag, 'processed')
assets.save_loaded_asset(hud_bp, only_if_is_dirty=False)
unreal.log('COMMERCE_UI_INSTALLED: original UMG trees and custom icons preserved; WoW assets untouched')

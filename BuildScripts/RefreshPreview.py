"""Run inside the disposable project. Reapply installers without replacing authored maps."""
import os
from pathlib import Path
import runpy
import shutil
import unreal

source=Path(os.environ['MYBOSSRUSH_SOURCE_PROJECT'])
preview=Path(unreal.Paths.project_dir()).resolve()
if preview==source.resolve():
    raise RuntimeError('RefreshPreview must run against the disposable project')
icons=source/'Content/UI/Icons/Adventurer'
target=preview/'Content/UI/Icons/Adventurer'
target.mkdir(parents=True,exist_ok=True)
for asset in icons.glob('*.uasset'):
    if not (target/asset.name).exists():
        shutil.copy2(asset,target/asset.name)
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(['/Game/UI/Icons/Adventurer'],True)
os.environ.setdefault('ADVENTURER_ICONS',str(source/'Saved/UnusedIconSources'))
equipment_source=source/'Content/UI/Icons/Equipment'
equipment_target=preview/'Content/UI/Icons/Equipment'
equipment_target.mkdir(parents=True,exist_ok=True)
for asset in equipment_source.glob('*.uasset'):
    if not (equipment_target/asset.name).exists():
        shutil.copy2(asset,equipment_target/asset.name)
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(['/Game/UI/Icons/Equipment'],True)
for name in ['InstallAdventurerIcons.py','InstallEquipmentIcons.py','InstallSevarogPresentation.py','InstallRuneStone.py','InstallMerchant.py']:
    runpy.run_path(str(source/'BuildScripts'/name))
assets=unreal.EditorAssetLibrary
for name in ['Strike','Flourish','Rend','Interrupt','Dash','Defense','Poise','Rage']:
    definition=assets.load_asset('/Game/Testing/DA_'+('' if name=='Dash' else 'Adventurers')+name)
    icon=definition.get_editor_property('icon')
    if not icon or not icon.get_path_name().startswith('/Game/UI/Icons/Adventurer/'):
        raise RuntimeError('Preview icon not configured: '+name)
for path in ['/Game/Blueprints/Encounter/BP_EncounterVendor','/Game/Blueprints/Encounter/BP_ShacklesRunestone']:
    cdo=unreal.get_default_object(assets.load_blueprint_class(path))
    if not cdo.get_editor_property('visual_mesh'):
        raise RuntimeError('Missing persistent visual: '+path)
unreal.log('PREVIEW_REFRESHED')

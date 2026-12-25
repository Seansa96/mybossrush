"""Unreal integration check for the disposable verification project only."""
import hashlib
import importlib.util
from pathlib import Path
import unreal


assets = unreal.EditorAssetLibrary
source_project = Path(__file__).resolve().parents[2]
project = Path(unreal.Paths.project_dir()).resolve()
if project == source_project or project.name != 'FreePresentationVerification':
    raise RuntimeError('Run this preservation probe only in the disposable verification project')
legacy = ['WBP_VendorMenu', 'WBP_InventoryMenu', 'WBP_AbilityTree']
for name in legacy:
    relative = Path('Content/UI') / (name + '.uasset')
    assert hashlib.sha256((source_project / relative).read_bytes()).digest() == hashlib.sha256((project / relative).read_bytes()).digest(), 'Legacy UMG layout changed: ' + name

strike = assets.load_asset('/Game/Testing/DA_AdventurersStrike')
entry_bp = assets.load_asset('/Game/UI/WBP_MenuEntry')
entry = unreal.get_default_object(assets.load_blueprint_class('/Game/UI/WBP_MenuEntry'))
icon = strike.get_editor_property('icon')
width = entry.get_editor_property('tooltip_width')
try:
    strike.set_editor_property('icon', None)
    entry.set_editor_property('tooltip_width', 347.0)
    assets.save_loaded_asset(strike, only_if_is_dirty=False)
    assets.save_loaded_asset(entry_bp, only_if_is_dirty=False)
    layout_paths = [project / 'Content/UI' / (name + '.uasset') for name in
                    ['WBP_MenuEntry', 'WBP_VendorMenu_Grid', 'WBP_InventoryMenu_Icons', 'WBP_AbilityTree_Icons']]
    hashes = [hashlib.sha256(path.read_bytes()).digest() for path in layout_paths]
    spec = importlib.util.spec_from_file_location('commerce_installer', source_project / 'BuildScripts/InstallCommerceUI.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    assert strike.get_editor_property('icon') is None, 'Intentional icon clear was overwritten'
    assert abs(entry.get_editor_property('tooltip_width') - 347.0) < .001, 'Custom tooltip width was overwritten'
    assert hashes == [hashlib.sha256(path.read_bytes()).digest() for path in layout_paths], 'Existing widget assets were rewritten'
finally:
    strike.set_editor_property('icon', icon)
    entry.set_editor_property('tooltip_width', width)
    assets.save_loaded_asset(strike, only_if_is_dirty=False)
    assets.save_loaded_asset(entry_bp, only_if_is_dirty=False)
unreal.log('COMMERCE_PRESERVATION_VERIFIED: legacy layouts, authored trees, custom style and deliberate icon clears preserved')

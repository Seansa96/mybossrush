"""Run with UnrealEditor-Cmd -ExecutePythonScript after staging the supplied FBX."""
from pathlib import Path
import unreal as u
import zipfile

folder = '/Game/InfernalLord'
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
source = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())) / 'DemonSource/FBX/infernal_demon_lord.fbx'
fresh = not assets.list_assets(folder)
if fresh:
    if not source.exists():
        with zipfile.ZipFile(Path.home() / 'Downloads/Boss_Demo_Pack.zip') as pack:
            for name in ('FBX/infernal_demon_lord.fbx', 'LICENSE.txt', 'README.txt'):
                pack.extract(name, source.parents[1])
    task = u.AssetImportTask()
    task.filename = str(source)
    task.destination_path = folder
    task.automated = True
    task.save = True
    options = u.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = u.FBXImportType.FBXIT_SKELETAL_MESH
    options.import_as_skeletal = True
    options.import_mesh = True
    options.import_animations = True
    options.import_materials = True
    options.import_textures = True
    options.anim_sequence_import_data.set_editor_property('use_default_sample_rate', True)
    task.options = options
    tools.import_asset_tasks([task])
    task.get_objects()
    assets.save_directory(folder, only_if_is_dirty=False)
for path in assets.list_assets(folder):
    obj = assets.load_asset(path)
    if fresh and isinstance(obj, u.AnimSequence) and path.split('.')[0].endswith('_run') and not obj.get_editor_property('force_root_lock'):
        obj.set_editor_property('force_root_lock', True)
        assets.save_loaded_asset(obj)
    u.log('DEMON_ASSET %s %s' % (obj.get_class().get_name(), path))
assert len(assets.list_assets(folder)) >= 21
if not assets.does_asset_exist(folder + '/BP_InfernalLord'):
    factory = u.BlueprintFactory()
    factory.set_editor_property('parent_class', u.InfernalLord)
    bp = tools.create_asset('BP_InfernalLord', folder, u.Blueprint, factory)
    assets.save_loaded_asset(bp)
assert assets.load_blueprint_class(folder + '/BP_InfernalLord')
u.log('INFERNAL_INSTALLED')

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
bp_cls = assets.load_blueprint_class(folder + '/BP_InfernalLord')
assert bp_cls
cdo = u.get_default_object(bp_cls)
sk = assets.load_asset(folder + '/infernal_demon_lord')
changed = False
if sk and not cdo.get_editor_property('boss_skeletal_mesh'):
    cdo.set_editor_property('boss_skeletal_mesh', sk)
    mesh_comp = cdo.get_editor_property('boss_mesh')
    if mesh_comp:
        mesh_comp.set_skeletal_mesh(sk)
    changed = True
scale = cdo.get_editor_property('mesh_relative_scale')
if scale.x <= 2.0 and scale.y <= 2.0 and scale.z <= 2.0:
    cdo.set_editor_property('mesh_relative_scale', u.Vector(95.0, 95.0, 95.0))
    mesh_comp = cdo.get_editor_property('boss_mesh')
    if mesh_comp:
        mesh_comp.set_relative_scale3d(u.Vector(95.0, 95.0, 95.0))
    changed = True
if changed:
    assets.save_asset(folder + '/BP_InfernalLord', only_if_is_dirty=False)
u.log('INFERNAL_INSTALLED')

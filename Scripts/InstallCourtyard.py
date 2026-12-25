"""Run against the disposable preview project. Only adds missing, named courtyard dressing."""
from pathlib import Path
import os
import unreal

assets = unreal.EditorAssetLibrary
level = unreal.EditorLevelLibrary
root = Path(os.environ.get('MYBOSSRUSH_ASSET_LIBRARY', 'D:/GameAssetLibrary'))
source = root / 'Licensed/Environment/KenneyCastle/Files/Models/FBX format'
destination = '/Game/Environment/Courtyard'
palette_path = destination + '/colormap'
new_palette = not assets.does_asset_exist(palette_path)
if new_palette:
    task = unreal.AssetImportTask()
    task.filename = str(source / 'Textures/colormap.png')
    task.destination_path = destination
    task.destination_name = 'colormap'
    task.automated = True
    task.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    task.get_objects()
palette = assets.load_asset(palette_path) or assets.load_asset(destination + '/colormap')
if not palette:
    raise RuntimeError('Missing castle palette')
if new_palette:
    palette.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
    assets.save_loaded_asset(palette)
material_path = destination + '/M_CastlePalette'
created_material = not assets.does_asset_exist(material_path)
if created_material:
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_CastlePalette', destination, unreal.Material, unreal.MaterialFactoryNew())
    sample = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionTextureSample)
    sample.texture = palette
    unreal.MaterialEditingLibrary.connect_material_property(sample, 'RGB', unreal.MaterialProperty.MP_BASE_COLOR)
    rough = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionConstant)
    rough.r = .9
    unreal.MaterialEditingLibrary.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    unreal.MaterialEditingLibrary.recompile_material(mat)
    assets.save_loaded_asset(mat)
material = assets.load_asset(material_path)
paving_path = destination + '/M_CourtyardPaving'
if not assets.does_asset_exist(paving_path):
    paving = unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_CourtyardPaving', destination, unreal.Material, unreal.MaterialFactoryNew())
    uv = unreal.MaterialEditingLibrary.create_material_expression(paving, unreal.MaterialExpressionTextureCoordinate)
    uv.u_tiling = 18
    uv.v_tiling = 18
    for suffix, prop in [('D', unreal.MaterialProperty.MP_BASE_COLOR), ('N', unreal.MaterialProperty.MP_NORMAL)]:
        sample = unreal.MaterialEditingLibrary.create_material_expression(paving, unreal.MaterialExpressionTextureSample)
        sample.texture = assets.load_asset('/Game/StarterContent/Textures/T_CobbleStone_Smooth_' + suffix)
        if suffix == 'N': sample.sampler_type = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
        unreal.MaterialEditingLibrary.connect_material_expressions(uv, '', sample, 'Coordinates')
        unreal.MaterialEditingLibrary.connect_material_property(sample, 'RGB', prop)
    unreal.MaterialEditingLibrary.recompile_material(paving)
    assets.save_loaded_asset(paving)
names = ['wall', 'wall-pillar', 'tower-square-top', 'flag-banner-long',
         'tree-large', 'tree-small', 'rocks-large', 'tree-log', 'ground-hills']
meshes = {}
for name in names:
    path = destination + '/' + name.replace('-', '_')
    new_mesh = not assets.does_asset_exist(path)
    if new_mesh:
        task = unreal.AssetImportTask()
        task.filename = str(source / (name + '.fbx'))
        task.destination_path = destination
        task.destination_name = name.replace('-', '_')
        task.automated = True
        task.save = True
        options = unreal.FbxImportUI()
        options.import_mesh = True
        options.import_materials = True
        options.import_textures = True
        options.import_as_skeletal = False
        options.static_mesh_import_data.combine_meshes = True
        options.static_mesh_import_data.auto_generate_collision = False
        task.options = options
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        task.get_objects()
    mesh = assets.load_asset(path)
    if not isinstance(mesh, unreal.StaticMesh):
        raise RuntimeError('Missing imported mesh ' + path)
    meshes[name] = mesh
    if new_mesh or created_material:
        for index in range(len(mesh.get_editor_property('static_materials'))):
            mesh.set_material(index, material)
        assets.save_loaded_asset(mesh)

if not level.load_level('/Game/Testing/Encounter'):
    raise RuntimeError('Encounter level unavailable')
existing = {a.get_actor_label(): a for a in level.get_all_level_actors()}

def place(label, mesh, center, size, yaw=0, collision=False):
    label = 'Courtyard_' + label
    if label in existing:
        return existing[label]
    box = mesh.get_bounding_box()
    extent = box.max - box.min
    pivot = (box.max + box.min) * .5
    scale = unreal.Vector(size[0] / max(extent.x, .01), size[1] / max(extent.y, .01), size[2] / max(extent.z, .01))
    rotation = unreal.Rotator(pitch=0, yaw=yaw, roll=0)
    offset = unreal.MathLibrary.transform_direction(unreal.Transform(rotation=rotation), pivot * scale)
    actor = level.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*center) - offset, rotation)
    actor.set_actor_label(label)
    actor.set_folder_path('Courtyard/Dressing')
    component = actor.static_mesh_component
    component.set_static_mesh(mesh)
    component.set_collision_profile_name('BlockAll' if collision else 'NoCollision')
    actor.set_actor_scale3d(scale)
    existing[label] = actor
    return actor

wall = meshes['wall']
# New walls are outside the original collision boundaries, never inside the playable floor.
for side in (-1, 1):
    for i in range(6):
        place('ArenaWall_%s_%s' % (side, i), wall, (-1250+i*500, side*1580, 350), (500,100,700), collision=True)
    for i in range(3):
        place('East_%s_%s' % (side, i), wall, (1580, side*(250+i*500),350),(500,100,700),90,True)
        place('West_%s_%s' % (side, i), wall, (-1580,side*(470+i*420),350),(420,100,700),90,True)
    place('LobbySide_%s' % side,wall,(-2150,side*680,350),(1300,100,700),collision=True)
place('LobbyBack',wall,(-2780,0,350),(1400,100,700),90,True)
for x,y in [(1580,1580),(1580,-1580),(-1580,1580),(-1580,-1580),(-2780,680),(-2780,-680)]:
    place('Tower_%s_%s' % (x,y),meshes['tower-square-top'],(x,y,450),(420,420,900))
for side in (-1,1):
    place('GatewayPillar_%s'%side,meshes['wall-pillar'],(-1540,side*300,360),(120,120,720))
    place('GateBanner_%s'%side,meshes['flag-banner-long'],(-1460,side*360,500),(30,140,250),90)
    for i in range(5):
        place('Tree_%s_%s'%(side,i),meshes['tree-large'],(-2600+i*1050,side*2200,650),(700,700,1300))
    place('RockBank_%s'%side,meshes['rocks-large'],(800,side*2050,100),(1500,700,350))
# Terrain fills the distant horizon rather than ending at the arena slab.
cube = assets.load_asset('/Engine/BasicShapes/Cube')
terrain = place('HorizonGround',cube,(0,0,-160),(60000,60000,100))
if terrain.static_mesh_component.get_material(0).get_name() in ('WorldGridMaterial', 'BasicShapeMaterial'):
    grass = assets.load_asset('/Game/StarterContent/Materials/M_Ground_Grass')
    if grass: terrain.static_mesh_component.set_material(0, grass)
for label in ('Arena floor', 'Lobby floor'):
    actor = existing.get(label)
    if actor:
        current = actor.static_mesh_component.get_material(0)
        if not current or current.get_name() in ('WorldGridMaterial', 'BasicShapeMaterial', 'DefaultMaterial', 'M_CobbleStone_Smooth'):
            stone = assets.load_asset(paving_path)
            if stone: actor.static_mesh_component.set_material(0, stone)
place('GateLintel',wall,(-1540,0,730),(700,140,140),90)
for side in (-1,1):
    place('DistantHills_%s'%side,meshes['ground-hills'],(side*12000,7000,-200),(18000,18000,2800))
    place('SupplyTimber_%s'%side,meshes['tree-log'],(-2400,side*420,35),(300,80,70))
place('QuartermasterBanner',meshes['flag-banner-long'],(-2100,-600,400),(35,180,300),90)
place('QuartermasterBackdrop',wall,(-2100,-610,220),(600,80,440))
level.save_current_level()
unreal.log('COURTYARD_READY: original encounter floor, gate, collision and gameplay retained')

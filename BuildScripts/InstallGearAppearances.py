"""Idempotent installer for the 5 starter UGearAppearanceDefinition assets and their wiring onto Content/Testing/DA_*."""
import unreal

assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
folder = '/Game/Gear/Appearances'

sword_mesh = assets.load_asset('/Game/ThirdParty/MirZAD_ArmingSword/SM_KnightArmingSword')
chest_mesh = assets.load_asset('/Game/StarterContent/Shapes/Shape_Cube')
boot_mesh = assets.load_asset('/Game/StarterContent/Shapes/Shape_Cylinder')

mat_steel = assets.load_asset('/Game/StarterContent/Materials/M_Metal_Burnished_Steel')
mat_gold = assets.load_asset('/Game/StarterContent/Materials/M_Metal_Gold')
mat_chrome = assets.load_asset('/Game/StarterContent/Materials/M_Metal_Chrome')

if not sword_mesh or not chest_mesh or not boot_mesh:
    raise RuntimeError('Missing required static meshes for gear appearances')


def make_attachment(mesh, socket_name, loc, rot, scale, material=None):
    att = unreal.GearMeshAttachment()
    att.set_editor_property('mesh', mesh)
    att.set_editor_property('attach_socket', socket_name)
    att.set_editor_property('relative_location', unreal.Vector(*loc))
    att.set_editor_property('relative_rotation', unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]))
    att.set_editor_property('relative_scale', unreal.Vector(*scale))
    if material:
        att.set_editor_property('material_overrides', [material])
    att.set_editor_property('cast_shadow', True)
    return att


def load_or_create_appearance(asset_name, display_name, slot_enum, attachments):
    pkg_path = f'{folder}/{asset_name}'
    existing = assets.load_asset(pkg_path)
    if existing:
        return existing

    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.GearAppearanceDefinition)
    created = tools.create_asset(asset_name, folder, unreal.GearAppearanceDefinition, factory)
    if not created:
        raise RuntimeError(f'Failed to create {pkg_path}')

    created.set_editor_property('display_name', display_name)
    created.set_editor_property('appearance_slot', slot_enum)
    created.set_editor_property('attachments', attachments)
    if not assets.save_loaded_asset(created, only_if_is_dirty=False):
        raise RuntimeError(f'Failed to save {pkg_path}')
    return created


app_training = load_or_create_appearance(
    'DA_App_TrainingSword', 'Training Sword', unreal.GearSlot.WEAPON,
    [make_attachment(sword_mesh, 'hand_r', (-7.5, 2.5, 1.0), (-12.0, 0.0, 0.0), (0.80, 0.80, 0.80), None)]
)
app_iron = load_or_create_appearance(
    'DA_App_IronSword', 'Iron Sword', unreal.GearSlot.WEAPON,
    [make_attachment(sword_mesh, 'hand_r', (-7.5, 2.5, 1.0), (-12.0, 0.0, 0.0), (0.94, 0.94, 0.94), mat_steel)]
)
app_champion = load_or_create_appearance(
    'DA_App_ChampionBlade', 'Champion Blade', unreal.GearSlot.WEAPON,
    [make_attachment(sword_mesh, 'hand_r', (-7.5, 2.5, 1.0), (-12.0, 0.0, 0.0), (1.14, 1.14, 1.14), mat_gold)]
)
app_chest = load_or_create_appearance(
    'DA_App_VanguardChest', 'Vanguard Chestplate', unreal.GearSlot.CHEST,
    [make_attachment(chest_mesh, 'spine_03', (2.0, 0.0, -14.0), (0.0, 0.0, 0.0), (0.28, 0.34, 0.36), mat_steel)]
)
app_boots = load_or_create_appearance(
    'DA_App_SwiftBoots', 'Swift Boots', unreal.GearSlot.BOOTS,
    [
        make_attachment(boot_mesh, 'foot_l', (2.0, 0.0, -4.0), (0.0, 0.0, 0.0), (0.18, 0.14, 0.14), mat_chrome),
        make_attachment(boot_mesh, 'foot_r', (2.0, 0.0, -4.0), (0.0, 0.0, 0.0), (0.18, 0.14, 0.14), mat_chrome),
    ]
)

wiring = [
    ('/Game/Testing/DA_TrainingSword', app_training, 0),
    ('/Game/Testing/DA_IronSword', app_iron, 40),
    ('/Game/Testing/DA_ChampionBlade', app_champion, 110),
    ('/Game/Testing/DA_VanguardChest', app_chest, 55),
    ('/Game/Testing/DA_SwiftBoots', app_boots, 50),
]

wired_count = 0
for item_path, app_asset, default_cost in wiring:
    item = assets.load_asset(item_path)
    if not item:
        raise RuntimeError(f'Missing gear item DataAsset: {item_path}')
    changed = False
    if not item.get_editor_property('appearance'):
        item.set_editor_property('appearance', app_asset)
        changed = True
    if item.get_editor_property('default_vendor_gold_cost') == 0 and default_cost > 0:
        item.set_editor_property('default_vendor_gold_cost', default_cost)
        changed = True
    if changed:
        if not assets.save_loaded_asset(item, only_if_is_dirty=False):
            raise RuntimeError(f'Failed to save {item_path}')
        wired_count += 1

unreal.log(f'GEAR_APPEARANCES_INSTALLED wired={wired_count}')

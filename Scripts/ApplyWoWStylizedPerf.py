"""Idempotent WoW-stylized lighting, shadow culling, draw-distance, and texture-cap pass for /Game/Testing/Encounter."""
import unreal

assets = unreal.EditorAssetLibrary
level = unreal.EditorLevelLibrary

if not level.load_level('/Game/Testing/Encounter'):
    raise RuntimeError('Failed to load /Game/Testing/Encounter')

actors = level.get_all_level_actors()
by_label = {a.get_actor_label(): a for a in actors}

# 1. Ensure a clean stylized SkyLight exists so shadows stay bright/readable without Lumen GI.
sky_label = 'Courtyard_SkyLight'
if sky_label not in by_label:
    sky = level.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 1200), unreal.Rotator(0, 0, 0))
    sky.set_actor_label(sky_label)
    sky.set_folder_path('Courtyard/Lighting')
    comp = sky.light_component
    comp.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
    cubemap = assets.load_asset('/Engine/MapTemplates/Sky/DaylightAmbientCubemap')
    if cubemap:
        comp.set_editor_property('source_type', unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
        comp.set_editor_property('cubemap', cubemap)
    comp.set_editor_property('intensity', 1.35)
    comp.set_editor_property('lower_hemisphere_is_black', True)
    comp.set_editor_property('lower_hemisphere_color', unreal.LinearColor(0.24, 0.27, 0.34, 1.0))
    comp.set_editor_property('cast_shadows', False)
    comp.set_editor_property('real_time_capture', False)
    by_label[sky_label] = sky
    unreal.log('Added stylized Courtyard_SkyLight (SLS_SPECIFIED_CUBEMAP, no Lumen required)')

# 2. Tune DirectionalLight for fast, crisp 2-cascade CSM covering the playable courtyard.
dir_light = by_label.get('DirectionalLight')
if dir_light:
    dl = dir_light.get_component_by_class(unreal.DirectionalLightComponent)
    if dl:
        dl.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
        dl.set_editor_property('dynamic_shadow_distance_movable_light', 3800.0)
        dl.set_editor_property('dynamic_shadow_cascades', 2)
        dl.set_editor_property('cascade_distribution_exponent', 2.0)
        dl.set_editor_property('use_ray_traced_distance_field_shadows', False)
        unreal.log('Configured DirectionalLight for 2-cascade stylized CSM (3800 cm)')

# 3. Disable unnecessary dynamic shadow casting on distant/backdrop/floor meshes & cull small lobby props.
no_shadow_prefixes = (
    'Courtyard_HorizonGround',
    'Courtyard_DistantHills_',
    'Courtyard_Tree_',
    'Courtyard_RockBank_',
    'Courtyard_GateBanner_',
    'Courtyard_QuartermasterBanner',
    'Courtyard_SupplyTimber_',
)
no_shadow_exact = {'Arena floor', 'Lobby floor'}
cull_lobby_prefixes = ('Courtyard_SupplyTimber_', 'Courtyard_QuartermasterBanner')

shadows_disabled = 0
culled_props = 0
for actor in actors:
    label = actor.get_actor_label()
    strip_shadow = (label in no_shadow_exact) or any(label.startswith(p) for p in no_shadow_prefixes)
    cull_prop = any(label.startswith(p) for p in cull_lobby_prefixes)
    if not strip_shadow and not cull_prop:
        continue
    for smc in actor.get_components_by_class(unreal.StaticMeshComponent):
        if strip_shadow:
            smc.set_editor_property('cast_shadow', False)
            smc.set_editor_property('affect_distance_field_lighting', False)
            shadows_disabled += 1
        if cull_prop:
            smc.set_editor_property('ld_max_draw_distance', 4500.0)
            culled_props += 1

level.save_current_level()

# 4. Cap oversized 4K textures on the small 3rd-person Knight Arming Sword to 512px.
sword_tex_capped = 0
for tex_path in [
    '/Game/ThirdParty/MirZAD_ArmingSword/T_KnightArmingSword_BaseColor',
    '/Game/ThirdParty/MirZAD_ArmingSword/T_KnightArmingSword_Normal_DirectX',
    '/Game/ThirdParty/MirZAD_ArmingSword/T_KnightArmingSword_ORM',
]:
    tex = assets.load_asset(tex_path)
    if isinstance(tex, unreal.Texture2D):
        if tex.get_editor_property('max_texture_size') == 0 or tex.get_editor_property('max_texture_size') > 512:
            tex.set_editor_property('max_texture_size', 512)
            assets.save_loaded_asset(tex)
            sword_tex_capped += 1

unreal.log(f'WOW_STYLIZED_PERF_APPLIED shadows_disabled={shadows_disabled} culled_props={culled_props} sword_tex_capped={sword_tex_capped}')

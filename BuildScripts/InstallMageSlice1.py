"""Idempotent installer for Arcane Mage Slice 1 assets (/Game/Mage/BP_Mage and 11 DA_Mage_* DataAssets).
Preserves existing user-tuned Blueprint/DataAsset edits when re-run.
"""
import unreal

assets = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

MAGE_ROOT = '/Game/Mage'
ABILITIES_DIR = '/Game/Mage/Abilities'
BP_MAGE_PATH = f'{MAGE_ROOT}/BP_Mage'
BP_ADVENTURER_PATH = '/Game/Blueprints/Encounter/BP_Adventurer'
BP_GAMEMODE_PATH = '/Game/Blueprints/Encounter/BP_EncounterGameMode'


def ensure_dir(path: str):
    if not assets.does_directory_exist(path):
        assets.make_directory(path)


def load_optional(path: str):
    return assets.load_asset(path) if assets.does_asset_exist(path) else None


def create_or_get_ability(asset_name: str, defaults: dict):
    full_path = f'{ABILITIES_DIR}/{asset_name}'
    created = False
    if assets.does_asset_exist(full_path):
        da = assets.load_asset(full_path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.AbilityDefinition.static_class())
        da = asset_tools.create_asset(asset_name, ABILITIES_DIR, unreal.AbilityDefinition, factory)
        created = True

    if not da:
        raise RuntimeError(f'Failed to create/load {full_path}')

    changed = created
    if created:
        for prop, val in defaults.items():
            if val is not None:
                da.set_editor_property(prop, val)
    else:
        # Non-destructive backfill: only fill unset icon/VFX/audio references
        for opt_prop in ('icon', 'hit_impact_effect', 'cast_swing_sound', 'hit_impact_sound'):
            if opt_prop in defaults and defaults[opt_prop] is not None:
                if da.get_editor_property(opt_prop) is None:
                    da.set_editor_property(opt_prop, defaults[opt_prop])
                    changed = True

    if changed:
        if not assets.save_loaded_asset(da, only_if_is_dirty=False):
            raise RuntimeError(f'Failed to save {full_path}')
    return da, created


def main():
    ensure_dir(MAGE_ROOT)
    ensure_dir(ABILITIES_DIR)

    # Starter icons (reusing existing clean icons until dedicated arcane icons are imported)
    icon_blast = load_optional('/Game/UI/Icons/Adventurer/T_Adventurer_Strike')
    icon_missiles = load_optional('/Game/UI/Icons/Adventurer/T_Adventurer_Flourish')
    icon_pulse = load_optional('/Game/UI/Icons/Adventurer/T_Adventurer_Rend')
    icon_wrath = load_optional('/Game/UI/Icons/Adventurer/T_Adventurer_Rage')
    icon_spellsteal = load_optional('/Game/UI/Icons/Adventurer/T_Adventurer_Interrupt')
    icon_blink = load_optional('/Game/UI/Icons/Adventurer/T_Adventurer_Dash')
    icon_ward = load_optional('/Game/UI/Icons/Adventurer/T_Adventurer_Defense')
    icon_evocation = load_optional('/Game/UI/Icons/Adventurer/T_Adventurer_Poise')

    # Starter VFX & SFX
    vfx_sparks = load_optional('/Game/StarterContent/Particles/P_Sparks')
    vfx_explosion = load_optional('/Game/StarterContent/Particles/P_Explosion')
    sfx_bolt_cast = load_optional('/Game/Audio/Combat/SFX_Boss_SoulBoltCast')
    sfx_laser_fire = load_optional('/Game/Audio/Combat/SFX_Boss_LaserFire')
    sfx_cataclysm_blast = load_optional('/Game/Audio/Combat/SFX_Boss_CataclysmBlast')
    sfx_cataclysm_chan = load_optional('/Game/Audio/Combat/SFX_Boss_CataclysmChannel')
    sfx_interrupt = load_optional('/Game/Audio/Combat/SFX_Ability_Interrupt')
    sfx_teleport = load_optional('/Game/Audio/Combat/SFX_Boss_Teleport')
    sfx_buff = load_optional('/Game/Audio/Combat/SFX_Ability_Buff')
    sfx_pulse = load_optional('/Game/Audio/Combat/SFX_Boss_ShacklesPulse')

    arcane_blue = unreal.LinearColor(0.45, 0.72, 1.0, 1.0)
    arcane_purple = unreal.LinearColor(0.75, 0.38, 1.0, 1.0)
    arcane_gold = unreal.LinearColor(1.0, 0.78, 0.30, 1.0)

    specs = {
        'DA_Mage_ArcaneBlast': {
            'display_name': 'Arcane Blast',
            'description': 'Planted arcane bolt. Deals heavy damage and generates 1 Arcane Exergy. Scales with Arcane Exergy damage, cast time, and Mana cost.',
            'icon': icon_blast,
            'progression_tier': 0,
            'is_starting_ability': True,
            'unlock_source_label': 'Starting Ability',
            'base_damage': 26.0,
            'mana_cost': 12.0,
            'cooldown': 0.0,
            'cast_time': 1.5,
            'has_cast_time': True,
            'is_channeled': False,
            'affected_by_haste': True,
            'triggers_global_cooldown': True,
            'can_be_used_while_casting': False,
            'cancels_current_cast': False,
            'requires_target': True,
            'effect_type': unreal.AbilityEffectType.DIRECT_DAMAGE,
            'use_spell_scaling': True,
            'exergy_stacks_granted': 1,
            'affected_by_exergy_damage': True,
            'affected_by_exergy_cast_time': True,
            'affected_by_exergy_mana_cost': True,
            'hit_impact_effect': vfx_sparks,
            'hit_impact_scale': 1.15,
            'hit_impact_duration': 0.22,
            'cast_swing_sound': sfx_bolt_cast,
            'cast_swing_sound_volume': 0.65,
            'cast_swing_sound_pitch': 1.25,
            'hit_impact_sound': sfx_laser_fire,
            'hit_impact_sound_volume': 0.70,
            'hit_impact_sound_pitch': 1.35,
        },
        'DA_Mage_ArcaneMissiles': {
            'display_name': 'Arcane Missiles',
            'description': 'Channel 4 arcane bolts over 2.0s for a steady damage profile. Generates 1 Arcane Exergy and scales with Exergy damage, channel duration, and Mana cost.',
            'icon': icon_missiles,
            'progression_tier': 0,
            'is_starting_ability': True,
            'unlock_source_label': 'Starting Ability',
            'base_damage': 32.0,
            'mana_cost': 14.0,
            'cooldown': 0.0,
            'cast_time': 2.0,
            'has_cast_time': True,
            'is_channeled': True,
            'channel_tick_count': 4,
            'affected_by_haste': True,
            'triggers_global_cooldown': True,
            'can_be_used_while_casting': False,
            'cancels_current_cast': False,
            'requires_target': True,
            'effect_type': unreal.AbilityEffectType.CHANNELED_DAMAGE,
            'use_spell_scaling': True,
            'exergy_stacks_granted': 1,
            'affected_by_exergy_damage': True,
            'affected_by_exergy_cast_time': True,
            'affected_by_exergy_mana_cost': True,
            'hit_impact_effect': vfx_sparks,
            'hit_impact_scale': 0.85,
            'hit_impact_duration': 0.16,
            'cast_swing_sound': sfx_bolt_cast,
            'cast_swing_sound_volume': 0.50,
            'cast_swing_sound_pitch': 1.45,
            'hit_impact_sound': sfx_pulse,
            'hit_impact_sound_volume': 0.55,
            'hit_impact_sound_pitch': 1.50,
        },
        'DA_Mage_ArcanePulse': {
            'display_name': 'Arcane Pulse',
            'description': 'Instant arcane burst usable while moving. Generates 1 Arcane Exergy and scales with Exergy damage and Mana cost.',
            'icon': icon_pulse,
            'progression_tier': 0,
            'is_starting_ability': True,
            'unlock_source_label': 'Starting Ability',
            'base_damage': 18.0,
            'mana_cost': 10.0,
            'cooldown': 6.0,
            'cast_time': 0.0,
            'has_cast_time': False,
            'is_channeled': False,
            'affected_by_haste': True,
            'triggers_global_cooldown': True,
            'can_be_used_while_casting': False,
            'cancels_current_cast': False,
            'requires_target': True,
            'effect_type': unreal.AbilityEffectType.DIRECT_DAMAGE,
            'use_spell_scaling': True,
            'exergy_stacks_granted': 1,
            'affected_by_exergy_damage': True,
            'affected_by_exergy_cast_time': False,
            'affected_by_exergy_mana_cost': True,
            'hit_impact_effect': vfx_sparks,
            'hit_impact_scale': 1.0,
            'hit_impact_duration': 0.20,
            'cast_swing_sound': sfx_pulse,
            'cast_swing_sound_volume': 0.70,
            'cast_swing_sound_pitch': 1.25,
            'hit_impact_sound': sfx_laser_fire,
            'hit_impact_sound_volume': 0.65,
            'hit_impact_sound_pitch': 1.45,
        },
        'DA_Mage_ArcaneWrath': {
            'display_name': 'Arcane Wrath',
            'description': 'Constant 3.0s cast (unaffected by Arcane Exergy or Haste). Dumps all Arcane Exergy stacks to deal massive damage multiplied by dumped stacks, then triggers 10s Recovery (no Exergy gain, 4x Mana regen).',
            'icon': icon_wrath,
            'progression_tier': 0,
            'is_starting_ability': True,
            'unlock_source_label': 'Starting Ability',
            'base_damage': 22.0,
            'mana_cost': 0.0,
            'cooldown': 0.0,
            'cast_time': 3.0,
            'has_cast_time': True,
            'is_channeled': False,
            'affected_by_haste': False,
            'triggers_global_cooldown': True,
            'can_be_used_while_casting': False,
            'cancels_current_cast': False,
            'requires_target': True,
            'effect_type': unreal.AbilityEffectType.ARCANE_WRATH_DUMP,
            'use_spell_scaling': True,
            'exergy_stacks_granted': 0,
            'affected_by_exergy_damage': False,
            'affected_by_exergy_cast_time': False,
            'affected_by_exergy_mana_cost': False,
            'hit_impact_effect': vfx_explosion,
            'hit_impact_scale': 1.45,
            'hit_impact_duration': 0.35,
            'cast_swing_sound': sfx_cataclysm_chan,
            'cast_swing_sound_volume': 0.65,
            'cast_swing_sound_pitch': 1.25,
            'hit_impact_sound': sfx_cataclysm_blast,
            'hit_impact_sound_volume': 0.90,
            'hit_impact_sound_pitch': 1.15,
        },
        'DA_Mage_Spellsteal': {
            'display_name': 'Spellsteal',
            'description': 'Off-GCD interrupt (12s CD). Interrupting a boss spell temporarily replaces this slot with the stolen spell for up to 15s (0 Mana, 1 cast).',
            'icon': icon_spellsteal,
            'progression_tier': 0,
            'is_starting_ability': True,
            'unlock_source_label': 'Starting Ability',
            'base_damage': 0.0,
            'mana_cost': 0.0,
            'cooldown': 12.0,
            'cast_time': 0.0,
            'has_cast_time': False,
            'is_channeled': False,
            'affected_by_haste': False,
            'triggers_global_cooldown': False,
            'can_be_used_while_casting': True,
            'cancels_current_cast': False,
            'requires_target': True,
            'effect_type': unreal.AbilityEffectType.SPELLSTEAL_INTERRUPT,
            'spellsteal_hold_duration': 15.0,
            'hit_impact_effect': vfx_sparks,
            'hit_impact_scale': 1.2,
            'hit_impact_duration': 0.22,
            'hit_impact_sound': sfx_interrupt,
            'hit_impact_sound_volume': 0.95,
            'hit_impact_sound_pitch': 1.20,
        },
        'DA_Mage_Blink': {
            'display_name': 'Blink',
            'description': 'Teleport 900 cm in your movement direction (or forward). Cancels current cast baseline (upgradable via Shimmer talent in Slice 2).',
            'icon': icon_blink,
            'progression_tier': 0,
            'is_starting_ability': True,
            'unlock_source_label': 'Starting Ability',
            'base_damage': 0.0,
            'mana_cost': 8.0,
            'cooldown': 15.0,
            'cast_time': 0.0,
            'has_cast_time': False,
            'is_channeled': False,
            'affected_by_haste': False,
            'triggers_global_cooldown': True,
            'can_be_used_while_casting': True,
            'cancels_current_cast': True,
            'requires_target': False,
            'effect_type': unreal.AbilityEffectType.BLINK_TELEPORT,
            'blink_distance': 900.0,
            'cast_swing_sound': sfx_teleport,
            'cast_swing_sound_volume': 0.85,
            'cast_swing_sound_pitch': 1.25,
        },
        'DA_Mage_ArcaneWard': {
            'display_name': 'Arcane Ward',
            'description': 'Defensive barrier reducing damage taken by 40% for 6.0s. Off-GCD and usable while casting without interrupting your spell.',
            'icon': icon_ward,
            'progression_tier': 0,
            'is_starting_ability': True,
            'unlock_source_label': 'Starting Ability',
            'base_damage': 0.0,
            'mana_cost': 0.0,
            'cooldown': 60.0,
            'cast_time': 0.0,
            'has_cast_time': False,
            'is_channeled': False,
            'affected_by_haste': False,
            'triggers_global_cooldown': False,
            'can_be_used_while_casting': True,
            'cancels_current_cast': False,
            'requires_target': False,
            'effect_type': unreal.AbilityEffectType.SELF_BUFF,
            'status_id': 'ArcaneWard',
            'effect_duration': 6.0,
            'buff_damage_reduction_percent': 40.0,
            'status_badge_color': arcane_blue,
            'cast_swing_sound': sfx_buff,
            'cast_swing_sound_volume': 0.85,
            'cast_swing_sound_pitch': 1.10,
        },
        'DA_Mage_Evocation': {
            'display_name': 'Evocation',
            'description': 'Usable at 0 Exergy after dumping stacks. Channel for 5.0s to gain 10 Exergy stacks and 10s of Inverted Exergy (+2 stacks/cast, faster casts, cheaper Mana, boosted regen, and 2x Exergy damage bonus).',
            'icon': icon_evocation,
            'progression_tier': 0,
            'is_starting_ability': True,
            'unlock_source_label': 'Starting Ability',
            'base_damage': 0.0,
            'mana_cost': 0.0,
            'cooldown': 90.0,
            'cast_time': 5.0,
            'has_cast_time': True,
            'is_channeled': True,
            'affected_by_haste': False,
            'triggers_global_cooldown': True,
            'can_be_used_while_casting': False,
            'cancels_current_cast': False,
            'requires_target': False,
            'effect_type': unreal.AbilityEffectType.EVOCATION_CHANNEL,
            'status_badge_color': arcane_purple,
            'cast_swing_sound': sfx_cataclysm_chan,
            'cast_swing_sound_volume': 0.65,
            'cast_swing_sound_pitch': 1.35,
            'hit_impact_sound': sfx_buff,
            'hit_impact_sound_volume': 0.90,
            'hit_impact_sound_pitch': 1.25,
        },
        'DA_Mage_StolenSoulBolt': {
            'display_name': 'Stolen Soul Bolt',
            'description': 'Stolen from Sevarog. Free instant soul nuke that scales with Arcane Exergy damage without adding Exergy stacks.',
            'icon': icon_spellsteal,
            'progression_tier': 0,
            'is_starting_ability': False,
            'unlock_source_label': 'Spellsteal (Sevarog)',
            'base_damage': 55.0,
            'mana_cost': 0.0,
            'cooldown': 0.0,
            'cast_time': 0.0,
            'has_cast_time': False,
            'is_channeled': False,
            'affected_by_haste': False,
            'triggers_global_cooldown': True,
            'requires_target': True,
            'effect_type': unreal.AbilityEffectType.DIRECT_DAMAGE,
            'use_spell_scaling': True,
            'exergy_stacks_granted': 0,
            'affected_by_exergy_damage': True,
            'affected_by_exergy_cast_time': False,
            'affected_by_exergy_mana_cost': False,
            'hit_impact_effect': vfx_explosion,
            'hit_impact_scale': 1.15,
            'hit_impact_duration': 0.25,
            'cast_swing_sound': sfx_bolt_cast,
            'cast_swing_sound_volume': 0.85,
            'cast_swing_sound_pitch': 0.95,
            'hit_impact_sound': sfx_cataclysm_blast,
            'hit_impact_sound_volume': 0.75,
            'hit_impact_sound_pitch': 1.30,
        },
        'DA_Mage_StolenEternalRage': {
            'display_name': 'Stolen Eternal Rage',
            'description': 'Stolen from the Infernal Demon Lord. Free instant buff granting +40% Haste for 10s.',
            'icon': icon_wrath,
            'progression_tier': 0,
            'is_starting_ability': False,
            'unlock_source_label': 'Spellsteal (Infernal)',
            'base_damage': 0.0,
            'mana_cost': 0.0,
            'cooldown': 0.0,
            'cast_time': 0.0,
            'has_cast_time': False,
            'is_channeled': False,
            'affected_by_haste': False,
            'triggers_global_cooldown': False,
            'can_be_used_while_casting': True,
            'cancels_current_cast': False,
            'requires_target': False,
            'effect_type': unreal.AbilityEffectType.SELF_BUFF,
            'status_id': 'StolenEternalRage',
            'effect_duration': 10.0,
            'buff_haste_bonus_percent': 40.0,
            'status_badge_color': arcane_gold,
            'cast_swing_sound': sfx_buff,
            'cast_swing_sound_volume': 0.90,
            'cast_swing_sound_pitch': 1.20,
        },
        'DA_Mage_StolenArcaneSurge': {
            'display_name': 'Stolen Arcane Surge',
            'description': 'Stolen enemy energy unleashed as a free instant arcane blast scaling with Arcane Exergy damage.',
            'icon': icon_spellsteal,
            'progression_tier': 0,
            'is_starting_ability': False,
            'unlock_source_label': 'Spellsteal (Fallback)',
            'base_damage': 45.0,
            'mana_cost': 0.0,
            'cooldown': 0.0,
            'cast_time': 0.0,
            'has_cast_time': False,
            'is_channeled': False,
            'affected_by_haste': False,
            'triggers_global_cooldown': True,
            'requires_target': True,
            'effect_type': unreal.AbilityEffectType.DIRECT_DAMAGE,
            'use_spell_scaling': True,
            'exergy_stacks_granted': 0,
            'affected_by_exergy_damage': True,
            'affected_by_exergy_cast_time': False,
            'affected_by_exergy_mana_cost': False,
            'hit_impact_effect': vfx_sparks,
            'hit_impact_scale': 1.25,
            'hit_impact_duration': 0.25,
            'hit_impact_sound': sfx_laser_fire,
            'hit_impact_sound_volume': 0.80,
            'hit_impact_sound_pitch': 1.25,
        },
    }

    created_count = 0
    das = {}
    for name, props in specs.items():
        da, was_created = create_or_get_ability(name, props)
        das[name] = da
        if was_created:
            created_count += 1

    # Create or load BP_Mage
    bp_created = False
    if assets.does_asset_exist(BP_MAGE_PATH):
        bp_mage = assets.load_asset(BP_MAGE_PATH)
    else:
        bp_factory = unreal.BlueprintFactory()
        bp_factory.set_editor_property('parent_class', unreal.MageCharacter.static_class())
        bp_mage = asset_tools.create_asset('BP_Mage', MAGE_ROOT, unreal.Blueprint, bp_factory)
        bp_created = True

    if not bp_mage:
        raise RuntimeError(f'Failed to create/load {BP_MAGE_PATH}')

    mage_cls = assets.load_blueprint_class(BP_MAGE_PATH)
    mage_cdo = unreal.get_default_object(mage_cls)

    bp_dirty = bp_created

    # Copy SkeletalMesh, AnimBP, and Dodge Roll Montage from BP_Adventurer if unset
    adv_cls = assets.load_blueprint_class(BP_ADVENTURER_PATH) if assets.does_asset_exist(BP_ADVENTURER_PATH) else None
    if adv_cls:
        adv_cdo = unreal.get_default_object(adv_cls)
        adv_mesh = adv_cdo.get_editor_property('mesh')
        mage_mesh = mage_cdo.get_editor_property('mesh')
        if adv_mesh and mage_mesh:
            if mage_mesh.get_editor_property('skeletal_mesh') is None and adv_mesh.get_editor_property('skeletal_mesh') is not None:
                mage_mesh.set_editor_property('skeletal_mesh', adv_mesh.get_editor_property('skeletal_mesh'))
                mage_mesh.set_editor_property('relative_location', adv_mesh.get_editor_property('relative_location'))
                mage_mesh.set_editor_property('relative_rotation', adv_mesh.get_editor_property('relative_rotation'))
                mage_mesh.set_editor_property('relative_scale3d', adv_mesh.get_editor_property('relative_scale3d'))
                bp_dirty = True
            if mage_mesh.get_editor_property('anim_class') is None and adv_mesh.get_editor_property('anim_class') is not None:
                mage_mesh.set_editor_property('anim_class', adv_mesh.get_editor_property('anim_class'))
                bp_dirty = True

        adv_dodge = adv_cdo.get_editor_property('dodge_component')
        mage_dodge = mage_cdo.get_editor_property('dodge_component')
        if adv_dodge and mage_dodge:
            if mage_dodge.get_editor_property('roll_montage') is None and adv_dodge.get_editor_property('roll_montage') is not None:
                mage_dodge.set_editor_property('roll_montage', adv_dodge.get_editor_property('roll_montage'))
                bp_dirty = True

    # Wire the 11 Mage ability references on BP_Mage CDO if unset
    ability_prop_map = {
        'arcane_blast_definition': das['DA_Mage_ArcaneBlast'],
        'arcane_missiles_definition': das['DA_Mage_ArcaneMissiles'],
        'arcane_pulse_definition': das['DA_Mage_ArcanePulse'],
        'arcane_wrath_definition': das['DA_Mage_ArcaneWrath'],
        'spellsteal_definition': das['DA_Mage_Spellsteal'],
        'blink_definition': das['DA_Mage_Blink'],
        'arcane_ward_definition': das['DA_Mage_ArcaneWard'],
        'evocation_definition': das['DA_Mage_Evocation'],
        'stolen_soul_bolt_definition': das['DA_Mage_StolenSoulBolt'],
        'stolen_eternal_rage_definition': das['DA_Mage_StolenEternalRage'],
        'stolen_arcane_surge_definition': das['DA_Mage_StolenArcaneSurge'],
    }
    for prop_name, da_obj in ability_prop_map.items():
        if mage_cdo.get_editor_property(prop_name) is None:
            mage_cdo.set_editor_property(prop_name, da_obj)
            bp_dirty = True

    if bp_dirty:
        unreal.BlueprintEditorLibrary.compile_blueprint(bp_mage)
        if not assets.save_asset(BP_MAGE_PATH, only_if_is_dirty=False):
            raise RuntimeError(f'Failed to save {BP_MAGE_PATH}')

    # Wire BP_Mage into BP_EncounterGameMode's MageClass if unset
    gm_wired = False
    if assets.does_asset_exist(BP_GAMEMODE_PATH):
        gm_bp = assets.load_asset(BP_GAMEMODE_PATH)
        gm_cls = assets.load_blueprint_class(BP_GAMEMODE_PATH)
        gm_cdo = unreal.get_default_object(gm_cls)
        if gm_cdo.get_editor_property('mage_class') is None:
            gm_cdo.set_editor_property('mage_class', mage_cls)
            unreal.BlueprintEditorLibrary.compile_blueprint(gm_bp)
            if not assets.save_asset(BP_GAMEMODE_PATH, only_if_is_dirty=False):
                raise RuntimeError(f'Failed to save {BP_GAMEMODE_PATH}')
            gm_wired = True

    unreal.log(
        f'MAGE_SLICE1_INSTALLED created_das={created_count} bp_created={bp_created} '
        f'bp_dirty={bp_dirty} gm_wired={gm_wired}'
    )


if __name__ == '__main__':
    main()

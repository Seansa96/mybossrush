"""Run once with UnrealEditor-Cmd -ExecutePythonScript to author test assets and Lobby/Arena map."""
import os
import sys
import unreal

script_dir = os.path.dirname(os.path.abspath(__file__))
if script_dir not in sys.path:
    sys.path.insert(0, script_dir)
import GenerateCombatAudio

tools = unreal.AssetToolsHelpers.get_asset_tools()
library = unreal.EditorAssetLibrary
library.make_directory('/Game/Testing')
library.make_directory('/Game/Audio/Combat')

# 1. Generate and non-destructively import stylized combat audio WAVs
project_root = os.path.abspath(os.path.join(script_dir, '..'))
wav_dir = os.path.join(project_root, 'Intermediate', 'GeneratedAudio')
wav_paths = GenerateCombatAudio.generate_all(wav_dir)
import_tasks = []
for wav_path in wav_paths:
    asset_name = os.path.splitext(os.path.basename(wav_path))[0]
    asset_path = '/Game/Audio/Combat/' + asset_name
    if not library.does_asset_exist(asset_path):
        task = unreal.AssetImportTask()
        task.filename = wav_path
        task.destination_path = '/Game/Audio/Combat'
        task.destination_name = asset_name
        task.automated = True
        task.replace_existing = False
        task.save = True
        import_tasks.append(task)
if import_tasks:
    tools.import_asset_tasks(import_tasks)
    unreal.log(f'ENCOUNTER_AUDIO_IMPORTED={len(import_tasks)}')


def data_asset(name, asset_class):
    path = '/Game/Testing/' + name
    existing = library.load_asset(path) if library.does_asset_exist(path) else None
    if existing:
        return existing, False
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', asset_class)
    return tools.create_asset(name, '/Game/Testing', asset_class, factory), True


strike_montage = library.load_asset('/Game/Animations/Adventurer/AM_AdventurersStrike') if library.does_asset_exist('/Game/Animations/Adventurer/AM_AdventurersStrike') else None
strike_swing_sfx = library.load_asset('/Game/Audio/Combat/SFX_AdventurersStrike_Swing') if library.does_asset_exist('/Game/Audio/Combat/SFX_AdventurersStrike_Swing') else None
strike_hit_sfx = library.load_asset('/Game/Audio/Combat/SFX_AdventurersStrike_Hit') if library.does_asset_exist('/Game/Audio/Combat/SFX_AdventurersStrike_Hit') else None
flourish_hit_sfx = library.load_asset('/Game/Audio/Combat/SFX_Ability_Flourish_Hit') if library.does_asset_exist('/Game/Audio/Combat/SFX_Ability_Flourish_Hit') else None
buff_sfx = library.load_asset('/Game/Audio/Combat/SFX_Ability_Buff') if library.does_asset_exist('/Game/Audio/Combat/SFX_Ability_Buff') else None
interrupt_sfx = library.load_asset('/Game/Audio/Combat/SFX_Ability_Interrupt') if library.does_asset_exist('/Game/Audio/Combat/SFX_Ability_Interrupt') else None

# 2. Author all 8 Adventurer Ability DataAssets (non-destructively)
ability_specs = [
    dict(
        asset='DA_AdventurersStrike', display="Adventurer's Strike",
        desc='Deals 5 damage. Costs 10 Mana. Triggers GCD. Builds toward Adventurer\'s Flourish.',
        tier=0, starting=True, source='Starting Ability', vendor_cost=0,
        dmg=5.0, mana=10.0, cd=0.0, gcd=True, req_target=True, contact=0.27,
        effect=unreal.AbilityEffectType.DIRECT_DAMAGE, status_id='Strike',
        counts_strike=True, req_strikes=0, dur=0.0, dot_dmg=0.0,
        cast_sfx=strike_swing_sfx, hit_sfx=strike_hit_sfx,
        badge=unreal.LinearColor(0.85, 0.85, 0.90, 1.0), buffs={},
    ),
    dict(
        asset='DA_AdventurersFlourish', display="Adventurer's Flourish",
        desc='Deals 20 damage for 0 Mana. Usable after two Adventurer\'s Strikes, then enters a 10s cooldown.',
        tier=0, starting=True, source='Starting Ability', vendor_cost=0,
        dmg=20.0, mana=0.0, cd=10.0, gcd=True, req_target=True, contact=0.27,
        effect=unreal.AbilityEffectType.DIRECT_DAMAGE, status_id='Flourish',
        counts_strike=False, req_strikes=2, dur=0.0, dot_dmg=0.0,
        cast_sfx=strike_swing_sfx, hit_sfx=flourish_hit_sfx,
        badge=unreal.LinearColor(0.95, 0.78, 0.22, 1.0), buffs={},
    ),
    dict(
        asset='DA_AdventurersRend', display="Adventurer's Rend",
        desc='Inflicts a Bleed dealing 30 damage over 10s (ignores Armor). Costs 20 Mana.',
        tier=1, starting=False, source='Boss Milestone 1 / Vendor Test Unlock (0g)', vendor_cost=0,
        dmg=0.0, mana=20.0, cd=0.0, gcd=True, req_target=True, contact=0.20,
        effect=unreal.AbilityEffectType.APPLY_BLEED_DO_T, status_id='Rend',
        counts_strike=False, req_strikes=0, dur=10.0, dot_dmg=30.0,
        cast_sfx=strike_swing_sfx, hit_sfx=strike_hit_sfx,
        badge=unreal.LinearColor(0.78, 0.14, 0.18, 1.0), buffs={},
    ),
    dict(
        asset='DA_AdventurersInterrupt', display="Adventurer's Interrupt",
        desc='Interrupts an enemy target\'s interruptible cast. 0 Mana, off-GCD, 12s cooldown.',
        tier=2, starting=False, source='Boss Milestone 2 / Vendor Test Unlock (0g)', vendor_cost=0,
        dmg=0.0, mana=0.0, cd=12.0, gcd=False, req_target=True, contact=0.0,
        effect=unreal.AbilityEffectType.INTERRUPT_TARGET_CAST, status_id='Interrupt',
        counts_strike=False, req_strikes=0, dur=0.0, dot_dmg=0.0,
        cast_sfx=None, hit_sfx=interrupt_sfx,
        badge=unreal.LinearColor(0.45, 0.85, 1.0, 1.0), buffs={},
    ),
    dict(
        asset='DA_Dash', display='Dash',
        desc='Increases movement speed by 70% for 4s. Costs 30 Mana, 30s cooldown.',
        tier=3, starting=False, source='Boss Milestone 3 / Vendor Test Unlock (0g)', vendor_cost=0,
        dmg=0.0, mana=30.0, cd=30.0, gcd=True, req_target=False, contact=0.0,
        effect=unreal.AbilityEffectType.SELF_BUFF, status_id='Dash',
        counts_strike=False, req_strikes=0, dur=4.0, dot_dmg=0.0,
        cast_sfx=buff_sfx, hit_sfx=None,
        badge=unreal.LinearColor(0.22, 0.78, 0.90, 1.0),
        buffs={'buff_move_speed_bonus_percent': 70.0},
    ),
    dict(
        asset='DA_AdventurersDefense', display="Adventurer's Defense",
        desc='Reduces incoming damage by 50% for 6s. Costs 20 Mana, 60s cooldown.',
        tier=4, starting=False, source='Boss Milestone 4 / Vendor Test Unlock (0g)', vendor_cost=0,
        dmg=0.0, mana=20.0, cd=60.0, gcd=True, req_target=False, contact=0.0,
        effect=unreal.AbilityEffectType.SELF_BUFF, status_id='Defense',
        counts_strike=False, req_strikes=0, dur=6.0, dot_dmg=0.0,
        cast_sfx=buff_sfx, hit_sfx=None,
        badge=unreal.LinearColor(0.25, 0.55, 0.95, 1.0),
        buffs={'buff_damage_reduction_percent': 50.0},
    ),
    dict(
        asset='DA_AdventurersPoise', display="Adventurer's Poise",
        desc='Increases attack speed by 30% for 30s; Mana-spending abilities empower your next auto-attack by +2 damage. Costs 50 Mana.',
        tier=5, starting=False, source='Boss Milestone 5 / Vendor Test Unlock (0g)', vendor_cost=0,
        dmg=0.0, mana=50.0, cd=0.0, gcd=True, req_target=False, contact=0.0,
        effect=unreal.AbilityEffectType.SELF_BUFF, status_id='Poise',
        counts_strike=False, req_strikes=0, dur=30.0, dot_dmg=0.0,
        cast_sfx=buff_sfx, hit_sfx=None,
        badge=unreal.LinearColor(0.92, 0.72, 0.22, 1.0),
        buffs={'buff_attack_speed_bonus_percent': 30.0, 'buff_empower_next_auto_bonus': 2.0},
    ),
    dict(
        asset='DA_AdventurersRage', display="Adventurer's Rage",
        desc='For 15s: +100% attack speed, -10 Mana cost (if >= 10), +100% Mana regen, +30% move speed, +50% ability damage, and 50% attack lifesteal. 60s cooldown.',
        tier=6, starting=False, source='Boss Milestone 6 / Vendor Test Unlock (0g)', vendor_cost=0,
        dmg=0.0, mana=0.0, cd=60.0, gcd=True, req_target=False, contact=0.0,
        effect=unreal.AbilityEffectType.SELF_BUFF, status_id='Rage',
        counts_strike=False, req_strikes=0, dur=15.0, dot_dmg=0.0,
        cast_sfx=buff_sfx, hit_sfx=None,
        badge=unreal.LinearColor(0.88, 0.20, 0.16, 1.0),
        buffs={
            'buff_attack_speed_bonus_percent': 100.0,
            'buff_move_speed_bonus_percent': 30.0,
            'buff_ability_damage_bonus_percent': 50.0,
            'buff_mana_regen_bonus_percent': 100.0,
            'buff_mana_cost_flat_reduction': 10.0,
            'buff_mana_cost_reduction_threshold': 10.0,
            'buff_attack_lifesteal_percent': 50.0,
        },
    ),
]

for spec in ability_specs:
    asset, created = data_asset(spec['asset'], unreal.AbilityDefinition)
    dirty = created
    if created:
        asset.set_editor_property('display_name', spec['display'])
        asset.set_editor_property('description', spec['desc'])
        asset.set_editor_property('base_damage', spec['dmg'])
        asset.set_editor_property('mana_cost', spec['mana'])
        asset.set_editor_property('cooldown', spec['cd'])
        asset.set_editor_property('triggers_global_cooldown', spec['gcd'])
        asset.set_editor_property('requires_target', spec['req_target'])
        asset.set_editor_property('contact_time', spec['contact'])
        asset.set_editor_property('montage_play_rate', 1.0)
        if spec['req_target'] and strike_montage:
            asset.set_editor_property('attack_montage', strike_montage)
    # Non-destructively populate Slice 2 effect config when StatusId is still unset ('None')
    if str(asset.get_editor_property('status_id')) in ('', 'None'):
        asset.set_editor_property('effect_type', spec['effect'])
        asset.set_editor_property('status_id', spec['status_id'])
        asset.set_editor_property('counts_as_strike_for_procs', spec['counts_strike'])
        asset.set_editor_property('required_strike_count', spec['req_strikes'])
        asset.set_editor_property('effect_duration', spec['dur'])
        asset.set_editor_property('do_t_total_damage', spec['dot_dmg'])
        asset.set_editor_property('do_t_tick_interval', 1.0)
        asset.set_editor_property('status_badge_color', spec['badge'])
        for k, v in spec['buffs'].items():
            asset.set_editor_property(k, v)
        if spec['cast_sfx'] and not asset.get_editor_property('cast_swing_sound'):
            asset.set_editor_property('cast_swing_sound', spec['cast_sfx'])
        if spec['hit_sfx'] and (not asset.get_editor_property('hit_impact_sound') or spec['asset'] == 'DA_AdventurersFlourish'):
            asset.set_editor_property('hit_impact_sound', spec['hit_sfx'])
        dirty = True
    # Non-destructively ensure progression metadata is populated on existing Strike too
    if not str(asset.get_editor_property('unlock_source_label')):
        asset.set_editor_property('progression_tier', spec['tier'])
        asset.set_editor_property('is_starting_ability', spec['starting'])
        asset.set_editor_property('unlock_source_label', spec['source'])
        asset.set_editor_property('vendor_test_gold_cost', spec['vendor_cost'])
        dirty = True
    if not str(asset.get_editor_property('description')):
        asset.set_editor_property('description', spec['desc'])
        dirty = True
    if dirty:
        library.save_loaded_asset(asset)

# 3. Author Starting Weapon & Test Gear DataAssets (non-destructively)
gear_specs = [
    dict(asset='DA_TrainingSword', display='Training Sword', desc='Balanced starter blade (15-15 Weapon Damage).', slot=unreal.GearSlot.WEAPON, sell=5, min_d=15.0, max_d=15.0, mods=[]),
    dict(asset='DA_IronSword', display='Iron Sword', desc='Forged steel blade (22-26 Weapon Damage).', slot=unreal.GearSlot.WEAPON, sell=25, min_d=22.0, max_d=26.0, mods=[]),
    dict(asset='DA_VanguardChest', display='Vanguard Chestplate', desc='+50 Stamina (+50 Max Health), +15 Armor.', slot=unreal.GearSlot.CHEST, sell=20, min_d=0.0, max_d=0.0, mods=[(unreal.GearStat.STAMINA, 50.0), (unreal.GearStat.ARMOR, 15.0)]),
    dict(asset='DA_SwiftBoots', display='Boots of Speed', desc='+20% Attack Speed.', slot=unreal.GearSlot.BOOTS, sell=20, min_d=0.0, max_d=0.0, mods=[(unreal.GearStat.ATTACK_SPEED, 20.0)]),
    dict(asset='DA_ChampionBlade', display='Champion Blade', desc='Masterwork blade (30-35 Weapon Damage, +10% Attack Speed).', slot=unreal.GearSlot.WEAPON, sell=40, min_d=30.0, max_d=35.0, mods=[(unreal.GearStat.ATTACK_SPEED, 10.0)]),
]

for spec in gear_specs:
    item, created = data_asset(spec['asset'], unreal.GearItemDefinition)
    if created:
        item.set_editor_property('display_name', spec['display'])
        item.set_editor_property('description', spec['desc'])
        item.set_editor_property('gear_slot', spec['slot'])
        item.set_editor_property('sell_value', spec['sell'])
        dmg = unreal.AttackValueRange()
        dmg.set_editor_property('min_damage', spec['min_d'])
        dmg.set_editor_property('max_damage', spec['max_d'])
        item.set_editor_property('weapon_damage_range', dmg)
        mods = []
        for stat, val in spec['mods']:
            m = unreal.GearStatModifier()
            m.set_editor_property('stat', stat)
            m.set_editor_property('value', val)
            mods.append(m)
        item.set_editor_property('stat_modifiers', mods)
        library.save_loaded_asset(item)

# 4. Build Blueprints and UMG Widget Blueprints
bp_ui_built = unreal.EncounterAnimAssetBuilder.build_encounter_blueprint_and_ui_assets()
unreal.log(f'ENCOUNTER_BP_UI_BUILT={bp_ui_built}')

# 5. Create or upgrade /Game/Testing/Encounter with same-map Lobby anteroom, Vendor, and Arena Gate
level_path = '/Game/Testing/Encounter'
cube = library.load_asset('/Engine/BasicShapes/Cube')

if not library.does_asset_exist(level_path):
    unreal.EditorLevelLibrary.new_level(level_path)
    def spawn_block(name, location, scale):
        actor = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*location))
        actor.set_actor_label(name)
        actor.static_mesh_component.set_static_mesh(cube)
        actor.set_actor_scale3d(unreal.Vector(*scale))
        return actor
    spawn_block('Arena floor', (0, 0, -50), (30, 30, 1))
    spawn_block('North wall', (0, 1500, 100), (30, .3, 2))
    spawn_block('South wall', (0, -1500, 100), (30, .3, 2))
    spawn_block('East wall', (1500, 0, 100), (.3, 30, 2))
    unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-2200, 0, 100))
    light = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(-55, -30, 0))
    light.light_component.set_editor_property('intensity', 4.0)
    unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 500))
    unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector())
    unreal.EditorLevelLibrary.save_current_level()

if library.does_asset_exist(level_path):
    unreal.EditorLevelLibrary.load_level(level_path)
    actors = unreal.EditorLevelLibrary.get_all_level_actors()
    by_label = {a.get_actor_label(): a for a in actors}

    # Replace old solid 'West wall' with split doorway walls if still present
    if 'West wall' in by_label:
        unreal.EditorLevelLibrary.destroy_actor(by_label['West wall'])
        del by_label['West wall']

    def ensure_block(name, location, scale):
        if name in by_label:
            return by_label[name]
        actor = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*location))
        actor.set_actor_label(name)
        actor.static_mesh_component.set_static_mesh(cube)
        actor.set_actor_scale3d(unreal.Vector(*scale))
        by_label[name] = actor
        return actor

    # Arena west doorway flanking walls (leaves 500cm open hallway at Y in [-250, 250])
    ensure_block('West wall North', (-1500, 875, 100), (.3, 12.5, 2))
    ensure_block('West wall South', (-1500, -875, 100), (.3, 12.5, 2))

    # Lobby anteroom on West side (X in [-2700, -1500], Y in [-600, 600])
    ensure_block('Lobby floor', (-2100, 0, -50), (12, 12, 1))
    ensure_block('Lobby West wall', (-2700, 0, 100), (.3, 12, 2))
    ensure_block('Lobby North wall', (-2100, 600, 100), (12, .3, 2))
    ensure_block('Lobby South wall', (-2100, -600, 100), (12, .3, 2))

    # Ensure PlayerStart sits inside the Lobby facing East (+X) toward the hallway
    for a in actors:
        if isinstance(a, unreal.PlayerStart):
            loc = a.get_actor_location()
            if loc.x > -1500.0:
                a.set_actor_location_and_rotation(unreal.Vector(-2200, 0, 100), unreal.Rotator(0, 0, 0), False, False)

    # Spawn BP_EncounterVendor in the Lobby if not already placed
    vendor_class = unreal.load_class(None, '/Game/Blueprints/Encounter/BP_EncounterVendor.BP_EncounterVendor_C')
    if vendor_class and 'Lobby Vendor' not in by_label:
        vendor_actor = unreal.EditorLevelLibrary.spawn_actor_from_class(vendor_class, unreal.Vector(-2100, -350, 90), unreal.Rotator(0, 90, 0))
        vendor_actor.set_actor_label('Lobby Vendor')

    # Spawn BP_ArenaGate at the Lobby -> Arena hallway threshold if not already placed
    gate_class = unreal.load_class(None, '/Game/Blueprints/Encounter/BP_ArenaGate.BP_ArenaGate_C')
    if gate_class and 'Arena Gate' not in by_label:
        gate_actor = unreal.EditorLevelLibrary.spawn_actor_from_class(gate_class, unreal.Vector(-1460, 0, 100), unreal.Rotator(0, 0, 0))
        gate_actor.set_actor_label('Arena Gate')

    bp_game_mode = unreal.load_class(None, '/Game/Blueprints/Encounter/BP_EncounterGameMode.BP_EncounterGameMode_C')
    if bp_game_mode:
        world = unreal.EditorLevelLibrary.get_editor_world()
        world.get_world_settings().set_editor_property('default_game_mode', bp_game_mode)

    unreal.EditorLevelLibrary.save_current_level()
    unreal.log('ENCOUNTER_LOBBY_AND_GAMEMODE_WIRED')

unreal.log('ENCOUNTER_SETUP_COMPLETE')

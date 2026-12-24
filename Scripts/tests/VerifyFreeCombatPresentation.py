"""Run only in a disposable project copy; exercises persisted wiring and editor-edit preservation."""
import importlib.util
from pathlib import Path
import unreal


spec = importlib.util.spec_from_file_location(
    "wire_presentation", Path(__file__).resolve().parents[1] / "WireFreeCombatPresentation.py")
wire = importlib.util.module_from_spec(spec)
spec.loader.exec_module(wire)
assets = unreal.EditorAssetLibrary
player_bp = assets.load_asset("/Game/Blueprints/Encounter/BP_Adventurer")
boss_bp = assets.load_asset("/Game/Blueprints/Encounter/BP_SevarogBoss")
player = unreal.get_default_object(assets.load_blueprint_class(player_bp.get_path_name()))
boss = unreal.get_default_object(assets.load_blueprint_class(boss_bp.get_path_name()))
strike = assets.load_asset("/Game/Testing/DA_AdventurersStrike")
auto = player.get_component_by_class(unreal.AutoAttackComponent)
dodge = player.get_component_by_class(unreal.DodgeComponent)

assert "/FreePackAudition/" in auto.get_editor_property("swing_sound").get_path_name()
assert "/FreePackAudition/" in strike.get_editor_property("hit_impact_sound").get_path_name()
assert "/FreePackAudition/" in dodge.get_editor_property("roll_sound").get_path_name()
assert "/FreePackAudition/" in boss.get_editor_property("cone_impact_sound").get_path_name()
for target, field in ((auto, "hit_impact_effect"), (strike, "hit_impact_effect"),
                      (dodge, "roll_effect"), (boss, "cone_windup_effect"), (boss, "cone_impact_effect")):
    assert target.get_editor_property(field), field

timing_fields = [(auto, "contact_time"), (auto, "attack_speed"), (strike, "contact_time"),
                 (strike, "mana_cost"), (strike, "cooldown"), (dodge, "duration"), (dodge, "distance"),
                 (dodge, "invulnerability_duration"), (dodge, "max_charges"), (dodge, "recharge_time"),
                 (boss, "windup_duration"), (boss, "recovery_duration"), (boss, "cone_range"), (boss, "cone_angle")]
snapshot = [target.get_editor_property(field) for target, field in timing_fields]
original_sound = dodge.get_editor_property("roll_sound")
original_volume = dodge.get_editor_property("roll_sound_volume")
original_effect = boss.get_editor_property("cone_impact_effect")
try:
    dodge.set_editor_property("roll_sound", None)
    dodge.set_editor_property("roll_sound_volume", .123)
    boss.set_editor_property("cone_impact_effect", None)
    wire.main()
    assert dodge.get_editor_property("roll_sound") is None, "Intentional sound clear overwritten"
    assert abs(dodge.get_editor_property("roll_sound_volume") - .123) < .0001, "Custom volume overwritten"
    assert boss.get_editor_property("cone_impact_effect") is None, "Intentional effect clear overwritten"
    assert snapshot == [target.get_editor_property(field) for target, field in timing_fields], "Gameplay tuning changed"
finally:
    dodge.set_editor_property("roll_sound", original_sound)
    dodge.set_editor_property("roll_sound_volume", original_volume)
    boss.set_editor_property("cone_impact_effect", original_effect)
    assets.save_loaded_asset(player_bp, only_if_is_dirty=False)
    assets.save_loaded_asset(boss_bp, only_if_is_dirty=False)
unreal.log("FREE_COMBAT_VERIFIED: persisted references, intentional clears, custom gain, and gameplay tuning preserved")

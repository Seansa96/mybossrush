"""Run with UnrealEditor-Cmd -ExecutePythonScript, after compiling the presentation hooks.

One-time migration of stock encounter presentation; subsequent runs preserve editor edits.
This does not invoke SetupEncounter or GenerateCombatAudio.
"""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import wave


def may_replace(current_path, legacy_paths, already_processed):
    return not already_processed and (not current_path or current_path in legacy_paths)


def main():
    import unreal

    library = unreal.EditorAssetLibrary
    root = Path(os.environ.get("MYBOSSRUSH_ASSET_LIBRARY", "D:/GameAssetLibrary")).resolve()
    selection_root = (root / "Selections/MyBossRush/Audio").resolve()
    manifest = json.loads((root / "Selections/MyBossRush/CombatAssets.json").read_text(encoding="utf-8-sig"))
    destination = "/Game/Audio/Combat/FreePackAudition"
    sounds = {}
    windup_duration = None
    # Validate every source before creating or changing any Unreal asset.
    for entry in manifest["Audio"]:
        source = Path(entry["StagedFile"]).resolve()
        if source.parent != selection_root or entry["License"] != "CC0-1.0" or source.suffix.lower() != ".wav":
            raise RuntimeError("Only the licensed, staged WAV shortlist may be imported")
        if not entry["Name"].startswith("SFX_") or not entry["Name"].replace("_", "").isalnum():
            raise RuntimeError("Unsafe sound asset name")
        if hashlib.sha256(source.read_bytes()).hexdigest().upper() != entry["SHA256"]:
            raise RuntimeError("Changed source; re-audition and update manifest: " + str(source))
        if entry["Name"] == "SFX_Boss_ConeWindup":
            with wave.open(str(source), "rb") as wav:
                windup_duration = wav.getnframes() / wav.getframerate()

    library.make_directory(destination)
    tasks = []
    for entry in manifest["Audio"]:
        path = destination + "/" + entry["Name"]
        if library.does_asset_exist(path):
            continue
        source = Path(entry["StagedFile"])
        # The supplied windup is very quiet. Apply gain to a derived import copy, not the original library WAV.
        if entry["Name"] == "SFX_Boss_ConeWindup":
            ffmpeg = shutil.which("ffmpeg")
            if not ffmpeg:
                raise RuntimeError("ffmpeg is required for the existing windup WAV gain adjustment")
            adjusted = Path(unreal.Paths.project_intermediate_dir()) / "FreeCombatAudio" / source.name
            adjusted.parent.mkdir(parents=True, exist_ok=True)
            subprocess.run([ffmpeg, "-v", "error", "-y", "-i", str(source), "-af", "volume=19dB",
                            "-c:a", "pcm_s16le", str(adjusted)], check=True)
            source = adjusted
        task = unreal.AssetImportTask()
        task.filename = str(source)
        task.destination_path = destination
        task.destination_name = entry["Name"]
        task.automated = True
        task.replace_existing = False
        task.save = True
        tasks.append(task)
    if tasks:
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for entry in manifest["Audio"]:
        sounds[entry["Name"]] = library.load_asset(destination + "/" + entry["Name"])
        if not isinstance(sounds[entry["Name"]], unreal.SoundWave):
            raise RuntimeError("Expected imported SoundWave: " + entry["Name"])

    def effect(path):
        asset = library.load_asset(path)
        if not isinstance(asset, unreal.ParticleSystem):
            raise RuntimeError("Install the Sevarog pack with dependencies before wiring: " + path)
        return asset

    sparks = effect("/Game/StarterContent/Particles/P_Sparks")
    strike_effect = effect("/Game/ParagonSevarog/FX/Particles/Abilities/Primary/FX/P_Sevarog_Melee_SucessfulImpact")
    dodge_effect = effect("/Game/ParagonSevarog/FX/Particles/Abilities/Relentless/FX/P_Sevarog_Relentless_Dustkick")
    windup_effect = effect("/Game/ParagonSevarog/FX/Particles/Abilities/Ultimate/FX/P_UltActivate")
    cone_effect = effect("/Game/ParagonSevarog/FX/Particles/Abilities/Ultimate/FX/P_UltMeshArc_Expanding")

    player_bp = library.load_asset("/Game/Blueprints/Encounter/BP_Adventurer")
    boss_bp = library.load_asset("/Game/Blueprints/Encounter/BP_SevarogBoss")
    strike = library.load_asset("/Game/Testing/DA_AdventurersStrike")
    if not player_bp or not boss_bp or not strike:
        raise RuntimeError("Existing encounter Blueprints and Strike asset are required; no map/UI builder is run")
    player = unreal.get_default_object(library.load_blueprint_class(player_bp.get_path_name()))
    boss = unreal.get_default_object(library.load_blueprint_class(boss_bp.get_path_name()))
    auto = player.get_component_by_class(unreal.AutoAttackComponent)
    dodge = player.get_component_by_class(unreal.DodgeComponent)
    if not auto or not dodge:
        raise RuntimeError("Expected native combat components on BP_Adventurer")

    def assign(owner_asset, target, field, value, legacy=(), companion=None):
        tag = "FreeCombatV1_" + target.get_name() + "_" + field
        current = target.get_editor_property(field)
        current_path = current.get_path_name() if current else ""
        if may_replace(current_path, legacy, bool(library.get_metadata_tag(owner_asset, tag))):
            target.set_editor_property(field, value)
            if companion:
                companion()
            unreal.log("FREE_COMBAT_ASSIGNED " + field + "=" + value.get_path_name())
        elif not library.get_metadata_tag(owner_asset, tag):
            unreal.log("FREE_COMBAT_PRESERVED_CUSTOM " + field + "=" + current_path)
        # A processed null is a deliberate editor choice on future runs, not a missing default.
        library.set_metadata_tag(owner_asset, tag, "processed")

    def old_sound(name):
        return ("/Game/Audio/Combat/" + name + "." + name,)

    assign(player_bp, auto, "swing_sound", sounds["SFX_AutoAttack_Swing"], old_sound("SFX_AutoAttack_Swing"))
    assign(player_bp, auto, "hit_sound", sounds["SFX_AutoAttack_Hit"], old_sound("SFX_AutoAttack_Hit"))
    assign(player_bp, auto, "hit_impact_effect", sparks)
    assign(strike, strike, "cast_swing_sound", sounds["SFX_AdventurersStrike_Swing"], old_sound("SFX_AdventurersStrike_Swing"))
    assign(strike, strike, "hit_impact_sound", sounds["SFX_AdventurersStrike_Hit"], old_sound("SFX_AdventurersStrike_Hit"))

    def strike_scale():
        # Migrate only the previous builder's stock spark scale, never a differently tuned value.
        if abs(strike.get_editor_property("hit_impact_scale") - 1.35) < .0001:
            strike.set_editor_property("hit_impact_scale", .35)

    assign(strike, strike, "hit_impact_effect", strike_effect, (sparks.get_path_name(),), strike_scale)
    assign(player_bp, dodge, "roll_sound", sounds["SFX_Dodge_Movement"])
    assign(player_bp, dodge, "roll_effect", dodge_effect)

    def windup_reference():
        if abs(boss.get_editor_property("windup_sound_reference_duration") - 1.2) < .0001:
            boss.set_editor_property("windup_sound_reference_duration", windup_duration)

    assign(boss_bp, boss, "cone_windup_sound", sounds["SFX_Boss_ConeWindup"], old_sound("SFX_Boss_ConeWindup"), windup_reference)
    assign(boss_bp, boss, "cone_impact_sound", sounds["SFX_Boss_ConeImpact"], old_sound("SFX_Boss_ConeImpact"))
    assign(boss_bp, boss, "player_hit_sound", sounds["SFX_Boss_PlayerHit"], old_sound("SFX_Boss_PlayerHit"))
    assign(boss_bp, boss, "cone_windup_effect", windup_effect)
    assign(boss_bp, boss, "cone_impact_effect", cone_effect)
    for asset in (strike, player_bp, boss_bp):
        if not library.save_loaded_asset(asset, only_if_is_dirty=False):
            raise RuntimeError("Could not save " + asset.get_path_name())
    unreal.log("FREE_COMBAT_PRESENTATION_WIRED: gameplay timers, map, UI, animations and WoW references unchanged")


if __name__ == "__main__":
    main()

"""Import processed spectral Sevarog voicelines and non-destructively wire BP_SevarogBoss.

Run via UnrealEditor-Cmd after ProcessSevarogVoicelines.py and C++ compilation:
    UnrealEditor-Cmd.exe MyBossRush.uproject -ExecutePythonScript=BuildScripts/InstallSevarogVoicelines.py -NullRHI -Unattended -nop4 -nosplash -nosound
"""
import array
import os
import sys
import wave
from pathlib import Path
import unreal


DEST_FOLDER = "/Game/Audio/Voice/Sevarog"
BOSS_BP_PATH = "/Game/Blueprints/Encounter/BP_SevarogBoss"

# CueName -> (list of asset names, volume, priority, fade_out_previous)
CUE_SPECS = [
    ("Pull", ["VO_Sevarog_Pull_01", "VO_Sevarog_Pull_02", "VO_Sevarog_Pull_03"], 1.00, 20, 0.05),
    ("ConeCleave", ["VO_Sevarog_Grunt_01", "VO_Sevarog_Grunt_02", "VO_Sevarog_Grunt_03"], 0.92, 10, 0.03),
    ("SoulBolt", ["VO_Sevarog_SoulBolt_01", "VO_Sevarog_SoulBolt_02", "VO_Sevarog_SoulBolt_03"], 1.00, 20, 0.04),
    ("GrandCataclysm", ["VO_Sevarog_Cataclysm_01", "VO_Sevarog_Cataclysm_02"], 1.08, 25, 0.05),
    ("ShacklesOfNight", ["VO_Sevarog_Shackles_01", "VO_Sevarog_Shackles_02"], 1.05, 25, 0.05),
    ("ShacklesBroken", ["VO_Sevarog_ShacklesBroken_01", "VO_Sevarog_ShacklesBroken_02", "VO_Sevarog_ShacklesBroken_03"], 1.05, 25, 0.04),
    ("ShadowLaser", ["VO_Sevarog_ShadowLaser_01", "VO_Sevarog_ShadowLaser_02", "VO_Sevarog_ShadowLaser_03"], 1.00, 20, 0.04),
    ("Interrupted", ["VO_Sevarog_Interrupt_01", "VO_Sevarog_Interrupt_02", "VO_Sevarog_Interrupt_03"], 1.08, 20, 0.00),
    ("Death", ["VO_Sevarog_Death_01"], 1.10, 100, 0.04),
]


def verify_wav(wav_path: Path) -> None:
    if not wav_path.is_file():
        raise RuntimeError(f"Missing processed voiceline WAV: {wav_path}")
    with wave.open(str(wav_path), "rb") as audio:
        if audio.getsampwidth() != 2 or audio.getframerate() != 48000 or audio.getnchannels() not in (1, 2):
            raise RuntimeError(f"Expected 48 kHz 16-bit PCM WAV: {wav_path}")
        samples = array.array("h", audio.readframes(audio.getnframes()))
        if sys.byteorder != "little":
            samples.byteswap()
        if not samples or max(abs(sample) for sample in samples) < 128:
            raise RuntimeError(f"Silent or near-silent WAV: {wav_path}")


def main() -> None:
    assets = unreal.EditorAssetLibrary
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    reimport = os.environ.get("MYBOSSRUSH_REIMPORT_VOICE", "0") == "1"

    staged_dir = Path(unreal.Paths.project_intermediate_dir()) / "ProcessedAudio" / "SevarogVoice"
    if not staged_dir.is_dir():
        raise RuntimeError(
            f"Processed voicelines directory missing: {staged_dir}. Run BuildScripts/ProcessSevarogVoicelines.py first."
        )

    if not assets.does_directory_exist(DEST_FOLDER):
        assets.make_directory(DEST_FOLDER)

    imported_sounds = {}
    for _, asset_names, _, _, _ in CUE_SPECS:
        for asset_name in asset_names:
            wav_path = staged_dir / f"{asset_name}.wav"
            verify_wav(wav_path)
            asset_path = f"{DEST_FOLDER}/{asset_name}"
            if reimport or not assets.does_asset_exist(asset_path):
                task = unreal.AssetImportTask()
                task.filename = str(wav_path)
                task.destination_path = DEST_FOLDER
                task.destination_name = asset_name
                task.automated = True
                task.replace_existing = True
                task.save = True
                asset_tools.import_asset_tasks([task])
                task.get_objects()
            sound = assets.load_asset(asset_path)
            if not isinstance(sound, unreal.SoundBase):
                raise RuntimeError(f"Failed to import SoundBase: {asset_path}")
            imported_sounds[asset_name] = sound

    boss_class = assets.load_blueprint_class(BOSS_BP_PATH)
    if not boss_class:
        raise RuntimeError(f"Missing Blueprint class: {BOSS_BP_PATH}")
    boss_cdo = unreal.get_default_object(boss_class)
    voice_comp = boss_cdo.get_editor_property("voice_component")
    if not voice_comp:
        raise RuntimeError("BP_SevarogBoss CDO has no voice_component; recompile C++ first.")

    existing_cues = dict(voice_comp.get_editor_property("voice_cues"))
    modified = False

    for cue_name, asset_names, volume, priority, fade_out in CUE_SPECS:
        key = unreal.Name(cue_name)
        current = existing_cues.get(key)
        has_lines = False
        if current is not None:
            current_lines = list(current.get_editor_property("lines"))
            has_lines = any(line is not None for line in current_lines)
        if has_lines:
            continue

        cue_set = current if current is not None else unreal.VoiceCueSet()
        cue_set.set_editor_property("lines", [imported_sounds[name] for name in asset_names])
        cue_set.set_editor_property("volume_multiplier", float(volume))
        cue_set.set_editor_property("pitch_min", 0.98)
        cue_set.set_editor_property("pitch_max", 1.02)
        cue_set.set_editor_property("play_chance", 1.0)
        cue_set.set_editor_property("priority", int(priority))
        cue_set.set_editor_property("interrupt_current_voice", True)
        cue_set.set_editor_property("fade_out_previous_duration", float(fade_out))
        existing_cues[key] = cue_set
        modified = True

    if modified:
        voice_comp.set_editor_property("voice_cues", existing_cues)

    # Also import and wire the growing Shackles pulse charge hum SFX if present and unassigned
    charge_wav = Path(unreal.Paths.project_intermediate_dir()) / "GeneratedAudio" / "SFX_Boss_ShacklesCharge.wav"
    charge_asset_path = "/Game/Audio/Combat/SFX_Boss_ShacklesCharge"
    if charge_wav.is_file():
        verify_wav(charge_wav)
        if reimport or not assets.does_asset_exist(charge_asset_path):
            task = unreal.AssetImportTask()
            task.filename = str(charge_wav)
            task.destination_path = "/Game/Audio/Combat"
            task.destination_name = "SFX_Boss_ShacklesCharge"
            task.automated = True
            task.replace_existing = True
            task.save = True
            asset_tools.import_asset_tasks([task])
            task.get_objects()
        charge_sound = assets.load_asset(charge_asset_path)
        if not isinstance(charge_sound, unreal.SoundBase):
            raise RuntimeError(f"Failed to import SoundBase: {charge_asset_path}")
        if not boss_cdo.get_editor_property("shackles_charge_sound"):
            boss_cdo.set_editor_property("shackles_charge_sound", charge_sound)
            modified = True

    if modified:
        assets.save_asset(BOSS_BP_PATH)

    unreal.log(f"SEVAROG_VOICELINES_INSTALLED count={len(imported_sounds)} bp_modified={modified}")


main()

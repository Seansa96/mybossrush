"""Import cleaned merchant voicelines and non-destructively wire BP_EncounterVendor.

Run via UnrealEditor-Cmd after ProcessMerchantVoicelines.py and C++ compilation:
    UnrealEditor-Cmd.exe MyBossRush.uproject -ExecutePythonScript=BuildScripts/InstallMerchantVoicelines.py -NullRHI -Unattended -nop4 -nosplash -nosound
"""
import array
import os
import sys
import wave
from pathlib import Path
import unreal


DEST_FOLDER = "/Game/Audio/Voice/Merchant"
VENDOR_BP_PATH = "/Game/Blueprints/Encounter/BP_EncounterVendor"

CUE_SPECS = [
    (
        "Greeting",
        [f"VO_Merchant_Greeting_{i:02d}" for i in range(1, 10)],
        1.00,
        10,
        0.05,
    ),
    (
        "Farewell",
        [f"VO_Merchant_Bye_{i:02d}" for i in range(1, 7)],
        1.00,
        10,
        0.05,
    ),
]


def verify_wav(wav_path: Path) -> None:
    if not wav_path.is_file():
        raise RuntimeError(f"Missing processed merchant voiceline WAV: {wav_path}")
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

    staged_dir = Path(unreal.Paths.project_intermediate_dir()) / "ProcessedAudio" / "MerchantVoice"
    if not staged_dir.is_dir():
        raise RuntimeError(
            f"Processed merchant voicelines directory missing: {staged_dir}. Run BuildScripts/ProcessMerchantVoicelines.py first."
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

    vendor_class = assets.load_blueprint_class(VENDOR_BP_PATH)
    if not vendor_class:
        raise RuntimeError(f"Missing Blueprint class: {VENDOR_BP_PATH}")
    vendor_cdo = unreal.get_default_object(vendor_class)
    voice_comp = vendor_cdo.get_editor_property("voice_component")
    if not voice_comp:
        raise RuntimeError("BP_EncounterVendor CDO has no voice_component; recompile C++ first.")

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
        cue_set.set_editor_property("pitch_min", 0.99)
        cue_set.set_editor_property("pitch_max", 1.01)
        cue_set.set_editor_property("play_chance", 1.0)
        cue_set.set_editor_property("priority", int(priority))
        cue_set.set_editor_property("interrupt_current_voice", True)
        cue_set.set_editor_property("fade_out_previous_duration", float(fade_out))
        existing_cues[key] = cue_set
        modified = True

    if modified:
        voice_comp.set_editor_property("voice_cues", existing_cues)
        assets.save_asset(VENDOR_BP_PATH)

    unreal.log(f"MERCHANT_VOICELINES_INSTALLED count={len(imported_sounds)} bp_modified={modified}")


main()

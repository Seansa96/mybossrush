"""Import three licensed grunts and fill an empty HUD sound array; never rebuild UMG layouts."""
import hashlib
import json
import os
import array
import sys
import wave
from pathlib import Path
import unreal


root = Path(os.environ.get('MYBOSSRUSH_ASSET_LIBRARY', 'D:/GameAssetLibrary'))
selection = root / 'Selections/MyBossRush/Audio/PlayerHurt'
manifest = json.loads((selection / 'Manifest.json').read_text(encoding='utf-8-sig'))
if manifest['License'] != 'CC0-1.0' or manifest['SourceSHA256'] != '80A9FB09203BB8FEB065BA15197609B118CBE167C9A2264670A31EE22C384ADB':
    raise RuntimeError('Unexpected player hurt audio provenance; run SetupPlayerHurtAudio.ps1')
original = root / 'Licensed/Audio/NocturnalVanguard_FemaleHurt/female_hurt_grunts_groans_1.ogg'
if hashlib.sha256(original.read_bytes()).hexdigest().upper() != manifest['SourceSHA256']:
    raise RuntimeError('Original hurt recording differs from the audited source')
assets = unreal.EditorAssetLibrary
sounds = []
for index in range(1, 4):
    name = 'PlayerHurt{:02d}'.format(index)
    clip = next(c for c in manifest['Clips'] if c['Name'] == name)
    source = selection / (name + '.wav')
    if clip['File'] != source.name or hashlib.sha256(source.read_bytes()).hexdigest().upper() != clip['SHA256']:
        raise RuntimeError('Selected hurt audio changed: ' + str(source))
    with wave.open(str(source), 'rb') as audio:
        if audio.getsampwidth() != 2 or audio.getnchannels() != 1 or audio.getframerate() != 48000:
            raise RuntimeError('Expected mono 48 kHz PCM16 hurt audio: ' + str(source))
        samples = array.array('h', audio.readframes(audio.getnframes()))
        if sys.byteorder != 'little':
            samples.byteswap()
        if not samples or max(abs(sample) for sample in samples) < 64:
            raise RuntimeError('Silent or near-silent hurt audio: ' + str(source))
    path = '/Game/Audio/Combat/PlayerHurt/' + name
    if not assets.does_asset_exist(path):
        task = unreal.AssetImportTask()
        task.filename = str(source)
        task.destination_path = '/Game/Audio/Combat/PlayerHurt'
        task.destination_name = name
        task.automated = True
        task.replace_existing = False
        task.save = True
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        task.get_objects()
    sound = assets.load_asset(path)
    if not isinstance(sound, unreal.SoundBase):
        raise RuntimeError('Player hurt audio import failed: ' + path)
    sounds.append(sound)

hud_path = '/Game/UI/WBP_EncounterHUD'
hud_class = assets.load_blueprint_class(hud_path)
if not hud_class:
    raise RuntimeError('Missing WBP_EncounterHUD; no layouts were created or replaced')
hud = unreal.get_default_object(hud_class)
if not hud.get_editor_property('player_hurt_sounds'):
    hud.set_editor_property('player_hurt_sounds', sounds)
    assets.save_asset(hud_path)
unreal.log('PLAYER_HURT_AUDIO_INSTALLED: existing sound overrides and UMG layout preserved')

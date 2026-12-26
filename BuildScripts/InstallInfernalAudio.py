"""Import supplied/processed Infernal recordings; preserve existing voice tuning."""
from pathlib import Path
import os
import unreal as u

processed_default = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_intermediate_dir())) / 'ProcessedAudio/InfernalVoice'
raw_default = Path.home() / 'Downloads/infernal_demon_lord_voicelines'
source = Path(os.environ.get('MYBOSSRUSH_INFERNAL_VOICE', str(processed_default if processed_default.is_dir() else raw_default)))
reimport_voice = os.environ.get('MYBOSSRUSH_INFERNAL_REIMPORT', '0') == '1'
music_source = Path(os.environ.get('MYBOSSRUSH_INFERNAL_MUSIC', 'D:/GameAssetLibrary/Licensed/Music/MyBossRushSelection/Wav/InfernalBoss.wav'))
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
folder = '/Game/Audio/Voice/Infernal'
pools = [
    ('Pull', 'idl_pull', 3), ('InfernalCharge', 'idl_charge', 3),
    ('ChargeRelease', 'idl_grunt', 2), ('AbyssalRain', 'idl_abyssalrain', 2),
    ('ChaosRain', 'idl_chaosrain', 3), ('DanceOfHell', 'idl_dance', 3),
    ('FiresOfEternalRage', 'idl_cast', 3), ('Interrupted', 'idl_successfulinterrupt', 2),
    ('Eruption', 'idl_eruption', 1), ('Death', 'idl_death', 1)
]
aliases = {'idl_pull_2': 'idl_pull2', 'idl_successfulinterrupt_1': 'idL-successfulinterrupt_1',
           'idl_eruption_1': 'idl_eruption', 'idl_death_1': 'idl_death'}

def sound(path, file, looping=False, replace=False):
    if replace or not assets.does_asset_exist(path):
        if not file.is_file():
            raise RuntimeError('Missing supplied audio: ' + str(file))
        task = u.AssetImportTask()
        task.filename = str(file)
        task.destination_path, task.destination_name = path.rsplit('/', 1)
        task.automated = task.save = True
        task.replace_existing = replace
        tools.import_asset_tasks([task])
        task.get_objects()
        obj = assets.load_asset(path)
        if not isinstance(obj, u.SoundWave):
            raise RuntimeError('Audio import failed: ' + path)
        obj.set_editor_property('looping', looping)
        obj.set_editor_property('sound_group', u.SoundGroup.SOUNDGROUP_MUSIC if looping else u.SoundGroup.SOUNDGROUP_VOICE)
        assets.save_loaded_asset(obj)
    obj = assets.load_asset(path)
    assert isinstance(obj, u.SoundBase)
    return obj

boss_class = assets.load_blueprint_class('/Game/InfernalLord/BP_InfernalLord')
if not boss_class:
    raise RuntimeError('Run InstallInfernal.py first')
boss = u.get_default_object(boss_class)
voice = boss.get_editor_property('voice_component')
cues = dict(voice.get_editor_property('voice_cues'))
for cue, prefix, count in pools:
    lines = []
    for i in range(1, count + 1):
        name = prefix + '_' + str(i)
        candidate = source / (name + '.wav')
        if not candidate.is_file():
            candidate = source / (aliases.get(name, name) + '.wav')
        lines.append(sound(folder + '/' + name, candidate, False, reimport_voice))
    key = u.Name(cue)
    current = cues.get(key)
    if current and any(current.get_editor_property('lines')):
        continue
    entry = u.VoiceCueSet()
    entry.set_editor_property('lines', lines)
    entry.set_editor_property('pitch_min', 1.0)
    entry.set_editor_property('pitch_max', 1.0)
    entry.set_editor_property('priority', 100 if cue == 'Death' else 20)
    cues[key] = entry
voice.set_editor_property('voice_cues', cues)
sound('/Game/Audio/Music/InfernalBoss', music_source, True)
assets.save_asset('/Game/InfernalLord/BP_InfernalLord')
assert len(cues) >= 10
u.log('INFERNAL_AUDIO_INSTALLED: 23 lines, 10 pools, looping Whispers of the Abyss')

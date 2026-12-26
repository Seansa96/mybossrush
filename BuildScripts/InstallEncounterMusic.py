"""Import only music supplied by the user. Never downloads recordings."""
import os
from pathlib import Path
import wave
import unreal

root=Path(os.environ.get('MYBOSSRUSH_MUSIC_LIBRARY','D:/GameAssetLibrary/Licensed/Music/MyBossRushSelection'))
assets=unreal.EditorAssetLibrary
folder='/Game/Audio/Music'
names=['Boss','Victory','CelticImpulse','FolkRound','LordOfTheLand','SkyeCuillin','SuonatoreDiLiuto','TellerOfTheTales']
with wave.open(str(root/'Wav/Victory.wav'),'rb') as clip:
    if abs(clip.getnframes()/clip.getframerate()-4)>0.01: raise RuntimeError('Victory must be exactly four seconds')
sounds={}
for name in names:
    path=folder+'/'+name
    if not assets.does_asset_exist(path):
        task=unreal.AssetImportTask()
        task.filename=str(root/'Wav'/(name+'.wav'))
        task.destination_path=folder
        task.automated=True
        task.save=True
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        task.get_objects()
        sound=assets.load_asset(path)
        sound.set_editor_property('looping',name=='Boss')
        sound.set_editor_property('sound_group',unreal.SoundGroup.SOUNDGROUP_MUSIC)
        assets.save_loaded_asset(sound)
    sounds[name]=assets.load_asset(path)
    if not isinstance(sounds[name],unreal.SoundBase): raise RuntimeError(path)
path=folder+'/DA_EncounterMusic'
if not assets.does_asset_exist(path):
    factory=unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class',unreal.EncounterMusicDefinition)
    definition=unreal.AssetToolsHelpers.get_asset_tools().create_asset('DA_EncounterMusic',folder,unreal.EncounterMusicDefinition,factory)
    definition.set_editor_property('boss_track',sounds['Boss'])
    definition.set_editor_property('victory_cue',sounds['Victory'])
    definition.set_editor_property('lobby_tracks',[sounds[name] for name in names[2:]])
    assets.save_loaded_asset(definition)
unreal.log('ENCOUNTER_MUSIC_INSTALLED')

"""Fresh-process checks for local music imports and death-quote availability."""
import unreal
a=unreal.EditorAssetLibrary
definition=a.load_asset('/Game/Audio/Music/DA_EncounterMusic')
assert isinstance(definition,unreal.EncounterMusicDefinition)
tracks=definition.get_editor_property('lobby_tracks')
assert len(tracks)==6 and len({t.get_path_name() for t in tracks})==6
assert all(t and t.get_editor_property('duration')>0 for t in tracks)
boss=definition.get_editor_property('boss_track')
assert boss.get_editor_property('looping')
victory=definition.get_editor_property('victory_cue')
assert abs(victory.get_editor_property('duration')-4)<.02
quote=a.load_asset('/Game/Audio/Voice/Sevarog/VO_Sevarog_Death_01')
assert quote and quote.get_editor_property('duration')>0
boss_actor=unreal.get_default_object(a.load_blueprint_class('/Game/Blueprints/Encounter/BP_SevarogBoss'))
voice=boss_actor.get_editor_property('voice_component')
death=dict(voice.get_editor_property('voice_cues')).get(unreal.Name('Death'))
assert death and quote in death.get_editor_property('lines')
mode=unreal.get_default_object(a.load_blueprint_class('/Game/Blueprints/Encounter/BP_EncounterGameMode'))
assert mode.get_editor_property('music_definition')==definition
unreal.log('ENCOUNTER_MUSIC_VERIFIED: six lobby tracks, looping boss, four-second victory, death quote and GameMode reference')

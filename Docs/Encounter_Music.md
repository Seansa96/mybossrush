# Supplied Encounter Music

Sevarog: **Shadowforge Convergence**, AlkaKrab, from the user's supplied Tracks mp3 folder (track 2). Lobby: Kevin MacLeod's Celtic Impulse, Folk Round, Lord of the Land, Skye Cuillin, Suonatore di Liuto and Teller of the Tales.

Infernal Demon Lord overrides the shared boss track with **Whispers of the Abyss**, AlkaKrab (user-supplied track 1). Its BattleMusic property is editor-tunable; Sevarog retains the shared boss track. The derived WAV stays beside the other selections on D:, imported as /Game/Audio/Music/InfernalBoss. Music licensing and Git exclusions below apply equally to this track.

Lobby credits: Music by Kevin MacLeod (incompetech.com), licensed under Creative Commons Attribution 4.0 International, https://creativecommons.org/licenses/by/4.0/. Include these six titles, creator/source and license in the game's credits. Audio converted from user-supplied MP3 to PCM WAV for Unreal.

AlkaKrab's supplied license permits game use and timing/volume/transition edits, but prohibits redistribution of recordings as-is; it requests contacting the author for open-source game use. The license PDF and original MP3s stay in D:/GameAssetLibrary/Licensed/Music/MyBossRushSelection. No music recordings, WAVs, or imported SoundWaves are committed. Confirm terms with the author before an open-source release containing this music.

**Victory clip warning:** its metadata identifies Final Fantasy Victory Fanfare, attributed to AudioFX. This user-supplied clip is not established as royalty-free or covered by AlkaKrab's license. Keep it private and replace it or obtain appropriate rights before distribution. The derivative uses exactly seconds 0–4, with a 0.15-second fade-in and a fade-out from 2.5 to 4 seconds.

## Setup

Run BuildScripts/PrepareEncounterMusic.ps1 to stage originals and create derived WAVs on D:. Compile and run BuildScripts/InstallEncounterMusic.py through UnrealEditor-Cmd -ExecutePythonScript against each desired project. The installer creates missing assets only and never replaces a tuned definition. MYBOSSRUSH_MUSIC_LIBRARY overrides the source folder.

Settings: /Game/Audio/Music/DA_EncounterMusic. Edit playlist, sound references, volumes, voice ducking, fades and lobby gap in Editor. GameMode's MusicDefinition soft reference can select another definition; its music component is visible in the Blueprint.

Lobby uses a shuffled bag, avoids immediate repeats and has a short editable gap. Countdown/defeat fades music out; active combat loops the boss track. Victory fades the boss track promptly and plays the four-second cue quietly, ducked further while the death quote speaks. Other boss speech also ducks music. No adaptive stems, ability-driven crescendos or combat timing changes.

Restarting or returning to the lobby clears the victory cue. Teardown stops owned playback. Each local project needs its own imports because music is excluded from Git. No preview setup or launcher is required.

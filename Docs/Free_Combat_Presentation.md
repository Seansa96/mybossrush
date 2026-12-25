# Licensed Encounter Presentation

## Ownership and Installation

Implementation is on the `codex` branch. Per AGENTS.md, the primary workspace's Blueprint/UMG assets remain owned by Antigravity. Codex validates imports and Blueprint changes in the disposable, ignored `Saved/FreePresentationVerification` project, not in the primary playable project. No binary asset changes belong in this source commit.

After merging the source changes, the primary-workspace owner should close Unreal Editor, build, then run this focused installer against the real project:

```powershell
./BuildScripts/BuildEncounter.cmd
$editor = 'C:/Program Files/Epic Games/UE_5.2/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$project = (Join-Path (Get-Location) 'MyBossRush.uproject').Replace('\', '/')
$script = (Join-Path (Get-Location) 'BuildScripts/WireFreeCombatPresentation.py').Replace('\', '/')
& $editor $project "-ExecutePythonScript=$script" -Unattended -nop4 -nosplash -NullRHI -nosound
```

The default library is `D:/GameAssetLibrary`; override it with `MYBOSSRUSH_ASSET_LIBRARY` if needed. The existing Sevarog pack and Starter Content must be installed. If this is a fresh machine, run `SetupAssetLibrary.ps1` and `SelectCombatAssets.ps1` first (see Asset_Sources.md). ffmpeg must be on PATH for a first-time windup import. The installer does **not** run `SetupEncounter.py`, generate audio, rebuild animations, alter the map, or touch UI layouts.

It imports nine CC0 WAVs as new SoundWave assets into `/Game/Audio/Combat/FreePackAudition`, then assigns the eight active cues. The extra dodge whoosh remains an editor-selectable alternative. Source paths, CC0 declarations, and SHA-256 hashes are validated before import; only WAVs directly in the licensed selection folder are accepted. WoW exports are never searched, loaded, copied, converted, or imported by this installer.

## Wiring and Tuning

| Event | Editor owner | Sound / effect |
| --- | --- | --- |
| Auto-attack start | BP_Adventurer / AutoAttackComponent | Licensed swing via SwingSound |
| Auto-attack resolved contact | Same component | Licensed metal hit via HitSound; existing P_Sparks via HitImpactEffect |
| Strike commitment | DA_AdventurersStrike | Licensed heavier swing via CastSwingSound |
| Strike resolved contact | Same data asset | Licensed heavier metal hit via HitImpactSound; P_Sevarog_Melee_SucessfulImpact via HitImpactEffect |
| Successful dodge start | BP_Adventurer / DodgeComponent | RollSound; ground dust via RollEffect |
| Cone windup start | BP_SevarogBoss | ConeWindupSound; attached P_UltActivate via ConeWindupEffect |
| Cone resolution (hit or avoided) | BP_SevarogBoss | ConeImpactSound; ground arc P_UltMeshArc_Expanding via ConeImpactEffect |
| Player actually inside cone and vulnerable | BP_SevarogBoss | Existing PlayerHitSound hook, now assigned licensed thud |

All presentation fields are editable and Blueprint-readable/writable. Existing volume, pitch, cadence, and impact lifetime controls remain in place. New dodge controls: RollSoundVolume, RollSoundPitch, RollEffectScale, RollEffectDuration, RollEffectOffset, RollEffectRotation. New cone controls: ConeWindupEffectScale/Offset/Rotation and ConeImpactEffectScale/Duration/Offset/Rotation. Clear the new dodge sound/effect or cone effect references to disable them. Existing auto/Strike/cone audio fallback behavior is unchanged; mute those cues with their volume controls. No new gameplay component, stat system, or presentation manager was introduced.

Dodge dust stays at its takeoff location, deactivates after RollEffectDuration, and is destroyed at roll completion. Its maximum lifetime is bounded by the roll lockout. The roll audio stops on completion, death, reset, or EndPlay. Failed dodge input spawns nothing. Cone windup particles end when the existing windup sound stops (including reset/death/encounter stop); cone impact particles are destroyed after their cosmetic duration. The impact timer, particles, and impact audio are explicitly canceled during encounter cleanup. These bounds also handle donor effects authored as loops.

The windup source's peak is approximately -25 dBFS. First import applies +19 dB to a derived WAV under Intermediate/FreeCombatAudio, keeping the library original untouched; the imported asset is self-contained. Playback duration scaling uses the source WAV's actual duration (approximately 1.1104s) rather than changing the boss's gameplay windup. Existing source SoundWaves and prior generated combat audio are not overwritten.

## Preservation Rules

- References are migrated only when empty or still pointing at the exact old stock combat asset. Custom assets are preserved.
- Per-field metadata records the first migration. Re-running preserves later edits, including deliberate null references, custom sound levels, and different effect choices.
- Existing numeric tuning is not reset. The only stock presentation migrations are Strike's old 1.35 spark scale to 0.35 for the new donor impact, and the old 1.2s audio-reference duration to the actual licensed windup WAV duration. Differently tuned values remain untouched.
- Auto-attack/Strike contact times, attack cadence, damage, resources, GCD, queueing, montage timing, dodge movement/i-frames/charges/recharge, and boss windup/recovery/range/angle are unchanged.
- The precise cone ground telegraph remains authoritative. The new mesh arc is cosmetic and never participates in damage or targeting.
- Large packs, private references, raw archives, temporary projects, generated binaries, and local audition SoundWaves remain excluded from Git. Commit source/scripts/docs only; clones recreate ignored sounds with the installer.

## Verification and Feel Test

Run the pure Python migration policy tests with `python -m unittest discover -s BuildScripts/tests -v`. `BuildScripts/tests/VerifyFreeCombatPresentation.py` is an Unreal script for disposable projects only: it reloads persisted defaults, checks wiring, tests intentional clears/custom gain across another install, and verifies gameplay tuning is unchanged. Do not run it against user-authored production assets, because its preservation probes deliberately edit and restore properties.

Run `MyBossRush.Encounter` automation after the installer. The regression `MyBossRush.Encounter.VFX.DodgeAndConeLifetimePreserveTiming` exercises rejected dodge input, dust lifetime, reset/death cleanup, cone windup/contact timing, impact lifetime, and canceled reset timers using a looping test emitter. It is marked NonNullRHI: use a renderer (e.g. `-RenderOffscreen`), not `-NullRHI`, to exercise actual particles. Existing tests cover committed Strike across dodge, auto-attack cadence, queues, invulnerability, and retries.

Validation in the disposable project: UE 5.2.1 Development Editor build passed, all 17 encounter tests passed with rendering enabled (seven reported existing asset/import warnings), all four Python policy tests passed, and a fresh-process Unreal check confirmed saved references plus preservation of later clears/custom gain/gameplay tuning. The offscreen D3D12 startup logged a handled swap-chain ensure before the tests; this did not fail the suite. No listening mix or visual-scale approval is implied by these automated checks.

Finally play `/Game/Testing/Encounter`: listen for a distinct but restrained Strike; verify moving auto-attacks and mid-dodge committed hits remain synchronized; dodge into and out of the cone; test death/rematch during windup and impact. Check the cone outline remains visible, arc orientation matches the boss's forward direction, dust does not trail indefinitely, and no particles persist between attempts. Headless automation does not replace a human audio mix and visual-scale audition.

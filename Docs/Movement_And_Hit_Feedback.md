# Dodge Sliding and Player Hit Feedback

## Integration

Source changes live on `codex`; merge into the primary project through Antigravity. Do not replace its movement tuning, Blueprint subclasses, or authored UMG layouts.

Close the Editor and build after merging, then run:

```powershell
./BuildScripts/BuildEncounter.cmd
./BuildScripts/SetupPlayerHurtAudio.ps1
$editor = 'C:/Program Files/Epic Games/UE_5.2/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$project = (Join-Path (Get-Location) 'MyBossRush.uproject').Replace('\', '/')
$script = (Join-Path (Get-Location) 'BuildScripts/InstallPlayerHurtAudio.py').Replace('\', '/')
& $editor $project "-ExecutePythonScript=$script" -Unattended -nop4 -nosplash -NullRHI -nosound
```

Confirm `PLAYER_HURT_AUDIO_INSTALLED` in the log; Unreal can exit successfully even when Python fails. The installer imports missing SoundWaves and fills **only an empty** `PlayerHurtSounds` array on `/Game/UI/WBP_EncounterHUD`. It never rebuilds widget trees, replaces existing audio, or changes gameplay settings. Run it a second time to verify preservation. `MYBOSSRUSH_ASSET_LIBRARY` overrides the default D: library for the installer; pass the same path as `-LibraryRoot` to the setup script.

## Behavior and Tuning

- `BP_Adventurer > DodgeComponent > Dodge | Collision`: `bSlideAlongBosses` defaults on; `CollisionStepDistance` defaults to 20 cm. Smaller steps follow curved blockers more closely. Work per tick is bounded to 128 steps.
- Dodge uses swept CharacterMovement moves. On hitting `ATestEncounterBoss` (including Blueprint subclasses), unused displacement is redirected horizontally along its capsule. Initial lateral intent chooses the side; an exactly centered collision chooses a stable default side for that dodge. The side never alternates mid-roll.
- World geometry and non-boss actors still block. Sliding cannot pass through an adjacent wall, teleport through the boss, or push the player upward. A physically impassable corner can still stop a roll.
- Slide movement shares the original travel budget. Distance, ease-out curve, duration, charges, invulnerability, attack contact times, and the instant-ability queue are unchanged. This is not an automatic successful dodge: avoid the attack area or use the existing invulnerability window.
- `WBP_EncounterHUD > HUD | Hit Feedback`: 0.35-second fading health-bar and health-text tint, strength 0.65. Health damage uses red; fully absorbed shield hits use blue. The text cue remains visible when a fatal hit empties the bar. Duration, strength, colors, and the visual toggle are editable; authored resting colors are restored afterward.
- Existing health bars work immediately after the source merge. An optional `UBorder` named `DamageFeedbackBorder` can provide an additional frame flash in UMG; use a transparent-center border brush, not a solid full-screen overlay. No new layout is required or generated.
- `HUD | Hit Feedback | Audio`: three short female grunt variations, random with no immediate repeat when multiple distinct sounds exist; volume 0.35, minimum interval 0.5 seconds. Set volume to zero to mute. Null entries are ignored and duplicate entries do not bias selection.
- Only actual health damage produces a grunt. Shield-only hits still pulse the HUD. Healing, zero damage, avoided attacks and damage after death do not start cues. Fatal hits can cue once. Reset, observed-player changes and widget teardown stop audio and clear feedback.
- HealthComponent exposes `OnDamageReceived(HealthComponent, HealthDamage, ShieldDamage)` after existing damage/death processing, plus `OnHealthReset`. Damage arithmetic and return values remain unchanged. HUD cosmetics observe these events; gameplay never depends on audio or UI.

## Test

Run `Automation RunTests MyBossRush` in Unreal's Session Frontend or command line. Focused tests live under `MyBossRush.Feedback` and cover centered/glancing slides, capsule separation, travel budget, wall/corner blocking, coarse frames, toggle behavior, damage/shield tint, reset/death cleanup, and random audio selection/throttling.

In the encounter, roll toward Sevarog from straight ahead and both shoulders during cleave and lasers. Verify sideways translation without passing through walls. Take a health hit and a shield-only hit, then retry rapidly. Audition all three grunts at normal listening volume and tune strength/volume in `WBP_EncounterHUD`. Verify existing auto-attack and Strike contact timing remains intact. Automated checks cannot establish subjective movement or audio feel.

## Future Four-Player Co-op

No networking or multiplayer systems are added here. Keep single-player encounter tuning, but plan ownership/authority before adding many more systems. UE already includes networking; a new networking plugin is not the immediate requirement.

For co-op, server authority should own damage, resources, cooldowns, rewards and boss decisions; each local player should own input and HUD/audio. Shared encounter state must be client-visible rather than accessed only through GameMode. Boss targeting must support multiple players instead of assuming player index zero. Save data needs a stable player identity.

This dodge still runs outside CharacterMovement's predicted saved-move simulation. Using its sweep helpers does **not** make dodge network-predicted. Before co-op, implement predicted dodge through the CharacterMovement networking path (or an appropriate root-motion source) and synchronize authoritative state. An early two-client PIE smoke test is advisable before a large ability catalogue, even if full multiplayer testing, sessions and matchmaking are deferred.

References: [Epic networking overview](https://dev.epicgames.com/documentation/en-us/unreal-engine/networking-overview-for-unreal-engine), [networked character movement](https://dev.epicgames.com/documentation/en-us/unreal-engine/understanding-networked-movement-in-the-character-movement-component-for-unreal-engine).

# Sevarog Presentation Audition

Source/scripts are on codex. Authored Blueprint, mesh/material and audio changes are validated only in the ignored preview project. Main is not changed. After merging, Antigravity should build and run `BuildScripts/InstallSevarogPresentation.py` through UnrealEditor-Cmd's `-ExecutePythonScript` against the real project. Do not run the general encounter builder. The installer requires the existing Sevarog pack, Courtyard wall_pillar import and licensed audio library.

## Sources

- [Epic Paragon: Sevarog](https://www.fab.com/listings/a4882b5e-cfad-4830-a3dd-46a6c31a79b2): free Unreal Engine character/FX pack, **not CC0**. Use under its Epic license. Large originals and their dependencies stay at D:/GameAssetLibrary/Licensed/VFX/ParagonSevarog; preserve original paths. No new full-pack download or Git inclusion.
- UntamedPixels Game SFX: existing CC0 library at D:/GameAssetLibrary/Licensed/Audio/UntamedPixels_GameSFX. Existing source and license records are documented in Asset_Sources.md. Five unmodified nonmusical spell clips are selected from 07_magic_spells. No original audio is generated, and private WoW assets are never used.
- Runestone visual: existing CC0 Kenney Castle Kit wall_pillar, imported by the courtyard installer. The capsule, targetability, health and spawn rules remain unchanged.
- Character material pass: existing Unreal mannequin materials retain their original UV textures. Two new tint instances add blue/brass differentiation to Quinn. Quartermaster's existing cylinder receives Starter Content oak material only when using an engine default. This is **not** a humanoid model replacement or a new character texture pack.

## Wiring and Tuning

BP_SevarogBoss exposes Particle, Scale, Lifetime and Offset for SoulCastEffect, SoulImpactEffect, CataclysmChannelEffect, CataclysmBlastEffect and ShacklesPulseEffect.

Soul casting uses P_SiphonCasting; resolution bursts P_SiphonImpact at the player's position. No projectile or damage delay is introduced. Cataclysm channels P_UltimateLooping and resolves P_Sevarog_Subjugate_Blast. Shackles pulses P_SubjugateSwirls at Sevarog's feet. Existing cone arc/windup effects remain: their free-pack wiring already preserves the precise cone telegraph.

Channel effects stop on interrupt, resolution and reset. Short effects have bounded lifetimes and are destroyed on cleanup/EndPlay. Particle scale never affects damage range. The Cataclysm haze, attack geometry and hit timers are unchanged.

Sound references remain editable on the boss Blueprint. Rising Soul Bolt and Cataclysm audio uses each clip's duration for pitch-based cast synchronization. This can change timbre; audition shorter/longer cast durations. The installer replaces only missing or original synthesized cues once, retaining custom references. A metadata marker also preserves later VFX edits, including intentionally cleared references.

## Verify Before Main

Build passed and all 19 MyBossRush.Encounter tests passed in the disposable preview (eight tests retained particle warnings). The preview animation folder was synced to include current locomotion assets before the final run. Visual sizing and subjective audio character are not established by these tests.

Use UserScripts/PreviewCourtyard.cmd. Check Soul Bolt interruption, Cataclysm channel and blast, pulses during Shackles, runestone death, player death and quick rematches. Check several viewing angles for donor effects obscuring telegraphs. Adjust size/offset/volume in Editor. Audio selections require a listening pass; this installer does not establish that they satisfy the desired sinister character.

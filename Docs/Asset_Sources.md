# Third-Party Asset Sources & Audition Record

## Selected Fantasy Runestone

Low Poly Fantasy Rune Stone by Danciu Cristian-Alexa, **CC BY 4.0**, supplied by the user from Sketchfab. This is not CC0. Source, required credit, changes and installation are recorded in [Runestone_Credits.md](Runestone_Credits.md). Original FBX/textures remain at D:/GameAssetLibrary/Licensed/Props/DanciuRuneStone; the preview installer replaces the old courtyard pillar without changing collision or encounter rules.

## Quartermaster Merchant

[Mint Medieval Merchant](https://mint.gg/free-3d-models/medieval-merchant-character), publisher-declared CC0. The original GLB, extracted textures and converted FBX stay at D:/GameAssetLibrary/Licensed/Characters/MintMerchant. Reacquire with BuildScripts/SetupMerchant.ps1; conversion and non-destructive preview installation are documented in [Quartermaster_Model.md](Quartermaster_Model.md). Static model only; integrated display base retained.

## Fortified Courtyard Preview

[Kenney Castle Kit](https://kenney.nl/assets/castle-kit), CC0: selected walls, pillars, towers, banners, trees, rocks and hills. Originals and archive stay at `D:/GameAssetLibrary/Licensed/Environment/KenneyCastle`; no full pack enters Git. Reacquire with `BuildScripts/SetupCourtyardAssets.ps1`. See [Courtyard.md](Courtyard.md) for import commands, preview launcher, pinned archive hash and preservation rules. Existing Unreal Starter Content supplies the paving texture. This environment pass does not replace the sword, vendor character or runestone gameplay actors.

Imported third-party originals are stored in separate folders under `Content/ThirdParty/` and `Content/ParagonSevarog/`. Download archives, new sound packs, and private references live outside Git in `D:\GameAssetLibrary`. Existing project template assets (`ABP_Quinn`, `ABP_Manny`, `SKM_Quinn`, `ThirdPersonMap`) are preserved unmodified.

## 1. Player Weapon — Medieval Knight Arming Sword

- **Listing**: [Medieval Knight Arming Sword - Forged Steel (4K PBR)](https://www.fab.com/listings/8064634e-2af4-4d40-a1fe-bbfd683278bd)
- **Publisher / Seller**: `MirZAD_3d` (via Fab)
- **Price / Entitlement**: Free
- **License / Terms**: Creative Commons Attribution 4.0 (**CC-BY 4.0**; attribution to `MirZAD_3d` required) + Fab EULA.
- **Source Package**: `knightarmingsword_fbx.zip` (`SM_KnightArmingSword.fbx` + 4K PBR PNGs: `BaseColor`, `Normal_DirectX`, `ORM`).
- **UE 5.2 Compatibility**: Verified via FBX static mesh import at `100.0` uniform scale (source FBX authored in meters; rescaled to centimeters) and custom PBR material `M_KnightArmingSword` (`R=AO`, `G=Roughness`, `B=Metallic`, DirectX Y- normal map).
- **Project Location**: `Content/ThirdParty/MirZAD_ArmingSword/`
- **Audition Result**: Passed. Attached to Quinn's `hand_r` (`RelativeLocation=(-7.5, 2.5, 1.0)`, `RelativeRotation=(-12, 0, 0)`, `Scale=0.85`, no collision). Right-hand grip wraps the handle with pommel and crossguard aligned and off-hand empty.

## 2. Player Combat & Dodge Animations — Quaternius Universal Animation Library 1 & 2

- **Auditioned Via**: KinemIQ listings ([Sword Slash A](https://kinemiq.app/animations/sword-slash-a/), [Heavy Slash B](https://kinemiq.app/animations/sword-heavy-slash-b/), [Dodge Roll](https://kinemiq.app/animations/dodge-roll/)), which credit upstream CC0 clips by **Quaternius**. Because KinemIQ restricts free exports without an account after 1 export, original unedited in-place archives were acquired directly from Quaternius's official itch.io pages:
  - [Universal Animation Library (Standard)](https://quaternius.itch.io/universal-animation-library)
  - [Universal Animation Library 2 (Standard)](https://quaternius.itch.io/universal-animation-library-2)
- **Publisher / Author**: `@Quaternius`
- **Price / Entitlement**: Free
- **License / Terms**: **CC0 1.0 Universal (Public Domain Dedication)** — confirmed in `License.txt` inside both archives.
- **UE 5.2 Compatibility**: Verified via UE 5.2 Interchange GLB import using duplicated `/Interchange/Pipelines/DefaultAssetsPipeline` (`IP_Quaternius_30Hz` / `IP_Quaternius_UAL2`) with `30Hz` baking and frame snapping enabled (filtering out unrelated clips with mismatched keyframe counts). Retargeted to `SKM_Quinn` / `SK_Mannequin` via `IK_Quaternius` and `RTG_Quaternius_to_UE5Manny` (with Quinn's target retarget pose aligned to `MM_T_Pose`, verified within `<1.5°` arm alignment error, pure FK limb retargeting, root motion disabled, and `ForceRootLock=true`).
- **Project Locations**:
  - Originals & IK Rig/Retargeter: `Content/ThirdParty/Quaternius_UAL/`
  - Retargeted clips & Montages: `Content/Animations/Adventurer/`
- **Audition Results**:
  - **Auto-Attack (`RTG_Sword_Regular_A` -> `AM_AutoAttack`, `0.433s`, `UpperBody` slot)**: Passed. One-handed right-to-left slash (`hand_l` stays free), peak swing velocity at `0.253s`. Configured `ContactTime = 0.25s`.
  - **Adventurer's Strike (`RTG_Sword_Regular_B` -> `AM_AdventurersStrike`, `0.533s`, `UpperBody` slot)**: Passed. Distinct one-handed left-to-right heavy cleave (`min_hand_dist = 25 cm`, expanding to `87 cm`), peak extension/speed at `0.25–0.28s`. Configured `ContactTime = 0.27s`.
  - **Dodge Roll (`RTG_Roll` -> `AM_DodgeRoll`, trimmed `0.136s..0.887s` = `0.751s`, `DefaultSlot`)**: Passed. Trimming the `0.48s` stand-up recovery tail brings playback over the `0.35s` dodge duration to `~2.14x` with `0.10s` blend-out into `ABP_Quinn` locomotion, preserving `400 cm / 0.35s / 0.20s` invulnerability cleanly without root drift or Foot IK floor pinning.

## 3. First Boss — Paragon: Sevarog

- **Listing**: [Paragon: Sevarog](https://www.fab.com/listings/a4882b5e-cfad-4830-a3dd-46a6c31a79b2)
- **Publisher / Seller**: `Epic Games` (via Fab / Epic Games Launcher)
- **Price / Entitlement**: Free
- **License / Terms**: **Fab Standard License**. Listing restriction: *"You may not use the trademark PARAGON to advertise or name your game."*
- **UE 5.2 Compatibility**: Verified supported (`4.19–4.27`, `5.0–5.9`), installed via Epic Games Launcher into `Content/ParagonSevarog/`.
- **Visual Reuse Scope**: Visual skeletal mesh (`Sevarog`), idle (`Idle`), cone attack (`Ultimate_Swing_120fps`), and death (`Death_front`) clips only. Zero Paragon donor Blueprints, AnimBPs, or gameplay systems are reused.
- **Project Locations**:
  - Originals: `Content/ParagonSevarog/` (untouched)
  - Project Boss AnimBP & Montage: `Content/Animations/Boss/ABP_SevarogBoss`, `Content/Animations/Boss/AM_SevarogConeAttack`
- **Audition Result**: Passed. `Ultimate_Swing_120fps` (`2.633s`, 120fps source, impact at `t = 0.755s`) plays at `AttackImpactTime / WindupDuration` (`~0.63x` for `1.2s` windup) so the colossal hammer smash aligns with the 100% windup bar and ground cone impact, then accelerates cleanly to `>= 1.0x` to finish recovery within `RecoveryDuration` (`2.0s`).

## 4. External Combat Sound and VFX Library

The asset library is `D:\GameAssetLibrary`. The focused `WireFreeCombatPresentation.py` installer wires this selection into a compiled encounter without invoking the general map/UI/audio-generation builder. Imports and Blueprint changes are validated in an ignored disposable project, while the primary workspace's binary assets remain owned by Antigravity. See [Free_Combat_Presentation.md](Free_Combat_Presentation.md) for deployment, preservation rules, tuning, and testing. Human listening/visual-scale approval remains required.

### Licensed sound sources

- [800 Free Game Sound Effects by UntamedPixels](https://untamedpixels.itch.io/gamesoundeffects): free CC0 collection. Original source credits are in the downloaded `Files/LICENSES.txt`; retained alongside the shortlist. Sword, movement, and boss sound candidates come from this collection.
- [Basic Spell Impacts by lentikula](https://lentikula.itch.io/freecc0-basic-spell-impacts-sfx): 20 CC0 elemental spell impacts (48 kHz, 24-bit WAV), retained as future-class alternatives rather than adding elemental magic to the physical Strike.
- Both archives, extracted files, and source-page snapshots live under `Licensed/Audio/`. `Licenses/AudioPacks.json` records archive hashes and URLs. These packs are outside Git.

### Current shortlist

`Selections/MyBossRush/CombatAssets.json` records exact source filenames, hashes, target properties, and timing. The nine staged WAVs total approximately 1 MB and remain external until auditioned. No new audio was synthesized.

| Action | Sound candidates | VFX candidates |
| --- | --- | --- |
| Sword auto-attack | `SFX_AutoAttack_Swing`, `SFX_AutoAttack_Hit` | Existing StarterContent `P_Sparks` |
| Adventurer's Strike | `SFX_AdventurersStrike_Swing`, `SFX_AdventurersStrike_Hit` | Sevarog `P_Sevarog_Melee_SucessfulImpact`, audition at small scale |
| Dodge | `SFX_Dodge_Movement`; optional `SFX_Dodge_Whoosh_Alternate` | Sevarog `P_Sevarog_Relentless_Dustkick`, brief ground burst |
| Cone windup | `SFX_Boss_ConeWindup` | Sevarog `P_UltActivate`, attached boss/hammer audition |
| Cone impact | `SFX_Boss_ConeImpact`; `SFX_Boss_PlayerHit` only on confirmed hit | Sevarog `P_UltMeshArc_Expanding`, cosmetic only |

Technical checks confirm all selected WAVs decode as stereo 48 kHz, have nonzero duration, and have peaks below 0 dBFS. This does not establish perceptual quality or absence of clipping in the original recordings. The windup source is quiet (about -25 dBFS peak); adjust per-cue gain during audition. Do not change system volume to compensate. Hit cues should fire at existing gameplay contact resolution, not montage start; dodge should sound only on successful activation.

The existing Paragon pack has been copied to `Licensed/VFX/ParagonSevarog/Content/ParagonSevarog` with all 1,071 files (approximately 1.45 GB decimal) and donor folder paths intact. Restore that entire folder at `Content/ParagonSevarog`, or reacquire the free pack through the Fab listing in section 3 / Epic Launcher Library, selecting this UE 5.2 project. Do not import loose `.uasset` files, flatten paths, or copy particle files without dependencies. `P_Sparks` comes from the project's existing Starter Content, not the Sevarog backup. Preview donor particles in-editor before adoption: attachments, orientation, scale, looping, and bounds can require project-specific setup. Preserve the precise cone ground warning; an expanding mesh arc must never imply a different hit area.

### Recreate and audition

Run from the `MyBossRush-codex` worktree in PowerShell:

```powershell
./BuildScripts/SetupAssetLibrary.ps1 -IncludeWoWTools
./BuildScripts/ExportWoWCombatReferences.ps1 -CreateWavPreviews
./BuildScripts/SelectCombatAssets.ps1
```

The first script requests the normal free itch.io download links (no purchase or account required at setup time), retains notices, and stores the packs on D:. The third copies missing Sevarog backup files without mirroring, deleting, or overwriting existing files. Restore a fresh folder if the donor version changes; it is not an automatic version synchronizer.

For a manual audition, import only `Selections/MyBossRush/Audio/*.wav` into `/Game/Audio/Combat/FreePackAudition` as **new** SoundWave assets. The focused installer automates that import and one-time migration of stock presentation references; custom references and subsequent editor edits are preserved. It also populates the new dedicated dodge and cone effect hooks. Preview the particle paths from the JSON in the source project. No animation timing, damage logic, map, or shared UMG layout is modified. Coordinate real Blueprint asset updates in the primary worktree with its owner.

Check repeated auto-attacks for fatiguing transients, Strike for a distinct readable contact, dodge at its 0.35-second duration, and boss windup/impact at the current 1.2-second windup. Test successful dodge, player hit, interrupted windup, death/reset, and rapid rematches for stale sounds or lingering particles. Stop looped donor effects explicitly when integrating them.

### Private WoW reference experiment

Local source: `D:\Program Files(x86)\World of Warcraft`, product `wow_classic`, build `3.4.3.52237`. [Official CASCExplorer/CASCConsole release source](https://github.com/WoW-Tools/CASCExplorer) and the [public filename index](https://github.com/wowdev/wow-listfile) are retained under `Tools/`. The exporter uses local-storage mode and an exact 18-file allowlist, not a bulk export. All 18 exported successfully; their original paths and SHA-256 hashes are recorded in `PrivateReference/WoW/ExportManifest.json`.

The nine combat sounds cover weapon whooshes, one-handed sword hits, Cleave, and Whirlwind. Nine raw VFX files cover Cleave, Warrior Shockwave, shockwave textures, and dust. WAV preview copies are under `PrivateReference/WoW/Audio`. Raw `.m2`, `.skin`, and `.blp` files are reference material only: dependencies are incomplete, textures have not been converted, and these are not usable Unreal particle systems. No music, dialogue, encryption workaround, missing-content reconstruction, or gameplay integration is included. Private export does not establish redistribution permission; these assets stay separate from licensed selections and must not enter Git or a distributed build.

### Git policy

Keep the entire D: library external. `.gitignore` additionally excludes local `AssetLibrary/`, `Content/PrivateReference/`, `Content/ThirdParty/WoW/`, `Content/ThirdParty/FreePacks/`, and `Content/Audio/Combat/FreePackAudition/`, alongside the existing Sevarog and archive exclusions. Only source scripts, documentation, and ignore rules are intended for Git. Run `BuildScripts/CheckGitLimits.ps1` before committing any future imports. Ignore rules do not untrack files already committed; review staged changes before pushing.

## 5. Commerce and Ability Icons - Ravenmore

- Publisher: **Ravenmore**, [official Fantasy Icon Pack](https://ravenmore.itch.io/fantasy-icon-pack).
- Free 2017 PNG subset (`RavenmoreIconPack_2017.zip`, official upload 649305). The prototype uses ten unchanged 128px icons; the larger PSD, unused images and archive stay outside the project at `D:/GameAssetLibrary/Licensed/UI/RavenmoreFantasyIcons`.
- Publisher permission allows commercial game projects; credit/link is appreciated. **This is not CC0.** Do not redistribute the originals as another asset pack, use them for NFTs, or train AI on them. A publisher-page snapshot is retained by SetupCommerceIcons.ps1.
- Audited archive SHA-256: `17F8328420CFCB28780BB632E5D2F26C32722E31B5F7568C353544BD8A86999C`. The setup/import scripts pin this version and never overwrite edited imported textures.
- Ability placeholders: Strike = sword, Flourish = gold sword, Rend = dagger, Interrupt = hammer, Dash = boot, Defense = shield, Poise = helmet, Rage = double axe. These are readable prototype symbols, not final bespoke ability illustrations. Test gear uses wood/silver/gold swords, armor and boots.
- Selected Unreal textures: `/Game/UI/Icons/Ravenmore/T_UI_*`. Optional `Icon` properties on AbilityDefinition and GearItemDefinition allow replacement directly in Editor.
- See [Commerce_UI.md](Commerce_UI.md) for the focused installer, preservation rules, persistent buyback and rendered UI checks. No WoW export or image-reference icon is imported.

## 6. Player Hurt Vocals - Nocturnal_Vanguard / AuraVoice

- Original author recording: [Female Hurt Grunts & Groans](https://opengameart.org/content/female-hurt-grunts-groans), published February 14, 2023. The publisher identifies herself as AuraVoice and offers these past-project SFX under **CC0**. These are nonverbal vocal sound effects, not music.
- Original OGG SHA-256: `80A9FB09203BB8FEB065BA15197609B118CBE167C9A2264670A31EE22C384ADB` (48 kHz mono, 12.953375 seconds). Source, publisher-page snapshot and CC0 notice stay at `D:/GameAssetLibrary/Licensed/Audio/NocturnalVanguard_FemaleHurt`.
- `BuildScripts/SetupPlayerHurtAudio.ps1` trims three existing takes at 0.30, 2.06 and 3.68 seconds into 0.88, 0.70 and 0.50-second mono PCM WAVs. Short edge fades and loudness normalization are editing only; no audio is generated. Requires ffmpeg on PATH. Existing selections are never overwritten.
- Selected files and hash/provenance manifest: `D:/GameAssetLibrary/Selections/MyBossRush/Audio/PlayerHurt`. `BuildScripts/InstallPlayerHurtAudio.py` verifies the manifest and imports only these three into `/Game/Audio/Combat/PlayerHurt`. Imports remain ignored by Git and never touch the private WoW reference folder.
- See [Movement_And_Hit_Feedback.md](Movement_And_Hit_Feedback.md) for the focused, non-destructive HUD wiring and tuning. Audio preference and movement feel still require an in-game listening/playtest pass.

## Infernal Demon Lord

User-supplied Boss_Demo_Pack.zip, Made by Natan (studio.tripo3d.ai / rapidassets.ai). The supplied LICENSE.txt allows game use and modification but restricts raw redistribution. Keep source files under Saved/DemonSource and the imported model and Blueprint under Content/InfernalLord, outside Git.

After compiling the editor target, run UnrealEditor-Cmd with the project path and -ExecutePythonScript pointing at BuildScripts/InstallInfernal.py. It reads the archive from Downloads, imports the embedded texture, mesh and 17 clips, locks the run root, and creates BP_InfernalLord only if missing. Existing assets are preserved. Assign that class to the GameMode InfernalClass for explicit cooking; the editor also looks it up by path.

Lobby: approach the cylinder by spawn, E for Arena Marshal, 1 for Sevarog or 2 for Infernal Demon Lord. E cancels. Walk through the existing gate. Choice lasts through retries and lobby returns until the session ends. Tune MarshalOffset in the GameMode and Infernal settings on BP_InfernalLord.

First-pass sequence: charge, rain, interruptible rage, Dance (jump, fast rain, wall, charge), exposed window, Chaos Rain, then Eruption. Successful rage accelerates attack casts and recovery by 1.4x, preserving lock, reaction and special phase timers. Each meteor can hit independently. The three smaller demons use Tab targeting. Each surviving imp sends a wall toward center. Eruption closes the arena after its ten-second cast and ignores shields and dodge. Geometry and pitched grunt audio are placeholders. Run MyBossRush.Infernal.Sequence in Unreal Automation.

Infernal voice update: BuildScripts/InstallInfernalAudio.py imports 23 supplied WAVs from Downloads/infernal_demon_lord_voicelines into ignored Content/Audio/Voice/Infernal. It also imports the local InfernalBoss.wav music selection. It fills missing Blueprint voice pools without overwriting populated/tuned pools. Cue pools map charge windup, actual charge grunts, Abyssal Rain, Chaos Rain, Dance, rage cast, successful interrupt, pull, Eruption, and death. Numbering aliases for idl_pull2 and idL-successfulinterrupt_1 are handled explicitly. Playback uses the existing voice component, no-repeat selection, original pitch, and existing music ducking. The pull introduction takes precedence over the first charge windup; charge release and subsequent abilities may cut prior lines. Successful interrupt cuts cast speech immediately. Small summoned imps do not emit boss dialogue. Death uses idl_death.

# How to Play

## Launch

Open `MyBossRush.uproject` in Unreal Engine 5.2.1, open `/Game/Testing/Encounter`, and press Play. `UserScripts/PlayEncounter.cmd` launches the same arena as a standalone game through the installed editor. A compiled Development Editor build is required; this is not a packaged executable.

## Controls

- **WASD**: move. **Mouse**: look. **Space**: jump.
- **Left Shift**: dodge roll in the movement direction (forward, backward, or lateral), or forward while stationary.
- **1–8**: Action Bar slots (Slot 1 starts with Adventurer's Strike; Slot 2 with Adventurer's Flourish; newly unlocked abilities auto-populate open slots and can be reassigned in the Ability Tree).
- **E**: interact with the Lobby Quartermaster Vendor when nearby.
- **Tab**: cycle targets between living Shackles of Night Runestones and Sevarog.
- **I** or **B**: toggle Inventory & Equipment menu.
- **K**: toggle Adventurer Ability Tree & Action Bar slot assignment menu.
- **Esc**: close open menus.
- **R**: quick rematch after Victory or during defeat reset.

## Encounter

The boss (**Sevarog**) is selected automatically. Combat starts after a three-second countdown. Quinn wields the Medieval Knight Arming Sword in her right hand with an empty off-hand. Auto-attacks use the equipped weapon (15 damage per swing), pause outside 200 cm, resume on returning, and apply damage at visible sword contact (`0.25s`). Adventurer's Strike requires a living target within 250 cm and resolves damage at sword contact (`0.27s`). Hit impact sparks appear at damage resolution so hits remain readable even when resolving mid-dodge. Mana starts at 100 and regenerates at 5 per second.

Sevarog has 1000 HP. He locks his facing toward the player, rears his hammer through a 1.2-second cone windup synchronized to the ground cone warning and HUD windup bar, strikes once for 25 damage at impact, then recovers for two seconds. Move outside the cone or time a dodge to avoid impact.

Dodge travels up to 400 cm over 0.35 seconds, stopping at obstacles, and aligns Quinn with the travel direction using the authored `AM_DodgeRoll` montage. The first 0.20 seconds grant invulnerability against the boss attack. Two charges recharge sequentially, one per four seconds. Auto-attacks continue mechanically during dodge. A Strike that has already started remains committed when dodge interrupts its montage and resolves once at contact time if the captured target is still valid, alive, and in range. A Strike first requested during dodge waits in the latest-input-wins queue until both dodge lockout and global cooldown end; Mana is spent only at committed execution.

Death stops combat, cancels all pending hits and montages, and resets the encounter after two seconds, followed by another countdown. Victory plays Sevarog's death animation and waits for `R`. Each retry restores HP, Mana, dodge charges, boss health, animations, and combat timers with no stale state.

## Tuning and Assets

All encounter tuning knobs and HUD elements are exposed directly in Unreal Editor via Blueprints, DataAssets, and a UMG Widget Blueprint (edit, click **Compile & Save**, and press **Play**):

- **`/Game/Blueprints/Encounter/BP_Adventurer`** (`AAdventurerCharacter`): exposes all combat subcomponents (`AutoAttackComponent`, `AbilityComponent`, `DodgeComponent`, `HealthComponent`, `ResourceComponent`, `TargetingComponent`, `EquipmentComponent`, `WeaponDamageComponent`), `AdventurerStrikeDefinition`, `StartingWeapon`, `SwordMesh`, `WeaponAttachSocket`, and sword transform offsets.
  - **AutoAttackComponent**: `AttackRange`, `AttackSpeed`, `BaseDamage`, `ContactTime` (`0.25s`), `AttackMontage`, `MontagePlayRate`, `HitImpactEffect`, `HitImpactScale`, and rhythmic audio knobs (`SwingSound`, `HitSound`, `CadenceCycleLength`, `CadencePitchStep`, `CadenceResetWindow`, `PitchRandomVariance`).
  - **AbilityComponent**: `AbilityRange`, `GlobalCooldownDuration`, `KnownAbilities`, `DefaultHitImpactEffect`, and `DefaultHitImpactSound`.
  - **DodgeComponent**: `Distance` (`400`), `Duration` (`0.35s`), `InvulnerabilityStart` (`0.0s`), `InvulnerabilityDuration` (`0.20s`), `MaxCharges` (`2`), `RechargeTime` (`4.0s`), `RollMontage` (`AM_DodgeRoll`), `AnimationDuration`, `AnimationPlayRate`, and `RollBlendOutTime`.
- **`/Game/Testing/DA_AdventurersStrike`** (`UAbilityDefinition`): `BaseDamage`, `ManaCost`, `Cooldown`, `CastTime`, `AttackMontage`, `ContactTime` (`0.27s`), `MontagePlayRate`, `HitImpactEffect`, `HitImpactScale`, `CastSwingSound`, `HitImpactSound`, and audio volume/pitch sliders.
- **`/Game/Testing/DA_TrainingSword`** (`UGearItemDefinition`): `WeaponDamageRange` (`MinDamage`/`MaxDamage`) and `StatModifiers`.
- **`/Game/Blueprints/Encounter/BP_SevarogBoss`** (`ATestEncounterBoss`): `BossDisplayName`, `ConeRange`, `ConeAngle`, `ConeDamage`, `WindupDuration`, `RecoveryDuration`, `Health`, `BossSkeletalMesh`, `BossAnimClass`, `ConeAttackMontage`, `IdleAnimation`, `DeathAnimation`, `AttackImpactTime` (`0.755s`), `MinRecoveryPlayRate`, mesh transform offsets, and attack audio (`ConeWindupSound`, `bScaleWindupSoundToDuration`, `ConeImpactSound`, `PlayerHitSound`, and volume/pitch sliders).
- **`/Game/Audio/Combat/`**: stylized non-realistic combat `SoundWave` assets (`SFX_AutoAttack_Swing`, `SFX_AutoAttack_Hit`, `SFX_AdventurersStrike_Swing`, `SFX_AdventurersStrike_Hit`, `SFX_Boss_ConeWindup`, `SFX_Boss_ConeImpact`, `SFX_Boss_PlayerHit`) — swap or tune directly in the Blueprints/DataAssets.
- **`/Game/UI/WBP_EncounterHUD`** (`UEncounterHUDWidget`): editable UMG Widget Blueprint exposing independently-positioned/toggleable containers for Boss Health/Cast bars (distinguishing uninterruptible orange **Cleave** vs. interruptible purple **Soul Bolt**), **Target Debuffs/DoTs** (`TargetDebuffsBox`), Player Health/Mana bars, **Player Buffs** (`PlayerBuffsBox`), Dodge status/recharge bar, **WoW-style 8-slot Action Bar** (`ActionBarBox`), Lobby prompts (`InteractionPromptText`), and encounter banner—all backed by `BindWidgetOptional`, `BlueprintPure` view getters (`GetPlayerBuffs`, `GetTargetDebuffs`, `GetActionBarSlots`), and customizable style/visibility properties for both Unreal Editor and future player UI Edit Mode.
- **`/Game/Blueprints/Encounter/BP_EncounterHUD`** (`AEncounterHUD`): sets `HUDWidgetClass` (`WBP_EncounterHUD`) and ground telegraph cone colors (`ConeStartColor`, `ConeEndColor`, `ConeFillAlpha`).
- **`/Game/Blueprints/Encounter/BP_EncounterGameMode`** (`AMyBossRushGameMode`): wires `DefaultPawnClass` (`BP_Adventurer`), `HUDClass` (`BP_EncounterHUD`), `BossClass` (`BP_SevarogBoss`), `BossSpawnDistance`, `StartCountdownDuration`, and `DefeatRetryDelay`.

See `Docs/Asset_Sources.md` for third-party asset attributions, licenses, and UE 5.2 import/retargeting details.

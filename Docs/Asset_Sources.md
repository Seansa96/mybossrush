# Third-Party Asset Sources & Audition Record

All third-party originals are stored in separate folders under `Content/ThirdParty/` and `Content/ParagonSevarog/`. Existing project template assets (`ABP_Quinn`, `ABP_Manny`, `SKM_Quinn`, `ThirdPersonMap`) are preserved unmodified.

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

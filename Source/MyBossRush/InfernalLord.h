#pragma once

#include "CoreMinimal.h"
#include "TestEncounterBoss.h"
#include "InfernalLord.generated.h"

UCLASS(Blueprintable)
class MYBOSSRUSH_API AInfernalLord : public ATestEncounterBoss
{
	GENERATED_BODY()
public:
	AInfernalLord();
	void ResetEncounter(APawn* Player) override;
	void SetEncounterActive(bool bActive) override;
	void EndPlay(const EEndPlayReason::Type Reason) override;
	void Tick(float Delta) override;
	bool IsCasting() const override;
	bool IsCurrentCastInterruptible() const override;
	bool TryInterruptCast() override;
	FString GetCurrentCastName() const override;
	float GetCurrentCastDuration() const override { return Duration; }
	float GetCurrentCastProgress() const override;
	float GetCurrentCastRemainingSeconds() const override { return FMath::Max(0.f, Duration - Age); }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="5", UIMax="5"))
	float TrackTime = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="2", UIMax="2"))
	float LockTime = .5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="5000", UIMax="5000"))
	float ChargeSpeed = 2500.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="250", UIMax="250"))
	float LaneRadius = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="100", UIMax="100"))
	float ChargeDamage = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="3", UIMax="3"))
	float StunTime = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="5", UIMax="5"))
	float RainCast = 1.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="4", UIMax="4"))
	float FallDelay = 1.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="1", UIMin="1", ClampMax="40", UIMax="40"))
	int32 MeteorCount = 20;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="300", UIMax="300"))
	float MeteorRadius = 105.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="150", UIMax="150"))
	float MeteorDamage = 50.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="6", UIMax="6"))
	float RageTime = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="1", UIMin="1", ClampMax="3", UIMax="3"))
	float HasteFactor = 1.4f;
	/** Minimum breathing room (seconds) after an ability finishes before starting the next scheduled ability (scaled down by HasteFactor if Rage completes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Schedule", meta=(ClampMin="0.0", UIMin="0.0", ClampMax="10.0", UIMax="10.0"))
	float Recovery = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Schedule", meta=(ClampMin="0.0", UIMin="0.0", ClampMax="60.0", UIMax="30.0"))
	float FirstChargeDelay = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Schedule", meta=(ClampMin="1.0", UIMin="1.0", ClampMax="60.0", UIMax="30.0"))
	float ChargeCooldown = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Schedule", meta=(ClampMin="0.0", UIMin="0.0", ClampMax="60.0", UIMax="30.0"))
	float FirstRageDelay = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Schedule", meta=(ClampMin="1.0", UIMin="1.0", ClampMax="60.0", UIMax="30.0"))
	float RageCooldown = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Schedule", meta=(ClampMin="0.0", UIMin="0.0", ClampMax="60.0", UIMax="30.0"))
	float FirstRainDelay = 15.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Schedule", meta=(ClampMin="1.0", UIMin="1.0", ClampMax="60.0", UIMax="30.0"))
	float RainCooldown = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Schedule", meta=(ClampMin="0.0", UIMin="0.0", ClampMax="120.0", UIMax="60.0"))
	float FirstDanceDelay = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Schedule", meta=(ClampMin="5.0", UIMin="5.0", ClampMax="120.0", UIMax="60.0"))
	float DanceCooldown = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Schedule", meta=(ClampMin="0.0", UIMin="0.0", ClampMax="120.0", UIMax="90.0"))
	float FirstChaosDelay = 45.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Schedule", meta=(ClampMin="5.0", UIMin="5.0", ClampMax="120.0", UIMax="60.0"))
	float ChaosCooldown = 30.f;

	/** Encounter elapsed time (seconds) when Eruption enrage becomes ready (casts immediately after any in-progress ability finishes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Schedule", meta=(ClampMin="10.0", UIMin="30.0", ClampMax="300.0", UIMax="240.0"))
	float EruptionTriggerTime = 120.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="4", UIMax="4"))
	float LeapTime = 1.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="1", UIMax="1"))
	float ComboFactor = .25f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="6", UIMax="6"))
	float WallCast = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="1200", UIMax="1200"))
	float WallSpeed = 510.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="700", UIMax="700"))
	float GapWidth = 300.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="150", UIMax="150"))
	float WallDamage = 50.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Fire Wave", meta=(ClampMin="30", UIMin="80", UIMax="350"))
	float WaveHeight = 165.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Fire Wave", meta=(ClampMin="0", UIMin="0", UIMax="100"))
	float CrestCurl = 48.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Fire Wave", meta=(ClampMin="0", UIMin="0", UIMax="3"))
	float FlameSpeed = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Fire Wave")
	TObjectPtr<UMaterialInterface> WaveMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="20", UIMax="20"))
	float ExposedTime = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="3", UIMax="3"))
	float ExposedMultiplier = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="500", UIMax="500"))
	float ImpHealth = 150.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="60", UIMax="60"))
	float ChaosTime = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="30", UIMax="30"))
	float EnrageTime = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal") TObjectPtr<UAnimSequence> Roar;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal") TObjectPtr<UAnimSequence> Leap;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal") TObjectPtr<USoundBase> RoarSound;

	/** Scale multiplier applied to Boss MeshRelativeScale for spawned Chaos Imps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|Visuals", meta=(ClampMin="0.2", UIMin="0.25", ClampMax="1.5", UIMax="1.0"))
	float ImpMeshScaleMultiplier = 0.50f;

	/** Fire particle attached to the boss during channels, Rage, and Infernal Charge. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|VFX")
	TObjectPtr<UParticleSystem> BossFireAuraEffect = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|VFX", meta=(ClampMin="0.1", UIMin="0.25", ClampMax="6.0", UIMax="4.0"))
	float BossFireAuraScale = 1.6f;

	/** Fire particle trailing each falling Abyssal Rain meteor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|VFX")
	TObjectPtr<UParticleSystem> MeteorTrailEffect = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|VFX", meta=(ClampMin="0.1", UIMin="0.25", ClampMax="5.0", UIMax="3.0"))
	float MeteorTrailScale = 1.15f;

	/** Explosion burst spawned when meteors land, on Charge release/impact, and on Imp summon/death. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|VFX")
	TObjectPtr<UParticleSystem> FireBurstEffect = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|VFX", meta=(ClampMin="0.1", UIMin="0.25", ClampMax="6.0", UIMax="4.0"))
	float FireBurstScale = 1.35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|VFX", meta=(ClampMin="0.1", UIMin="0.2", ClampMax="5.0", UIMax="2.5"))
	float FireBurstLifetime = 1.0f;

	/** Fire particle emitters riding along each moving Wall of Flame segment. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|VFX")
	TObjectPtr<UParticleSystem> FlameWallEffect = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|VFX", meta=(ClampMin="0.1", UIMin="0.25", ClampMax="6.0", UIMax="4.0"))
	float FlameWallEffectScale = 1.55f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|VFX", meta=(ClampMin="1", UIMin="1", ClampMax="8", UIMax="6"))
	int32 FlameWallEmittersPerSide = 3;

	/** Fiery aura attached to Chaos Imps while alive. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|VFX")
	TObjectPtr<UParticleSystem> ImpAuraEffect = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal|VFX", meta=(ClampMin="0.1", UIMin="0.2", ClampMax="4.0", UIMax="2.5"))
	float ImpAuraScale = 0.85f;

private:
	friend class FInfernalEncounterTest;
	friend class FMageSlice1FoundationTest;
	enum class EMove : uint8 { Idle, Track, Locked, Charge, Rest, Rain, Falling, Rage, Dance, Wall, Exposed, Chaos, Eruption, Collapse };
	EMove Move = EMove::Idle;
	float Age = 0, Duration = 1, SpeedFactor = 1, StunLeft = 0;
	float EncounterElapsed = 0;
	float NextChargeTime = 5.f, NextRageTime = 10.f, NextRainTime = 15.f, NextDanceTime = 20.f, NextChaosTime = 45.f;
	bool bEruptionStarted = false;
	bool bCombo = false, bHit = false, bImp = false;
	FVector StartPoint, EndPoint;
	TWeakObjectPtr<APawn> Victim;
	TArray<FVector> Meteors;
	TArray<TWeakObjectPtr<AInfernalLord>> Imps;
	struct FWall
	{
		FVector Origin, Forward;
		float Distance = 0;
		bool bTouched = false;
	};
	TArray<FWall> Walls;
	UPROPERTY(Transient) TArray<TObjectPtr<class UProceduralMeshComponent>> WaveMeshes;
	float FlameClock = 0;
	void DrawWave(int32 Index, FVector Center, FRotator Rotation, float Width);
	void HideWavesFrom(int32 First);
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Markers;
	UPROPERTY(Transient) TArray<TObjectPtr<UParticleSystemComponent>> FireEmitters;
	UPROPERTY(Transient) TObjectPtr<UParticleSystemComponent> BossAuraEmitter;
	TArray<TWeakObjectPtr<UParticleSystemComponent>> ActiveBurstEmitters;
	int32 Used = 0;
	int32 UsedFireEmitters = 0;
	void Marker(const TCHAR* Shape, FVector Pos, FVector Size, FRotator Rot, FLinearColor Color);
	void PlaceFireEmitter(UParticleSystem* Template, const FVector& Pos, float Scale);
	void SetBossFireAuraActive(bool bActive, UParticleSystem* Template = nullptr, float Scale = 1.0f);
	void SpawnFireBurst(const FVector& Pos, float ScaleMultiplier = 1.0f);
	void ClearFireEmitters();
	void ApplyPresentationAssets() override;
	void PlayClip(UAnimSequence* Clip, bool bLoop = false);
	void Enter(EMove NewMove, float Seconds);
	void Advance();
	void RestAfterAbility();
	void ResetScheduleTimers();
	EMove PickNextScheduledAbility() const;
	bool TryStartScheduledAbility();
	void Aim();
	void Summon();
	UFUNCTION() void ImpDied(UHealthComponent* Dead);
	void UpdateWalls(float Delta);
	void SetStunned(bool bValue);
	bool Hit(float Amount);
	void ClearHazards();
};

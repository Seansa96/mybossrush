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
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Infernal", meta=(ClampMin="0.01", UIMin="0.01", ClampMax="10", UIMax="10"))
	float Recovery = 3.f;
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

private:
	friend class FInfernalEncounterTest;
	enum class EMove : uint8 { Idle, Track, Locked, Charge, Rest, Rain, Falling, Rage, Dance, Wall, Exposed, Chaos, Eruption, Collapse };
	EMove Move = EMove::Idle;
	EMove NextMove = EMove::Idle;
	float Age = 0, Duration = 1, SpeedFactor = 1, StunLeft = 0;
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
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Markers;
	int32 Used = 0;
	void Marker(const TCHAR* Shape, FVector Pos, FVector Size, FRotator Rot, FLinearColor Color);
	void ApplyPresentationAssets() override;
	void PlayClip(UAnimSequence* Clip, bool bLoop = false);
	void Enter(EMove NewMove, float Seconds);
	void Advance();
	void RestBefore(EMove Next);
	void Aim();
	void Summon();
	UFUNCTION() void ImpDied(UHealthComponent* Dead);
	void UpdateWalls(float Delta);
	void SetStunned(bool bValue);
	bool Hit(float Amount);
	void ClearHazards();
};

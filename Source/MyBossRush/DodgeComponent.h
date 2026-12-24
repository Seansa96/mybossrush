#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DodgeComponent.generated.h"

class UAnimMontage;

UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class MYBOSSRUSH_API UDodgeComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UDodgeComponent();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge", meta=(ClampMin="0.0", UIMin="0.0", UIMax="1000.0")) float Distance = 400.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge", meta=(ClampMin="0.01", UIMin="0.05", UIMax="1.5")) float Duration = .35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge", meta=(ClampMin="0.0", UIMin="0.0", UIMax="1.0")) float InvulnerabilityStart = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge", meta=(ClampMin="0.0", UIMin="0.0", UIMax="1.5")) float InvulnerabilityDuration = .2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge", meta=(ClampMin="1", UIMin="1", UIMax="6")) int32 MaxCharges = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge", meta=(ClampMin="0.01", UIMin="0.5", UIMax="15.0")) float RechargeTime = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|Animation") TObjectPtr<UAnimMontage> RollMontage;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|Animation", meta=(ClampMin="0.01", UIMin="0.05", UIMax="1.5")) float AnimationDuration = .35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|Animation", meta=(ClampMin="0.01", UIMin="0.25", UIMax="3.0")) float AnimationPlayRate = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|Animation", meta=(ClampMin="0.0", UIMin="0.0", UIMax="0.5")) float RollBlendOutTime = .10f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dodge") int32 CurrentCharges = 2;
	UFUNCTION(BlueprintCallable, Category="Dodge") bool TryDodge();
	UFUNCTION(BlueprintCallable, Category="Dodge") void ResetDodge();
	UFUNCTION(BlueprintPure, Category="Dodge") bool IsDodging() const { return bDodging; }
	UFUNCTION(BlueprintPure, Category="Dodge") bool IsInvulnerable() const;
	UFUNCTION(BlueprintPure, Category="Dodge") float GetLockoutRemaining() const;
	UFUNCTION(BlueprintPure, Category="Dodge") float GetRechargeProgress() const;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
private:
	bool bDodging = false;
	float Elapsed = 0.f, RechargeElapsed = 0.f;
	float ActiveDuration = .35f, ActiveDistance = 400.f, ActiveInvulnerabilityStart = 0.f, ActiveInvulnerabilityDuration = .2f;
	FVector Direction = FVector::ForwardVector;
	FRotator MeshRotation = FRotator::ZeroRotator;
	FVector MeshLocation = FVector::ZeroVector;
	FVector RollAxis = FVector::RightVector;
	void FinishDodge(bool bImmediateStop = false);
};

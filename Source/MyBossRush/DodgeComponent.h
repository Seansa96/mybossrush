#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DodgeComponent.generated.h"

class UAnimMontage;
class UAudioComponent;
class UParticleSystem;
class UParticleSystemComponent;
class USoundBase;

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
	/** Redirect blocked dodge travel around bosses, without ignoring their collision or sliding through walls. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|Collision") bool bSlideAlongBosses = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|Collision", meta=(ClampMin="1.0", ClampMax="100.0", UIMin="5.0", UIMax="50.0")) float CollisionStepDistance = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|Animation") TObjectPtr<UAnimMontage> RollMontage;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|Animation", meta=(ClampMin="0.01", UIMin="0.05", UIMax="1.5")) float AnimationDuration = .35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|Animation", meta=(ClampMin="0.01", UIMin="0.25", UIMax="3.0")) float AnimationPlayRate = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|Animation", meta=(ClampMin="0.0", UIMin="0.0", UIMax="0.5")) float RollBlendOutTime = .10f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dodge") int32 CurrentCharges = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|Audio") TObjectPtr<USoundBase> RollSound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|Audio", meta=(ClampMin="0.0", ClampMax="2.0", UIMin="0.0", UIMax="1.5")) float RollSoundVolume = .6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|Audio", meta=(ClampMin="0.25", ClampMax="3.0", UIMin="0.5", UIMax="2.0")) float RollSoundPitch = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|VFX") TObjectPtr<UParticleSystem> RollEffect;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|VFX", meta=(ClampMin="0.01", UIMin="0.05", UIMax="3.0")) float RollEffectScale = .35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|VFX", meta=(ClampMin="0.01", UIMin="0.05", UIMax="1.0")) float RollEffectDuration = .15f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|VFX", meta=(UIMin="-200.0", UIMax="200.0")) FVector RollEffectOffset = FVector(0.f, 0.f, -88.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dodge|VFX") FRotator RollEffectRotation = FRotator::ZeroRotator;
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
	float SlideSide = 0.f;
	FRotator MeshRotation = FRotator::ZeroRotator;
	FVector MeshLocation = FVector::ZeroVector;
	FVector RollAxis = FVector::RightVector;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> ActiveRollAudio;
	UPROPERTY(Transient) TObjectPtr<UParticleSystemComponent> ActiveRollEffect;
	void StopRollPresentation();
	void MoveDodge(class ACharacter* Character, float TravelDistance);
	void FinishDodge(bool bImmediateStop = false);
};

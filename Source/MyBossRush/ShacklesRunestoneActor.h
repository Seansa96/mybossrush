// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TargetableInterface.h"
#include "ShacklesRunestoneActor.generated.h"

class ATestEncounterBoss;
class UCapsuleComponent;
class UCombatStatusComponent;
class UHealthComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UTextRenderComponent;

UCLASS(Blueprintable)
class MYBOSSRUSH_API AShacklesRunestoneActor : public AActor, public ITargetableInterface
{
	GENERATED_BODY()

public:
	AShacklesRunestoneActor();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Encounter|Shackles")
	void InitializeRunestone(ATestEncounterBoss* InOwnerBoss, float InMaxHealth);

	UFUNCTION(BlueprintPure, Category = "Encounter|Shackles")
	bool IsAlive() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Encounter|Shackles")
	FString DisplayName = TEXT("Night Runestone");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Encounter|Shackles")
	FColor TetherBeamColor = FColor(165, 55, 255);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter|Shackles")
	TObjectPtr<UCapsuleComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter|Shackles")
	TObjectPtr<UStaticMeshComponent> StoneMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Runestone|Appearance") TObjectPtr<UStaticMesh> VisualMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Runestone|Appearance") FTransform VisualTransform;
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter|Shackles")
	TObjectPtr<UHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter|Shackles")
	TObjectPtr<UCombatStatusComponent> StatusComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter|Shackles")
	TObjectPtr<UTextRenderComponent> OverheadLabel;

private:
	UFUNCTION()
	void HandleRunestoneDepleted(UHealthComponent* DeadHealth);

	TWeakObjectPtr<ATestEncounterBoss> OwnerBoss;
	bool bNotifiedDeath = false;
};

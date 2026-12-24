// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EncounterArenaGate.generated.h"

class UBoxComponent;
class USceneComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS(Blueprintable)
class MYBOSSRUSH_API AEncounterArenaGate : public AActor
{
	GENERATED_BODY()

public:
	AEncounterArenaGate();
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintCallable, Category = "Encounter|Gate")
	void SetGateLocked(bool bLocked);

	UFUNCTION(BlueprintPure, Category = "Encounter|Gate")
	bool IsGateLocked() const { return bIsLocked; }

	/** World location inside the Arena where the player is positioned on quick rematch (or gate reference). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Encounter|Gate")
	FVector BossSpawnWorldLocation = FVector(0.0f, 0.0f, 100.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Encounter|Gate")
	FVector RematchPlayerWorldLocation = FVector(-500.0f, 0.0f, 100.0f);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter|Gate")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter|Gate")
	TObjectPtr<UStaticMeshComponent> GateBarrierMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter|Gate")
	TObjectPtr<UBoxComponent> ArenaEntryTrigger;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter|Gate")
	TObjectPtr<UTextRenderComponent> GateSignText;

private:
	UFUNCTION()
	void HandleThresholdOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	bool bIsLocked = false;
};

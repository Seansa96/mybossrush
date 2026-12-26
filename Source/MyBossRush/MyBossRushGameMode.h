// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MyBossRushGameMode.generated.h"

class AAdventurerCharacter;
class AEncounterArenaGate;
class ATestEncounterBoss;
class UGearItemDefinition;
class UEncounterMusicComponent;
class UEncounterMusicDefinition;

UENUM(BlueprintType)
enum class EEncounterPhase : uint8
{
	Lobby,
	Countdown,
	Active,
	Victory,
	DefeatReset
};

UCLASS()
class MYBOSSRUSH_API AMyBossRushGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMyBossRushGameMode();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Selection")
	TSubclassOf<class AInfernalLord> InfernalClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Selection")
	TSubclassOf<class AMageCharacter> MageClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Selection")
	FVector MarshalOffset = FVector(165, 115, -10);
	UPROPERTY(BlueprintReadOnly, Category="Encounter|Selection")
	bool bInfernalSelected = false;
	UPROPERTY(BlueprintReadOnly, Category="Encounter|Selection")
	bool bMageSelected = false;
	UPROPERTY(BlueprintReadOnly, Category="Encounter|Selection")
	bool bSelectingBoss = false;
	UPROPERTY(Transient) TObjectPtr<AActor> Marshal;
	bool NearMarshal() const;
	UFUNCTION(BlueprintCallable, Category="Encounter|Selection")
	bool ChooseBoss(bool bInfernal);
	UFUNCTION(BlueprintCallable, Category="Encounter|Selection")
	bool ChoosePlayerClass(bool bSelectMage);
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Encounter|Music") TObjectPtr<UEncounterMusicComponent> MusicComponent;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Music") TSoftObjectPtr<UEncounterMusicDefinition> MusicDefinition;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category="Encounter")
	void RestartEncounter();

	UFUNCTION(BlueprintCallable, Category="Encounter")
	void EnterArenaFromLobby();

	UFUNCTION(BlueprintCallable, Category="Encounter")
	void ReturnToLobby();

	UFUNCTION(BlueprintPure, Category="Encounter")
	bool IsInLobby() const { return Phase == EEncounterPhase::Lobby; }

	UFUNCTION(BlueprintPure, Category="Encounter")
	EEncounterPhase GetEncounterPhase() const { return Phase; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter")
	TSubclassOf<ATestEncounterBoss> BossClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter", meta=(ClampMin="0.0", UIMin="50.0", UIMax="1000.0"))
	float BossSpawnDistance = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter", meta=(ClampMin="0.0", UIMin="0.0", UIMax="10.0"))
	float StartCountdownDuration = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter", meta=(ClampMin="0.0", UIMin="0.5", UIMax="10.0"))
	float DefeatRetryDelay = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Rewards", meta=(ClampMin="0", UIMin="0", UIMax="500"))
	int32 VictoryGoldReward = 50;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Rewards")
	bool bUnlockNextAbilityOnVictory = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Rewards")
	TArray<TObjectPtr<UGearItemDefinition>> VictoryGearRewards;

	UPROPERTY(BlueprintReadOnly, Category="Encounter")
	EEncounterPhase Phase = EEncounterPhase::Lobby;

	UPROPERTY(BlueprintReadOnly, Category="Encounter")
	bool bEncounterActive = false;

	UPROPERTY(BlueprintReadOnly, Category="Encounter")
	FString EncounterMessage;

	UPROPERTY(BlueprintReadOnly, Category="Encounter")
	TObjectPtr<ATestEncounterBoss> Boss;

	UPROPERTY(BlueprintReadOnly, Category="Encounter")
	int32 BossKillsCount = 0;

private:
	friend class FInfernalEncounterTest;
	friend class FMageSlice1FoundationTest;
	void StartEncounter();
	void ResetEncounter(bool bToLobby, bool bTeleportPlayer);
	void SpawnOrResetBoss(const FVector& SpawnLocation);
	void GrantVictoryRewards();
	void SetCombatEnabled(bool bEnabled);
	void SetGateLocked(bool bLocked);

	UPROPERTY()
	TObjectPtr<AAdventurerCharacter> EncounterPlayer;

	UPROPERTY()
	TObjectPtr<AEncounterArenaGate> ArenaGate;

	FTransform PlayerStartTransform;
	float Countdown = 3.0f;
	float DeathResetRemaining = 0.0f;
	bool bInitialized = false;
	bool bHasLobbyGate = false;
};

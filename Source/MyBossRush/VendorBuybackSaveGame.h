#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "VendorBuybackSaveGame.generated.h"

class UGearItemDefinition;

USTRUCT(BlueprintType)
struct FVendorBuybackEntry
{
	GENERATED_BODY()
	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Buyback") FGuid EntryId;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Buyback") FName VendorId;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Buyback") TSoftObjectPtr<UGearItemDefinition> Item;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Buyback") int32 GoldPrice = 0;
};

UCLASS()
class MYBOSSRUSH_API UVendorBuybackSaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY(SaveGame) int32 Version = 1;
	UPROPERTY(SaveGame) TArray<FVendorBuybackEntry> Entries;
};

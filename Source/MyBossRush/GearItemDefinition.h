// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GearItemDefinition.generated.h"

class UGearAppearanceDefinition;
class UTexture2D;

UENUM(BlueprintType)
enum class EGearSlot : uint8
{
	Weapon,
	Helmet,
	Chest,
	Boots,
	Hands,
	Legs
};

UENUM(BlueprintType)
enum class EGearStat : uint8
{
	Stamina,
	Armor,
	Intellect,
	Strength,
	Agility,
	CriticalStrike,
	AttackSpeed,
	Haste,
	CooldownReduction,
	Mastery,
	Lifesteal
};

USTRUCT(BlueprintType)
struct FGearStatModifier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear")
	EGearStat Stat = EGearStat::Stamina;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear", meta = (UIMin = "-100.0", UIMax = "250.0"))
	float Value = 0.0f;
};

USTRUCT(BlueprintType)
struct FAttackValueRange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "250.0"))
	float MinDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "250.0"))
	float MaxDamage = 0.0f;
};

UCLASS(BlueprintType)
class MYBOSSRUSH_API UGearItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear|Presentation")
	TObjectPtr<UTexture2D> Icon;

	/** Visual 3D appearance (meshes, sockets, offsets, scales, material overrides) rendered when this item is equipped. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear|Presentation")
	TObjectPtr<UGearAppearanceDefinition> Appearance;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear|Economy", meta = (ClampMin = "0", UIMin = "0", UIMax = "2000"))
	int32 DefaultVendorGoldCost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear|Economy", meta = (ClampMin = "0", UIMin = "0", UIMax = "1000"))
	int32 SellValue = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear")
	EGearSlot GearSlot = EGearSlot::Weapon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear")
	TArray<FGearStatModifier> StatModifiers;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	FAttackValueRange WeaponDamageRange;
};

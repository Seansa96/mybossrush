// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GearItemDefinition.h"
#include "GearAppearanceDefinition.generated.h"

class UMaterialInterface;
class UStaticMesh;

/** Single socket-attached StaticMesh entry inside a gear appearance (supports paired slots like Boots/Hands via multiple entries). */
USTRUCT(BlueprintType)
struct FGearMeshAttachment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	/** Bone or socket name on the character SkeletalMesh (e.g. hand_r, head, spine_03, foot_l, foot_r). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	FName AttachSocket = TEXT("hand_r");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance|Transform", meta = (UIMin = "-100.0", UIMax = "100.0"))
	FVector RelativeLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance|Transform", meta = (UIMin = "-180.0", UIMax = "180.0"))
	FRotator RelativeRotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance|Transform", meta = (UIMin = "0.05", UIMax = "5.0"))
	FVector RelativeScale = FVector::OneVector;

	/** Optional per-material-slot overrides on this mesh (index matches the StaticMesh's material slot index). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance|Materials")
	TArray<TObjectPtr<UMaterialInterface>> MaterialOverrides;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance|Rendering")
	bool bCastShadow = true;
};

/**
 * Reusable visual appearance DataAsset for gear pieces and future Transmog overrides.
 * Decouples character-attached 3D meshes, sockets, offsets, scales, and materials from item stats.
 */
UCLASS(BlueprintType)
class MYBOSSRUSH_API UGearAppearanceDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	EGearSlot AppearanceSlot = EGearSlot::Weapon;

	/** One or more static meshes attached to character skeleton sockets when this appearance is active. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	TArray<FGearMeshAttachment> Attachments;
};

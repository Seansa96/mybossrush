// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BossHealthWidget.generated.h"

class UHealthComponent;
class UProgressBar;

UCLASS()
class MYBOSSRUSH_API UBossHealthWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Call this to set the boss whose health will be tracked */
	UFUNCTION(BlueprintCallable, Category = "Boss Health")
	void SetBossTarget(AActor* InBoss);

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> HealthBar;

private:
	UPROPERTY()
	TObjectPtr<UHealthComponent> TrackedHealthComponent;
};

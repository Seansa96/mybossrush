// Copyright Epic Games, Inc. All Rights Reserved.

#include "BossHealthWidget.h"
#include "HealthComponent.h"
#include "Components/ProgressBar.h"
#include "GameFramework/Actor.h"

void UBossHealthWidget::SetBossTarget(AActor* InBoss)
{
	if (InBoss)
	{
		TrackedHealthComponent = InBoss->FindComponentByClass<UHealthComponent>();
	}
	else
	{
		TrackedHealthComponent = nullptr;
	}
}

void UBossHealthWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (HealthBar && TrackedHealthComponent)
	{
		float MaxHealth = FMath::Max(1.0f, TrackedHealthComponent->MaxHealth);
		float CurrentHealth = FMath::Max(0.0f, TrackedHealthComponent->CurrentHealth);
		
		HealthBar->SetPercent(CurrentHealth / MaxHealth);
	}
	else if (HealthBar)
	{
		HealthBar->SetPercent(0.0f);
	}
}

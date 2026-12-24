// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "MenuActionProxy.generated.h"

DECLARE_DELEGATE_TwoParams(FOnMenuProxyClicked, FName, int32);

UCLASS()
class MYBOSSRUSH_API UMenuActionProxy : public UObject
{
	GENERATED_BODY()

public:
	FName ActionTag = NAME_None;
	int32 Index = INDEX_NONE;
	FOnMenuProxyClicked OnTriggered;

	UFUNCTION()
	void HandleClicked()
	{
		OnTriggered.ExecuteIfBound(ActionTag, Index);
	}
};

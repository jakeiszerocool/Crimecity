#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "TownAiSettings.generated.h"

UENUM()
enum class ETownAiService : uint8
{
	Anthropic,
	OpenAiStyle // OpenAI, and most local servers such as llama.cpp
};

// Project Settings > Game > Town AI
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Town AI"))
class UTownAiSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Service") ETownAiService Service = ETownAiService::Anthropic;
	UPROPERTY(Config, EditAnywhere, Category = "Service") FString Url;
	UPROPERTY(Config, EditAnywhere, Category = "Service") FString Model;
	UPROPERTY(Config, EditAnywhere, Category = "Service") FString OpenAiTokenField = TEXT("max_completion_tokens");
	UPROPERTY(Config, EditAnywhere, Category = "Limits") int32 MaxOutputTokens = 250;
	UPROPERTY(Config, EditAnywhere, Category = "Limits") float TimeoutSeconds = 12.f;
	UPROPERTY(Config, EditAnywhere, Category = "Limits") int32 MaxRequestsAtOnce = 3;
	UPROPERTY(Config, EditAnywhere, Category = "Cost") double InputPricePerMillion = 0.0;
	UPROPERTY(Config, EditAnywhere, Category = "Cost") double OutputPricePerMillion = 0.0;
	UPROPERTY(Config, EditAnywhere, Category = "Cost") double DefaultMonthlyCap = 5.0;
};

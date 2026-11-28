#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Networking/CustomNetSubsystem.h"
#include "IceBrawlerHUD.generated.h"

class SIceBrawlerRootWidget;

UCLASS()
class DSA_SAMPLE_AG_API AIceBrawlerHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	TSharedPtr<SIceBrawlerRootWidget> RootWidget;
};

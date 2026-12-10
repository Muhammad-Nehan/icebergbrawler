#pragma once

#include "CoreMinimal.h"
#include "UI/FrontEnd/IceFrontEndTypes.h"
#include "UI/IceBrawlerUIStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class APlayerController;
class SBorder;
class SIceControlsScreen;
class SIceCreditsScreen;
class SIceLoadingScreen;
class SIceMainMenuScreen;
class SIcePlayModeScreen;
class SIceSettingsScreen;
class UCustomNetSubsystem;
class UIceBrawlerSettingsSubsystem;

class SIceFrontEnd : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SIceFrontEnd)
		: _Theme(nullptr)
		, _NetSubsystem(nullptr)
		, _PlayerController(nullptr)
	{}
		SLATE_ARGUMENT(const IceBrawlerUI::FIceBrawlerUITheme*, Theme)
		SLATE_ARGUMENT(UCustomNetSubsystem*, NetSubsystem)
		SLATE_ARGUMENT(APlayerController*, PlayerController)
		SLATE_EVENT(FOnIcePlayRequested, OnJoinLan)
		SLATE_EVENT(FOnIcePlayRequested, OnStartSolo)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	void PollKeyboard(float DeltaTime);
	bool IsTextEntryFocused() const;
	bool ShouldBeVisible() const;
	void GoTo(EFrontEndScreen TargetScreen, bool bInstant = false);

private:
	enum class EPendingAction : uint8
	{
		None = 0,
		JoinLan,
		StartSolo
	};

	TSharedRef<SWidget> BuildSharedBackground();
	void SyncConnectionEdge();
	void ApplyTransitionVisuals();
	void ExecutePendingActionIfReady();

	void BeginJoinLan();
	void BeginStartSolo();
	void TriggerQuitGame();

	TSharedPtr<SWidget> GetScreenWidget(EFrontEndScreen Screen) const;
	void NotifyScreenEntered(EFrontEndScreen Screen);

#if !UE_BUILD_SHIPPING
	void UpdateAutomatedTour(float DeltaTime);
	void CaptureTourShot(const TCHAR* Filename);
#endif

	const IceBrawlerUI::FIceBrawlerUITheme* Theme = nullptr;
	UCustomNetSubsystem* Net = nullptr;
	APlayerController* PC = nullptr;
	UIceBrawlerSettingsSubsystem* Settings = nullptr;

	FOnIcePlayRequested OnJoinLanDelegate;
	FOnIcePlayRequested OnStartSoloDelegate;

	TSharedPtr<SBorder> SubScreenScrim;
	TSharedPtr<SIceLoadingScreen> LoadingScreen;
	TSharedPtr<SIceMainMenuScreen> MainMenuScreen;
	TSharedPtr<SIcePlayModeScreen> PlayModeScreen;
	TSharedPtr<SIceSettingsScreen> SettingsScreen;
	TSharedPtr<SIceControlsScreen> ControlsScreen;
	TSharedPtr<SIceCreditsScreen> CreditsScreen;

	EFrontEndScreen CurrentScreen = EFrontEndScreen::Loading;
	EFrontEndScreen PreviousScreen = EFrontEndScreen::Loading;
	float TransitionAlpha = 1.0f;
	float TransitionDuration = 0.30f;
	float SubScrimAlpha = 0.0f;

	int32 MainSelectionIdx = -1;
	int32 PlaySelectionIdx = 0;
	int32 SettingsSelectionIdx = -1;
	bool bSkipKeyboardOneFrame = false;
	bool bWasConnected = false;

	EPendingAction PendingAction = EPendingAction::None;
	int32 PendingDelayFrames = 0;

#if !UE_BUILD_SHIPPING
	bool bTourActive = false;
	bool bOneShotActive = false;
	int32 TourStage = 0;
	float TourTimerSec = 0.0f;
	FString OneShotName = TEXT("Check");
#endif
};

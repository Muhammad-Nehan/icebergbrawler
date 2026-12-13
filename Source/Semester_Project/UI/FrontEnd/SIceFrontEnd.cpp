#include "UI/FrontEnd/SIceFrontEnd.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#if WITH_EDITOR
#include "Editor/EditorEngine.h"
#include "PlayInEditorDataTypes.h"
#include "Slate/SceneViewport.h"
#include "Widgets/SViewport.h"
#endif
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Networking/CustomNetSubsystem.h"
#include "Settings/IceBrawlerSettingsSubsystem.h"
#include "Styling/CoreStyle.h"
#include "UI/FrontEnd/IceFrontEndWidgets.h"
#include "UI/FrontEnd/SIceControlsScreen.h"
#include "UI/FrontEnd/SIceCreditsScreen.h"
#include "UI/FrontEnd/SIceLoadingScreen.h"
#include "UI/FrontEnd/SIceMainMenuScreen.h"
#include "UI/FrontEnd/SIcePlayModeScreen.h"
#include "UI/FrontEnd/SIceSettingsScreen.h"
#include "UnrealClient.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SWindow.h"

namespace
{
	bool IsFrontEndWindowActive(APlayerController* PC)
	{
		if (PC == nullptr)
		{
			return false;
		}
		UWorld* World = PC->GetWorld();
		if (World == nullptr || !FSlateApplication::IsInitialized())
		{
			return true;
		}
		if (World->WorldType != EWorldType::PIE)
		{
			return FSlateApplication::Get().IsActive();
		}
		UGameViewportClient* GVC = World->GetGameViewport();
		TSharedPtr<SWindow> MyWin = GVC ? GVC->GetWindow() : nullptr;
		if (!MyWin.IsValid())
		{
			return true;
		}
		return MyWin == FSlateApplication::Get().GetActiveTopLevelWindow();
	}
}

void SIceFrontEnd::Construct(const FArguments& InArgs)
{
	Theme = InArgs._Theme;
	Net = InArgs._NetSubsystem;
	PC = InArgs._PlayerController;
	OnJoinLanDelegate = InArgs._OnJoinLan;
	OnStartSoloDelegate = InArgs._OnStartSolo;

	if (PC != nullptr && PC->GetGameInstance() != nullptr)
	{
		Settings = PC->GetGameInstance()->GetSubsystem<UIceBrawlerSettingsSubsystem>();
	}

	bWasConnected = (Net != nullptr && Net->IsConnected());
	SetCanTick(true);

	SetVisibility(TAttribute<EVisibility>::CreateLambda([this]()
	{
		return ShouldBeVisible() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
	}));

	ChildSlot
	[
		SNew(SOverlay)
		.Visibility_Lambda([this]()
		{
			return ShouldBeVisible() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
		})

		// Shared menu background + subtle atmospheric snowfall (hidden during boot LoadingScreen)
		+ SOverlay::Slot()
		[
			SNew(SOverlay)
			.Visibility_Lambda([this]()
			{
				return (CurrentScreen == EFrontEndScreen::Loading && TransitionAlpha >= 1.0f)
					? EVisibility::Collapsed
					: EVisibility::HitTestInvisible;
			})
			+ SOverlay::Slot()
			[
				BuildSharedBackground()
			]
			+ SOverlay::Slot()
			[
				SNew(SIceSnowfall)
				.FlakeCount(40)
			]
		]

		// Screen 1: Main Menu
		+ SOverlay::Slot()
		[
			SAssignNew(MainMenuScreen, SIceMainMenuScreen)
			.Theme(Theme)
			.SelectedIndex_Lambda([this]() { return MainSelectionIdx; })
			.OnHoverIndex_Lambda([this](int32 Idx) { MainSelectionIdx = Idx; })
			.OnPlayGame_Lambda([this]() { GoTo(EFrontEndScreen::PlayMode); })
			.OnSettings_Lambda([this]() { GoTo(EFrontEndScreen::Settings); })
			.OnCredits_Lambda([this]() { GoTo(EFrontEndScreen::Credits); })
			.OnExitGame_Lambda([this]() { TriggerQuitGame(); })
		]

		// Screen 2: Play Game Mode Select
		+ SOverlay::Slot()
		[
			SAssignNew(PlayModeScreen, SIcePlayModeScreen)
			.Theme(Theme)
			.SelectedIndex_Lambda([this]() { return PlaySelectionIdx; })
			.OnHoverIndex_Lambda([this](int32 Idx) { PlaySelectionIdx = Idx; })
			.ErrorMessage_Lambda([this]() -> FText
			{
				if (Net != nullptr && !Net->GetLastErrorMessage().IsEmpty())
				{
					return FText::FromString(Net->GetLastErrorMessage());
				}
				return FText::GetEmpty();
			})
			.LanBusyText_Lambda([this]() -> FText
			{
				return (PendingAction == EPendingAction::JoinLan)
					? FText::FromString(TEXT("SEARCHING FOR LAN SERVER..."))
					: FText::GetEmpty();
			})
			.SoloBusyText_Lambda([this]() -> FText
			{
				return (PendingAction == EPendingAction::StartSolo)
					? FText::FromString(TEXT("STARTING SOLO ARENA..."))
					: FText::GetEmpty();
			})
			.OnSelectLan_Lambda([this]()
			{
				PlaySelectionIdx = 0;
				BeginJoinLan();
			})
			.OnSelectSolo_Lambda([this]()
			{
				PlaySelectionIdx = 1;
				BeginStartSolo();
			})
			.OnCommitName_Lambda([this]()
			{
				if (PlaySelectionIdx == 1)
				{
					BeginStartSolo();
				}
				else
				{
					PlaySelectionIdx = 0;
					BeginJoinLan();
				}
			})
			.OnBack_Lambda([this]() { GoTo(EFrontEndScreen::MainMenu); })
		]

		// Screen 3: Settings
		+ SOverlay::Slot()
		[
			SAssignNew(SettingsScreen, SIceSettingsScreen)
			.Theme(Theme)
			.Settings(Settings)
			.SelectedIndex_Lambda([this]() { return SettingsSelectionIdx; })
			.OnHoverIndex_Lambda([this](int32 Idx) { SettingsSelectionIdx = Idx; })
			.OnOpenControls_Lambda([this]() { GoTo(EFrontEndScreen::Controls); })
			.OnBack_Lambda([this]() { GoTo(EFrontEndScreen::MainMenu); })
		]

		// Screen 4: Controls
		+ SOverlay::Slot()
		[
			SAssignNew(ControlsScreen, SIceControlsScreen)
			.Theme(Theme)
			.OnBack_Lambda([this]() { GoTo(EFrontEndScreen::Settings); })
		]

		// Screen 5: Credits
		+ SOverlay::Slot()
		[
			SAssignNew(CreditsScreen, SIceCreditsScreen)
			.Theme(Theme)
			.OnBack_Lambda([this]() { GoTo(EFrontEndScreen::MainMenu); })
		]

		// Screen 0: Initial Boot Loading Screen (topmost overlay)
		+ SOverlay::Slot()
		[
			SAssignNew(LoadingScreen, SIceLoadingScreen)
			.Theme(Theme)
			.PreloadProgress_Lambda([this]()
			{
				return Settings != nullptr ? Settings->GetPreloadProgress() : 1.0f;
			})
			.OnFinished_Lambda([this]()
			{
				if (Settings != nullptr)
				{
					Settings->MarkBootSequenceDone();
				}
				if (CurrentScreen == EFrontEndScreen::Loading)
				{
					GoTo(EFrontEndScreen::MainMenu);
				}
			})
		]
	];

	EFrontEndScreen StartScreen = EFrontEndScreen::MainMenu;
	if (Settings == nullptr || !Settings->IsBootSequenceDone())
	{
		if (Settings != nullptr)
		{
			Settings->StartPreload();
		}
		StartScreen = EFrontEndScreen::Loading;
	}

#if !UE_BUILD_SHIPPING
	FString OverrideScreen;
	if (FParse::Value(FCommandLine::Get(), TEXT("IBFrontEnd="), OverrideScreen))
	{
		if (OverrideScreen.Equals(TEXT("Loading"), ESearchCase::IgnoreCase))
		{
			StartScreen = EFrontEndScreen::Loading;
		}
		else if (OverrideScreen.Equals(TEXT("MainMenu"), ESearchCase::IgnoreCase) || OverrideScreen.Equals(TEXT("Main"), ESearchCase::IgnoreCase))
		{
			StartScreen = EFrontEndScreen::MainMenu;
		}
		else if (OverrideScreen.Equals(TEXT("PlayMode"), ESearchCase::IgnoreCase) || OverrideScreen.Equals(TEXT("Play"), ESearchCase::IgnoreCase))
		{
			StartScreen = EFrontEndScreen::PlayMode;
		}
		else if (OverrideScreen.Equals(TEXT("Settings"), ESearchCase::IgnoreCase))
		{
			StartScreen = EFrontEndScreen::Settings;
		}
		else if (OverrideScreen.Equals(TEXT("Controls"), ESearchCase::IgnoreCase))
		{
			StartScreen = EFrontEndScreen::Controls;
		}
		else if (OverrideScreen.Equals(TEXT("Credits"), ESearchCase::IgnoreCase))
		{
			StartScreen = EFrontEndScreen::Credits;
		}
		OneShotName = OverrideScreen;
	}

	bTourActive = FParse::Param(FCommandLine::Get(), TEXT("IBTour"));
	bOneShotActive = !bTourActive && FParse::Param(FCommandLine::Get(), TEXT("IBShot"));
	if (bTourActive || bOneShotActive)
	{
		const FString ShotDir = FPaths::ProjectSavedDir() / TEXT("Screenshots/IBTour");
		IFileManager::Get().MakeDirectory(*ShotDir, true);
		UE_LOG(LogTemp, Display, TEXT("IBTour: Initialized (bTourActive=%d bOneShotActive=%d StartScreen=%d)"),
			bTourActive ? 1 : 0, bOneShotActive ? 1 : 0, static_cast<int32>(StartScreen));
	}
#endif

	CurrentScreen = StartScreen;
	PreviousScreen = StartScreen;
	TransitionAlpha = 1.0f;
	NotifyScreenEntered(StartScreen);
	ApplyTransitionVisuals();
}

TSharedRef<SWidget> SIceFrontEnd::BuildSharedBackground()
{
	TSharedRef<SWidget> Base = (Theme != nullptr && Theme->bHasBackdropTexture)
		? StaticCastSharedRef<SWidget>(
			SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFill)
			[
				SNew(SImage)
				.Image(&Theme->MenuBackdropBrush)
			])
		: StaticCastSharedRef<SWidget>(
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(IceBrawlerUI::Palette::AbyssBg));

	TSharedRef<SOverlay> Overlay = SNew(SOverlay)
		+ SOverlay::Slot()
		[
			Base
		];

	if (Theme != nullptr && Theme->bHasVignetteTexture)
	{
		Overlay->AddSlot()
		[
			SNew(SImage)
			.Image(&Theme->MenuVignetteBrush)
		];
	}

	// Darkening scrim fades in behind frosted sub-screens (PlayMode, Settings, Controls, Credits)
	Overlay->AddSlot()
	[
		SAssignNew(SubScreenScrim, SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(IceBrawlerUI::Palette::NavyDeep)
		.RenderOpacity(0.0f)
	];

	return Overlay;
}

bool SIceFrontEnd::ShouldBeVisible() const
{
	return CurrentScreen == EFrontEndScreen::Loading || Net == nullptr || !Net->IsConnected();
}

bool SIceFrontEnd::IsTextEntryFocused() const
{
	return ShouldBeVisible()
		&& CurrentScreen == EFrontEndScreen::PlayMode
		&& PlayModeScreen.IsValid()
		&& PlayModeScreen->IsTextEntryFocused();
}

TSharedPtr<SWidget> SIceFrontEnd::GetScreenWidget(EFrontEndScreen Screen) const
{
	switch (Screen)
	{
	case EFrontEndScreen::Loading:  return LoadingScreen;
	case EFrontEndScreen::MainMenu: return MainMenuScreen;
	case EFrontEndScreen::PlayMode: return PlayModeScreen;
	case EFrontEndScreen::Settings: return SettingsScreen;
	case EFrontEndScreen::Controls: return ControlsScreen;
	case EFrontEndScreen::Credits:  return CreditsScreen;
	default:                        return nullptr;
	}
}

void SIceFrontEnd::NotifyScreenEntered(EFrontEndScreen Screen)
{
	bSkipKeyboardOneFrame = true;
	switch (Screen)
	{
	case EFrontEndScreen::Loading:
		if (LoadingScreen.IsValid()) LoadingScreen->OnEnter();
		break;
	case EFrontEndScreen::MainMenu:
		MainSelectionIdx = -1;
		if (MainMenuScreen.IsValid()) MainMenuScreen->OnEnter();
		break;
	case EFrontEndScreen::PlayMode:
		PlaySelectionIdx = 0;
		if (PlayModeScreen.IsValid()) PlayModeScreen->OnEnter();
		break;
	case EFrontEndScreen::Settings:
		SettingsSelectionIdx = -1;
		if (SettingsScreen.IsValid()) SettingsScreen->OnEnter();
		break;
	case EFrontEndScreen::Controls:
		if (ControlsScreen.IsValid()) ControlsScreen->OnEnter();
		break;
	case EFrontEndScreen::Credits:
		if (CreditsScreen.IsValid()) CreditsScreen->OnEnter();
		break;
	default:
		break;
	}
}

void SIceFrontEnd::GoTo(EFrontEndScreen TargetScreen, bool bInstant)
{
	if (CurrentScreen == TargetScreen && !bInstant)
	{
		return;
	}

	if (FSlateApplication::IsInitialized() && TargetScreen != EFrontEndScreen::PlayMode)
	{
		FSlateApplication::Get().ClearKeyboardFocus(EFocusCause::Cleared);
	}

	const bool bFromLoading = (CurrentScreen == EFrontEndScreen::Loading && TargetScreen == EFrontEndScreen::MainMenu);
	PreviousScreen = CurrentScreen;
	CurrentScreen = TargetScreen;
	TransitionDuration = bFromLoading ? 0.35f : 0.16f;
	TransitionAlpha = bInstant ? 1.0f : 0.0f;

	NotifyScreenEntered(TargetScreen);
	ApplyTransitionVisuals();
}

void SIceFrontEnd::ApplyTransitionVisuals()
{
	const float ClampedT = FMath::Clamp(TransitionAlpha, 0.0f, 1.0f);
	const float EaseOut = 1.0f - FMath::Pow(1.0f - ClampedT, 3.0f);

	const bool bLoadingTransition = (PreviousScreen == EFrontEndScreen::Loading && CurrentScreen == EFrontEndScreen::MainMenu);

	for (uint8 RawIdx = 0; RawIdx <= static_cast<uint8>(EFrontEndScreen::Credits); ++RawIdx)
	{
		const EFrontEndScreen Screen = static_cast<EFrontEndScreen>(RawIdx);
		TSharedPtr<SWidget> Widget = GetScreenWidget(Screen);
		if (!Widget.IsValid())
		{
			continue;
		}

		Widget->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

		if (Screen == CurrentScreen)
		{
			Widget->SetVisibility(EVisibility::SelfHitTestInvisible);
			Widget->SetRenderOpacity(EaseOut);
			if (bLoadingTransition || Screen == EFrontEndScreen::Loading)
			{
				Widget->SetRenderTransform(FSlateRenderTransform());
			}
			else
			{
				const float OffsetY = 10.0f * (1.0f - EaseOut);
				Widget->SetRenderTransform(FSlateRenderTransform(FVector2D(0.0f, OffsetY)));
			}
		}
		else if (Screen == PreviousScreen && ClampedT < 1.0f)
		{
			Widget->SetVisibility(EVisibility::HitTestInvisible);
			Widget->SetRenderOpacity(1.0f - EaseOut);
			Widget->SetRenderTransform(FSlateRenderTransform());
		}
		else
		{
			Widget->SetVisibility(EVisibility::Collapsed);
			Widget->SetRenderOpacity(0.0f);
			Widget->SetRenderTransform(FSlateRenderTransform());
		}
	}
}

void SIceFrontEnd::SyncConnectionEdge()
{
	const bool bIsNowConnected = (Net != nullptr && Net->IsConnected());
	if (bWasConnected && !bIsNowConnected)
	{
		PendingAction = EPendingAction::None;
		PendingDelayFrames = 0;
		GoTo(EFrontEndScreen::MainMenu, true);
	}
	bWasConnected = bIsNowConnected;
}

void SIceFrontEnd::ExecutePendingActionIfReady()
{
	if (PendingAction == EPendingAction::None)
	{
		return;
	}
	if (PendingDelayFrames > 0)
	{
		--PendingDelayFrames;
		return;
	}

	const EPendingAction ActionToRun = PendingAction;
	const FString EnteredName = PlayModeScreen.IsValid() ? PlayModeScreen->GetEnteredName() : FString();
	PendingAction = EPendingAction::None;

	if (ActionToRun == EPendingAction::JoinLan)
	{
		OnJoinLanDelegate.ExecuteIfBound(EnteredName);
	}
	else if (ActionToRun == EPendingAction::StartSolo)
	{
		OnStartSoloDelegate.ExecuteIfBound(EnteredName);
	}
}

void SIceFrontEnd::BeginJoinLan()
{
	if (PendingAction != EPendingAction::None || !PlayModeScreen.IsValid())
	{
		return;
	}
	const FString Entered = PlayModeScreen->GetEnteredName();
	if (Entered.IsEmpty())
	{
		if (Net != nullptr)
		{
			Net->SetLastErrorMessage(TEXT("Please enter your name to join a LAN match."));
		}
		PlayModeScreen->FocusName();
		return;
	}
	if (Net != nullptr)
	{
		Net->SetLastErrorMessage(TEXT(""));
	}
	PendingAction = EPendingAction::JoinLan;
	PendingDelayFrames = 2;
}

void SIceFrontEnd::BeginStartSolo()
{
	if (PendingAction != EPendingAction::None)
	{
		return;
	}
	if (Net != nullptr)
	{
		Net->SetLastErrorMessage(TEXT(""));
	}
	PendingAction = EPendingAction::StartSolo;
	PendingDelayFrames = 2;
}

void SIceFrontEnd::TriggerQuitGame()
{
	// Disconnect only this client's session cleanly before closing its window/process.
	if (Net != nullptr)
	{
		Net->DisconnectFromServer();
	}

	if (PC == nullptr)
	{
		return;
	}

	UWorld* TargetWorld = PC->GetWorld();
	if (TargetWorld == nullptr)
	{
		return;
	}

#if WITH_EDITOR
	// When multiple PIE windows share one editor process, UKismetSystemLibrary::QuitGame executes
	// `quit` -> UEditorEngine::RequestEndPlayMap(), which terminates ALL running PIE clients at once.
	// Tear down only this client's PIE context when more than one PIE client is running.
	if (TargetWorld->WorldType == EWorldType::PIE && GEditor != nullptr)
	{
		int32 ActivePieCount = 0;
		for (const FWorldContext& Ctx : GEditor->GetWorldContexts())
		{
			if (Ctx.WorldType == EWorldType::PIE && Ctx.World() != nullptr)
			{
				++ActivePieCount;
			}
		}

		if (ActivePieCount > 1)
		{
			TWeakObjectPtr<UWorld> WeakWorld(TargetWorld);
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld](float) -> bool
			{
				if (GEditor == nullptr || GEditor->PlayWorld == nullptr || GEditor->ShouldEndPlayMap())
				{
					return false;
				}

				UWorld* W = WeakWorld.Get();
				FWorldContext* TargetCtx = (W != nullptr) ? GEditor->GetWorldContextFromWorld(W) : nullptr;
				if (TargetCtx == nullptr || TargetCtx->WorldType != EWorldType::PIE)
				{
					return false;
				}

				int32 RemainingPieCount = 0;
				for (const FWorldContext& Ctx : GEditor->GetWorldContexts())
				{
					if (Ctx.WorldType == EWorldType::PIE && Ctx.World() != nullptr)
					{
						++RemainingPieCount;
					}
				}
				if (RemainingPieCount <= 1)
				{
					GEditor->RequestEndPlayMap();
					return false;
				}

				// Unhook close delegates on this single PIE viewport/window so closing it doesn't trigger RequestEndPlayMap().
				if (TargetCtx->GameViewport != nullptr)
				{
					TargetCtx->GameViewport->OnCloseRequested().RemoveAll(GEditor);
					TargetCtx->GameViewport->OnGameViewportInputKey().Unbind();
				}
				if (FSlatePlayInEditorInfo* TargetSlate = GEditor->SlatePlayInEditorMap.Find(TargetCtx->ContextHandle))
				{
					if (TSharedPtr<SWindow> PieWin = TargetSlate->SlatePlayInEditorWindow.Pin())
					{
						PieWin->SetRequestDestroyWindowOverride(FRequestDestroyWindowOverride());
					}
				}

				GEditor->GameViewport = TargetCtx->GameViewport;
				GEditor->TeardownPlaySession(*TargetCtx);
				GEditor->ShutdownWorldNetDriver(W);
				GEditor->DestroyWorldContext(W);

				// Point GEditor's active PlayWorld/GameViewport and Slate's registered viewport at a surviving PIE client.
				for (const FWorldContext& Ctx : GEditor->GetWorldContexts())
				{
					if (Ctx.WorldType == EWorldType::PIE && Ctx.World() != nullptr && Ctx.GameViewport != nullptr)
					{
						GEditor->PlayWorld = Ctx.World();
						GEditor->GameViewport = Ctx.GameViewport;
						if (FSlatePlayInEditorInfo* SurvSlate = GEditor->SlatePlayInEditorMap.Find(Ctx.ContextHandle))
						{
							if (SurvSlate->SlatePlayInEditorWindowViewport.IsValid())
							{
								if (TSharedPtr<SViewport> SurvViewport = SurvSlate->SlatePlayInEditorWindowViewport->GetViewportWidget().Pin())
								{
									FSlateApplication::Get().RegisterGameViewport(SurvViewport.ToSharedRef());
								}
							}
						}
						break;
					}
				}

				return false;
			}));
			return;
		}
	}
#endif

	UKismetSystemLibrary::QuitGame(TargetWorld, PC, EQuitPreference::Quit, false);
}

void SIceFrontEnd::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	const float Dt = FMath::Min(InDeltaTime, 0.05f);

	if (TransitionAlpha < 1.0f)
	{
		TransitionAlpha = FMath::Min(1.0f, TransitionAlpha + Dt / FMath::Max(0.05f, TransitionDuration));
		ApplyTransitionVisuals();
	}

	const bool bIsSubScreen = (CurrentScreen == EFrontEndScreen::PlayMode
		|| CurrentScreen == EFrontEndScreen::Settings
		|| CurrentScreen == EFrontEndScreen::Controls
		|| CurrentScreen == EFrontEndScreen::Credits);
	const float TargetScrimAlpha = bIsSubScreen ? 0.45f : 0.0f;
	if (!FMath::IsNearlyEqual(SubScrimAlpha, TargetScrimAlpha, 0.0005f))
	{
		SubScrimAlpha = FMath::FInterpTo(SubScrimAlpha, TargetScrimAlpha, Dt, 10.0f);
		if (SubScreenScrim.IsValid())
		{
			SubScreenScrim->SetRenderOpacity(SubScrimAlpha);
		}
	}

	ExecutePendingActionIfReady();
}

void SIceFrontEnd::PollKeyboard(float DeltaTime)
{
	SyncConnectionEdge();

#if !UE_BUILD_SHIPPING
	UpdateAutomatedTour(DeltaTime);
#endif

	if (PC == nullptr || !ShouldBeVisible() || PendingAction != EPendingAction::None)
	{
		return;
	}
	if (!IsFrontEndWindowActive(PC))
	{
		return;
	}
	if (bSkipKeyboardOneFrame)
	{
		bSkipKeyboardOneFrame = false;
		return;
	}

	auto JustPressed = [this](const FKey& Key)
	{
		return PC->WasInputKeyJustPressed(Key);
	};

	switch (CurrentScreen)
	{
	case EFrontEndScreen::PlayMode:
		if (!IsTextEntryFocused() && (JustPressed(EKeys::Escape) || JustPressed(EKeys::BackSpace)))
		{
			GoTo(EFrontEndScreen::MainMenu);
		}
		break;

	case EFrontEndScreen::Settings:
		if (JustPressed(EKeys::Escape) || JustPressed(EKeys::BackSpace))
		{
			GoTo(EFrontEndScreen::MainMenu);
		}
		break;

	case EFrontEndScreen::Controls:
		if (JustPressed(EKeys::Escape) || JustPressed(EKeys::BackSpace))
		{
			GoTo(EFrontEndScreen::Settings);
		}
		break;

	case EFrontEndScreen::Credits:
		if (JustPressed(EKeys::Escape) || JustPressed(EKeys::BackSpace))
		{
			GoTo(EFrontEndScreen::MainMenu);
		}
		break;

	default:
		break;
	}
}

#if !UE_BUILD_SHIPPING
void SIceFrontEnd::CaptureTourShot(const TCHAR* Filename)
{
	const FString FullPath = FPaths::ProjectSavedDir() / TEXT("Screenshots/IBTour") / Filename;
	FScreenshotRequest::RequestScreenshot(FullPath, true, false);
	UE_LOG(LogTemp, Display, TEXT("IBTour: Captured screenshot -> %s"), *FullPath);
}

void SIceFrontEnd::UpdateAutomatedTour(float DeltaTime)
{
	if (bOneShotActive)
	{
		TourTimerSec += FMath::Min(DeltaTime, 0.1f);
		if (TourStage == 0 && TourTimerSec >= 0.9f)
		{
			const FString Filename = FString::Printf(TEXT("IBShot_%s.png"), *OneShotName);
			CaptureTourShot(*Filename);
			TourStage = 1;
			TourTimerSec = 0.0f;
		}
		else if (TourStage == 1 && TourTimerSec >= 0.35f)
		{
			TourStage = 2;
			TriggerQuitGame();
		}
		return;
	}

	if (!bTourActive)
	{
		return;
	}

	TourTimerSec += FMath::Min(DeltaTime, 0.1f);

	switch (TourStage)
	{
	case 0: // Step 1: Loading screen at 1.2s
		if (TourTimerSec >= 1.2f)
		{
			CaptureTourShot(TEXT("IBTour_01_Loading.png"));
			TourStage = 1;
			TourTimerSec = 0.0f;
		}
		break;

	case 1: // Wait for automatic transition to MainMenu
		if (CurrentScreen == EFrontEndScreen::MainMenu)
		{
			TourStage = 2;
			TourTimerSec = 0.0f;
		}
		else if (TourTimerSec >= 12.0f)
		{
			UE_LOG(LogTemp, Error, TEXT("IBTour: Timed out waiting for Loading -> MainMenu"));
			GoTo(EFrontEndScreen::MainMenu);
			TourStage = 2;
			TourTimerSec = 0.0f;
		}
		break;

	case 2: // Step 2: MainMenu shot after entrance completes (1.5s)
		if (TourTimerSec >= 1.5f)
		{
			CaptureTourShot(TEXT("IBTour_02_MainMenu.png"));
			MainSelectionIdx = 1; // Select SETTINGS for hover check
			TourStage = 3;
			TourTimerSec = 0.0f;
		}
		break;

	case 3: // Step 3: MainMenu hover/selection feedback (index 1)
		if (TourTimerSec >= 0.45f)
		{
			CaptureTourShot(TEXT("IBTour_03_MainMenu_Hover.png"));
			GoTo(EFrontEndScreen::PlayMode);
			TourStage = 4;
			TourTimerSec = 0.0f;
		}
		break;

	case 4: // Step 4: PlayMode shot
		if (TourTimerSec >= 0.55f)
		{
			CaptureTourShot(TEXT("IBTour_04_PlayMode.png"));
			if (PlayModeScreen.IsValid())
			{
				PlayModeScreen->SetEnteredName(TEXT(""));
			}
			PlaySelectionIdx = 0;
			BeginJoinLan(); // Triggers empty-name error without connecting
			TourStage = 5;
			TourTimerSec = 0.0f;
		}
		break;

	case 5: // Step 5: Empty name validation error banner shot
		if (TourTimerSec >= 0.35f)
		{
			CaptureTourShot(TEXT("IBTour_05_PlayMode_Error.png"));
			if (Net != nullptr)
			{
				Net->SetLastErrorMessage(TEXT(""));
			}
			GoTo(EFrontEndScreen::Settings);
			TourStage = 6;
			TourTimerSec = 0.0f;
		}
		break;

	case 6: // Step 6: Settings shot (Music ON)
		if (TourTimerSec >= 0.55f)
		{
			CaptureTourShot(TEXT("IBTour_06_Settings.png"));
			if (Settings != nullptr)
			{
				Settings->SetMusicEnabled(false);
			}
			TourStage = 7;
			TourTimerSec = 0.0f;
		}
		break;

	case 7: // Step 7: Music toggled OFF -> verify component stopped after 0.8s fade -> toggle ON
		if (TourTimerSec >= 0.85f)
		{
			UE_LOG(LogTemp, Display, TEXT("IBTour: After toggle OFF -> IsMusicEnabled=%d IsMusicPlaying=%d"),
				(Settings && Settings->IsMusicEnabled()) ? 1 : 0,
				(Settings && Settings->IsMusicPlaying()) ? 1 : 0);
			CaptureTourShot(TEXT("IBTour_07_Settings_MusicOff.png"));
			if (Settings != nullptr)
			{
				Settings->SetMusicEnabled(true);
			}
			TourStage = 8;
			TourTimerSec = 0.0f;
		}
		break;

	case 8: // Wait for Music ON fade-in to register playing, log, then open Controls
		if (TourTimerSec >= 0.65f)
		{
			UE_LOG(LogTemp, Display, TEXT("IBTour: After toggle ON -> IsMusicEnabled=%d IsMusicPlaying=%d"),
				(Settings && Settings->IsMusicEnabled()) ? 1 : 0,
				(Settings && Settings->IsMusicPlaying()) ? 1 : 0);
			GoTo(EFrontEndScreen::Controls);
			TourStage = 9;
			TourTimerSec = 0.0f;
		}
		break;

	case 9: // Step 8: Controls shot
		if (TourTimerSec >= 0.55f)
		{
			CaptureTourShot(TEXT("IBTour_08_Controls.png"));
			GoTo(EFrontEndScreen::Settings);
			GoTo(EFrontEndScreen::MainMenu);
			GoTo(EFrontEndScreen::Credits);
			TourStage = 10;
			TourTimerSec = 0.0f;
		}
		break;

	case 10: // Step 9: Credits shot
		if (TourTimerSec >= 0.55f)
		{
			CaptureTourShot(TEXT("IBTour_09_Credits.png"));
			GoTo(EFrontEndScreen::MainMenu);
			GoTo(EFrontEndScreen::PlayMode);
			if (PlayModeScreen.IsValid())
			{
				PlayModeScreen->SetEnteredName(TEXT("TourPlayer"));
			}
			PlaySelectionIdx = 1;
			BeginStartSolo();
			TourStage = 11;
			TourTimerSec = 0.0f;
		}
		break;

	case 11: // Step 10: Wait 6s for Solo local server -> Lobby, capture Lobby shot
		if (TourTimerSec >= 6.0f)
		{
			const bool bConnected = (Net != nullptr && Net->IsConnected());
			const int32 PhaseVal = Net != nullptr ? static_cast<int32>(Net->GetCurrentPhase()) : -1;
			UE_LOG(LogTemp, Display, TEXT("IBTour: Solo Lobby check -> Connected=%d Phase=%d"), bConnected ? 1 : 0, PhaseVal);
			CaptureTourShot(TEXT("IBTour_10_SoloLobby.png"));
			if (Net != nullptr)
			{
				Net->DisconnectFromServer();
			}
			TourStage = 12;
			TourTimerSec = 0.0f;
		}
		break;

	case 12: // Step 11: Wait 1.5s for return to MainMenu, capture shot
		if (TourTimerSec >= 1.5f)
		{
			UE_LOG(LogTemp, Display, TEXT("IBTour: Post-disconnect -> Screen=%d Connected=%d"),
				static_cast<int32>(CurrentScreen),
				(Net != nullptr && Net->IsConnected()) ? 1 : 0);
			CaptureTourShot(TEXT("IBTour_11_BackToMainMenu.png"));
			TourStage = 13;
			TourTimerSec = 0.0f;
		}
		break;

	case 13: // Wait briefly so final screenshot flushes to disk before exit
		if (TourTimerSec >= 0.5f)
		{
			UE_LOG(LogTemp, Display, TEXT("IBTour: Finished all 11 tour steps cleanly."));
			TourStage = 14;
			TriggerQuitGame();
		}
		break;

	default:
		break;
	}
}
#endif

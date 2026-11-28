#include "IceBrawlerHUD.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Styling/CoreStyle.h"

class SIceBrawlerRootWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SIceBrawlerRootWidget) {}
		SLATE_ARGUMENT(UCustomNetSubsystem*, NetSubsystem)
		SLATE_ARGUMENT(APlayerController*, PlayerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		Net = InArgs._NetSubsystem;
		PC = InArgs._PlayerController;

		ChildSlot
		[
			SNew(SBox)
			.Padding(20.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					BuildTopBar()
				]
				+ SVerticalBox::Slot()
				.FillHeight(1.0f)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				[
					BuildCenterPanel()
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					BuildGameplayBottomHUD()
				]
			]
		];
	}

	TSharedRef<SWidget> BuildGameplayBottomHUD()
	{
		return SNew(SBorder)
			.Visibility_Lambda([this]()
			{
				return (Net != nullptr && Net->IsConnected() && Net->GetCurrentPhase() == EGameMatchPhase::Playing)
					? EVisibility::Visible : EVisibility::Collapsed;
			})
			.BorderBackgroundColor(FLinearColor(0.05f, 0.10f, 0.18f, 0.85f))
			.Padding(FMargin(16.0f, 10.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 12.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text_Lambda([this]() -> FText
					{
						if (Net == nullptr) return FText::GetEmpty();
						const int32 LocalId = Net->GetLocalPlayerId();
						for (const FClientPlayerView& P : Net->GetCachedPlayers())
						{
							if (P.PlayerId == LocalId)
							{
								return FText::FromString(FString::Printf(TEXT("HP: %d / 100   |   SCORE: %d"), P.Health, P.TotalScore));
							}
						}
						return FText::FromString(TEXT("HP: 100 / 100"));
					})
					.ColorAndOpacity(FLinearColor(0.6f, 0.95f, 0.80f, 1.0f))
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0.0f, 0.0f, 16.0f, 0.0f)
				[
					SNew(SProgressBar)
					.Percent_Lambda([this]() -> TOptional<float>
					{
						if (Net == nullptr) return 1.0f;
						const int32 LocalId = Net->GetLocalPlayerId();
						for (const FClientPlayerView& P : Net->GetCachedPlayers())
						{
							if (P.PlayerId == LocalId)
							{
								return FMath::Clamp(static_cast<float>(P.Health) / 100.0f, 0.0f, 1.0f);
							}
						}
						return 1.0f;
					})
					.FillColorAndOpacity(FLinearColor(0.22f, 0.80f, 0.98f, 1.0f))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("WASD: Move | Shift: Sprint | Space: Jump | LMB: Punch | RMB: Kick | Q: Defend | E: Dodge")))
					.ColorAndOpacity(FLinearColor(0.80f, 0.90f, 0.98f, 1.0f))
				]
			];
	}

private:
	TSharedRef<SWidget> BuildTopBar()
	{
		return SNew(SBorder)
			.BorderBackgroundColor(FLinearColor(0.05f, 0.10f, 0.18f, 0.85f))
			.Padding(FMargin(16.0f, 10.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f)
				[
					SNew(STextBlock)
					.Text_Lambda([this]() -> FText
					{
						if (Net == nullptr || !Net->IsConnected())
						{
							return FText::FromString(TEXT("ICEBERG BRAWLER  |  LAN MULTIPLAYER ARENA"));
						}
						if (Net->GetCurrentPhase() == EGameMatchPhase::Playing)
						{
							return FText::FromString(FString::Printf(
								TEXT("ROUND %d / 3   |   TIME: %.0fs   |   ALIVE: %d"),
								Net->GetCurrentRound(),
								FMath::Max(0.0f, Net->GetRemainingTimeSec()),
								Net->GetActivePlayerCount()));
						}
						return FText::FromString(FString::Printf(
							TEXT("CONNECTED (ID %d)   |   PLAYERS: %d / 5   |   TIMER: %.0fs"),
							Net->GetLocalPlayerId(),
							Net->GetCachedPlayers().Num(),
							FMath::Max(0.0f, Net->GetRemainingTimeSec())));
					})
					.ColorAndOpacity(FLinearColor(0.75f, 0.92f, 1.0f, 1.0f))
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(STextBlock)
					.Text_Lambda([this]() -> FText
					{
						if (Net == nullptr || !Net->IsConnected())
						{
							return FText::FromString(TEXT("OFFLINE"));
						}
						return FText::FromString(FString::Printf(TEXT("PING: %.0f ms"), Net->GetNetStats().AverageLatencyMs));
					})
					.ColorAndOpacity(FLinearColor(0.6f, 0.95f, 0.75f, 1.0f))
				]
			];
	}

	TSharedRef<SWidget> BuildCenterPanel()
	{
		return SNew(SBorder)
			.Visibility_Lambda([this]()
			{
				if (Net != nullptr && Net->IsConnected() && Net->GetCurrentPhase() == EGameMatchPhase::Playing)
				{
					return EVisibility::Collapsed;
				}
				return EVisibility::Visible;
			})
			.BorderBackgroundColor(FLinearColor(0.06f, 0.12f, 0.22f, 0.92f))
			.Padding(FMargin(28.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
				[
					SNew(STextBlock)
					.Text_Lambda([this]() -> FText
					{
						if (Net == nullptr || !Net->IsConnected()) return FText::FromString(TEXT("MAIN MENU - JOIN LAN MATCH"));
						switch (Net->GetCurrentPhase())
						{
						case EGameMatchPhase::Matchmaking:  return FText::FromString(TEXT("MATCHMAKING (MIN 3 / MAX 5 PLAYERS)"));
						case EGameMatchPhase::Lobby:        return FText::FromString(TEXT("PRE-MATCH LOBBY - SELECT YOUR ANIMAL"));
						case EGameMatchPhase::RoundResults: return FText::FromString(TEXT("ROUND RESULTS"));
						case EGameMatchPhase::FinalResults: return FText::FromString(TEXT("FINAL MATCH RESULTS"));
						case EGameMatchPhase::MatchFailed:  return FText::FromString(TEXT("Unable to find a match. Not enough players connected."));
						default:                            return FText::FromString(TEXT("ICEBERG BRAWLER"));
						}
					})
					.ColorAndOpacity(FLinearColor::White)
				]
				// Connection inputs (Main Menu)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
				[
					SNew(SHorizontalBox)
					.Visibility_Lambda([this]() { return (Net == nullptr || !Net->IsConnected()) ? EVisibility::Visible : EVisibility::Collapsed; })
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("Server IP:")))
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SAssignNew(IpTextBox, SEditableTextBox).Text(FText::FromString(TEXT("127.0.0.1")))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
				[
					SNew(SHorizontalBox)
					.Visibility_Lambda([this]() { return (Net == nullptr || !Net->IsConnected()) ? EVisibility::Visible : EVisibility::Collapsed; })
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("Player Name:")))
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SAssignNew(NameTextBox, SEditableTextBox).Text(FText::FromString(TEXT("Brawler")))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f)
				[
					SNew(SHorizontalBox)
					.Visibility_Lambda([this]() { return (Net == nullptr || !Net->IsConnected()) ? EVisibility::Visible : EVisibility::Collapsed; })
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f)
					[
						SNew(SButton)
						.OnClicked_Lambda([this]()
						{
							if (Net != nullptr && IpTextBox.IsValid() && NameTextBox.IsValid())
							{
								Net->ConnectToServer(IpTextBox->GetText().ToString(), NameTextBox->GetText().ToString());
							}
							return FReply::Handled();
						})
						[
							SNew(STextBlock).Text(FText::FromString(TEXT("  PLAY / CONNECT  ")))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f)
					[
						SNew(SButton)
						.OnClicked_Lambda([this]()
						{
							if (Net != nullptr && NameTextBox.IsValid())
							{
								Net->StartLocalServerAndPlay(NameTextBox->GetText().ToString());
							}
							return FReply::Handled();
						})
						[
							SNew(STextBlock).Text(FText::FromString(TEXT("  SOLO TEST (AUTO-SERVER)  ")))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SButton)
						.OnClicked_Lambda([this]()
						{
							if (PC != nullptr)
							{
								UKismetSystemLibrary::QuitGame(PC, PC, EQuitPreference::Quit, false);
							}
							return FReply::Handled();
						})
						[
							SNew(STextBlock).Text(FText::FromString(TEXT("  EXIT  ")))
						]
					]
				]
				// Error feedback message when connection fails
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
				[
					SNew(STextBlock)
					.Visibility_Lambda([this]()
					{
						return (Net != nullptr && !Net->IsConnected() && !Net->GetLastErrorMessage().IsEmpty())
							? EVisibility::Visible : EVisibility::Collapsed;
					})
					.Text_Lambda([this]()
					{
						return (Net != nullptr) ? FText::FromString(Net->GetLastErrorMessage()) : FText::GetEmpty();
					})
					.ColorAndOpacity(FLinearColor(1.0f, 0.45f, 0.45f, 1.0f))
				]
				// Character Selection buttons (Lobby)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f)
				[
					SNew(SHorizontalBox)
					.Visibility_Lambda([this]() { return (Net != nullptr && Net->IsConnected() && Net->GetCurrentPhase() == EGameMatchPhase::Lobby) ? EVisibility::Visible : EVisibility::Collapsed; })
					+ SHorizontalBox::Slot().AutoWidth().Padding(4.0f)[ BuildAnimalButton(EAnimalChoice::PolarBear, TEXT("Polar Bear")) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(4.0f)[ BuildAnimalButton(EAnimalChoice::GrizzlyBear, TEXT("Grizzly Bear")) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(4.0f)[ BuildAnimalButton(EAnimalChoice::ArcticWolf, TEXT("Arctic Wolf")) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(4.0f)[ BuildAnimalButton(EAnimalChoice::ArcticFox, TEXT("Arctic Fox")) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(4.0f)[ BuildAnimalButton(EAnimalChoice::SnowLeopard, TEXT("Snow Leopard")) ]
				]
				// Live Player / Results list
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f)
				[
					SNew(STextBlock)
					.Visibility_Lambda([this]() { return (Net != nullptr && Net->IsConnected()) ? EVisibility::Visible : EVisibility::Collapsed; })
					.Text_Lambda([this]() -> FText
					{
						if (Net == nullptr) return FText::GetEmpty();
						FString Summary;
						for (const FClientPlayerView& P : Net->GetCachedPlayers())
						{
							Summary += FString::Printf(TEXT("• %s (ID %d)  |  Score: %d  |  HP: %d\n"),
								*P.PlayerName, P.PlayerId, P.TotalScore, P.Health);
						}
						return FText::FromString(Summary);
					})
					.ColorAndOpacity(FLinearColor(0.88f, 0.96f, 1.0f, 1.0f))
				]
				// Force Start button (Solo / Quick Test in any non-Playing phase)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f)
				[
					SNew(SButton)
					.Visibility_Lambda([this]()
					{
						return (Net != nullptr && Net->IsConnected() &&
							Net->GetCurrentPhase() != EGameMatchPhase::Playing)
							? EVisibility::Visible : EVisibility::Collapsed;
					})
					.OnClicked_Lambda([this]()
					{
						if (Net != nullptr) Net->SendForceStartMatch();
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Text_Lambda([this]() -> FText
						{
							if (Net != nullptr && Net->GetCurrentPhase() == EGameMatchPhase::Lobby)
							{
								return FText::FromString(TEXT("  START ROUND NOW (SOLO / QUICK TEST)  "));
							}
							return FText::FromString(TEXT("  ENTER LOBBY / SOLO TEST  "));
						})
					]
				]
				// Disconnect / Return to Menu
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f)
				[
					SNew(SButton)
					.Visibility_Lambda([this]() { return (Net != nullptr && Net->IsConnected()) ? EVisibility::Visible : EVisibility::Collapsed; })
					.OnClicked_Lambda([this]()
					{
						if (Net != nullptr) Net->DisconnectFromServer();
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("  RETURN TO MENU / CANCEL  ")))
					]
				]
			];
	}

	TSharedRef<SWidget> BuildAnimalButton(EAnimalChoice Choice, const FString& Label)
	{
		return SNew(SButton)
			.OnClicked_Lambda([this, Choice]()
			{
				if (Net != nullptr)
				{
					Net->SendSelectCharacter(Choice);
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text(FText::FromString(Label))
			];
	}

	UCustomNetSubsystem* Net = nullptr;
	APlayerController* PC = nullptr;
	TSharedPtr<SEditableTextBox> IpTextBox;
	TSharedPtr<SEditableTextBox> NameTextBox;
};

void AIceBrawlerHUD::BeginPlay()
{
	Super::BeginPlay();

	UCustomNetSubsystem* Net = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCustomNetSubsystem>() : nullptr;
	APlayerController* PC = GetOwningPlayerController();

	if (GEngine != nullptr && GEngine->GameViewport != nullptr)
	{
		RootWidget = SNew(SIceBrawlerRootWidget)
			.NetSubsystem(Net)
			.PlayerController(PC);
		GEngine->GameViewport->AddViewportWidgetContent(RootWidget.ToSharedRef(), 10);
	}

	if (PC != nullptr)
	{
		PC->SetInputMode(FInputModeGameAndUI());
		PC->bShowMouseCursor = true;
	}
}

void AIceBrawlerHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (RootWidget.IsValid() && GEngine != nullptr && GEngine->GameViewport != nullptr)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(RootWidget.ToSharedRef());
		RootWidget.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

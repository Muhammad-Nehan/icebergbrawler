#include "IceBrawlerHUD.h"
#include "IceBrawlerUIStyle.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

class SIceBrawlerRootWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SIceBrawlerRootWidget) {}
		SLATE_ARGUMENT(UCustomNetSubsystem*, NetSubsystem)
		SLATE_ARGUMENT(APlayerController*, PlayerController)
	SLATE_END_ARGS()

	virtual ~SIceBrawlerRootWidget() override
	{
		Theme.Reset();
	}

	void Construct(const FArguments& InArgs)
	{
		Net = InArgs._NetSubsystem;
		PC = InArgs._PlayerController;
		Theme.Initialize();

		ChildSlot
		[
			SNew(SOverlay)

			// Layer 0: Full-bleed Antarctic Key-Art Backdrop + Sapphire Vignette (Main Menu only)
			+ SOverlay::Slot()
			[
				BuildMainMenuBackdropLayer()
			]

			// Layer 1: Foreground Chrome, Hero Main Menu / Connected Panels, Gameplay HUD
			+ SOverlay::Slot()
			[
				SNew(SBox)
				.Padding(FMargin(28.0f, 22.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						BuildTopBar()
					]
					+ SVerticalBox::Slot()
					.FillHeight(1.0f)
					[
						SNew(SOverlay)
						+ SOverlay::Slot()
						.HAlign(HAlign_Left)
						.VAlign(VAlign_Center)
						.Padding(FMargin(42.0f, 12.0f, 0.0f, 12.0f))
						[
							BuildMainMenuCard()
						]
						+ SOverlay::Slot()
						.HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
						[
							BuildConnectedCenterPanel()
						]
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						BuildGameplayBottomHUD()
					]
				]
			]
		];
	}

private:
	bool IsInMainMenu() const
	{
		return Net == nullptr || !Net->IsConnected();
	}

	TSharedRef<SWidget> BuildMainMenuBackdropLayer()
	{
		TSharedRef<SWidget> BaseBackdrop = Theme.bHasBackdropTexture
			? StaticCastSharedRef<SWidget>(
				SNew(SScaleBox)
				.Stretch(EStretch::ScaleToFill)
				[
					SNew(SImage)
					.Image(&Theme.MenuBackdropBrush)
				])
			: StaticCastSharedRef<SWidget>(
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(IceBrawlerUI::Palette::AbyssBg));

		TSharedRef<SOverlay> BackdropStack = SNew(SOverlay)
			.Visibility_Lambda([this]()
			{
				return IsInMainMenu() ? EVisibility::Visible : EVisibility::Collapsed;
			})
			+ SOverlay::Slot()
			[
				BaseBackdrop
			];

		if (Theme.bHasVignetteTexture)
		{
			BackdropStack->AddSlot()
			[
				SNew(SImage)
				.Image(&Theme.MenuVignetteBrush)
			];
		}

		return BackdropStack;
	}

	TSharedRef<SWidget> BuildHairlineDivider(float VerticalMargin = 14.0f)
	{
		return SNew(SBox)
			.Padding(FMargin(0.0f, VerticalMargin))
			.HeightOverride(1.0f)
			[
				SNew(SBorder)
				.BorderImage(Theme.DividerBrush.Get())
				.Padding(0.0f)
			];
	}

	TSharedRef<SWidget> BuildTopBar()
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.BorderImage(Theme.TopPillBrush.Get())
				.Padding(FMargin(16.0f, 8.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(0.0f, 0.0f, 10.0f, 0.0f)
					[
						SNew(SBox)
						.WidthOverride(16.0f)
						.HeightOverride(4.0f)
						[
							SNew(SBorder)
							.BorderImage(Theme.AccentPillGoldBrush.Get())
							.Padding(0.0f)
						]
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Font_Lambda([this]()
						{
							return IsInMainMenu()
								? IceBrawlerUI::MakeFont("Bold", 10.0f, 160)
								: IceBrawlerUI::MakeFont("Bold", 11.5f, 60);
						})
						.Text_Lambda([this]() -> FText
						{
							if (IsInMainMenu())
							{
								return FText::FromString(TEXT("ANTARCTIC ARENA   •   LAN EDITION"));
							}
							if (Net->GetCurrentPhase() == EGameMatchPhase::Playing)
							{
								return FText::FromString(FString::Printf(
									TEXT("ROUND %d / 3   •   TIME %.0fs   •   ALIVE %d"),
									Net->GetCurrentRound(),
									FMath::Max(0.0f, Net->GetRemainingTimeSec()),
									Net->GetActivePlayerCount()));
							}
							return FText::FromString(FString::Printf(
								TEXT("CONNECTED (ID %d)   •   PLAYERS %d / 5   •   TIMER %.0fs"),
								Net->GetLocalPlayerId(),
								Net->GetCachedPlayers().Num(),
								FMath::Max(0.0f, Net->GetRemainingTimeSec())));
						})
						.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
					]
				]
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.0f)
			[
				SNew(SSpacer)
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.BorderImage(Theme.TopPillBrush.Get())
				.Padding(FMargin(16.0f, 8.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(0.0f, 0.0f, 8.0f, 0.0f)
					[
						SNew(SBox)
						.WidthOverride(8.0f)
						.HeightOverride(8.0f)
						[
							SNew(SBorder)
							.BorderImage_Lambda([this]() -> const FSlateBrush*
							{
								return IsInMainMenu() ? Theme.StatusDotOfflineBrush.Get() : Theme.StatusDotOnlineBrush.Get();
							})
							.Padding(0.0f)
						]
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Font(IceBrawlerUI::MakeFont("Bold", 10.0f, 120))
						.Text_Lambda([this]() -> FText
						{
							if (IsInMainMenu())
							{
								return FText::FromString(TEXT("SERVER OFFLINE  •  READY"));
							}
							return FText::FromString(FString::Printf(TEXT("ONLINE  •  PING %.0f MS"), Net->GetNetStats().AverageLatencyMs));
						})
						.ColorAndOpacity_Lambda([this]()
						{
							return IsInMainMenu()
								? IceBrawlerUI::Palette::IceMuted
								: IceBrawlerUI::Palette::OnlineEmerald;
						})
					]
				]
			];
	}

	TSharedRef<SWidget> BuildMainMenuCard()
	{
		return SNew(SBox)
			.WidthOverride(472.0f)
			.Visibility_Lambda([this]()
			{
				return IsInMainMenu() ? EVisibility::Visible : EVisibility::Collapsed;
			})
			[
				SNew(SBorder)
				.BorderImage(Theme.GlassCardBrush.Get())
				.Padding(FMargin(34.0f, 30.0f))
				[
					SNew(SVerticalBox)

					// Editorial Kicker
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 10.0f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						.Padding(0.0f, 0.0f, 10.0f, 0.0f)
						[
							SNew(SBox)
							.WidthOverride(28.0f)
							.HeightOverride(3.0f)
							[
								SNew(SBorder)
								.BorderImage(Theme.AccentPillGoldBrush.Get())
								.Padding(0.0f)
							]
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Font(IceBrawlerUI::MakeFont("Bold", 10.0f, 220))
							.Text(FText::FromString(TEXT("SEASON I   •   POLAR KNOCKOUT")))
							.ColorAndOpacity(IceBrawlerUI::Palette::GoldAccent)
						]
					]

					// Stacked Hero Display Title
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Font(IceBrawlerUI::MakeFont("Black", 38.0f, 35))
						.Text(FText::FromString(TEXT("ICEBERG")))
						.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
						.ShadowOffset(FVector2D(0.0f, 3.0f))
						.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f))
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, -6.0f, 0.0f, 10.0f)
					[
						SNew(STextBlock)
						.Font(IceBrawlerUI::MakeFont("Black", 38.0f, 35))
						.Text(FText::FromString(TEXT("BRAWLER")))
						.ColorAndOpacity(IceBrawlerUI::Palette::GlacierCyan)
						.ShadowOffset(FVector2D(0.0f, 3.0f))
						.ShadowColorAndOpacity(FLinearColor(0.0f, 0.05f, 0.14f, 0.65f))
					]

					// Concise Purposeful Premise
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Font(IceBrawlerUI::MakeFont("Regular", 11.0f))
						.AutoWrapText(true)
						.Text(FText::FromString(TEXT("Outlast up to 5 Arctic predators on a shrinking ice shelf. Snap safety ropes, deflect off glacier spires, and claim the frost crown.")))
						.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						BuildHairlineDivider(18.0f)
					]

					// Fighter Callsign Input
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 6.0f)
					[
						SNew(STextBlock)
						.Font(IceBrawlerUI::MakeFont("Bold", 9.5f, 150))
						.Text(FText::FromString(TEXT("FIGHTER CALLSIGN")))
						.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 14.0f)
					[
						SAssignNew(NameTextBox, SEditableTextBox)
						.Style(&Theme.InputStyle)
						.Text(FText::FromString(TEXT("Brawler")))
						.HintText(FText::FromString(TEXT("Enter your fighter callsign...")))
					]

					// Server IP Input + Port Specification
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 6.0f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Font(IceBrawlerUI::MakeFont("Bold", 9.5f, 150))
							.Text(FText::FromString(TEXT("ARENA SERVER IP")))
							.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Font(IceBrawlerUI::MakeFont("Medium", 9.0f, 80))
							.Text(FText::FromString(TEXT("TCP 7777  /  UDP 7778")))
							.ColorAndOpacity(IceBrawlerUI::Palette::IceSubtle)
						]
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 20.0f)
					[
						SAssignNew(IpTextBox, SEditableTextBox)
						.Style(&Theme.InputStyle)
						.Text(FText::FromString(TEXT("127.0.0.1")))
						.HintText(FText::FromString(TEXT("Host IP (e.g. 127.0.0.1 or LAN IP)")))
					]

					// Primary Action: Join LAN Match
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 10.0f)
					[
						SNew(SButton)
						.ButtonStyle(&Theme.PrimaryButtonStyle)
						.OnClicked_Lambda([this]()
						{
							if (Net != nullptr && IpTextBox.IsValid() && NameTextBox.IsValid())
							{
								Net->ConnectToServer(IpTextBox->GetText().ToString(), NameTextBox->GetText().ToString());
							}
							return FReply::Handled();
						})
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							.HAlign(HAlign_Center)
							[
								SNew(STextBlock)
								.Font(IceBrawlerUI::MakeFont("Black", 13.0f, 110))
								.Text(FText::FromString(TEXT("JOIN LAN ARENA")))
								.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							.HAlign(HAlign_Center)
							.Padding(0.0f, 2.0f, 0.0f, 0.0f)
							[
								SNew(STextBlock)
								.Font(IceBrawlerUI::MakeFont("Regular", 9.5f))
								.Text(FText::FromString(TEXT("Connect to hosted multiplayer session at Server IP")))
								.ColorAndOpacity(FLinearColor(0.84f, 0.95f, 1.0f, 0.85f))
							]
						]
					]

					// Secondary Gold-Trimmed Action: Solo Auto-Server
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SButton)
						.ButtonStyle(&Theme.GoldButtonStyle)
						.OnClicked_Lambda([this]()
						{
							if (Net != nullptr && NameTextBox.IsValid())
							{
								Net->StartLocalServerAndPlay(NameTextBox->GetText().ToString());
							}
							return FReply::Handled();
						})
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							.HAlign(HAlign_Center)
							[
								SNew(STextBlock)
								.Font(IceBrawlerUI::MakeFont("Bold", 12.5f, 95))
								.Text(FText::FromString(TEXT("SOLO TEST   •   AUTO-HOST SERVER")))
								.ColorAndOpacity(IceBrawlerUI::Palette::GoldAccent)
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							.HAlign(HAlign_Center)
							.Padding(0.0f, 2.0f, 0.0f, 0.0f)
							[
								SNew(STextBlock)
								.Font(IceBrawlerUI::MakeFont("Regular", 9.5f))
								.Text(FText::FromString(TEXT("Launch local dedicated server and enter arena solo")))
								.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
							]
						]
					]

					// Connection Error Alert Banner (only visible on error)
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 12.0f, 0.0f, 0.0f)
					[
						SNew(SBorder)
						.Visibility_Lambda([this]()
						{
							return (Net != nullptr && !Net->IsConnected() && !Net->GetLastErrorMessage().IsEmpty())
								? EVisibility::Visible : EVisibility::Collapsed;
						})
						.BorderImage(Theme.ErrorBannerBrush.Get())
						.Padding(FMargin(14.0f, 10.0f))
						[
							SNew(STextBlock)
							.Font(IceBrawlerUI::MakeFont("Medium", 10.5f))
							.AutoWrapText(true)
							.Text_Lambda([this]()
							{
								return (Net != nullptr) ? FText::FromString(Net->GetLastErrorMessage()) : FText::GetEmpty();
							})
							.ColorAndOpacity(IceBrawlerUI::Palette::AlertCrimsonText)
						]
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						BuildHairlineDivider(16.0f)
					]

					// Card Footer: Quit + Match Rules Tag
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						[
							SNew(SButton)
							.ButtonStyle(&Theme.DangerGhostButtonStyle)
							.OnClicked_Lambda([this]()
							{
								if (PC != nullptr)
								{
									UKismetSystemLibrary::QuitGame(PC, PC, EQuitPreference::Quit, false);
								}
								return FReply::Handled();
							})
							[
								SNew(STextBlock)
								.Font(IceBrawlerUI::MakeFont("Bold", 10.0f, 100))
								.Text(FText::FromString(TEXT("EXIT GAME")))
								.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
							]
						]
						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						[
							SNew(SSpacer)
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Font(IceBrawlerUI::MakeFont("Medium", 9.5f, 100))
							.Text(FText::FromString(TEXT("3 – 5 PLAYERS   •   3 ROUNDS")))
							.ColorAndOpacity(IceBrawlerUI::Palette::IceSubtle)
						]
					]
				]
			];
	}

	TSharedRef<SWidget> BuildConnectedCenterPanel()
	{
		return SNew(SBorder)
			.Visibility_Lambda([this]()
			{
				if (Net == nullptr || !Net->IsConnected() || Net->GetCurrentPhase() == EGameMatchPhase::Playing)
				{
					return EVisibility::Collapsed;
				}
				return EVisibility::Visible;
			})
			.BorderImage(Theme.GlassCardBrush.Get())
			.Padding(FMargin(32.0f, 26.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 12.0f)
				[
					SNew(STextBlock)
					.Font(IceBrawlerUI::MakeFont("Bold", 16.0f, 60))
					.Text_Lambda([this]() -> FText
					{
						if (Net == nullptr || !Net->IsConnected()) return FText::GetEmpty();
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
					.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
				]
				// Character Selection buttons (Lobby)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 8.0f)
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
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 10.0f)
				[
					SNew(STextBlock)
					.Font(IceBrawlerUI::MakeFont("Regular", 12.0f))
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
					.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
				]
				// Force Start button
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 6.0f)
				[
					SNew(SButton)
					.ButtonStyle(&Theme.PrimaryButtonStyle)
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
						SNew(STextBlock)
						.Font(IceBrawlerUI::MakeFont("Bold", 11.5f, 60))
						.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
						.Text_Lambda([this]() -> FText
						{
							if (Net != nullptr && Net->GetCurrentPhase() == EGameMatchPhase::Lobby)
							{
								return FText::FromString(TEXT("START ROUND NOW (SOLO / QUICK TEST)"));
							}
							return FText::FromString(TEXT("ENTER LOBBY / SOLO TEST"));
						})
					]
				]
				// Disconnect / Return to Menu
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 8.0f)
				[
					SNew(SButton)
					.ButtonStyle(&Theme.GhostButtonStyle)
					.OnClicked_Lambda([this]()
					{
						if (Net != nullptr) Net->DisconnectFromServer();
						return FReply::Handled();
					})
					[
						SNew(STextBlock)
						.Font(IceBrawlerUI::MakeFont("Bold", 10.5f, 80))
						.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
						.Text(FText::FromString(TEXT("RETURN TO MAIN MENU")))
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
			.BorderImage(Theme.TopPillBrush.Get())
			.Padding(FMargin(18.0f, 11.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 14.0f, 0.0f)
				[
					SNew(STextBlock)
					.Font(IceBrawlerUI::MakeFont("Bold", 11.5f, 40))
					.Text_Lambda([this]() -> FText
					{
						if (Net == nullptr) return FText::GetEmpty();
						const int32 LocalId = Net->GetLocalPlayerId();
						for (const FClientPlayerView& P : Net->GetCachedPlayers())
						{
							if (P.PlayerId == LocalId)
							{
								return FText::FromString(FString::Printf(TEXT("HP %d / 100   •   SCORE %d"), P.Health, P.TotalScore));
							}
						}
						return FText::FromString(TEXT("HP 100 / 100"));
					})
					.ColorAndOpacity(IceBrawlerUI::Palette::OnlineEmerald)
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
					.FillColorAndOpacity(IceBrawlerUI::Palette::GlacierCyan)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Font(IceBrawlerUI::MakeFont("Medium", 10.0f))
					.Text(FText::FromString(TEXT("WASD: Move  |  Shift: Sprint  |  Space: Jump  |  LMB: Punch  |  RMB: Kick  |  Q: Defend  |  E: Dodge")))
					.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
				]
			];
	}

	TSharedRef<SWidget> BuildAnimalButton(EAnimalChoice Choice, const FString& Label)
	{
		return SNew(SButton)
			.ButtonStyle(&Theme.GhostButtonStyle)
			.OnClicked_Lambda([this, Choice]()
			{
				if (Net != nullptr)
				{
					Net->SendSelectCharacter(Choice);
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Font(IceBrawlerUI::MakeFont("Bold", 11.0f, 40))
				.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
				.Text(FText::FromString(Label))
			];
	}

	IceBrawlerUI::FIceBrawlerUITheme Theme;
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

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

			// Layer 1: Foreground Chrome, Screen Views, Gameplay HUD
			+ SOverlay::Slot()
			[
				SNew(SBox)
				.Padding(FMargin(28.0f, 20.0f))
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
							BuildMatchmakingPanel()
						]
						+ SOverlay::Slot()
						.HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
						[
							BuildLobbyPanel()
						]
						+ SOverlay::Slot()
						.HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
						[
							BuildResultsFallbackPanel()
						]
						+ SOverlay::Slot()
						.HAlign(HAlign_Fill)
						.VAlign(VAlign_Fill)
						[
							BuildPlayingOverlays()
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

	void NotifyRoundStarted(int32 RoundNumber)
	{
		CombatFeed.Reset();
		BannerTitle = FString::Printf(TEXT("ROUND %d   —   FIGHT!"), RoundNumber);
		BannerSubtitle = TEXT("Knock rivals off the shrinking ice shelf. Snap safety ropes to break through!");
		bBannerCrimson = false;
		BannerExpireSec = FPlatformTime::Seconds() + 2.8;
	}

	void NotifyCombatEvent(int32 AttackerId, int32 VictimId, uint8 EventKind, int32 Damage)
	{
		const double NowSec = FPlatformTime::Seconds();
		FString Msg;
		FLinearColor Accent = IceBrawlerUI::Palette::GlacierCyan;

		if (EventKind == 7) // RopeBroken
		{
			Msg = FString::Printf(TEXT("%s snapped safety rope #%d!"), *GetPlayerDisplayName(AttackerId), VictimId + 1);
			Accent = IceBrawlerUI::Palette::GoldAccent;
		}
		else if (EventKind == 4) // Knockdown
		{
			Msg = FString::Printf(TEXT("%s knocked down %s!"), *GetPlayerDisplayName(AttackerId), *GetPlayerDisplayName(VictimId));
			Accent = IceBrawlerUI::Palette::GoldAccent;
		}
		else if (EventKind == 6) // DefendBlock / Parry
		{
			Msg = FString::Printf(TEXT("%s blocked %s's strike"), *GetPlayerDisplayName(VictimId), *GetPlayerDisplayName(AttackerId));
			Accent = IceBrawlerUI::Palette::GlacierCyan;
		}
		else if (EventKind == 5) // Elimination
		{
			Msg = FString::Printf(TEXT("%s knocked out %s!"),
				AttackerId > 0 ? *GetPlayerDisplayName(AttackerId) : TEXT("The sea"),
				*GetPlayerDisplayName(VictimId));
			Accent = IceBrawlerUI::Palette::AlertCrimsonText;
		}
		else if (EventKind == 8 && Net != nullptr && AttackerId == Net->GetLocalPlayerId())
		{
			Msg = TEXT("Deflected off arena barrier!");
			Accent = IceBrawlerUI::Palette::IceMuted;
		}
		else
		{
			return;
		}

		PushCombatFeed(Msg, Accent, NowSec + 4.2);
	}

	void NotifyPlayerEliminated(int32 PlayerId)
	{
		const FString Name = GetPlayerDisplayName(PlayerId);
		BannerTitle = FString::Printf(TEXT("%s RINGED OUT!"), *Name.ToUpper());
		BannerSubtitle = TEXT("Plunged into the Arctic sea");
		bBannerCrimson = true;
		BannerExpireSec = FPlatformTime::Seconds() + 2.4;
	}

private:
	struct FCombatFeedEntry
	{
		FString Message;
		FLinearColor Accent = IceBrawlerUI::Palette::GlacierCyan;
		double ExpireTimeSec = 0.0;
	};

	void PushCombatFeed(const FString& Msg, const FLinearColor& Accent, double ExpireSec)
	{
		const double NowSec = FPlatformTime::Seconds();
		CombatFeed.RemoveAll([NowSec](const FCombatFeedEntry& E) { return E.ExpireTimeSec <= NowSec; });
		if (CombatFeed.Num() >= 3)
		{
			CombatFeed.RemoveAt(0);
		}
		CombatFeed.Add({ Msg, Accent, ExpireSec });
	}

	FString GetPlayerDisplayName(int32 PlayerId) const
	{
		if (Net != nullptr)
		{
			for (const FClientPlayerView& P : Net->GetCachedPlayers())
			{
				if (P.PlayerId == PlayerId)
				{
					return P.PlayerName;
				}
			}
		}
		return FString::Printf(TEXT("Fighter #%d"), PlayerId);
	}

	const FCombatFeedEntry* GetActiveFeedEntry(int32 SlotFromNewest) const
	{
		const double NowSec = FPlatformTime::Seconds();
		int32 Found = 0;
		for (int32 i = CombatFeed.Num() - 1; i >= 0; --i)
		{
			if (CombatFeed[i].ExpireTimeSec > NowSec)
			{
				if (Found == SlotFromNewest)
				{
					return &CombatFeed[i];
				}
				++Found;
			}
		}
		return nullptr;
	}

	bool IsInMainMenu() const
	{
		return Net == nullptr || !Net->IsConnected();
	}

	bool IsPhase(EGameMatchPhase Phase) const
	{
		return Net != nullptr && Net->IsConnected() && Net->GetCurrentPhase() == Phase;
	}

	const FClientPlayerView* FindLocalPlayerView() const
	{
		if (Net == nullptr) return nullptr;
		const int32 LocalId = Net->GetLocalPlayerId();
		for (const FClientPlayerView& P : Net->GetCachedPlayers())
		{
			if (P.PlayerId == LocalId)
			{
				return &P;
			}
		}
		return nullptr;
	}

	const FClientPlayerView* FindAnimalOwner(EAnimalChoice Choice) const
	{
		if (Net == nullptr || Choice == EAnimalChoice::None) return nullptr;
		for (const FClientPlayerView& P : Net->GetCachedPlayers())
		{
			if (P.Animal == Choice)
			{
				return &P;
			}
		}
		return nullptr;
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
								: IceBrawlerUI::MakeFont("Bold", 11.0f, 70);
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
									TEXT("ROUND %d / 3   •   ALIVE %d / %d"),
									Net->GetCurrentRound(),
									Net->GetActivePlayerCount(),
									FMath::Max(1, Net->GetCachedPlayers().Num())));
							}
							if (Net->GetCurrentPhase() == EGameMatchPhase::Lobby)
							{
								return FText::FromString(FString::Printf(
									TEXT("FIGHTER DRAFT   •   %d / 5 PLAYERS   •   LAUNCH IN %.0fs"),
									Net->GetCachedPlayers().Num(),
									FMath::Max(0.0f, Net->GetRemainingTimeSec())));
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
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.Visibility_Lambda([this]()
				{
					return IsPhase(EGameMatchPhase::Playing) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
				})
				.BorderImage(Theme.TopPillBrush.Get())
				.Padding(FMargin(22.0f, 7.0f))
				[
					SNew(STextBlock)
					.Font(IceBrawlerUI::MakeFont("Black", 15.0f, 50))
					.Text_Lambda([this]() -> FText
					{
						const float Rem = Net ? FMath::Max(0.0f, Net->GetRemainingTimeSec()) : 0.0f;
						return FText::FromString(FString::Printf(TEXT("%.0fs"), Rem));
					})
					.ColorAndOpacity_Lambda([this]() -> FSlateColor
					{
						const float Rem = Net ? Net->GetRemainingTimeSec() : 180.0f;
						if (Rem <= 10.0f) return IceBrawlerUI::Palette::AlertCrimsonText;
						if (Rem <= 30.0f) return IceBrawlerUI::Palette::GoldAccent;
						return IceBrawlerUI::Palette::FrostWhite;
					})
				]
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

	// =========================================================================
	// AREA 1: MAIN MENU COMMAND CARD
	// =========================================================================
	TSharedRef<SWidget> BuildMainMenuCard()
	{
		return SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFit)
			.StretchDirection(EStretchDirection::DownOnly)
			.Visibility_Lambda([this]()
			{
				return IsInMainMenu() ? EVisibility::Visible : EVisibility::Collapsed;
			})
			[
				SNew(SBox)
				.WidthOverride(472.0f)
				[
					SNew(SBorder)
					.BorderImage(Theme.GlassCardBrush.Get())
					.Padding(FMargin(34.0f, 30.0f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 10.0f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)
							[
								SNew(SBox).WidthOverride(28.0f).HeightOverride(3.0f)
								[
									SNew(SBorder).BorderImage(Theme.AccentPillGoldBrush.Get()).Padding(0.0f)
								]
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Font(IceBrawlerUI::MakeFont("Bold", 10.0f, 220))
								.Text(FText::FromString(TEXT("SEASON I   •   POLAR KNOCKOUT")))
								.ColorAndOpacity(IceBrawlerUI::Palette::GoldAccent)
							]
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Font(IceBrawlerUI::MakeFont("Black", 38.0f, 35))
							.Text(FText::FromString(TEXT("ICEBERG")))
							.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
							.ShadowOffset(FVector2D(0.0f, 3.0f))
							.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, -6.0f, 0.0f, 10.0f)
						[
							SNew(STextBlock)
							.Font(IceBrawlerUI::MakeFont("Black", 38.0f, 35))
							.Text(FText::FromString(TEXT("BRAWLER")))
							.ColorAndOpacity(IceBrawlerUI::Palette::GlacierCyan)
							.ShadowOffset(FVector2D(0.0f, 3.0f))
							.ShadowColorAndOpacity(FLinearColor(0.0f, 0.05f, 0.14f, 0.65f))
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Font(IceBrawlerUI::MakeFont("Regular", 11.0f))
							.AutoWrapText(true)
							.Text(FText::FromString(TEXT("Outlast up to 5 Arctic predators on a shrinking ice shelf. Snap safety ropes, deflect off glacier spires, and claim the frost crown.")))
							.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
						]
						+ SVerticalBox::Slot().AutoHeight()[ BuildHairlineDivider(18.0f) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 6.0f)
						[
							SNew(STextBlock)
							.Font(IceBrawlerUI::MakeFont("Bold", 9.5f, 150))
							.Text(FText::FromString(TEXT("FIGHTER CALLSIGN")))
							.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
						[
							SAssignNew(NameTextBox, SEditableTextBox)
							.Style(&Theme.InputStyle)
							.Text(FText::FromString(TEXT("Brawler")))
							.HintText(FText::FromString(TEXT("Enter your fighter callsign...")))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 6.0f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Font(IceBrawlerUI::MakeFont("Bold", 9.5f, 150))
								.Text(FText::FromString(TEXT("ARENA SERVER IP")))
								.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Font(IceBrawlerUI::MakeFont("Medium", 9.0f, 80))
								.Text(FText::FromString(TEXT("TCP 7777  /  UDP 7778")))
								.ColorAndOpacity(IceBrawlerUI::Palette::IceSubtle)
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 20.0f)
						[
							SAssignNew(IpTextBox, SEditableTextBox)
							.Style(&Theme.InputStyle)
							.Text(FText::FromString(TEXT("127.0.0.1")))
							.HintText(FText::FromString(TEXT("Host IP (e.g. 127.0.0.1 or LAN IP)")))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 10.0f)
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
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
								[
									SNew(STextBlock)
									.Font(IceBrawlerUI::MakeFont("Black", 13.0f, 110))
									.Text(FText::FromString(TEXT("JOIN LAN ARENA")))
									.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
								]
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 2.0f, 0.0f, 0.0f)
								[
									SNew(STextBlock)
									.Font(IceBrawlerUI::MakeFont("Regular", 9.5f))
									.Text(FText::FromString(TEXT("Connect to hosted multiplayer session at Server IP")))
									.ColorAndOpacity(FLinearColor(0.84f, 0.95f, 1.0f, 0.85f))
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight()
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
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
								[
									SNew(STextBlock)
									.Font(IceBrawlerUI::MakeFont("Bold", 12.5f, 95))
									.Text(FText::FromString(TEXT("SOLO TEST   •   AUTO-HOST SERVER")))
									.ColorAndOpacity(IceBrawlerUI::Palette::GoldAccent)
								]
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 2.0f, 0.0f, 0.0f)
								[
									SNew(STextBlock)
									.Font(IceBrawlerUI::MakeFont("Regular", 9.5f))
									.Text(FText::FromString(TEXT("Launch local dedicated server and enter arena solo")))
									.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 0.0f)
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
						+ SVerticalBox::Slot().AutoHeight()[ BuildHairlineDivider(16.0f) ]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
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
							+ SHorizontalBox::Slot().FillWidth(1.0f)[ SNew(SSpacer) ]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Font(IceBrawlerUI::MakeFont("Medium", 9.5f, 100))
								.Text(FText::FromString(TEXT("3 – 5 PLAYERS   •   3 ROUNDS")))
								.ColorAndOpacity(IceBrawlerUI::Palette::IceSubtle)
							]
						]
					]
				]
			];
	}

	// =========================================================================
	// AREA 2A: MATCHMAKING QUEUE SCREEN
	// =========================================================================
	TSharedRef<SWidget> BuildQueueMetricBox(const FString& Label, TFunction<FText()> ValueFn, TFunction<FSlateColor()> ColorFn)
	{
		return SNew(SBorder)
			.BorderImage(Theme.SubCardBrush.Get())
			.Padding(FMargin(16.0f, 12.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
				[
					SNew(STextBlock)
					.Font(IceBrawlerUI::MakeFont("Bold", 9.0f, 140))
					.Text(FText::FromString(Label))
					.ColorAndOpacity(IceBrawlerUI::Palette::IceSubtle)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Font(IceBrawlerUI::MakeFont("Black", 20.0f, 30))
					.Text_Lambda([ValueFn]() { return ValueFn(); })
					.ColorAndOpacity_Lambda([ColorFn]() { return ColorFn(); })
				]
			];
	}

	TSharedRef<SWidget> BuildRosterRow(int32 SlotIdx, bool bShowAnimalAndReady)
	{
		return SNew(SBorder)
			.Visibility_Lambda([this, SlotIdx]()
			{
				return (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num()) ? EVisibility::Visible : EVisibility::Collapsed;
			})
			.BorderImage(Theme.WhiteRounded10Brush.Get())
			.BorderBackgroundColor_Lambda([this, SlotIdx]() -> FLinearColor
			{
				if (Net == nullptr || SlotIdx >= Net->GetCachedPlayers().Num()) return IceBrawlerUI::Palette::FrostedCardRow;
				const FClientPlayerView& P = Net->GetCachedPlayers()[SlotIdx];
				return (P.PlayerId == Net->GetLocalPlayerId())
					? FLinearColor(0.045f, 0.125f, 0.235f, 0.88f)
					: FLinearColor(0.024f, 0.056f, 0.118f, 0.72f);
			})
			.Padding(FMargin(12.0f, 9.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(SBox).WidthOverride(8.0f).HeightOverride(8.0f)
					[
						SNew(SBorder)
						.BorderImage(Theme.WhiteRounded6Brush.Get())
						.BorderBackgroundColor_Lambda([this, SlotIdx]() -> FLinearColor
						{
							if (Net == nullptr || SlotIdx >= Net->GetCachedPlayers().Num()) return IceBrawlerUI::Palette::IceSubtle;
							const FClientPlayerView& P = Net->GetCachedPlayers()[SlotIdx];
							if (const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(P.Animal))
							{
								return Info->Accent;
							}
							return IceBrawlerUI::Palette::OfflineAmber;
						})
						.Padding(0.0f)
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Font(IceBrawlerUI::MakeFont("Bold", 11.0f, 20))
						.Text_Lambda([this, SlotIdx]() -> FText
						{
							if (Net == nullptr || SlotIdx >= Net->GetCachedPlayers().Num()) return FText::GetEmpty();
							const FClientPlayerView& P = Net->GetCachedPlayers()[SlotIdx];
							const bool bIsYou = (P.PlayerId == Net->GetLocalPlayerId());
							return FText::FromString(bIsYou ? FString::Printf(TEXT("%s  (YOU)"), *P.PlayerName) : P.PlayerName);
						})
						.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Visibility(bShowAnimalAndReady ? EVisibility::Visible : EVisibility::Collapsed)
						.Font(IceBrawlerUI::MakeFont("Medium", 9.0f, 60))
						.Text_Lambda([this, SlotIdx]() -> FText
						{
							if (Net == nullptr || SlotIdx >= Net->GetCachedPlayers().Num()) return FText::GetEmpty();
							const FClientPlayerView& P = Net->GetCachedPlayers()[SlotIdx];
							if (const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(P.Animal))
							{
								return FText::FromString(Info->Name);
							}
							return FText::FromString(TEXT("Selecting fighter..."));
						})
						.ColorAndOpacity_Lambda([this, SlotIdx]()
						{
							if (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num())
							{
								if (const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(Net->GetCachedPlayers()[SlotIdx].Animal))
								{
									return Info->Accent;
								}
							}
							return IceBrawlerUI::Palette::OfflineAmber;
						})
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBorder)
					.BorderImage(Theme.WhiteRounded6Brush.Get())
					.BorderBackgroundColor_Lambda([this, SlotIdx, bShowAnimalAndReady]() -> FLinearColor
					{
						if (!bShowAnimalAndReady)
						{
							return FLinearColor(0.08f, 0.25f, 0.22f, 0.85f);
						}
						if (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num() && Net->GetCachedPlayers()[SlotIdx].bIsReady)
						{
							return FLinearColor(0.08f, 0.28f, 0.22f, 0.90f);
						}
						return FLinearColor(0.24f, 0.18f, 0.08f, 0.85f);
					})
					.Padding(FMargin(8.0f, 3.0f))
					[
						SNew(STextBlock)
						.Font(IceBrawlerUI::MakeFont("Bold", 8.5f, 100))
						.Text_Lambda([this, SlotIdx, bShowAnimalAndReady]() -> FText
						{
							if (!bShowAnimalAndReady)
							{
								return FText::FromString(TEXT("IN QUEUE"));
							}
							if (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num() && Net->GetCachedPlayers()[SlotIdx].bIsReady)
							{
								return FText::FromString(TEXT("READY"));
							}
							return FText::FromString(TEXT("PICKING"));
						})
						.ColorAndOpacity_Lambda([this, SlotIdx, bShowAnimalAndReady]()
						{
							if (!bShowAnimalAndReady || (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num() && Net->GetCachedPlayers()[SlotIdx].bIsReady))
							{
								return IceBrawlerUI::Palette::OnlineEmerald;
							}
							return IceBrawlerUI::Palette::GoldAccent;
						})
					]
				]
			];
	}

	TSharedRef<SWidget> BuildMatchmakingPanel()
	{
		TSharedRef<SVerticalBox> RosterRows = SNew(SVerticalBox);
		for (int32 i = 0; i < 5; ++i)
		{
			RosterRows->AddSlot()
				.AutoHeight()
				.Padding(0.0f, i == 0 ? 0.0f : 6.0f, 0.0f, 0.0f)
				[
					BuildRosterRow(i, false)
				];
		}

		return SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFit)
			.StretchDirection(EStretchDirection::DownOnly)
			.Visibility_Lambda([this]()
			{
				return IsPhase(EGameMatchPhase::Matchmaking) ? EVisibility::Visible : EVisibility::Collapsed;
			})
			[
				SNew(SBox)
				.WidthOverride(680.0f)
				[
					SNew(SBorder)
					.BorderImage(Theme.GlassCardBrush.Get())
					.Padding(FMargin(32.0f, 28.0f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)
							[
								SNew(SBox).WidthOverride(24.0f).HeightOverride(3.0f)
								[
									SNew(SBorder).BorderImage(Theme.AccentPillGoldBrush.Get()).Padding(0.0f)
								]
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Font(IceBrawlerUI::MakeFont("Bold", 9.5f, 200))
								.Text(FText::FromString(TEXT("LAN QUEUE   •   STAGING LOBBY")))
								.ColorAndOpacity(IceBrawlerUI::Palette::GoldAccent)
							]
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Font(IceBrawlerUI::MakeFont("Black", 24.0f, 35))
							.Text(FText::FromString(TEXT("ARENA MATCHMAKING")))
							.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 18.0f)
						[
							SNew(STextBlock)
							.Font(IceBrawlerUI::MakeFont("Regular", 10.5f))
							.AutoWrapText(true)
							.Text(FText::FromString(TEXT("Waiting for fighters to join the LAN match, or jump straight into Fighter Draft whenever you are ready.")))
							.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
						]

						// Live Queue Telemetry Strip
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 16.0f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 10.0f, 0.0f)
							[
								BuildQueueMetricBox(
									TEXT("CONNECTED"),
									[this]()
									{
										const int32 Num = Net ? Net->GetCachedPlayers().Num() : 0;
										return FText::FromString(FString::Printf(TEXT("%d / 5"), Num));
									},
									[this]()
									{
										const int32 Num = Net ? Net->GetCachedPlayers().Num() : 0;
										return Num >= 3 ? IceBrawlerUI::Palette::OnlineEmerald : IceBrawlerUI::Palette::GlacierCyan;
									})
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 10.0f, 0.0f)
							[
								BuildQueueMetricBox(
									TEXT("QUEUE TIMER"),
									[this]()
									{
										const float Rem = Net ? FMath::Max(0.0f, Net->GetRemainingTimeSec()) : 0.0f;
										return FText::FromString(FString::Printf(TEXT("%.0fs"), Rem));
									},
									[]() { return IceBrawlerUI::Palette::GoldAccent; })
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f)
							[
								BuildQueueMetricBox(
									TEXT("SERVER PING"),
									[this]()
									{
										const float Ms = Net ? Net->GetNetStats().AverageLatencyMs : 0.0f;
										return FText::FromString(FString::Printf(TEXT("%.0f ms"), Ms));
									},
									[]() { return IceBrawlerUI::Palette::FrostWhite; })
							]
						]

						// Connected Players List
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 18.0f)
						[
							SNew(SBorder)
							.BorderImage(Theme.SubCardBrush.Get())
							.Padding(FMargin(16.0f, 14.0f))
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 10.0f)
								[
									SNew(STextBlock)
									.Font(IceBrawlerUI::MakeFont("Bold", 9.5f, 150))
									.Text(FText::FromString(TEXT("STAGED PREDATORS")))
									.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
								]
								+ SVerticalBox::Slot().AutoHeight()
								[
									RosterRows
								]
							]
						]

						// Queue Action Controls
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 12.0f, 0.0f)
							[
								SNew(SButton)
								.ButtonStyle(&Theme.PrimaryButtonStyle)
								.OnClicked_Lambda([this]()
								{
									if (Net != nullptr) Net->SendForceStartMatch();
									return FReply::Handled();
								})
								[
									SNew(SVerticalBox)
									+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
									[
										SNew(STextBlock)
										.Font(IceBrawlerUI::MakeFont("Black", 12.0f, 95))
										.Text(FText::FromString(TEXT("ENTER FIGHTER DRAFT")))
										.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
									]
									+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 2.0f, 0.0f, 0.0f)
									[
										SNew(STextBlock)
										.Font(IceBrawlerUI::MakeFont("Regular", 9.0f))
										.Text(FText::FromString(TEXT("Advance immediately to character selection")))
										.ColorAndOpacity(FLinearColor(0.84f, 0.95f, 1.0f, 0.85f))
									]
								]
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(SButton)
								.ButtonStyle(&Theme.DangerGhostButtonStyle)
								.OnClicked_Lambda([this]()
								{
									if (Net != nullptr) Net->DisconnectFromServer();
									return FReply::Handled();
								})
								[
									SNew(STextBlock)
									.Font(IceBrawlerUI::MakeFont("Bold", 10.0f, 90))
									.Text(FText::FromString(TEXT("LEAVE QUEUE")))
									.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
								]
							]
						]
					]
				]
			];
	}

	// =========================================================================
	// AREA 2B: LUXURY CHARACTER SELECT LOBBY
	// =========================================================================
	TSharedRef<SWidget> BuildStatBarRow(const FString& Label, float Ratio, const FString& MultText, const FLinearColor& FillColor)
	{
		const float BarWidth = 76.0f;
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 6.0f, 0.0f)
			[
				SNew(SBox).WidthOverride(28.0f)
				[
					SNew(STextBlock)
					.Font(IceBrawlerUI::MakeFont("Bold", 8.0f, 80))
					.Text(FText::FromString(Label))
					.ColorAndOpacity(IceBrawlerUI::Palette::IceSubtle)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(BarWidth).HeightOverride(6.0f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					[
						SNew(SBorder)
						.BorderImage(Theme.StatTrackBrush.Get())
						.Padding(0.0f)
					]
					+ SOverlay::Slot().HAlign(HAlign_Left)
					[
						SNew(SBox).WidthOverride(FMath::Clamp(Ratio, 0.1f, 1.0f) * BarWidth)
						[
							SNew(SBorder)
							.BorderImage(Theme.WhiteRounded6Brush.Get())
							.BorderBackgroundColor(FillColor)
							.Padding(0.0f)
						]
					]
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock)
				.Font(IceBrawlerUI::MakeFont("Medium", 8.0f))
				.Text(FText::FromString(MultText))
				.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
			];
	}

	TSharedRef<SWidget> BuildAnimalDraftCard(const IceBrawlerUI::FAnimalRosterInfo& Info)
	{
		const FSlateBrush* PortraitBrush = Theme.GetPortraitBrush(Info.Choice);
		TSharedRef<SWidget> PortraitWidget = PortraitBrush != nullptr
			? StaticCastSharedRef<SWidget>(
				SNew(SScaleBox)
				.Stretch(EStretch::ScaleToFill)
				[
					SNew(SImage).Image(PortraitBrush)
				])
			: StaticCastSharedRef<SWidget>(
				SNew(SBorder)
				.BorderImage(Theme.WhiteRounded10Brush.Get())
				.BorderBackgroundColor(IceBrawlerUI::Palette::FrostedSubCard));

		return SNew(SBorder)
			.BorderImage_Lambda([this, Choice = Info.Choice]() -> const FSlateBrush*
			{
				const FClientPlayerView* Owner = FindAnimalOwner(Choice);
				if (Owner != nullptr && Net != nullptr)
				{
					if (Owner->PlayerId == Net->GetLocalPlayerId())
					{
						return Theme.CardFrameSelectedBrush.Get();
					}
					return Theme.CardFrameTakenBrush.Get();
				}
				return Theme.CardFrameNormalBrush.Get();
			})
			.Padding(0.0f)
			[
				SNew(SButton)
				.ButtonStyle(&Theme.CardButtonStyle)
				.OnClicked_Lambda([this, Choice = Info.Choice]()
				{
					if (Net != nullptr)
					{
						Net->SendSelectCharacter(Choice);
					}
					return FReply::Handled();
				})
				[
					SNew(SBox)
					.Padding(FMargin(10.0f, 10.0f))
					[
						SNew(SVerticalBox)

						// Top signature color strip
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
						[
							SNew(SBox).HeightOverride(3.0f)
							[
								SNew(SBorder)
								.BorderImage(Theme.WhiteRounded6Brush.Get())
								.BorderBackgroundColor_Lambda([this, Choice = Info.Choice, Accent = Info.Accent]() -> FLinearColor
								{
									const FClientPlayerView* Owner = FindAnimalOwner(Choice);
									if (Owner != nullptr && Net != nullptr && Owner->PlayerId != Net->GetLocalPlayerId())
									{
										return FLinearColor(0.35f, 0.45f, 0.58f, 0.50f);
									}
									return Accent;
								})
								.Padding(0.0f)
							]
						]

						// 3D Studio Bust Portrait + Ownership Status Badge
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 10.0f)
						[
							SNew(SBox).WidthOverride(132.0f).HeightOverride(158.0f)
							[
								SNew(SOverlay)
								+ SOverlay::Slot()
								[
									SNew(SBorder)
									.BorderImage(Theme.SubCardBrush.Get())
									.Padding(2.0f)
									[
										PortraitWidget
									]
								]
								+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(6.0f)
								[
									SNew(SBorder)
									.Visibility_Lambda([this, Choice = Info.Choice]()
									{
										return (FindAnimalOwner(Choice) != nullptr) ? EVisibility::Visible : EVisibility::Collapsed;
									})
									.BorderImage(Theme.WhiteRounded6Brush.Get())
									.BorderBackgroundColor_Lambda([this, Choice = Info.Choice]() -> FLinearColor
									{
										const FClientPlayerView* Owner = FindAnimalOwner(Choice);
										if (Owner != nullptr && Net != nullptr && Owner->PlayerId == Net->GetLocalPlayerId())
										{
											return IceBrawlerUI::Palette::GoldAccent;
										}
										return FLinearColor(0.14f, 0.19f, 0.28f, 0.92f);
									})
									.Padding(FMargin(6.0f, 2.0f))
									[
										SNew(STextBlock)
										.Font(IceBrawlerUI::MakeFont("Black", 7.5f, 80))
										.Text_Lambda([this, Choice = Info.Choice]() -> FText
										{
											const FClientPlayerView* Owner = FindAnimalOwner(Choice);
											if (Owner == nullptr) return FText::GetEmpty();
											if (Net != nullptr && Owner->PlayerId == Net->GetLocalPlayerId())
											{
												return FText::FromString(TEXT("YOUR PICK"));
											}
											return FText::FromString(FString::Printf(TEXT("LOCKED • %s"), *Owner->PlayerName.Left(7)));
										})
										.ColorAndOpacity_Lambda([this, Choice = Info.Choice]() -> FLinearColor
										{
											const FClientPlayerView* Owner = FindAnimalOwner(Choice);
											if (Owner != nullptr && Net != nullptr && Owner->PlayerId == Net->GetLocalPlayerId())
											{
												return FLinearColor(0.03f, 0.05f, 0.09f, 1.0f);
											}
											return IceBrawlerUI::Palette::IceMuted;
										})
									]
								]
							]
						]

						// Fighter Title & Archetype Role
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Font(IceBrawlerUI::MakeFont("Black", 11.0f, 30))
							.Text(FText::FromString(Info.Name))
							.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 1.0f, 0.0f, 8.0f)
						[
							SNew(STextBlock)
							.Font(IceBrawlerUI::MakeFont("Bold", 8.0f, 90))
							.Text(FText::FromString(Info.Role))
							.ColorAndOpacity(Info.Accent)
						]

						// Real ServerConfig Physics Stat Bars
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
						[
							BuildStatBarRow(TEXT("PWR"), Info.PowerRatio, FString::Printf(TEXT("%.2fx"), Info.PowerMul), Info.Accent)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
						[
							BuildStatBarRow(TEXT("WT"), Info.WeightRatio, FString::Printf(TEXT("%.2fx"), Info.WeightMul), Info.Accent)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							BuildStatBarRow(TEXT("SPD"), Info.SpeedRatio, FString::Printf(TEXT("%.2fx"), Info.SpeedMul), Info.Accent)
						]
					]
				]
			];
	}

	TSharedRef<SWidget> BuildLobbyPanel()
	{
		TSharedRef<SHorizontalBox> DraftStrip = SNew(SHorizontalBox);
		const TArray<IceBrawlerUI::FAnimalRosterInfo>& Roster = IceBrawlerUI::GetAnimalRoster();
		for (int32 i = 0; i < Roster.Num(); ++i)
		{
			DraftStrip->AddSlot()
				.AutoWidth()
				.Padding(i == 0 ? 0.0f : 10.0f, 0.0f, 0.0f, 0.0f)
				[
					BuildAnimalDraftCard(Roster[i])
				];
		}

		TSharedRef<SVerticalBox> LobbyRosterList = SNew(SVerticalBox);
		for (int32 i = 0; i < 5; ++i)
		{
			LobbyRosterList->AddSlot()
				.AutoHeight()
				.Padding(0.0f, i == 0 ? 0.0f : 6.0f, 0.0f, 0.0f)
				[
					BuildRosterRow(i, true)
				];
		}

		return SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFit)
			.StretchDirection(EStretchDirection::DownOnly)
			.Visibility_Lambda([this]()
			{
				return IsPhase(EGameMatchPhase::Lobby) ? EVisibility::Visible : EVisibility::Collapsed;
			})
			[
				SNew(SBox)
				.WidthOverride(1120.0f)
				[
					SNew(SBorder)
					.BorderImage(Theme.GlassCardBrush.Get())
					.Padding(FMargin(28.0f, 24.0f))
					[
						SNew(SVerticalBox)

						// Draft Header Row
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 16.0f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)
									[
										SNew(SBox).WidthOverride(22.0f).HeightOverride(3.0f)
										[
											SNew(SBorder).BorderImage(Theme.AccentPillGoldBrush.Get()).Padding(0.0f)
										]
									]
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
									[
										SNew(STextBlock)
										.Font(IceBrawlerUI::MakeFont("Bold", 9.5f, 190))
										.Text(FText::FromString(TEXT("PRE-MATCH DRAFT   •   CHOOSE YOUR PREDATOR")))
										.ColorAndOpacity(IceBrawlerUI::Palette::GoldAccent)
									]
								]
								+ SVerticalBox::Slot().AutoHeight()
								[
									SNew(STextBlock)
									.Font(IceBrawlerUI::MakeFont("Black", 22.0f, 30))
									.Text(FText::FromString(TEXT("SELECT YOUR FIGHTER")))
									.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
								]
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(SBorder)
								.BorderImage(Theme.SubCardBrush.Get())
								.Padding(FMargin(16.0f, 10.0f))
								[
									SNew(SVerticalBox)
									+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
									[
										SNew(STextBlock)
										.Font(IceBrawlerUI::MakeFont("Bold", 8.5f, 130))
										.Text(FText::FromString(TEXT("AUTO-START COUNTDOWN")))
										.ColorAndOpacity(IceBrawlerUI::Palette::IceSubtle)
									]
									+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
									[
										SNew(STextBlock)
										.Font(IceBrawlerUI::MakeFont("Black", 18.0f, 30))
										.Text_Lambda([this]() -> FText
										{
											const float Rem = Net ? FMath::Max(0.0f, Net->GetRemainingTimeSec()) : 0.0f;
											return FText::FromString(FString::Printf(TEXT("%.0fs"), Rem));
										})
										.ColorAndOpacity_Lambda([this]()
										{
											const float Rem = Net ? Net->GetRemainingTimeSec() : 30.0f;
											return Rem <= 8.0f ? IceBrawlerUI::Palette::GoldAccent : IceBrawlerUI::Palette::GlacierCyan;
										})
									]
								]
							]
						]

						// Main 2-Column Body: 5 Portrait Draft Cards + Sidebar (Spotlight / Roster / Launch)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 0.0f, 18.0f, 0.0f)
							[
								DraftStrip
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Fill)
							[
								SNew(SVerticalBox)

								// Active Selection Spotlight Card
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 10.0f)
								[
									SNew(SBorder)
									.BorderImage(Theme.SubCardBrush.Get())
									.Padding(FMargin(14.0f, 12.0f))
									[
										SNew(SVerticalBox)
										+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
										[
											SNew(STextBlock)
											.Font(IceBrawlerUI::MakeFont("Bold", 8.5f, 140))
											.Text(FText::FromString(TEXT("ACTIVE SELECTION")))
											.ColorAndOpacity(IceBrawlerUI::Palette::IceSubtle)
										]
										+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
										[
											SNew(STextBlock)
											.Font(IceBrawlerUI::MakeFont("Black", 14.0f, 30))
											.Text_Lambda([this]() -> FText
											{
												if (const FClientPlayerView* Me = FindLocalPlayerView())
												{
													if (const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(Me->Animal))
													{
														return FText::FromString(Info->Name);
													}
												}
												return FText::FromString(TEXT("NONE SELECTED"));
											})
											.ColorAndOpacity_Lambda([this]()
											{
												if (const FClientPlayerView* Me = FindLocalPlayerView())
												{
													if (const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(Me->Animal))
													{
														return Info->Accent;
													}
												}
												return IceBrawlerUI::Palette::OfflineAmber;
											})
										]
										+ SVerticalBox::Slot().AutoHeight()
										[
											SNew(STextBlock)
											.Font(IceBrawlerUI::MakeFont("Regular", 9.5f))
											.AutoWrapText(true)
											.Text_Lambda([this]() -> FText
											{
												if (const FClientPlayerView* Me = FindLocalPlayerView())
												{
													if (const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(Me->Animal))
													{
														return FText::FromString(Info->TacticalNote);
													}
												}
												return FText::FromString(TEXT("Click any unlocked predator card on the left to lock in your fighter."));
											})
											.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
										]
									]
								]

								// Connected Arena Roster
								+ SVerticalBox::Slot().FillHeight(1.0f).Padding(0.0f, 0.0f, 0.0f, 10.0f)
								[
									SNew(SBorder)
									.BorderImage(Theme.SubCardBrush.Get())
									.Padding(FMargin(14.0f, 12.0f))
									[
										SNew(SVerticalBox)
										+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
										[
											SNew(STextBlock)
											.Font(IceBrawlerUI::MakeFont("Bold", 8.5f, 140))
											.Text_Lambda([this]() -> FText
											{
												const int32 N = Net ? Net->GetCachedPlayers().Num() : 0;
												return FText::FromString(FString::Printf(TEXT("ARENA ROSTER   •   %d / 5"), N));
											})
											.ColorAndOpacity(IceBrawlerUI::Palette::IceSubtle)
										]
										+ SVerticalBox::Slot().AutoHeight()
										[
											LobbyRosterList
										]
									]
								]

								// Launch Round CTA + Return to Menu
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
								[
									SNew(SButton)
									.ButtonStyle(&Theme.PrimaryButtonStyle)
									.OnClicked_Lambda([this]()
									{
										if (Net != nullptr) Net->SendForceStartMatch();
										return FReply::Handled();
									})
									[
										SNew(SVerticalBox)
										+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
										[
											SNew(STextBlock)
											.Font(IceBrawlerUI::MakeFont("Black", 12.0f, 95))
											.Text(FText::FromString(TEXT("START ROUND NOW")))
											.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
										]
										+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 2.0f, 0.0f, 0.0f)
										[
											SNew(STextBlock)
											.Font(IceBrawlerUI::MakeFont("Regular", 8.5f))
											.Text(FText::FromString(TEXT("Auto-assigns remaining slots & starts Round 1")))
											.ColorAndOpacity(FLinearColor(0.84f, 0.95f, 1.0f, 0.85f))
										]
									]
								]
								+ SVerticalBox::Slot().AutoHeight()
								[
									SNew(SButton)
									.ButtonStyle(&Theme.DangerGhostButtonStyle)
									.HAlign(HAlign_Center)
									.OnClicked_Lambda([this]()
									{
										if (Net != nullptr) Net->DisconnectFromServer();
										return FReply::Handled();
									})
									[
										SNew(STextBlock)
										.Font(IceBrawlerUI::MakeFont("Bold", 9.5f, 90))
										.Text(FText::FromString(TEXT("RETURN TO MAIN MENU")))
										.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
									]
								]
							]
						]
					]
				]
			];
	}

	// =========================================================================
	// AREA 4 PLACEHOLDER (Styled Frosted Container Ready for Round/Final Podium Next)
	// =========================================================================
	TSharedRef<SWidget> BuildResultsFallbackPanel()
	{
		return SNew(SBorder)
			.Visibility_Lambda([this]()
			{
				const bool bShow = IsPhase(EGameMatchPhase::RoundResults)
					|| IsPhase(EGameMatchPhase::FinalResults)
					|| IsPhase(EGameMatchPhase::MatchFailed);
				return bShow ? EVisibility::Visible : EVisibility::Collapsed;
			})
			.BorderImage(Theme.GlassCardBrush.Get())
			.Padding(FMargin(32.0f, 26.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
				[
					SNew(STextBlock)
					.Font(IceBrawlerUI::MakeFont("Black", 18.0f, 50))
					.Text_Lambda([this]() -> FText
					{
						if (Net == nullptr || !Net->IsConnected()) return FText::GetEmpty();
						switch (Net->GetCurrentPhase())
						{
						case EGameMatchPhase::RoundResults: return FText::FromString(TEXT("ROUND RESULTS"));
						case EGameMatchPhase::FinalResults: return FText::FromString(TEXT("FINAL MATCH RESULTS"));
						case EGameMatchPhase::MatchFailed:  return FText::FromString(TEXT("Unable to find a match. Not enough players connected."));
						default:                            return FText::GetEmpty();
						}
					})
					.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f)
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
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f)
				[
					SNew(SButton)
					.ButtonStyle(&Theme.PrimaryButtonStyle)
					.OnClicked_Lambda([this]()
					{
						if (Net != nullptr) Net->SendForceStartMatch();
						return FReply::Handled();
					})
					[
						SNew(STextBlock)
						.Font(IceBrawlerUI::MakeFont("Bold", 11.5f, 60))
						.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
						.Text(FText::FromString(TEXT("PLAY AGAIN / ENTER LOBBY")))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f)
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

	// =========================================================================
	// AREA 3: LUXURY IN-GAME COMBAT HUD (HitTestInvisible — Never Blocks Combat Input)
	// =========================================================================
	TSharedRef<SWidget> BuildPlayingOverlays()
	{
		// Top-left live combat event feed (3 slots, auto-expiring)
		TSharedRef<SVerticalBox> FeedBox = SNew(SVerticalBox);
		for (int32 SlotIdx = 0; SlotIdx < 3; ++SlotIdx)
		{
			FeedBox->AddSlot()
				.AutoHeight()
				.Padding(0.0f, SlotIdx == 0 ? 0.0f : 5.0f, 0.0f, 0.0f)
				[
					SNew(SBorder)
					.Visibility_Lambda([this, SlotIdx]()
					{
						return (GetActiveFeedEntry(SlotIdx) != nullptr) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
					})
					.BorderImage(Theme.TopPillBrush.Get())
					.Padding(FMargin(12.0f, 6.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)
						[
							SNew(SBox).WidthOverride(3.0f).HeightOverride(12.0f)
							[
								SNew(SBorder)
								.BorderImage(Theme.WhiteRounded6Brush.Get())
								.BorderBackgroundColor_Lambda([this, SlotIdx]() -> FLinearColor
								{
									if (const FCombatFeedEntry* E = GetActiveFeedEntry(SlotIdx))
									{
										return E->Accent;
									}
									return IceBrawlerUI::Palette::GlacierCyan;
								})
								.Padding(0.0f)
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Font(IceBrawlerUI::MakeFont("Bold", 9.5f, 30))
							.Text_Lambda([this, SlotIdx]() -> FText
							{
								if (const FCombatFeedEntry* E = GetActiveFeedEntry(SlotIdx))
								{
									return FText::FromString(E->Message);
								}
								return FText::GetEmpty();
							})
							.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
						]
					]
				];
		}

		// Top-right compact player standings strip (shows all fighters, mini HP bar, & OUT status)
		TSharedRef<SVerticalBox> StandingsStrip = SNew(SVerticalBox);
		for (int32 i = 0; i < 5; ++i)
		{
			StandingsStrip->AddSlot()
				.AutoHeight()
				.Padding(0.0f, i == 0 ? 0.0f : 5.0f, 0.0f, 0.0f)
				[
					SNew(SBorder)
					.Visibility_Lambda([this, i]()
					{
						return (Net != nullptr && i < Net->GetCachedPlayers().Num()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
					})
					.BorderImage(Theme.WhiteRounded10Brush.Get())
					.BorderBackgroundColor_Lambda([this, i]() -> FLinearColor
					{
						if (Net == nullptr || i >= Net->GetCachedPlayers().Num()) return IceBrawlerUI::Palette::FrostedPill;
						const FClientPlayerView& P = Net->GetCachedPlayers()[i];
						if (P.bIsEliminated) return FLinearColor(0.015f, 0.030f, 0.060f, 0.56f);
						return (P.PlayerId == Net->GetLocalPlayerId())
							? FLinearColor(0.032f, 0.088f, 0.175f, 0.88f)
							: IceBrawlerUI::Palette::FrostedPill;
					})
					.Padding(FMargin(11.0f, 6.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 7.0f, 0.0f)
						[
							SNew(SBox).WidthOverride(7.0f).HeightOverride(7.0f)
							[
								SNew(SBorder)
								.BorderImage(Theme.WhiteRounded6Brush.Get())
								.BorderBackgroundColor_Lambda([this, i]() -> FLinearColor
								{
									if (Net != nullptr && i < Net->GetCachedPlayers().Num())
									{
										const FClientPlayerView& P = Net->GetCachedPlayers()[i];
										if (P.bIsEliminated) return FLinearColor(0.35f, 0.40f, 0.48f, 0.65f);
										if (const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(P.Animal))
										{
											return Info->Accent;
										}
									}
									return IceBrawlerUI::Palette::GlacierCyan;
								})
								.Padding(0.0f)
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)
						[
							SNew(SBox).WidthOverride(92.0f)
							[
								SNew(STextBlock)
								.Font(IceBrawlerUI::MakeFont("Bold", 9.5f, 20))
								.Text_Lambda([this, i]() -> FText
								{
									if (Net == nullptr || i >= Net->GetCachedPlayers().Num()) return FText::GetEmpty();
									const FClientPlayerView& P = Net->GetCachedPlayers()[i];
									return FText::FromString(P.PlayerName.Left(12));
								})
								.ColorAndOpacity_Lambda([this, i]() -> FSlateColor
								{
									if (Net != nullptr && i < Net->GetCachedPlayers().Num())
									{
										const FClientPlayerView& P = Net->GetCachedPlayers()[i];
										if (P.bIsEliminated) return IceBrawlerUI::Palette::IceSubtle;
										if (P.PlayerId == Net->GetLocalPlayerId()) return IceBrawlerUI::Palette::GlacierCyan;
									}
									return IceBrawlerUI::Palette::FrostWhite;
								})
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(SBox).WidthOverride(64.0f).HeightOverride(6.0f)
							.Visibility_Lambda([this, i]()
							{
								return (Net != nullptr && i < Net->GetCachedPlayers().Num() && !Net->GetCachedPlayers()[i].bIsEliminated)
									? EVisibility::HitTestInvisible : EVisibility::Collapsed;
							})
							[
								SNew(SOverlay)
								+ SOverlay::Slot()
								[
									SNew(SBorder).BorderImage(Theme.StatTrackBrush.Get()).Padding(0.0f)
								]
								+ SOverlay::Slot().HAlign(HAlign_Left)
								[
									SNew(SBox)
									.WidthOverride_Lambda([this, i]() -> FOptionalSize
									{
										if (Net != nullptr && i < Net->GetCachedPlayers().Num())
										{
											return FOptionalSize(64.0f * FMath::Clamp(static_cast<float>(Net->GetCachedPlayers()[i].Health) / 100.0f, 0.0f, 1.0f));
										}
										return FOptionalSize(64.0f);
									})
									[
										SNew(SBorder)
										.BorderImage(Theme.WhiteRounded6Brush.Get())
										.BorderBackgroundColor_Lambda([this, i]() -> FLinearColor
										{
											const int32 Hp = (Net != nullptr && i < Net->GetCachedPlayers().Num()) ? Net->GetCachedPlayers()[i].Health : 100;
											return IceBrawlerUI::GetHealthColor(Hp);
										})
										.Padding(0.0f)
									]
								]
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Visibility_Lambda([this, i]()
							{
								return (Net != nullptr && i < Net->GetCachedPlayers().Num() && Net->GetCachedPlayers()[i].bIsEliminated)
									? EVisibility::HitTestInvisible : EVisibility::Collapsed;
							})
							.Font(IceBrawlerUI::MakeFont("Black", 8.0f, 90))
							.Text(FText::FromString(TEXT("OUT")))
							.ColorAndOpacity(IceBrawlerUI::Palette::AlertCrimsonText)
						]
					]
				];
		}

		return SNew(SOverlay)
			.Visibility_Lambda([this]()
			{
				return IsPhase(EGameMatchPhase::Playing) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(0.0f, 12.0f, 0.0f, 0.0f)
			[
				FeedBox
			]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.0f, 20.0f, 0.0f, 0.0f)
			[
				SNew(SBorder)
				.Visibility_Lambda([this]()
				{
					return (FPlatformTime::Seconds() < BannerExpireSec && !BannerTitle.IsEmpty())
						? EVisibility::HitTestInvisible : EVisibility::Collapsed;
				})
				.BorderImage_Lambda([this]() -> const FSlateBrush*
				{
					return bBannerCrimson ? Theme.BannerCrimsonBrush.Get() : Theme.BannerGoldBrush.Get();
				})
				.Padding(FMargin(28.0f, 12.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock)
						.Font(IceBrawlerUI::MakeFont("Black", 19.0f, 70))
						.Text_Lambda([this]() { return FText::FromString(BannerTitle); })
						.ColorAndOpacity_Lambda([this]() -> FSlateColor
						{
							return bBannerCrimson ? IceBrawlerUI::Palette::AlertCrimsonText : IceBrawlerUI::Palette::GoldAccent;
						})
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 2.0f, 0.0f, 0.0f)
					[
						SNew(STextBlock)
						.Font(IceBrawlerUI::MakeFont("Medium", 10.0f, 40))
						.Text_Lambda([this]() { return FText::FromString(BannerSubtitle); })
						.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
					]
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.0f, 12.0f, 0.0f, 0.0f)
			[
				StandingsStrip
			];
	}

	TSharedRef<SWidget> BuildKeycapChip(const FString& KeyText, const FString& ActionText)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 5.0f, 0.0f)
			[
				SNew(SBorder)
				.BorderImage(Theme.KeycapBrush.Get())
				.Padding(FMargin(6.0f, 3.0f))
				[
					SNew(STextBlock)
					.Font(IceBrawlerUI::MakeFont("Black", 8.5f, 40))
					.Text(FText::FromString(KeyText))
					.ColorAndOpacity(IceBrawlerUI::Palette::GlacierCyan)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Font(IceBrawlerUI::MakeFont("Medium", 9.0f, 30))
				.Text(FText::FromString(ActionText))
				.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
			];
	}

	TSharedRef<SWidget> BuildGameplayBottomHUD()
	{
		return SNew(SHorizontalBox)
			.Visibility_Lambda([this]()
			{
				return IsPhase(EGameMatchPhase::Playing) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})

			// Bottom-Left Compact Luxury Fighter Vitals Card
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
			[
				SNew(SBox).WidthOverride(378.0f)
				[
					SNew(SBorder)
					.BorderImage(Theme.GlassCardBrush.Get())
					.Padding(FMargin(14.0f, 12.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 12.0f, 0.0f)
						[
							SNew(SBox).WidthOverride(50.0f).HeightOverride(62.0f)
							[
								SNew(SBorder)
								.BorderImage(Theme.SubCardBrush.Get())
								.Padding(2.0f)
								[
									SNew(SScaleBox).Stretch(EStretch::ScaleToFill)
									[
										SNew(SImage)
										.Image_Lambda([this]() -> const FSlateBrush*
										{
											if (const FClientPlayerView* Me = FindLocalPlayerView())
											{
												if (const FSlateBrush* B = Theme.GetPortraitBrush(Me->Animal))
												{
													return B;
												}
											}
											return Theme.SubCardBrush.Get();
										})
									]
								]
							]
						]
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 6.0f)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Font(IceBrawlerUI::MakeFont("Black", 11.5f, 40))
									.Text_Lambda([this]() -> FText
									{
										if (const FClientPlayerView* Me = FindLocalPlayerView())
										{
											if (const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(Me->Animal))
											{
												return FText::FromString(Info->Name);
											}
											return FText::FromString(Me->PlayerName.ToUpper());
										}
										return FText::FromString(TEXT("FIGHTER"));
									})
									.ColorAndOpacity(IceBrawlerUI::Palette::FrostWhite)
								]
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Font(IceBrawlerUI::MakeFont("Black", 11.0f, 60))
									.Text_Lambda([this]() -> FText
									{
										const int32 Score = (FindLocalPlayerView() != nullptr) ? FindLocalPlayerView()->TotalScore : 0;
										return FText::FromString(FString::Printf(TEXT("SCORE %d"), Score));
									})
									.ColorAndOpacity(IceBrawlerUI::Palette::GoldAccent)
								]
							]

							// Dynamic Color-Shifting Rounded Health Bar + Numeric HP
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 7.0f)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)
								[
									SNew(SBox).WidthOverride(206.0f).HeightOverride(10.0f)
									[
										SNew(SOverlay)
										+ SOverlay::Slot()
										[
											SNew(SBorder).BorderImage(Theme.StatTrackBrush.Get()).Padding(0.0f)
										]
										+ SOverlay::Slot().HAlign(HAlign_Left)
										[
											SNew(SBox)
											.WidthOverride_Lambda([this]() -> FOptionalSize
											{
												const int32 Hp = (FindLocalPlayerView() != nullptr) ? FindLocalPlayerView()->Health : 100;
												return FOptionalSize(206.0f * FMath::Clamp(static_cast<float>(Hp) / 100.0f, 0.0f, 1.0f));
											})
											[
												SNew(SBorder)
												.BorderImage(Theme.WhiteRounded6Brush.Get())
												.BorderBackgroundColor_Lambda([this]() -> FLinearColor
												{
													const int32 Hp = (FindLocalPlayerView() != nullptr) ? FindLocalPlayerView()->Health : 100;
													return IceBrawlerUI::GetHealthColor(Hp);
												})
												.Padding(0.0f)
											]
										]
									]
								]
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Font(IceBrawlerUI::MakeFont("Black", 11.0f, 30))
									.Text_Lambda([this]() -> FText
									{
										const int32 Hp = (FindLocalPlayerView() != nullptr) ? FindLocalPlayerView()->Health : 100;
										return FText::FromString(FString::Printf(TEXT("%d HP"), Hp));
									})
									.ColorAndOpacity_Lambda([this]() -> FSlateColor
									{
										const int32 Hp = (FindLocalPlayerView() != nullptr) ? FindLocalPlayerView()->Health : 100;
										return IceBrawlerUI::GetHealthColor(Hp);
									})
								]
							]

							// Live Interpolated Action State + Knockdown Risk Warning
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Font(IceBrawlerUI::MakeFont("Bold", 8.5f, 90))
									.Text_Lambda([this]() -> FText
									{
										if (Net != nullptr)
										{
											IceBrawlerNet::FPlayerSnapshot Snap{};
											if (Net->GetInterpolatedSnapshot(static_cast<uint32>(Net->GetLocalPlayerId()), Snap))
											{
												return FText::FromString(IceBrawlerUI::GetActionStateDisplay(Snap.ActionState, Snap.IsEliminated != 0));
											}
										}
										return FText::FromString(TEXT("READY"));
									})
									.ColorAndOpacity(IceBrawlerUI::Palette::IceMuted)
								]
								+ SHorizontalBox::Slot().FillWidth(1.0f)[ SNew(SSpacer) ]
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Visibility_Lambda([this]()
									{
										const FClientPlayerView* Me = FindLocalPlayerView();
										return (Me != nullptr && !Me->bIsEliminated && Me->Health <= 30)
											? EVisibility::HitTestInvisible : EVisibility::Collapsed;
									})
									.Font(IceBrawlerUI::MakeFont("Black", 8.0f, 80))
									.Text(FText::FromString(TEXT("KNOCKDOWN RISK")))
									.ColorAndOpacity(IceBrawlerUI::Palette::AlertCrimsonText)
								]
							]
						]
					]
				]
			]

			+ SHorizontalBox::Slot().FillWidth(1.0f)[ SNew(SSpacer) ]

			// Bottom-Right Compact Keycap Control Legend
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
			[
				SNew(SScaleBox)
				.Stretch(EStretch::ScaleToFit)
				.StretchDirection(EStretchDirection::DownOnly)
				[
					SNew(SBorder)
					.BorderImage(Theme.TopPillBrush.Get())
					.Padding(FMargin(14.0f, 9.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)[ BuildKeycapChip(TEXT("WASD"), TEXT("Move")) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)[ BuildKeycapChip(TEXT("SHIFT"), TEXT("Sprint")) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)[ BuildKeycapChip(TEXT("SPACE"), TEXT("Jump")) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)[ BuildKeycapChip(TEXT("LMB"), TEXT("Punch")) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)[ BuildKeycapChip(TEXT("RMB"), TEXT("Kick")) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)[ BuildKeycapChip(TEXT("Q"), TEXT("Guard")) ]
						+ SHorizontalBox::Slot().AutoWidth()[ BuildKeycapChip(TEXT("E"), TEXT("Dodge")) ]
					]
				]
			];
	}

	IceBrawlerUI::FIceBrawlerUITheme Theme;
	UCustomNetSubsystem* Net = nullptr;
	APlayerController* PC = nullptr;
	TSharedPtr<SEditableTextBox> IpTextBox;
	TSharedPtr<SEditableTextBox> NameTextBox;

	TArray<FCombatFeedEntry> CombatFeed;
	FString BannerTitle;
	FString BannerSubtitle;
	double BannerExpireSec = 0.0;
	bool bBannerCrimson = false;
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

	if (Net != nullptr)
	{
		Net->OnRoundStarted.AddDynamic(this, &AIceBrawlerHUD::HandleRoundStarted);
		Net->OnCombatEventReceived.AddDynamic(this, &AIceBrawlerHUD::HandleCombatEvent);
		Net->OnPlayerEliminatedNet.AddDynamic(this, &AIceBrawlerHUD::HandlePlayerEliminated);
	}

	if (PC != nullptr)
	{
		PC->SetInputMode(FInputModeGameAndUI());
		PC->bShowMouseCursor = true;
	}
}

void AIceBrawlerHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UCustomNetSubsystem* Net = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCustomNetSubsystem>() : nullptr)
	{
		Net->OnRoundStarted.RemoveDynamic(this, &AIceBrawlerHUD::HandleRoundStarted);
		Net->OnCombatEventReceived.RemoveDynamic(this, &AIceBrawlerHUD::HandleCombatEvent);
		Net->OnPlayerEliminatedNet.RemoveDynamic(this, &AIceBrawlerHUD::HandlePlayerEliminated);
	}

	if (RootWidget.IsValid() && GEngine != nullptr && GEngine->GameViewport != nullptr)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(RootWidget.ToSharedRef());
		RootWidget.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

void AIceBrawlerHUD::HandleRoundStarted(int32 RoundNumber)
{
	if (RootWidget.IsValid())
	{
		RootWidget->NotifyRoundStarted(RoundNumber);
	}
}

void AIceBrawlerHUD::HandleCombatEvent(int32 AttackerId, int32 VictimId, uint8 EventKind, int32 Damage)
{
	if (RootWidget.IsValid())
	{
		RootWidget->NotifyCombatEvent(AttackerId, VictimId, EventKind, Damage);
	}
}

void AIceBrawlerHUD::HandlePlayerEliminated(int32 PlayerId)
{
	if (RootWidget.IsValid())
	{
		RootWidget->NotifyPlayerEliminated(PlayerId);
	}
}

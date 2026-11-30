#include "IceBrawlerHUD.h"
#include "IceBrawlerUIStyle.h"
#include "Match/IceBrawlerGameMode.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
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

			// Layer 1: Foreground Screens & Minimal Gameplay Telemetry
			+ SOverlay::Slot()
			[
				SNew(SBox)
				.Padding(FMargin(28.0f, 22.0f))
				[
					SNew(SVerticalBox)

					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						BuildConnectedTopBar()
					]

					+ SVerticalBox::Slot()
					.FillHeight(1.0f)
					[
						SNew(SOverlay)

						// Area 1: Editorial Left-Anchored Main Menu
						+ SOverlay::Slot()
						.HAlign(HAlign_Left)
						.VAlign(VAlign_Center)
						.Padding(FMargin(40.0f, 8.0f, 0.0f, 8.0f))
						[
							BuildMainMenuScreen()
						]

						// Area 2A: Matchmaking Staging Slots
						+ SOverlay::Slot()
						.HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
						[
							BuildMatchmakingScreen()
						]

						// Area 2B: Character Draft Lobby (Edge-framed around live 3D showcase)
						+ SOverlay::Slot()
						.HAlign(HAlign_Fill)
						.VAlign(VAlign_Fill)
						[
							BuildLobbyScreen()
						]

						// Area 4A: Round Standings & Final Championship Podium
						+ SOverlay::Slot()
						.HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
						[
							BuildResultsScreen()
						]

						// Area 4B: Match Failed / Connection Lost
						+ SOverlay::Slot()
						.HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
						[
							BuildMatchFailedScreen()
						]

						// Area 3 Top Layer: Gameplay Banners, Combat Feed & Opponent Vitals
						+ SOverlay::Slot()
						.HAlign(HAlign_Fill)
						.VAlign(VAlign_Fill)
						[
							BuildPlayingTopOverlay()
						]
					]

					// Area 3 Bottom Layer: Fighter Vitals & Keycaps
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						BuildPlayingBottomHUD()
					]
				]
			]
		];
	}

	void NotifyRoundStarted(int32 RoundNumber)
	{
		CombatFeed.Reset();
		PendingLobbyChoice = EAnimalChoice::None;
		LastRankedResults.Reset();
		LastWinnerId = 0;
		bLastResultsFinal = false;
		BannerTitle = FString::Printf(TEXT("ROUND %d"), RoundNumber);
		BannerSubtitle = TEXT("Hold the shrinking shelf. Snap ropes and cast rivals to the sea.");
		bBannerCrimson = false;
		BannerExpireSec = FPlatformTime::Seconds() + 2.8;
	}

	void NotifyCombatEvent(int32 AttackerId, int32 VictimId, uint8 EventKind, int32 Damage)
	{
		const double NowSec = FPlatformTime::Seconds();
		FString Msg;
		FLinearColor Accent = IceBrawlerUI::Palette::FrostIvory;
		EFeedIconKind Icon = EFeedIconKind::Strike;

		if (EventKind == 7) // RopeBroken
		{
			Msg = FString::Printf(TEXT("%s snapped safety rope #%d"), *GetPlayerDisplayName(AttackerId), VictimId + 1);
			Accent = IceBrawlerUI::Palette::PolarBrass;
			Icon = EFeedIconKind::Rope;
		}
		else if (EventKind == 4) // Knockdown
		{
			Msg = FString::Printf(TEXT("%s knocked down %s"), *GetPlayerDisplayName(AttackerId), *GetPlayerDisplayName(VictimId));
			Accent = IceBrawlerUI::Palette::PolarBrass;
			Icon = EFeedIconKind::Strike;
		}
		else if (EventKind == 6) // DefendBlock
		{
			Msg = FString::Printf(TEXT("%s parried %s"), *GetPlayerDisplayName(VictimId), *GetPlayerDisplayName(AttackerId));
			Accent = IceBrawlerUI::Palette::CoolMist;
			Icon = EFeedIconKind::Strike;
		}
		else if (EventKind == 5) // Elimination
		{
			Msg = FString::Printf(TEXT("%s eliminated %s"),
				AttackerId > 0 ? *GetPlayerDisplayName(AttackerId) : TEXT("Arctic Sea"),
				*GetPlayerDisplayName(VictimId));
			Accent = IceBrawlerUI::Palette::StatusDanger;
			Icon = EFeedIconKind::Skull;
		}
		else if (EventKind == 8 && Net != nullptr && AttackerId == Net->GetLocalPlayerId())
		{
			Msg = TEXT("Rebounded off perimeter ice");
			Accent = IceBrawlerUI::Palette::CoolMist;
			Icon = EFeedIconKind::Strike;
		}
		else
		{
			return;
		}

		PushCombatFeed(Msg, Accent, Icon, NowSec + 4.0);
	}

	void NotifyPlayerEliminated(int32 PlayerId)
	{
		const FString Name = GetPlayerDisplayName(PlayerId);
		BannerTitle = FString::Printf(TEXT("%s RINGED OUT"), *Name.ToUpper());
		BannerSubtitle = TEXT("Claimed by the Arctic sea");
		bBannerCrimson = true;
		BannerExpireSec = FPlatformTime::Seconds() + 2.4;
	}

	void NotifyRoundOrMatchEnded(bool bIsFinalMatch, int32 WinnerPlayerId, const TArray<FClientPlayerView>& RankedEntries)
	{
		bLastResultsFinal = bIsFinalMatch;
		LastWinnerId = WinnerPlayerId;
		LastRankedResults = RankedEntries;
		LastRankedResults.Sort([](const FClientPlayerView& A, const FClientPlayerView& B)
		{
			if (A.Placement != B.Placement)
			{
				const int32 PlaceA = (A.Placement > 0) ? A.Placement : 99;
				const int32 PlaceB = (B.Placement > 0) ? B.Placement : 99;
				return PlaceA < PlaceB;
			}
			return A.TotalScore > B.TotalScore;
		});
	}

private:
	enum class EFeedIconKind : uint8
	{
		Strike,
		Rope,
		Skull
	};

	struct FCombatFeedEntry
	{
		FString Message;
		FLinearColor Accent = IceBrawlerUI::Palette::FrostIvory;
		EFeedIconKind IconKind = EFeedIconKind::Strike;
		double ExpireTimeSec = 0.0;
	};

	void PushCombatFeed(const FString& Msg, const FLinearColor& Accent, EFeedIconKind IconKind, double ExpireSec)
	{
		const double NowSec = FPlatformTime::Seconds();
		CombatFeed.RemoveAll([NowSec](const FCombatFeedEntry& E) { return E.ExpireTimeSec <= NowSec; });
		if (CombatFeed.Num() >= 3)
		{
			CombatFeed.RemoveAt(0);
		}
		CombatFeed.Add({ Msg, Accent, IconKind, ExpireSec });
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

	const FSlateBrush* GetFeedIconBrush(EFeedIconKind Kind) const
	{
		switch (Kind)
		{
		case EFeedIconKind::Rope:  return Theme.bHasIconRope ? &Theme.IconRopeBrush : FCoreStyle::Get().GetBrush("WhiteBrush");
		case EFeedIconKind::Skull: return Theme.bHasIconSkull ? &Theme.IconSkullBrush : FCoreStyle::Get().GetBrush("WhiteBrush");
		default:                   return Theme.bHasIconStrike ? &Theme.IconStrikeBrush : FCoreStyle::Get().GetBrush("WhiteBrush");
		}
	}

	const FSlateBrush* SafePortraitBrush(EAnimalChoice Choice) const
	{
		if (const FSlateBrush* B = Theme.GetPortraitBrush(Choice))
		{
			return B;
		}
		if (const FSlateBrush* B = Theme.GetPortraitBrush(EAnimalChoice::PolarBear))
		{
			return B;
		}
		return FCoreStyle::Get().GetBrush("NoBrush");
	}

	bool IsInMainMenu() const
	{
		return Net == nullptr || !Net->IsConnected();
	}

	bool IsPhase(EGameMatchPhase Phase) const
	{
		return Net != nullptr && Net->IsConnected() && Net->GetCurrentPhase() == Phase;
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
		return FString::Printf(TEXT("Fighter %d"), PlayerId);
	}

	EAnimalChoice GetActiveLobbyChoice() const
	{
		if (const FClientPlayerView* Local = FindLocalPlayerView())
		{
			if (Local->Animal != EAnimalChoice::None)
			{
				return Local->Animal;
			}
		}
		return (PendingLobbyChoice != EAnimalChoice::None) ? PendingLobbyChoice : EAnimalChoice::PolarBear;
	}

	void SelectLobbyFighter(EAnimalChoice Choice)
	{
		if (Choice == EAnimalChoice::None)
		{
			return;
		}
		PendingLobbyChoice = Choice;
		if (Net != nullptr)
		{
			Net->SendSelectCharacter(Choice);
		}
		if (PC != nullptr && PC->GetWorld() != nullptr)
		{
			if (AIceBrawlerGameMode* GM = Cast<AIceBrawlerGameMode>(UGameplayStatics::GetGameMode(PC->GetWorld())))
			{
				GM->PreviewLobbyAnimal(Choice);
			}
		}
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

	TArray<FClientPlayerView> BuildSortedStandings() const
	{
		if (LastRankedResults.Num() > 0)
		{
			return LastRankedResults;
		}
		TArray<FClientPlayerView> Fallback;
		if (Net != nullptr)
		{
			Fallback = Net->GetCachedPlayers();
			Fallback.Sort([](const FClientPlayerView& A, const FClientPlayerView& B)
			{
				return A.TotalScore > B.TotalScore;
			});
		}
		return Fallback;
	}

	FString GetValidatedCallsign() const
	{
		FString Name = NameTextBox.IsValid() ? NameTextBox->GetText().ToString().TrimStartAndEnd() : LastPlayerName;
		if (Name.IsEmpty())
		{
			Name = TEXT("Vanguard");
		}
		return Name;
	}

	FString GetValidatedServerIp() const
	{
		FString Ip = IpTextBox.IsValid() ? IpTextBox->GetText().ToString().TrimStartAndEnd() : LastServerIp;
		if (Ip.IsEmpty())
		{
			Ip = TEXT("127.0.0.1");
		}
		return Ip;
	}

	void TriggerJoinLan()
	{
		if (Net == nullptr) return;
		bLastWasSolo = false;
		PendingLobbyChoice = EAnimalChoice::None;
		LastServerIp = GetValidatedServerIp();
		LastPlayerName = GetValidatedCallsign();
		Net->ConnectToServer(LastServerIp, LastPlayerName);
	}

	void TriggerSoloArena()
	{
		if (Net == nullptr) return;
		bLastWasSolo = true;
		PendingLobbyChoice = EAnimalChoice::None;
		LastPlayerName = GetValidatedCallsign();
		Net->StartLocalServerAndPlay(LastPlayerName);
	}

	void TriggerReplayLastMode()
	{
		if (Net == nullptr) return;
		PendingLobbyChoice = EAnimalChoice::None;
		LastRankedResults.Reset();
		if (bLastWasSolo)
		{
			Net->StartLocalServerAndPlay(LastPlayerName);
		}
		else
		{
			Net->ConnectToServer(LastServerIp, LastPlayerName);
		}
	}

	TSharedRef<SWidget> BuildHairline(float TopPad, float BottomPad, float WidthLimit = -1.0f, const FLinearColor& Tint = IceBrawlerUI::Palette::IceHairline)
	{
		TSharedRef<SWidget> Line = SNew(SBox)
			.HeightOverride(1.0f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(Tint)
				.Padding(0.0f)
			];

		if (WidthLimit > 0.0f)
		{
			Line = SNew(SBox).WidthOverride(WidthLimit)[ Line ];
		}

		return SNew(SBox)
			.Padding(FMargin(0.0f, TopPad, 0.0f, BottomPad))
			[
				Line
			];
	}

	TSharedRef<SWidget> BuildMainMenuBackdropLayer()
	{
		TSharedRef<SWidget> Base = Theme.bHasBackdropTexture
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

		TSharedRef<SOverlay> Overlay = SNew(SOverlay)
			.Visibility_Lambda([this]()
			{
				return IsInMainMenu() ? EVisibility::Visible : EVisibility::Collapsed;
			})
			+ SOverlay::Slot()
			[
				Base
			];

		if (Theme.bHasVignetteTexture)
		{
			Overlay->AddSlot()
			[
				SNew(SImage)
				.Image(&Theme.MenuVignetteBrush)
			];
		}

		return Overlay;
	}

	// Only visible in Matchmaking / Lobby / Results / MatchFailed (Gameplay uses ultra-minimal corners instead)
	TSharedRef<SWidget> BuildConnectedTopBar()
	{
		return SNew(SBox)
			.Visibility_Lambda([this]()
			{
				if (IsInMainMenu() || IsPhase(EGameMatchPhase::Playing))
				{
					return EVisibility::Collapsed;
				}
				return EVisibility::HitTestInvisible;
			})
			.Padding(FMargin(0.0f, 0.0f, 0.0f, 12.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(SBorder)
					.BorderImage(&Theme.PlateSubBrush)
					.Padding(FMargin(16.0f, 7.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						.Padding(0.0f, 0.0f, 10.0f, 0.0f)
						[
							SNew(SBox)
							.WidthOverride(6.0f)
							.HeightOverride(14.0f)
							[
								SNew(SBorder)
								.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.BorderBackgroundColor(IceBrawlerUI::Palette::PolarBrass)
							]
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Font(Theme.FontBody(11.5f, true, 100))
							.Text_Lambda([this]() -> FText
							{
								if (Net == nullptr) return FText::GetEmpty();
								switch (Net->GetCurrentPhase())
								{
								case EGameMatchPhase::Matchmaking:  return FText::FromString(TEXT("STAGING ARENA"));
								case EGameMatchPhase::Lobby:        return FText::FromString(TEXT("FIGHTER DRAFT   —   PICK A CONTENDER BELOW"));
								case EGameMatchPhase::RoundResults: return FText::FromString(FString::Printf(TEXT("ROUND %d STANDINGS"), Net->GetCurrentRound()));
								case EGameMatchPhase::FinalResults: return FText::FromString(TEXT("CHAMPIONSHIP PODIUM"));
								case EGameMatchPhase::MatchFailed:  return FText::FromString(TEXT("MATCH HALTED"));
								default:                            return FText::GetEmpty();
								}
							})
							.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
						]
					]
				]

				+ SHorizontalBox::Slot().FillWidth(1.0f)[ SNew(SSpacer) ]

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(SBorder)
					.BorderImage(&Theme.PlateSubBrush)
					.Padding(FMargin(16.0f, 7.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 14.0f, 0.0f)
						[
							SNew(STextBlock)
							.Visibility_Lambda([this]()
							{
								return IsPhase(EGameMatchPhase::Lobby) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
							})
							.Font(Theme.FontNumeric(15.0f, 40))
							.Text_Lambda([this]() -> FText
							{
								if (Net == nullptr) return FText::GetEmpty();
								if (Net->GetCachedPlayers().Num() <= 1)
								{
									return FText::FromString(TEXT("SOLO FREE PICK"));
								}
								return FText::FromString(FString::Printf(TEXT("%.0FS DRAFT"), FMath::Max(0.0f, Net->GetRemainingTimeSec())));
							})
							.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 14.0f, 0.0f)
						[
							SNew(STextBlock)
							.Font(Theme.FontNumeric(15.0f, 40))
							.Text_Lambda([this]() -> FText
							{
								if (Net == nullptr) return FText::GetEmpty();
								return FText::FromString(FString::Printf(TEXT("%d / 5 CONTENDERS"), Net->GetCachedPlayers().Num()));
							})
							.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Font(Theme.FontNumeric(15.0f, 40))
							.Text_Lambda([this]() -> FText
							{
								if (Net == nullptr) return FText::GetEmpty();
								return FText::FromString(FString::Printf(TEXT("%.0f MS"), Net->GetNetStats().AverageLatencyMs));
							})
							.ColorAndOpacity_Lambda([this]() -> FSlateColor
							{
								if (Net == nullptr) return FSlateColor(IceBrawlerUI::Palette::CoolMist);
								const float Ms = Net->GetNetStats().AverageLatencyMs;
								if (Ms <= 75.0f)  return FSlateColor(IceBrawlerUI::Palette::StatusHealthy);
								if (Ms <= 140.0f) return FSlateColor(IceBrawlerUI::Palette::StatusWarn);
								return FSlateColor(IceBrawlerUI::Palette::StatusDanger);
							})
						]
					]
				]
			];
	}

	// =========================================================================
	// AREA 1 — MAIN MENU (Left-anchored asymmetrical editorial plate)
	// =========================================================================
	TSharedRef<SWidget> BuildMainMenuScreen()
	{
		return SNew(SScaleBox)
			.Visibility_Lambda([this]()
			{
				return IsInMainMenu() ? EVisibility::Visible : EVisibility::Collapsed;
			})
			.Stretch(EStretch::ScaleToFit)
			.StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SBox)
				.WidthOverride(456.0f)
				[
					SNew(SVerticalBox)

					// Editorial Title Block directly over scenic key art
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 18.0f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Font(Theme.FontDisplay(44.0f, 70))
							.Text(FText::FromString(TEXT("ICEBERG")))
							.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
							.ShadowOffset(FVector2D(0.0f, 3.0f))
							.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, -6.0f, 0.0f, 12.0f)
						[
							SNew(STextBlock)
							.Font(Theme.FontDisplay(44.0f, 70))
							.Text(FText::FromString(TEXT("BRAWLER")))
							.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
							.ShadowOffset(FVector2D(0.0f, 3.0f))
							.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f))
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
						[
							SNew(SBox)
							.WidthOverride(72.0f)
							.HeightOverride(2.0f)
							[
								SNew(SBorder)
								.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.BorderBackgroundColor(IceBrawlerUI::Palette::PolarBrass)
							]
						]
					]

					// Chamfered Glacial Slate Entry Card
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SBorder)
						.BorderImage(&Theme.PlateGlassBrush)
						.Padding(FMargin(26.0f, 24.0f))
						[
							SNew(SVerticalBox)

							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 6.0f)
							[
								SNew(STextBlock)
								.Font(Theme.FontBody(10.0f, true, 120))
								.Text(FText::FromString(TEXT("CALLSIGN")))
								.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 16.0f)
							[
								SAssignNew(NameTextBox, SEditableTextBox)
								.Style(&Theme.InputStyle)
								.Text(FText::FromString(TEXT("GlacierOne")))
								.HintText(FText::FromString(TEXT("Enter brawler name")))
							]

							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 6.0f)
							[
								SNew(STextBlock)
								.Font(Theme.FontBody(10.0f, true, 120))
								.Text(FText::FromString(TEXT("SERVER ADDRESS")))
								.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 22.0f)
							[
								SAssignNew(IpTextBox, SEditableTextBox)
								.Style(&Theme.InputStyle)
								.Text(FText::FromString(TEXT("127.0.0.1")))
								.HintText(FText::FromString(TEXT("Host LAN IPv4")))
							]

							// Clean Primary + Secondary Actions (zero helper subtitles!)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot()
								.FillWidth(0.58f)
								.Padding(0.0f, 0.0f, 10.0f, 0.0f)
								[
									SNew(SButton)
									.ButtonStyle(&Theme.BrassButtonStyle)
									.HAlign(HAlign_Center)
									.VAlign(VAlign_Center)
									.OnClicked_Lambda([this]()
									{
										TriggerJoinLan();
										return FReply::Handled();
									})
									[
										SNew(STextBlock)
										.Font(Theme.FontBody(12.5f, true, 85))
										.Text(FText::FromString(TEXT("JOIN LAN MATCH")))
										.ColorAndOpacity(IceBrawlerUI::Palette::BrassInk)
									]
								]
								+ SHorizontalBox::Slot()
								.FillWidth(0.42f)
								[
									SNew(SButton)
									.ButtonStyle(&Theme.SlateButtonStyle)
									.HAlign(HAlign_Center)
									.VAlign(VAlign_Center)
									.OnClicked_Lambda([this]()
									{
										TriggerSoloArena();
										return FReply::Handled();
									})
									[
										SNew(STextBlock)
										.Font(Theme.FontBody(12.5f, true, 85))
										.Text(FText::FromString(TEXT("SOLO ARENA")))
										.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
									]
								]
							]

							// Conditional Network Error Alert
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(0.0f, 14.0f, 0.0f, 0.0f)
							[
								SNew(SBorder)
								.Visibility_Lambda([this]()
								{
									return (Net != nullptr && !Net->GetLastErrorMessage().IsEmpty())
										? EVisibility::Visible
										: EVisibility::Collapsed;
								})
								.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.BorderBackgroundColor(IceBrawlerUI::Palette::AlertBg)
								.Padding(FMargin(12.0f, 9.0f))
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 2.0f, 8.0f, 0.0f)
									[
										SNew(SBox).WidthOverride(3.0f).HeightOverride(14.0f)
										[
											SNew(SBorder)
											.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
											.BorderBackgroundColor(IceBrawlerUI::Palette::StatusDanger)
										]
									]
									+ SHorizontalBox::Slot().FillWidth(1.0f)
									[
										SNew(STextBlock)
										.AutoWrapText(true)
										.Font(Theme.FontLight(11.0f))
										.Text_Lambda([this]() -> FText
										{
											return Net ? FText::FromString(Net->GetLastErrorMessage()) : FText::GetEmpty();
										})
										.ColorAndOpacity(IceBrawlerUI::Palette::StatusDanger)
									]
								]
							]

							+ SVerticalBox::Slot().AutoHeight()
							[
								BuildHairline(18.0f, 10.0f)
							]

							// Quiet Footer Utility Row
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[
									SNew(SButton)
									.ButtonStyle(&Theme.GhostButtonStyle)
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
										.Font(Theme.FontBody(10.5f, true, 90))
										.Text(FText::FromString(TEXT("EXIT")))
										.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
									]
								]
								+ SHorizontalBox::Slot().FillWidth(1.0f)[ SNew(SSpacer) ]
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Font(Theme.FontLight(10.0f, 60))
									.Text(FText::FromString(TEXT("TCP 7777   /   UDP 7778")))
									.ColorAndOpacity(IceBrawlerUI::Palette::SlateAsh)
								]
							]
						]
					]
				]
			];
	}

	// =========================================================================
	// AREA 2A — MATCHMAKING (5 Visual Staging Slots)
	// =========================================================================
	TSharedRef<SWidget> BuildMatchmakingSlot(int32 SlotIdx)
	{
		return SNew(SBorder)
			.BorderImage_Lambda([this, SlotIdx]() -> const FSlateBrush*
			{
				if (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num())
				{
					const FClientPlayerView& P = Net->GetCachedPlayers()[SlotIdx];
					return (P.PlayerId == Net->GetLocalPlayerId())
						? &Theme.PlateGoldActiveBrush
						: &Theme.PlateGlassBrush;
				}
				return &Theme.PlateSubBrush;
			})
			.Padding(FMargin(12.0f, 14.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
				[
					SNew(STextBlock)
					.Font(Theme.FontNumeric(22.0f, 30))
					.Text(FText::FromString(FString::Printf(TEXT("0%d"), SlotIdx + 1)))
					.ColorAndOpacity_Lambda([this, SlotIdx]() -> FSlateColor
					{
						if (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num())
						{
							const FClientPlayerView& P = Net->GetCachedPlayers()[SlotIdx];
							return FSlateColor(P.PlayerId == Net->GetLocalPlayerId()
								? IceBrawlerUI::Palette::PolarBrass
								: IceBrawlerUI::Palette::FrostIvory);
						}
						return FSlateColor(IceBrawlerUI::Palette::SlateAsh);
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 3.0f)
				[
					SNew(STextBlock)
					.Font(Theme.FontBody(12.5f, true))
					.Text_Lambda([this, SlotIdx]() -> FText
					{
						if (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num())
						{
							return FText::FromString(Net->GetCachedPlayers()[SlotIdx].PlayerName);
						}
						return FText::FromString(TEXT("Open Slot"));
					})
					.ColorAndOpacity_Lambda([this, SlotIdx]() -> FSlateColor
					{
						const bool bOccupied = (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num());
						return FSlateColor(bOccupied ? IceBrawlerUI::Palette::FrostIvory : IceBrawlerUI::Palette::SlateAsh);
					})
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Font(Theme.FontLight(10.0f))
					.Text_Lambda([this, SlotIdx]() -> FText
					{
						if (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num())
						{
							const FClientPlayerView& P = Net->GetCachedPlayers()[SlotIdx];
							return FText::FromString(P.PlayerId == Net->GetLocalPlayerId() ? TEXT("You") : TEXT("Joined"));
						}
						return FText::FromString(TEXT("Awaiting"));
					})
					.ColorAndOpacity_Lambda([this, SlotIdx]() -> FSlateColor
					{
						if (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num())
						{
							const FClientPlayerView& P = Net->GetCachedPlayers()[SlotIdx];
							return FSlateColor(P.PlayerId == Net->GetLocalPlayerId()
								? IceBrawlerUI::Palette::PolarBrass
								: IceBrawlerUI::Palette::CoolMist);
						}
						return FSlateColor(IceBrawlerUI::Palette::SlateAsh);
					})
				]
			];
	}

	TSharedRef<SWidget> BuildMatchmakingScreen()
	{
		TSharedRef<SHorizontalBox> SlotsRow = SNew(SHorizontalBox);
		for (int32 i = 0; i < 5; ++i)
		{
			SlotsRow->AddSlot()
				.FillWidth(1.0f)
				.Padding(i < 4 ? FMargin(0.0f, 0.0f, 10.0f, 0.0f) : FMargin(0.0f))
				[
					BuildMatchmakingSlot(i)
				];
		}

		return SNew(SScaleBox)
			.Visibility_Lambda([this]()
			{
				return IsPhase(EGameMatchPhase::Matchmaking) ? EVisibility::Visible : EVisibility::Collapsed;
			})
			.Stretch(EStretch::ScaleToFit)
			.StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SBox)
				.WidthOverride(680.0f)
				[
					SNew(SBorder)
					.BorderImage(&Theme.PlateGlassBrush)
					.Padding(FMargin(28.0f, 24.0f))
					[
						SNew(SVerticalBox)

						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight()
								[
									SNew(STextBlock)
									.Font(Theme.FontDisplay(24.0f, 40))
									.Text(FText::FromString(TEXT("STAGING ARENA")))
									.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
								]
								+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
								[
									SNew(STextBlock)
									.Font(Theme.FontLight(11.5f))
									.Text(FText::FromString(TEXT("Contenders gather here before entering the fighter draft.")))
									.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
								]
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Font(Theme.FontNumeric(30.0f, 30))
								.Text_Lambda([this]() -> FText
								{
									return FText::FromString(FString::Printf(TEXT("%.0fS"), Net ? FMath::Max(0.0f, Net->GetRemainingTimeSec()) : 0.0f));
								})
								.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
							]
						]

						+ SVerticalBox::Slot().AutoHeight()
						[
							BuildHairline(16.0f, 18.0f)
						]

						+ SVerticalBox::Slot().AutoHeight()
						[
							SlotsRow
						]

						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 22.0f, 0.0f, 0.0f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 12.0f, 0.0f)
							[
								SNew(SButton)
								.ButtonStyle(&Theme.BrassButtonStyle)
								.OnClicked_Lambda([this]()
								{
									if (Net != nullptr) Net->SendForceStartMatch();
									return FReply::Handled();
								})
								[
									SNew(STextBlock)
									.Font(Theme.FontBody(12.0f, true, 80))
									.Text(FText::FromString(TEXT("ENTER DRAFT")))
									.ColorAndOpacity(IceBrawlerUI::Palette::BrassInk)
								]
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f)[ SNew(SSpacer) ]
							+ SHorizontalBox::Slot().AutoWidth()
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
									.Font(Theme.FontBody(11.5f, true, 80))
									.Text(FText::FromString(TEXT("LEAVE")))
									.ColorAndOpacity(IceBrawlerUI::Palette::StatusDanger)
								]
							]
						]
					]
				]
			];
	}

	// =========================================================================
	// AREA 2B — CHARACTER DRAFT LOBBY (Open 3D Showcase Stage + Bottom Bar + Right Dossier)
	// =========================================================================
	TSharedRef<SWidget> BuildDossierStatRow(const TCHAR* Label, int32 StatKind)
	{
		auto ResolveRatio = [this, StatKind]() -> float
		{
			const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(GetActiveLobbyChoice());
			if (!Info) return 0.5f;
			if (StatKind == 0) return Info->PowerRatio;
			if (StatKind == 1) return Info->WeightRatio;
			return Info->SpeedRatio;
		};
		auto ResolveMulText = [this, StatKind]() -> FText
		{
			const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(GetActiveLobbyChoice());
			if (!Info) return FText::FromString(TEXT("--"));
			const float Mul = (StatKind == 0) ? Info->PowerMul : ((StatKind == 1) ? Info->WeightMul : Info->SpeedMul);
			return FText::FromString(FString::Printf(TEXT("%.2fX"), Mul));
		};

		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)
			[
				SNew(SBox).WidthOverride(48.0f)
				[
					SNew(STextBlock)
					.Font(Theme.FontBody(10.0f, true, 70))
					.Text(FText::FromString(Label))
					.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)
			[
				SNew(SBox).HeightOverride(6.0f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					[
						SNew(SBorder)
						.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
						.BorderBackgroundColor(IceBrawlerUI::Palette::SlateTrack)
					]
					+ SOverlay::Slot().HAlign(HAlign_Left)
					[
						SNew(SBox)
						.WidthOverride_Lambda([ResolveRatio]() -> FOptionalSize
						{
							return FOptionalSize(176.0f * FMath::Clamp(ResolveRatio(), 0.1f, 1.0f));
						})
						[
							SNew(SBorder)
							.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
							.BorderBackgroundColor(IceBrawlerUI::Palette::PolarBrass)
						]
					]
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(44.0f)
				[
					SNew(STextBlock)
					.Justification(ETextJustify::Right)
					.Font(Theme.FontNumeric(14.0f, 20))
					.Text_Lambda(ResolveMulText)
					.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
				]
			];
	}

	TSharedRef<SWidget> BuildLobbyCard(const IceBrawlerUI::FAnimalRosterInfo& Info, int32 RosterIdx)
	{
		const FSlateBrush* Portrait = SafePortraitBrush(Info.Choice);
		auto IsThisSelected = [this, Choice = Info.Choice]() -> bool
		{
			return GetActiveLobbyChoice() == Choice;
		};
		auto IsThisHovered = [this, RosterIdx]() -> bool
		{
			return LobbyCardButtons[RosterIdx].IsValid() && LobbyCardButtons[RosterIdx]->IsHovered();
		};

		return SNew(SBox)
			.WidthOverride(184.0f)
			[
				SAssignNew(LobbyCardButtons[RosterIdx], SButton)
				.ButtonStyle(&Theme.CardButtonStyle)
				.ClickMethod(EButtonClickMethod::MouseDown)
				.IsFocusable(false)
				.OnClicked_Lambda([this, Choice = Info.Choice]()
				{
					SelectLobbyFighter(Choice);
					return FReply::Handled();
				})
				[
					SNew(SBorder)
					.BorderImage_Lambda([this, Choice = Info.Choice, IsThisSelected, IsThisHovered]() -> const FSlateBrush*
					{
						if (IsThisSelected() || IsThisHovered())
						{
							return &Theme.PlateGoldActiveBrush;
						}
						if (FindAnimalOwner(Choice) != nullptr)
						{
							return &Theme.PlateSubBrush;
						}
						return &Theme.PlateGlassBrush;
					})
					.Padding(FMargin(0.0f))
					[
						SNew(SVerticalBox)

						// Crisp 3px Top Edge Bar (Brass when active/hovered)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SBox).HeightOverride(3.0f)
							[
								SNew(SBorder)
								.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.BorderBackgroundColor_Lambda([IsThisSelected, IsThisHovered]() -> FSlateColor
								{
									if (IsThisSelected()) return FSlateColor(IceBrawlerUI::Palette::PolarBrassBright);
									if (IsThisHovered())  return FSlateColor(IceBrawlerUI::Palette::PolarBrass);
									return FSlateColor(IceBrawlerUI::Palette::IceHairline);
								})
							]
						]

						// Square 96x96 Portrait Bust + Clear Labels (Zero clipped names!)
						+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(12.0f, 10.0f, 12.0f, 10.0f))
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 8.0f)
							[
								SNew(SBox).WidthOverride(92.0f).HeightOverride(92.0f)
								[
									SNew(SBorder)
									.BorderImage(&Theme.PlateSubBrush)
									.Padding(2.0f)
									[
										SNew(SImage)
										.Image(Portrait)
										.ColorAndOpacity_Lambda([this, Choice = Info.Choice]() -> FSlateColor
										{
											const FClientPlayerView* Owner = FindAnimalOwner(Choice);
											const FClientPlayerView* Local = FindLocalPlayerView();
											const bool bTakenByOther = (Owner != nullptr && (Local == nullptr || Owner->PlayerId != Local->PlayerId));
											return FSlateColor(bTakenByOther
												? FLinearColor(0.45f, 0.50f, 0.58f, 0.45f)
												: FLinearColor::White);
										})
									]
								]
							]
							+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
							[
								SNew(STextBlock)
								.Font(Theme.FontDisplay(13.5f, 20))
								.Text(FText::FromString(Info.Name))
								.ColorAndOpacity_Lambda([IsThisSelected]() -> FSlateColor
								{
									return FSlateColor(IsThisSelected() ? IceBrawlerUI::Palette::PolarBrassBright : IceBrawlerUI::Palette::FrostIvory);
								})
							]
							+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 1.0f, 0.0f, 6.0f)
							[
								SNew(STextBlock)
								.Font(Theme.FontLight(10.0f))
								.Text(FText::FromString(Info.Role))
								.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
							]
							+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
							[
								SNew(STextBlock)
								.Font(Theme.FontBody(9.5f, true, 80))
								.Text_Lambda([this, Choice = Info.Choice, IsThisSelected]() -> FText
								{
									const FClientPlayerView* Owner = FindAnimalOwner(Choice);
									const int32 LocalId = Net ? Net->GetLocalPlayerId() : 0;
									if (Owner != nullptr && Owner->PlayerId == LocalId)
									{
										return FText::FromString(TEXT("LOCKED"));
									}
									if (Owner != nullptr)
									{
										return FText::FromString(Owner->PlayerName.Left(12));
									}
									return IsThisSelected()
										? FText::FromString(TEXT("SELECTED"))
										: FText::FromString(TEXT("CLICK TO PICK"));
								})
								.ColorAndOpacity_Lambda([this, Choice = Info.Choice, IsThisSelected]() -> FSlateColor
								{
									const FClientPlayerView* Owner = FindAnimalOwner(Choice);
									const int32 LocalId = Net ? Net->GetLocalPlayerId() : 0;
									if (IsThisSelected() || (Owner != nullptr && Owner->PlayerId == LocalId))
									{
										return FSlateColor(IceBrawlerUI::Palette::PolarBrass);
									}
									if (Owner != nullptr)
									{
										return FSlateColor(IceBrawlerUI::Palette::CoolMist);
									}
									return FSlateColor(IceBrawlerUI::Palette::SlateAsh);
								})
							]
						]
					]
				]
			];
	}

	TSharedRef<SWidget> BuildLobbyRosterLine(int32 SlotIdx)
	{
		return SNew(SBox)
			.Visibility_Lambda([this, SlotIdx]()
			{
				return (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num())
					? EVisibility::Visible : EVisibility::Collapsed;
			})
			.Padding(FMargin(0.0f, 0.0f, 0.0f, 5.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Font(Theme.FontBody(11.0f, true))
					.Text_Lambda([this, SlotIdx]() -> FText
					{
						if (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num())
						{
							const FClientPlayerView& P = Net->GetCachedPlayers()[SlotIdx];
							return FText::FromString(P.PlayerId == Net->GetLocalPlayerId()
								? FString::Printf(TEXT("%s (You)"), *P.PlayerName)
								: P.PlayerName);
						}
						return FText::GetEmpty();
					})
					.ColorAndOpacity_Lambda([this, SlotIdx]() -> FSlateColor
					{
						if (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num())
						{
							const bool bLocal = (Net->GetCachedPlayers()[SlotIdx].PlayerId == Net->GetLocalPlayerId());
							return FSlateColor(bLocal ? IceBrawlerUI::Palette::PolarBrass : IceBrawlerUI::Palette::FrostIvory);
						}
						return FSlateColor(IceBrawlerUI::Palette::FrostIvory);
					})
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Font(Theme.FontLight(11.0f))
					.Text_Lambda([this, SlotIdx]() -> FText
					{
						if (Net != nullptr && SlotIdx < Net->GetCachedPlayers().Num())
						{
							const FClientPlayerView& P = Net->GetCachedPlayers()[SlotIdx];
							const EAnimalChoice Eff = (P.PlayerId == Net->GetLocalPlayerId() && P.Animal == EAnimalChoice::None)
								? GetActiveLobbyChoice()
								: P.Animal;
							const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(Eff);
							return Info ? FText::FromString(Info->Name) : FText::FromString(TEXT("Choosing"));
						}
						return FText::GetEmpty();
					})
					.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
				]
			];
	}

	TSharedRef<SWidget> BuildLobbyScreen()
	{
		TSharedRef<SHorizontalBox> CardsRow = SNew(SHorizontalBox);
		const TArray<IceBrawlerUI::FAnimalRosterInfo>& Roster = IceBrawlerUI::GetAnimalRoster();
		for (int32 i = 0; i < Roster.Num() && i < 5; ++i)
		{
			CardsRow->AddSlot()
				.AutoWidth()
				.Padding(i < Roster.Num() - 1 ? FMargin(0.0f, 0.0f, 12.0f, 0.0f) : FMargin(0.0f))
				[
					BuildLobbyCard(Roster[i], i)
				];
		}

		TSharedRef<SVerticalBox> RosterRows = SNew(SVerticalBox);
		for (int32 i = 0; i < 5; ++i)
		{
			RosterRows->AddSlot().AutoHeight()[ BuildLobbyRosterLine(i) ];
		}

		// Edge-framed composition: Center-left 3D ice stage stays completely clear for the live 3D brawler!
		return SNew(SOverlay)
			.Visibility_Lambda([this]()
			{
				return IsPhase(EGameMatchPhase::Lobby) ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
			})

			// Right-Anchored Fighter Dossier & Launch Plate
			+ SOverlay::Slot()
			.HAlign(HAlign_Right)
			.VAlign(VAlign_Center)
			.Padding(FMargin(0.0f, 0.0f, 0.0f, 175.0f))
			[
				SNew(SScaleBox)
				.Stretch(EStretch::ScaleToFit)
				.StretchDirection(EStretchDirection::DownOnly)
				[
					SNew(SBox)
					.WidthOverride(344.0f)
					[
						SNew(SBorder)
						.BorderImage(&Theme.PlateGlassBrush)
						.Padding(FMargin(22.0f, 20.0f))
						[
							SNew(SVerticalBox)

							// Active Fighter Title & Status
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
								[
									SNew(SVerticalBox)
									+ SVerticalBox::Slot().AutoHeight()
									[
										SNew(STextBlock)
										.Font(Theme.FontDisplay(22.0f, 20))
										.Text_Lambda([this]() -> FText
										{
											const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(GetActiveLobbyChoice());
											return Info ? FText::FromString(Info->Name) : FText::FromString(TEXT("Polar Bear"));
										})
										.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
									]
									+ SVerticalBox::Slot().AutoHeight()
									[
										SNew(STextBlock)
										.Font(Theme.FontBody(11.0f, true, 60))
										.Text_Lambda([this]() -> FText
										{
											const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(GetActiveLobbyChoice());
											return Info ? FText::FromString(Info->Role) : FText::GetEmpty();
										})
										.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
									]
								]
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Font(Theme.FontNumeric(14.0f, 40))
									.Text_Lambda([this]() -> FText
									{
										const FClientPlayerView* Local = FindLocalPlayerView();
										return (Local && Local->Animal != EAnimalChoice::None)
											? FText::FromString(TEXT("LOCKED"))
											: FText::FromString(TEXT("READY"));
									})
									.ColorAndOpacity(IceBrawlerUI::Palette::StatusHealthy)
								]
							]

							// Concise Tactical Profile
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 12.0f)
							[
								SNew(STextBlock)
								.AutoWrapText(true)
								.Font(Theme.FontLight(11.0f))
								.Text_Lambda([this]() -> FText
								{
									const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(GetActiveLobbyChoice());
									return Info ? FText::FromString(Info->TacticalNote) : FText::GetEmpty();
								})
								.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
							]

							// Clean Stat Bars + Exact Multipliers
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SBorder)
								.BorderImage(&Theme.PlateSubBrush)
								.Padding(FMargin(12.0f, 10.0f))
								[
									SNew(SVerticalBox)
									+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 6.0f)[ BuildDossierStatRow(TEXT("FORCE"), 0) ]
									+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 6.0f)[ BuildDossierStatRow(TEXT("MASS"), 1) ]
									+ SVerticalBox::Slot().AutoHeight()[ BuildDossierStatRow(TEXT("SPEED"), 2) ]
								]
							]

							+ SVerticalBox::Slot().AutoHeight()
							[
								BuildHairline(14.0f, 10.0f)
							]

							// Roster Summary
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
							[
								RosterRows
							]

							// Primary Start + Leave Actions
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 10.0f, 0.0f)
								[
									SNew(SButton)
									.ButtonStyle(&Theme.BrassButtonStyle)
									.ClickMethod(EButtonClickMethod::MouseDown)
									.IsFocusable(false)
									.HAlign(HAlign_Center)
									.OnClicked_Lambda([this]()
									{
										if (Net != nullptr)
										{
											Net->SendSelectCharacter(GetActiveLobbyChoice());
											Net->SendForceStartMatch();
										}
										return FReply::Handled();
									})
									[
										SNew(STextBlock)
										.Font(Theme.FontBody(12.5f, true, 85))
										.Text(FText::FromString(TEXT("START MATCH")))
										.ColorAndOpacity(IceBrawlerUI::Palette::BrassInk)
									]
								]
								+ SHorizontalBox::Slot().AutoWidth()
								[
									SNew(SButton)
									.ButtonStyle(&Theme.DangerGhostButtonStyle)
									.ClickMethod(EButtonClickMethod::MouseDown)
									.IsFocusable(false)
									.OnClicked_Lambda([this]()
									{
										PendingLobbyChoice = EAnimalChoice::None;
										if (Net != nullptr) Net->DisconnectFromServer();
										return FReply::Handled();
									})
									[
										SNew(STextBlock)
										.Font(Theme.FontBody(11.0f, true, 70))
										.Text(FText::FromString(TEXT("LEAVE")))
										.ColorAndOpacity(IceBrawlerUI::Palette::StatusDanger)
									]
								]
							]
						]
					]
				]
			]

			// Bottom Dock: 5 Spacious Selectable Contender Cards
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Bottom)
			[
				SNew(SScaleBox)
				.Stretch(EStretch::ScaleToFit)
				.StretchDirection(EStretchDirection::DownOnly)
				[
					CardsRow
				]
			];
	}

	// =========================================================================
	// AREA 3 — IN-GAME COMBAT HUD (100% HitTestInvisible, Edge-Anchored)
	// =========================================================================
	TSharedRef<SWidget> BuildRoundDiamond(int32 RoundIdx)
	{
		return SNew(SBox)
			.WidthOverride(10.0f)
			.HeightOverride(10.0f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor_Lambda([this, RoundIdx]() -> FSlateColor
				{
					const int32 Cur = Net ? Net->GetCurrentRound() : 1;
					if (RoundIdx < Cur) return FSlateColor(IceBrawlerUI::Palette::PolarBrass);
					if (RoundIdx == Cur) return FSlateColor(IceBrawlerUI::Palette::FrostIvory);
					return FSlateColor(IceBrawlerUI::Palette::SlateTrack);
				})
			];
	}

	TSharedRef<SWidget> BuildFeedLine(int32 SlotIdx)
	{
		return SNew(SBox)
			.Visibility_Lambda([this, SlotIdx]()
			{
				return GetActiveFeedEntry(SlotIdx) != nullptr ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			.Padding(FMargin(0.0f, 0.0f, 0.0f, 5.0f))
			[
				SNew(SBorder)
				.BorderImage(&Theme.PlateSubBrush)
				.Padding(FMargin(10.0f, 5.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)
					[
						SNew(SBox).WidthOverride(14.0f).HeightOverride(14.0f)
						[
							SNew(SImage)
							.Image_Lambda([this, SlotIdx]() -> const FSlateBrush*
							{
								const FCombatFeedEntry* Entry = GetActiveFeedEntry(SlotIdx);
								return Entry ? GetFeedIconBrush(Entry->IconKind) : FCoreStyle::Get().GetBrush("WhiteBrush");
							})
							.ColorAndOpacity_Lambda([this, SlotIdx]() -> FSlateColor
							{
								const FCombatFeedEntry* Entry = GetActiveFeedEntry(SlotIdx);
								return Entry ? FSlateColor(Entry->Accent) : FSlateColor(IceBrawlerUI::Palette::FrostIvory);
							})
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Font(Theme.FontBody(10.5f, false))
						.Text_Lambda([this, SlotIdx]() -> FText
						{
							const FCombatFeedEntry* Entry = GetActiveFeedEntry(SlotIdx);
							return Entry ? FText::FromString(Entry->Message) : FText::GetEmpty();
						})
						.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
					]
				]
			];
	}

	TSharedRef<SWidget> BuildOpponentMiniStrip(int32 OpponentSlotIdx)
	{
		auto ResolveOpponent = [this, OpponentSlotIdx]() -> const FClientPlayerView*
		{
			if (Net == nullptr) return nullptr;
			const int32 LocalId = Net->GetLocalPlayerId();
			int32 Seen = 0;
			for (const FClientPlayerView& P : Net->GetCachedPlayers())
			{
				if (P.PlayerId != LocalId)
				{
					if (Seen == OpponentSlotIdx)
					{
						return &P;
					}
					++Seen;
				}
			}
			return nullptr;
		};

		return SNew(SBox)
			.Visibility_Lambda([ResolveOpponent]()
			{
				return ResolveOpponent() != nullptr ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			.WidthOverride(176.0f)
			.Padding(FMargin(0.0f, 0.0f, 0.0f, 5.0f))
			[
				SNew(SBorder)
				.BorderImage(&Theme.PlateSubBrush)
				.Padding(FMargin(10.0f, 6.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Font(Theme.FontBody(10.5f, true))
							.Text_Lambda([ResolveOpponent]() -> FText
							{
								const FClientPlayerView* P = ResolveOpponent();
								return P ? FText::FromString(P->PlayerName.Left(12)) : FText::GetEmpty();
							})
							.ColorAndOpacity_Lambda([ResolveOpponent]() -> FSlateColor
							{
								const FClientPlayerView* P = ResolveOpponent();
								const bool bDead = (P == nullptr || P->bIsEliminated);
								return FSlateColor(bDead ? IceBrawlerUI::Palette::SlateAsh : IceBrawlerUI::Palette::FrostIvory);
							})
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Font(Theme.FontNumeric(13.0f, 20))
							.Text_Lambda([ResolveOpponent]() -> FText
							{
								const FClientPlayerView* P = ResolveOpponent();
								if (!P) return FText::GetEmpty();
								return P->bIsEliminated
									? FText::FromString(TEXT("KO"))
									: FText::FromString(FString::Printf(TEXT("%d PTS"), P->TotalScore));
							})
							.ColorAndOpacity_Lambda([ResolveOpponent]() -> FSlateColor
							{
								const FClientPlayerView* P = ResolveOpponent();
								return FSlateColor((P && P->bIsEliminated)
									? IceBrawlerUI::Palette::StatusDanger
									: IceBrawlerUI::Palette::PolarBrass);
							})
						]
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SBox).HeightOverride(4.0f)
						[
							SNew(SOverlay)
							+ SOverlay::Slot()
							[
								SNew(SBorder)
								.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.BorderBackgroundColor(IceBrawlerUI::Palette::SlateTrack)
							]
							+ SOverlay::Slot().HAlign(HAlign_Left)
							[
								SNew(SBox)
								.WidthOverride_Lambda([ResolveOpponent]() -> FOptionalSize
								{
									const FClientPlayerView* P = ResolveOpponent();
									const float Ratio = (P && !P->bIsEliminated) ? FMath::Clamp(P->Health / 100.0f, 0.0f, 1.0f) : 0.0f;
									return FOptionalSize(156.0f * Ratio);
								})
								[
									SNew(SBorder)
									.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
									.BorderBackgroundColor_Lambda([ResolveOpponent]() -> FSlateColor
									{
										const FClientPlayerView* P = ResolveOpponent();
										return P ? FSlateColor(IceBrawlerUI::GetHealthColor(P->Health)) : FSlateColor(IceBrawlerUI::Palette::SlateAsh);
									})
								]
							]
						]
					]
				]
			];
	}

	TSharedRef<SWidget> BuildPlayingTopOverlay()
	{
		TSharedRef<SVerticalBox> FeedStack = SNew(SVerticalBox);
		for (int32 i = 0; i < 3; ++i)
		{
			FeedStack->AddSlot().AutoHeight()[ BuildFeedLine(i) ];
		}

		TSharedRef<SVerticalBox> OpponentStack = SNew(SVerticalBox);
		for (int32 i = 0; i < 4; ++i)
		{
			OpponentStack->AddSlot().AutoHeight()[ BuildOpponentMiniStrip(i) ];
		}

		return SNew(SBox)
			.Visibility_Lambda([this]()
			{
				return IsPhase(EGameMatchPhase::Playing) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			[
				SNew(SOverlay)

				// Top-Left: Round Progression & Combat Feed
				+ SOverlay::Slot()
				.HAlign(HAlign_Left)
				.VAlign(VAlign_Top)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 10.0f)
					[
						SNew(SBorder)
						.BorderImage(&Theme.PlateSubBrush)
						.Padding(FMargin(14.0f, 8.0f))
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 12.0f, 0.0f)
							[
								SNew(STextBlock)
								.Font(Theme.FontDisplay(13.0f, 40))
								.Text_Lambda([this]() -> FText
								{
									return FText::FromString(FString::Printf(TEXT("ROUND %d"), Net ? Net->GetCurrentRound() : 1));
								})
								.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 4.0f, 0.0f)[ BuildRoundDiamond(1) ]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 4.0f, 0.0f)[ BuildRoundDiamond(2) ]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 12.0f, 0.0f)[ BuildRoundDiamond(3) ]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Font(Theme.FontNumeric(14.0f, 30))
								.Text_Lambda([this]() -> FText
								{
									return FText::FromString(FString::Printf(TEXT("%d ALIVE"), Net ? Net->GetActivePlayerCount() : 0));
								})
								.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
							]
						]
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						FeedStack
					]
				]

				// Top-Center: Match Clock + Timed Event Banner
				+ SOverlay::Slot()
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Top)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(SBorder)
						.BorderImage(&Theme.PlateSubBrush)
						.Padding(FMargin(22.0f, 6.0f))
						[
							SNew(STextBlock)
							.Font(Theme.FontNumeric(26.0f, 40))
							.Text_Lambda([this]() -> FText
							{
								const int32 TotalSec = Net ? FMath::Max(0, FMath::FloorToInt(Net->GetRemainingTimeSec())) : 0;
								return FText::FromString(FString::Printf(TEXT("%02d:%02d"), TotalSec / 60, TotalSec % 60));
							})
							.ColorAndOpacity_Lambda([this]() -> FSlateColor
							{
								const float Rem = Net ? Net->GetRemainingTimeSec() : 99.0f;
								return FSlateColor(Rem <= 15.0f ? IceBrawlerUI::Palette::StatusDanger : IceBrawlerUI::Palette::FrostIvory);
							})
						]
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 12.0f, 0.0f, 0.0f)
					[
						SNew(SBorder)
						.Visibility_Lambda([this]()
						{
							return (!BannerTitle.IsEmpty() && FPlatformTime::Seconds() < BannerExpireSec)
								? EVisibility::HitTestInvisible : EVisibility::Collapsed;
						})
						.BorderImage_Lambda([this]() -> const FSlateBrush*
						{
							return bBannerCrimson
								? FCoreStyle::Get().GetBrush("WhiteBrush")
								: &Theme.PlateGoldActiveBrush;
						})
						.BorderBackgroundColor_Lambda([this]() -> FSlateColor
						{
							return FSlateColor(bBannerCrimson ? IceBrawlerUI::Palette::AlertBg : FLinearColor::White);
						})
						.Padding(FMargin(28.0f, 12.0f))
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
							[
								SNew(STextBlock)
								.Font(Theme.FontDisplay(22.0f, 60))
								.Text_Lambda([this]() -> FText { return FText::FromString(BannerTitle); })
								.ColorAndOpacity_Lambda([this]() -> FSlateColor
								{
									return FSlateColor(bBannerCrimson ? IceBrawlerUI::Palette::StatusDanger : IceBrawlerUI::Palette::PolarBrassBright);
								})
							]
							+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 3.0f, 0.0f, 0.0f)
							[
								SNew(STextBlock)
								.Font(Theme.FontLight(11.5f))
								.Text_Lambda([this]() -> FText { return FText::FromString(BannerSubtitle); })
								.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
							]
						]
					]
				]

				// Top-Right: Ping & Opponents
				+ SOverlay::Slot()
				.HAlign(HAlign_Right)
				.VAlign(VAlign_Top)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[
						SNew(SBorder)
						.BorderImage(&Theme.PlateSubBrush)
						.Padding(FMargin(12.0f, 6.0f))
						[
							SNew(STextBlock)
							.Font(Theme.FontNumeric(14.0f, 30))
							.Text_Lambda([this]() -> FText
							{
								return FText::FromString(FString::Printf(TEXT("%.0f MS"), Net ? Net->GetNetStats().AverageLatencyMs : 0.0f));
							})
							.ColorAndOpacity_Lambda([this]() -> FSlateColor
							{
								const float Ms = Net ? Net->GetNetStats().AverageLatencyMs : 0.0f;
								if (Ms <= 75.0f)  return FSlateColor(IceBrawlerUI::Palette::StatusHealthy);
								if (Ms <= 140.0f) return FSlateColor(IceBrawlerUI::Palette::StatusWarn);
								return FSlateColor(IceBrawlerUI::Palette::StatusDanger);
							})
						]
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[
						OpponentStack
					]
				]
			];
	}

	TSharedRef<SWidget> BuildKeycapHint(const TCHAR* KeyText, const TCHAR* ActionText)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 5.0f, 0.0f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(IceBrawlerUI::Palette::SlateTrack)
				.Padding(FMargin(6.0f, 2.0f))
				[
					SNew(STextBlock)
					.Font(Theme.FontBody(9.5f, true, 40))
					.Text(FText::FromString(KeyText))
					.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Font(Theme.FontLight(10.0f))
				.Text(FText::FromString(ActionText))
				.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
			];
	}

	TSharedRef<SWidget> BuildPlayingBottomHUD()
	{
		return SNew(SHorizontalBox)
			.Visibility_Lambda([this]()
			{
				return IsPhase(EGameMatchPhase::Playing) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})

			// Bottom-Left: Fighter Vitals Plate
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
			[
				SNew(SBox).WidthOverride(368.0f)
				[
					SNew(SBorder)
					.BorderImage(&Theme.PlateGlassBrush)
					.Padding(FMargin(14.0f, 12.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 12.0f, 0.0f)
						[
							SNew(SBox).WidthOverride(58.0f).HeightOverride(58.0f)
							[
								SNew(SBorder)
								.BorderImage(&Theme.PlateSubBrush)
								.Padding(2.0f)
								[
									SNew(SImage)
									.Image_Lambda([this]() -> const FSlateBrush*
									{
										const FClientPlayerView* Local = FindLocalPlayerView();
										return SafePortraitBrush(Local ? Local->Animal : EAnimalChoice::PolarBear);
									})
								]
							]
						]
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Bottom)
								[
									SNew(STextBlock)
									.Font(Theme.FontDisplay(15.0f, 20))
									.Text_Lambda([this]() -> FText
									{
										const FClientPlayerView* Local = FindLocalPlayerView();
										const IceBrawlerUI::FAnimalRosterInfo* Info = Local ? IceBrawlerUI::FindAnimalInfo(Local->Animal) : nullptr;
										return Info ? FText::FromString(Info->Name) : FText::FromString(TEXT("Contender"));
									})
									.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
								]
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
								[
									SNew(STextBlock)
									.Font(Theme.FontNumeric(19.0f, 30))
									.Text_Lambda([this]() -> FText
									{
										const FClientPlayerView* Local = FindLocalPlayerView();
										return FText::FromString(FString::Printf(TEXT("%d PTS"), Local ? Local->TotalScore : 0));
									})
									.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
								]
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)
							[
								SNew(SBox).HeightOverride(11.0f)
								[
									SNew(SOverlay)
									+ SOverlay::Slot()
									[
										SNew(SBorder)
										.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
										.BorderBackgroundColor(IceBrawlerUI::Palette::SlateTrack)
									]
									+ SOverlay::Slot().HAlign(HAlign_Left)
									[
										SNew(SBox)
										.WidthOverride_Lambda([this]() -> FOptionalSize
										{
											const FClientPlayerView* Local = FindLocalPlayerView();
											const float Ratio = (Local && !Local->bIsEliminated) ? FMath::Clamp(Local->Health / 100.0f, 0.0f, 1.0f) : 0.0f;
											return FOptionalSize(266.0f * Ratio);
										})
										[
											SNew(SBorder)
											.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
											.BorderBackgroundColor_Lambda([this]() -> FSlateColor
											{
												const FClientPlayerView* Local = FindLocalPlayerView();
												return FSlateColor(Local ? IceBrawlerUI::GetHealthColor(Local->Health) : IceBrawlerUI::Palette::SlateAsh);
											})
										]
									]
								]
							]
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)
								[
									SNew(STextBlock)
									.Font(Theme.FontNumeric(14.0f, 20))
									.Text_Lambda([this]() -> FText
									{
										const FClientPlayerView* Local = FindLocalPlayerView();
										if (Local == nullptr) return FText::FromString(TEXT("100 HP"));
										return Local->bIsEliminated
											? FText::FromString(TEXT("ELIMINATED"))
											: FText::FromString(FString::Printf(TEXT("%d HP"), Local->Health));
									})
									.ColorAndOpacity_Lambda([this]() -> FSlateColor
									{
										const FClientPlayerView* Local = FindLocalPlayerView();
										return FSlateColor(Local ? IceBrawlerUI::GetHealthColor(Local->Health) : IceBrawlerUI::Palette::FrostIvory);
									})
								]
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Font(Theme.FontLight(10.5f))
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
										return FText::FromString(TEXT("Ready"));
									})
									.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
								]
								+ SHorizontalBox::Slot().FillWidth(1.0f)[ SNew(SSpacer) ]
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Visibility_Lambda([this]()
									{
										const FClientPlayerView* Local = FindLocalPlayerView();
										return (Local != nullptr && !Local->bIsEliminated && Local->Health <= 30)
											? EVisibility::HitTestInvisible : EVisibility::Collapsed;
									})
									.Font(Theme.FontBody(9.5f, true, 80))
									.Text(FText::FromString(TEXT("LOW BALANCE")))
									.ColorAndOpacity(IceBrawlerUI::Palette::StatusDanger)
								]
							]
						]
					]
				]
			]

			+ SHorizontalBox::Slot().FillWidth(1.0f)[ SNew(SSpacer) ]

			// Bottom-Right: Understated Keycap Legend
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
			[
				SNew(SScaleBox)
				.Stretch(EStretch::ScaleToFit)
				.StretchDirection(EStretchDirection::DownOnly)
				[
					SNew(SBorder)
					.BorderImage(&Theme.PlateSubBrush)
					.Padding(FMargin(14.0f, 8.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 11.0f, 0.0f)[ BuildKeycapHint(TEXT("WASD"), TEXT("Move")) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 11.0f, 0.0f)[ BuildKeycapHint(TEXT("SHIFT"), TEXT("Sprint")) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 11.0f, 0.0f)[ BuildKeycapHint(TEXT("SPACE"), TEXT("Jump")) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 11.0f, 0.0f)[ BuildKeycapHint(TEXT("LMB"), TEXT("Punch")) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 11.0f, 0.0f)[ BuildKeycapHint(TEXT("RMB"), TEXT("Kick")) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 11.0f, 0.0f)[ BuildKeycapHint(TEXT("Q"), TEXT("Guard")) ]
						+ SHorizontalBox::Slot().AutoWidth()[ BuildKeycapHint(TEXT("E"), TEXT("Dodge")) ]
					]
				]
			];
	}

	// =========================================================================
	// AREA 4A — ROUND RESULTS & FINAL CHAMPIONSHIP PODIUM
	// =========================================================================
	TSharedRef<SWidget> BuildStandingsRow(int32 RowIdx)
	{
		auto ResolveRow = [this, RowIdx](FClientPlayerView& OutView) -> bool
		{
			TArray<FClientPlayerView> Sorted = BuildSortedStandings();
			if (RowIdx < Sorted.Num())
			{
				OutView = Sorted[RowIdx];
				return true;
			}
			return false;
		};

		return SNew(SBox)
			.Visibility_Lambda([ResolveRow]()
			{
				FClientPlayerView Dummy{};
				return ResolveRow(Dummy) ? EVisibility::Visible : EVisibility::Collapsed;
			})
			.Padding(FMargin(0.0f, 0.0f, 0.0f, 7.0f))
			[
				SNew(SBorder)
				.BorderImage_Lambda([this, ResolveRow]() -> const FSlateBrush*
				{
					FClientPlayerView View{};
					if (ResolveRow(View) && Net && View.PlayerId == Net->GetLocalPlayerId())
					{
						return &Theme.PlateGoldActiveBrush;
					}
					return &Theme.PlateSubBrush;
				})
				.Padding(FMargin(14.0f, 9.0f))
				[
					SNew(SHorizontalBox)

					// Rank numeral
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 14.0f, 0.0f)
					[
						SNew(SBox).WidthOverride(34.0f)
						[
							SNew(STextBlock)
							.Font(Theme.FontNumeric(20.0f, 20))
							.Text_Lambda([ResolveRow, RowIdx]() -> FText
							{
								FClientPlayerView View{};
								const int32 Place = (ResolveRow(View) && View.Placement > 0) ? View.Placement : (RowIdx + 1);
								return FText::FromString(FString::Printf(TEXT("#%d"), Place));
							})
							.ColorAndOpacity_Lambda([RowIdx]() -> FSlateColor
							{
								return FSlateColor(RowIdx == 0 ? IceBrawlerUI::Palette::PolarBrassBright : IceBrawlerUI::Palette::FrostIvory);
							})
						]
					]

					// Portrait Thumb
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 12.0f, 0.0f)
					[
						SNew(SBox).WidthOverride(36.0f).HeightOverride(36.0f)
						[
							SNew(SImage)
							.Image_Lambda([this, ResolveRow]() -> const FSlateBrush*
							{
								FClientPlayerView View{};
								return SafePortraitBrush(ResolveRow(View) ? View.Animal : EAnimalChoice::PolarBear);
							})
						]
					]

					// Player Name + Animal
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Font(Theme.FontBody(13.0f, true))
							.Text_Lambda([this, ResolveRow]() -> FText
							{
								FClientPlayerView View{};
								if (!ResolveRow(View)) return FText::GetEmpty();
								return (Net && View.PlayerId == Net->GetLocalPlayerId())
									? FText::FromString(FString::Printf(TEXT("%s (You)"), *View.PlayerName))
									: FText::FromString(View.PlayerName);
							})
							.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Font(Theme.FontLight(10.0f))
							.Text_Lambda([ResolveRow]() -> FText
							{
								FClientPlayerView View{};
								if (ResolveRow(View))
								{
									if (const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(View.Animal))
									{
										return FText::FromString(Info->Name);
									}
								}
								return FText::FromString(TEXT("Contender"));
							})
							.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
						]
					]

					// Remaining HP
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 22.0f, 0.0f)
					[
						SNew(SBox).WidthOverride(64.0f)
						[
							SNew(STextBlock)
							.Font(Theme.FontNumeric(15.0f, 20))
							.Text_Lambda([ResolveRow]() -> FText
							{
								FClientPlayerView View{};
								if (!ResolveRow(View)) return FText::GetEmpty();
								return (View.bIsEliminated || View.Health <= 0)
									? FText::FromString(TEXT("KO"))
									: FText::FromString(FString::Printf(TEXT("%d HP"), View.Health));
							})
							.ColorAndOpacity_Lambda([ResolveRow]() -> FSlateColor
							{
								FClientPlayerView View{};
								if (ResolveRow(View) && !View.bIsEliminated && View.Health > 0)
								{
									return FSlateColor(IceBrawlerUI::GetHealthColor(View.Health));
								}
								return FSlateColor(IceBrawlerUI::Palette::StatusDanger);
							})
						]
					]

					// Round Points Awarded
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 22.0f, 0.0f)
					[
						SNew(SBox).WidthOverride(70.0f)
						[
							SNew(STextBlock)
							.Font(Theme.FontNumeric(16.0f, 20))
							.Text_Lambda([ResolveRow]() -> FText
							{
								FClientPlayerView View{};
								if (!ResolveRow(View)) return FText::GetEmpty();
								return FText::FromString(FString::Printf(TEXT("+%d"), View.PointsAwarded));
							})
							.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
						]
					]

					// Cumulative Score
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBox).WidthOverride(68.0f)
						[
							SNew(STextBlock)
							.Justification(ETextJustify::Right)
							.Font(Theme.FontNumeric(20.0f, 20))
							.Text_Lambda([ResolveRow]() -> FText
							{
								FClientPlayerView View{};
								if (!ResolveRow(View)) return FText::GetEmpty();
								return FText::FromString(FString::Printf(TEXT("%d"), View.TotalScore));
							})
							.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
						]
					]
				]
			];
	}

	TSharedRef<SWidget> BuildResultsScreen()
	{
		auto ResolveChampion = [this](FClientPlayerView& OutChamp) -> bool
		{
			TArray<FClientPlayerView> Sorted = BuildSortedStandings();
			if (Sorted.Num() == 0) return false;
			if (LastWinnerId != 0)
			{
				for (const FClientPlayerView& P : Sorted)
				{
					if (P.PlayerId == LastWinnerId)
					{
						OutChamp = P;
						return true;
					}
				}
			}
			OutChamp = Sorted[0];
			return true;
		};

		TSharedRef<SVerticalBox> StandingsRows = SNew(SVerticalBox);
		for (int32 i = 0; i < 5; ++i)
		{
			StandingsRows->AddSlot().AutoHeight()[ BuildStandingsRow(i) ];
		}

		return SNew(SScaleBox)
			.Visibility_Lambda([this]()
			{
				return (IsPhase(EGameMatchPhase::RoundResults) || IsPhase(EGameMatchPhase::FinalResults))
					? EVisibility::Visible : EVisibility::Collapsed;
			})
			.Stretch(EStretch::ScaleToFit)
			.StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SBox)
				.WidthOverride(740.0f)
				[
					SNew(SBorder)
					.BorderImage(&Theme.PlateGlassBrush)
					.Padding(FMargin(28.0f, 24.0f))
					[
						SNew(SVerticalBox)

						// Header
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 16.0f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 12.0f, 0.0f)
							[
								SNew(SBox).WidthOverride(26.0f).HeightOverride(26.0f)
								[
									SNew(SImage)
									.Image(Theme.bHasIconCrown ? &Theme.IconCrownBrush : FCoreStyle::Get().GetBrush("WhiteBrush"))
									.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
								]
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Font(Theme.FontDisplay(24.0f, 40))
								.Text_Lambda([this]() -> FText
								{
									if (IsPhase(EGameMatchPhase::FinalResults) || bLastResultsFinal)
									{
										return FText::FromString(TEXT("TOURNAMENT CHAMPION"));
									}
									return FText::FromString(FString::Printf(TEXT("ROUND %d STANDINGS"), Net ? Net->GetCurrentRound() : 1));
								})
								.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Font(Theme.FontNumeric(24.0f, 30))
								.Text_Lambda([this]() -> FText
								{
									if (IsPhase(EGameMatchPhase::FinalResults))
									{
										return FText::FromString(TEXT("FINAL PODIUM"));
									}
									return FText::FromString(FString::Printf(TEXT("NEXT %.0FS"), Net ? FMath::Max(0.0f, Net->GetRemainingTimeSec()) : 0.0f));
								})
								.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
							]
						]

						// Champion Spotlight Card
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 18.0f)
						[
							SNew(SBorder)
							.BorderImage(&Theme.PlateGoldActiveBrush)
							.Padding(FMargin(18.0f, 14.0f))
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 16.0f, 0.0f)
								[
									SNew(SBox).WidthOverride(68.0f).HeightOverride(68.0f)
									[
										SNew(SImage)
										.Image_Lambda([this, ResolveChampion]() -> const FSlateBrush*
										{
											FClientPlayerView Champ{};
											return SafePortraitBrush(ResolveChampion(Champ) ? Champ.Animal : EAnimalChoice::PolarBear);
										})
									]
								]
								+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
								[
									SNew(SVerticalBox)
									+ SVerticalBox::Slot().AutoHeight()
									[
										SNew(STextBlock)
										.Font(Theme.FontBody(10.0f, true, 100))
										.Text_Lambda([this]() -> FText
										{
											return (IsPhase(EGameMatchPhase::FinalResults) || bLastResultsFinal)
												? FText::FromString(TEXT("CROWNED CHAMPION OF THE ICEBERG"))
												: FText::FromString(TEXT("ROUND LEADER"));
										})
										.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
									]
									+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 2.0f)
									[
										SNew(STextBlock)
										.Font(Theme.FontDisplay(22.0f, 20))
										.Text_Lambda([ResolveChampion]() -> FText
										{
											FClientPlayerView Champ{};
											return ResolveChampion(Champ)
												? FText::FromString(Champ.PlayerName)
												: FText::FromString(TEXT("Awaiting Results"));
										})
										.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
									]
									+ SVerticalBox::Slot().AutoHeight()
									[
										SNew(STextBlock)
										.Font(Theme.FontLight(11.5f))
										.Text_Lambda([ResolveChampion]() -> FText
										{
											FClientPlayerView Champ{};
											if (ResolveChampion(Champ))
											{
												if (const IceBrawlerUI::FAnimalRosterInfo* Info = IceBrawlerUI::FindAnimalInfo(Champ.Animal))
												{
													return FText::FromString(Info->Name);
												}
											}
											return FText::GetEmpty();
										})
										.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
									]
								]
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[
									SNew(SVerticalBox)
									+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
									[
										SNew(STextBlock)
										.Font(Theme.FontBody(9.5f, true, 90))
										.Text(FText::FromString(TEXT("TOTAL SCORE")))
										.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
									]
									+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
									[
										SNew(STextBlock)
										.Font(Theme.FontNumeric(34.0f, 20))
										.Text_Lambda([ResolveChampion]() -> FText
										{
											FClientPlayerView Champ{};
											return ResolveChampion(Champ)
												? FText::FromString(FString::Printf(TEXT("%d"), Champ.TotalScore))
												: FText::FromString(TEXT("0"));
										})
										.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrassBright)
									]
								]
							]
						]

						// Column Header
						+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(14.0f, 0.0f, 14.0f, 7.0f))
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 14.0f, 0.0f)
							[
								SNew(SBox).WidthOverride(34.0f)
								[
									SNew(STextBlock).Font(Theme.FontBody(9.5f, true, 80)).Text(FText::FromString(TEXT("RANK"))).ColorAndOpacity(IceBrawlerUI::Palette::SlateAsh)
								]
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f)
							[
								SNew(STextBlock).Font(Theme.FontBody(9.5f, true, 80)).Text(FText::FromString(TEXT("CONTENDER"))).ColorAndOpacity(IceBrawlerUI::Palette::SlateAsh)
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 22.0f, 0.0f)
							[
								SNew(SBox).WidthOverride(64.0f)
								[
									SNew(STextBlock).Font(Theme.FontBody(9.5f, true, 80)).Text(FText::FromString(TEXT("VITALS"))).ColorAndOpacity(IceBrawlerUI::Palette::SlateAsh)
								]
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 22.0f, 0.0f)
							[
								SNew(SBox).WidthOverride(70.0f)
								[
									SNew(STextBlock).Font(Theme.FontBody(9.5f, true, 80)).Text(FText::FromString(TEXT("ROUND"))).ColorAndOpacity(IceBrawlerUI::Palette::SlateAsh)
								]
							]
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SNew(SBox).WidthOverride(68.0f)
								[
									SNew(STextBlock).Justification(ETextJustify::Right).Font(Theme.FontBody(9.5f, true, 80)).Text(FText::FromString(TEXT("TOTAL"))).ColorAndOpacity(IceBrawlerUI::Palette::SlateAsh)
								]
							]
						]

						+ SVerticalBox::Slot().AutoHeight()
						[
							StandingsRows
						]

						// Actions Footer
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 14.0f, 0.0f, 0.0f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Font(Theme.FontLight(11.0f))
								.Text_Lambda([this]() -> FText
								{
									return IsPhase(EGameMatchPhase::FinalResults)
										? FText::FromString(TEXT("Tournament concluded. Queue a fresh match or return to menu."))
										: FText::FromString(TEXT("Next round begins automatically when the intermission ends."));
								})
								.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)
							[
								SNew(SButton)
								.Visibility_Lambda([this]()
								{
									return IsPhase(EGameMatchPhase::FinalResults) ? EVisibility::Visible : EVisibility::Collapsed;
								})
								.ButtonStyle(&Theme.BrassButtonStyle)
								.OnClicked_Lambda([this]()
								{
									TriggerReplayLastMode();
									return FReply::Handled();
								})
								[
									SNew(STextBlock)
									.Font(Theme.FontBody(12.0f, true, 80))
									.Text(FText::FromString(TEXT("PLAY AGAIN")))
									.ColorAndOpacity(IceBrawlerUI::Palette::BrassInk)
								]
							]
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SNew(SButton)
								.ButtonStyle(&Theme.SlateButtonStyle)
								.OnClicked_Lambda([this]()
								{
									LastRankedResults.Reset();
									if (Net != nullptr) Net->DisconnectFromServer();
									return FReply::Handled();
								})
								[
									SNew(STextBlock)
									.Font(Theme.FontBody(12.0f, true, 80))
									.Text(FText::FromString(TEXT("MAIN MENU")))
									.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
								]
							]
						]
					]
				]
			];
	}

	// =========================================================================
	// AREA 4B — MATCH FAILED
	// =========================================================================
	TSharedRef<SWidget> BuildMatchFailedScreen()
	{
		return SNew(SScaleBox)
			.Visibility_Lambda([this]()
			{
				return IsPhase(EGameMatchPhase::MatchFailed) ? EVisibility::Visible : EVisibility::Collapsed;
			})
			.Stretch(EStretch::ScaleToFit)
			.StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SBox)
				.WidthOverride(480.0f)
				[
					SNew(SBorder)
					.BorderImage(&Theme.PlateGlassBrush)
					.Padding(FMargin(28.0f, 24.0f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 12.0f, 0.0f)
							[
								SNew(SBox).WidthOverride(24.0f).HeightOverride(24.0f)
								[
									SNew(SImage)
									.Image(Theme.bHasIconSkull ? &Theme.IconSkullBrush : FCoreStyle::Get().GetBrush("WhiteBrush"))
									.ColorAndOpacity(IceBrawlerUI::Palette::StatusDanger)
								]
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Font(Theme.FontDisplay(22.0f, 40))
								.Text(FText::FromString(TEXT("MATCH INTERRUPTED")))
								.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
							]
						]

						+ SVerticalBox::Slot().AutoHeight()
						[
							BuildHairline(14.0f, 14.0f, -1.0f, IceBrawlerUI::Palette::StatusDanger)
						]

						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 22.0f)
						[
							SNew(STextBlock)
							.AutoWrapText(true)
							.Font(Theme.FontLight(12.0f))
							.Text_Lambda([this]() -> FText
							{
								if (Net != nullptr && !Net->GetLastErrorMessage().IsEmpty())
								{
									return FText::FromString(Net->GetLastErrorMessage());
								}
								return FText::FromString(TEXT("All contenders left the arena or the server terminated the session."));
							})
							.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
						]

						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 10.0f, 0.0f)
							[
								SNew(SButton)
								.ButtonStyle(&Theme.BrassButtonStyle)
								.HAlign(HAlign_Center)
								.OnClicked_Lambda([this]()
								{
									TriggerReplayLastMode();
									return FReply::Handled();
								})
								[
									SNew(STextBlock)
									.Font(Theme.FontBody(12.0f, true, 80))
									.Text(FText::FromString(TEXT("RETRY")))
									.ColorAndOpacity(IceBrawlerUI::Palette::BrassInk)
								]
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f)
							[
								SNew(SButton)
								.ButtonStyle(&Theme.SlateButtonStyle)
								.HAlign(HAlign_Center)
								.OnClicked_Lambda([this]()
								{
									if (Net != nullptr) Net->DisconnectFromServer();
									return FReply::Handled();
								})
								[
									SNew(STextBlock)
									.Font(Theme.FontBody(12.0f, true, 80))
									.Text(FText::FromString(TEXT("MAIN MENU")))
									.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
								]
							]
						]
					]
				]
			];
	}

	IceBrawlerUI::FIceBrawlerUITheme Theme;
	UCustomNetSubsystem* Net = nullptr;
	APlayerController* PC = nullptr;
	TSharedPtr<SEditableTextBox> IpTextBox;
	TSharedPtr<SEditableTextBox> NameTextBox;
	TSharedPtr<SButton> LobbyCardButtons[5];
	EAnimalChoice PendingLobbyChoice = EAnimalChoice::None;

	bool bLastWasSolo = false;
	FString LastServerIp = TEXT("127.0.0.1");
	FString LastPlayerName = TEXT("GlacierOne");

	TArray<FCombatFeedEntry> CombatFeed;
	FString BannerTitle;
	FString BannerSubtitle;
	double BannerExpireSec = 0.0;
	bool bBannerCrimson = false;

	bool bLastResultsFinal = false;
	int32 LastWinnerId = 0;
	TArray<FClientPlayerView> LastRankedResults;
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
		Net->OnRoundOrMatchEnded.AddDynamic(this, &AIceBrawlerHUD::HandleRoundOrMatchEnded);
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
		Net->OnRoundOrMatchEnded.RemoveDynamic(this, &AIceBrawlerHUD::HandleRoundOrMatchEnded);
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

void AIceBrawlerHUD::HandleRoundOrMatchEnded(bool bIsFinalMatch, int32 WinnerPlayerId, const TArray<FClientPlayerView>& RankedEntries)
{
	if (RootWidget.IsValid())
	{
		RootWidget->NotifyRoundOrMatchEnded(bIsFinalMatch, WinnerPlayerId, RankedEntries);
	}
	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->SetInputMode(FInputModeGameAndUI());
		PC->bShowMouseCursor = true;
	}
}

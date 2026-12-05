#include "UI/FrontEnd/SIceLoadingScreen.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "UI/FrontEnd/IceFrontEndWidgets.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float LoadingBarWidth = 760.0f;
	static FSlateRoundedBoxBrush GLoadingTrackBrush(FLinearColor(0.015f, 0.042f, 0.090f, 0.90f), 5.0f, IceBrawlerUI::Palette::IceEdge, 1.0f);
}

void SIceLoadingScreen::Construct(const FArguments& InArgs)
{
	Theme = InArgs._Theme;
	PreloadProgressAttr = InArgs._PreloadProgress;
	OnFinishedDelegate = InArgs._OnFinished;

	SetCanTick(true);

	TArray<FSlateGradientStop> BottomDarkStops;
	BottomDarkStops.Add(FSlateGradientStop(FVector2D(0.0f, 0.0f), FLinearColor(0.010f, 0.026f, 0.058f, 0.12f)));
	BottomDarkStops.Add(FSlateGradientStop(FVector2D(0.0f, 0.56f), FLinearColor(0.010f, 0.026f, 0.058f, 0.25f)));
	BottomDarkStops.Add(FSlateGradientStop(FVector2D(0.0f, 0.80f), FLinearColor(0.010f, 0.026f, 0.058f, 0.72f)));
	BottomDarkStops.Add(FSlateGradientStop(FVector2D(0.0f, 1.00f), FLinearColor(0.008f, 0.020f, 0.048f, 0.94f)));

	TArray<FSlateGradientStop> BarFillStops;
	BarFillStops.Add(FSlateGradientStop(FVector2D(0.0f, 0.0f), IceBrawlerUI::Palette::ToggleOn));
	BarFillStops.Add(FSlateGradientStop(FVector2D(0.70f, 0.0f), IceBrawlerUI::Palette::IceGlow));
	BarFillStops.Add(FSlateGradientStop(FVector2D(1.00f, 0.0f), IceBrawlerUI::Palette::FrostIvory));

	TArray<FSlateGradientStop> ShimmerStops;
	ShimmerStops.Add(FSlateGradientStop(FVector2D(0.0f, 0.0f), FLinearColor(1.0f, 1.0f, 1.0f, 0.0f)));
	ShimmerStops.Add(FSlateGradientStop(FVector2D(0.5f, 0.0f), FLinearColor(1.0f, 1.0f, 1.0f, 0.55f)));
	ShimmerStops.Add(FSlateGradientStop(FVector2D(1.0f, 0.0f), FLinearColor(1.0f, 1.0f, 1.0f, 0.0f)));

	TSharedRef<SWidget> BackdropLayer = (Theme != nullptr && Theme->bHasLoadingBackdrop)
		? StaticCastSharedRef<SWidget>(
			SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFill)
			[
				SNew(SImage)
				.Image(&Theme->LoadingBackdropBrush)
			])
		: StaticCastSharedRef<SWidget>(
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(IceBrawlerUI::Palette::NavyDeep));

	FSlateFontInfo HeroIcebergFont = Theme ? Theme->FontDisplay(96.0f, 90) : FCoreStyle::GetDefaultFontStyle("Bold", 96.0f);
	HeroIcebergFont.OutlineSettings.OutlineSize = 2;
	HeroIcebergFont.OutlineSettings.OutlineColor = FLinearColor(0.010f, 0.026f, 0.058f, 0.90f);

	FSlateFontInfo HeroBrawlerFont = Theme ? Theme->FontDisplay(96.0f, 90) : FCoreStyle::GetDefaultFontStyle("Bold", 96.0f);
	HeroBrawlerFont.OutlineSettings.OutlineSize = 2;
	HeroBrawlerFont.OutlineSettings.OutlineColor = FLinearColor(0.010f, 0.026f, 0.058f, 0.90f);

	ChildSlot
	[
		SNew(SOverlay)
		.Clipping(EWidgetClipping::ClipToBounds)

		// Full-bleed arctic glacier panorama with Ken Burns motion
		+ SOverlay::Slot()
		[
			SAssignNew(BackdropScaleHolder, SBox)
			.RenderTransformPivot(FVector2D(0.5f, 0.5f))
			[
				BackdropLayer
			]
		]

		// Deep navy bottom vignette gradient (top-to-bottom is Orient_Horizontal in Slate)
		+ SOverlay::Slot()
		[
			SNew(SIceGradient)
			.Stops(BottomDarkStops)
			.Orientation(Orient_Horizontal)
		]

		// Drifting atmospheric snowfall
		+ SOverlay::Slot()
		[
			SNew(SIceSnowfall)
			.FlakeCount(80)
		]

		// Prominent Center Hero Title Logo
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Padding(FMargin(0.0f, 0.0f, 0.0f, 110.0f))
		[
			SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFit)
			.StretchDirection(EStretchDirection::DownOnly)
			[
				SAssignNew(LogoContainer, SBox)
				[
					SNew(SVerticalBox)

					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock)
						.Font(HeroIcebergFont)
						.Text(FText::FromString(TEXT("ICEBERG")))
						.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
						.ShadowOffset(FVector2D(0.0f, 4.0f))
						.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f))
						.Justification(ETextJustify::Center)
					]

					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, -14.0f, 0.0f, 16.0f)
					[
						SNew(STextBlock)
						.Font(HeroBrawlerFont)
						.Text(FText::FromString(TEXT("BRAWLER")))
						.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
						.ShadowOffset(FVector2D(0.0f, 4.0f))
						.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f))
						.Justification(ETextJustify::Center)
					]

					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 12.0f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(SBox).WidthOverride(84.0f).HeightOverride(1.5f)
							[
								SNew(SBorder)
								.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.BorderBackgroundColor(IceBrawlerUI::Palette::IceEdge)
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16.0f, 0.0f)
						[
							SNew(SIceIcon)
							.Icon(EIceIcon::Paw)
							.Size(26.0f)
							.Color(FSlateColor(IceBrawlerUI::Palette::PolarBrass))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(SBox).WidthOverride(84.0f).HeightOverride(1.5f)
							[
								SNew(SBorder)
								.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.BorderBackgroundColor(IceBrawlerUI::Palette::IceEdge)
							]
						]
					]

					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock)
						.Font(Theme ? Theme->FontBody(14.0f, true, 400) : FCoreStyle::GetDefaultFontStyle("Bold", 14.0f))
						.Text(FText::FromString(TEXT("LAST ONE STANDING ON THE ICE")))
						.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
						.ShadowOffset(FVector2D(0.0f, 2.0f))
						.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.80f))
					]
				]
			]
		]

		// Bottom Loading Progress & Rotating Tips
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(48.0f, 0.0f, 48.0f, 54.0f))
		[
			SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFit)
			.StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SBox)
				.WidthOverride(LoadingBarWidth)
				[
					SNew(SVerticalBox)

					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 12.0f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 14.0f, 0.0f)
						[
							SNew(SIceSpinner)
							.Size(24.0f)
							.Color(IceBrawlerUI::Palette::IceGlow)
						]
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SAssignNew(StatusTextBlock, STextBlock)
							.Font(Theme ? Theme->FontBody(15.0f, true, 100) : FCoreStyle::GetDefaultFontStyle("Bold", 15.0f))
							.Text(FText::FromString(TEXT("Preparing the arena...")))
							.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SAssignNew(PercentTextBlock, STextBlock)
							.Font(Theme ? Theme->FontNumeric(22.0f, 60) : FCoreStyle::GetDefaultFontStyle("Bold", 22.0f))
							.Text(FText::FromString(TEXT("0%")))
							.ColorAndOpacity(IceBrawlerUI::Palette::IceGlow)
						]
					]

					// Rounded Progress Track with Shimmer Fill
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 18.0f)
					[
						SNew(SBox)
						.WidthOverride(LoadingBarWidth)
						.HeightOverride(10.0f)
						[
							SNew(SBorder)
							.BorderImage(&GLoadingTrackBrush)
							.Padding(0.0f)
							.Clipping(EWidgetClipping::ClipToBounds)
							[
								SNew(SBox)
								.HAlign(HAlign_Left)
								[
									SAssignNew(ProgressFillClipBox, SBox)
									.WidthOverride(0.0f)
									.HeightOverride(10.0f)
									.Clipping(EWidgetClipping::ClipToBounds)
									[
										SNew(SOverlay)
										+ SOverlay::Slot()
										[
											SNew(SIceGradient)
											.Stops(BarFillStops)
											.Orientation(Orient_Vertical)
											.CornerRadius(FVector4f(5.0f, 5.0f, 5.0f, 5.0f))
										]
										+ SOverlay::Slot()
										.HAlign(HAlign_Left)
										[
											SAssignNew(ShimmerBox, SBox)
											.WidthOverride(120.0f)
											[
												SNew(SIceGradient)
												.Stops(ShimmerStops)
												.Orientation(Orient_Vertical)
											]
										]
									]
								]
							]
						]
					]

					// Rotating Gameplay Tip
					+ SVerticalBox::Slot()
					.AutoHeight()
					.HAlign(HAlign_Center)
					[
						SAssignNew(TipTextBlock, STextBlock)
						.Font(Theme ? Theme->FontBody(14.0f, false, 20) : FCoreStyle::GetDefaultFontStyle("Regular", 14.0f))
						.Text(FText::FromString(TEXT("Sprint into rivals to shove them toward the edge.")))
						.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
						.Justification(ETextJustify::Center)
					]
				]
			]
		]
	];

	OnEnter();
}

void SIceLoadingScreen::OnEnter()
{
	ElapsedSec = 0.0f;
	DisplayedProgress = 0.0f;
	FinishHoldSec = 0.0f;
	bFinishedFired = false;
	LastTipIdx = -1;
}

void SIceLoadingScreen::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	const float Dt = FMath::Min(InDeltaTime, 0.05f);
	ElapsedSec += Dt;

	// Smooth Ken Burns backdrop motion
	if (BackdropScaleHolder.IsValid())
	{
		const float KBT = FMath::Clamp(ElapsedSec / 4.2f, 0.0f, 1.0f);
		const float Scale = FMath::Lerp(1.07f, 1.00f, KBT);
		const FVector2D Drift(-10.0f * (1.0f - KBT), -4.0f * (1.0f - KBT));
		BackdropScaleHolder->SetRenderTransform(FSlateRenderTransform(FScale2D(Scale, Scale), Drift));
	}

	// Logo fade-in + subtle upward rise over 0.9s
	if (LogoContainer.IsValid())
	{
		const float Raw = FMath::Clamp(ElapsedSec / 0.9f, 0.0f, 1.0f);
		const float Ease = 1.0f - FMath::Pow(1.0f - Raw, 3.0f);
		LogoContainer->SetRenderOpacity(Ease);
		LogoContainer->SetRenderTransform(FSlateRenderTransform(FVector2D(0.0f, 20.0f * (1.0f - Ease))));
	}

	// Progress calculation
	const float Preload = FMath::Clamp(PreloadProgressAttr.Get(1.0f), 0.0f, 1.0f);
	const float Target = (ElapsedSec >= 10.0f)
		? 1.0f
		: FMath::Min(ElapsedSec / 2.8f, 0.15f + 0.85f * Preload);

	DisplayedProgress = FMath::FInterpTo(DisplayedProgress, Target, Dt, 6.0f);
	if (Target >= 1.0f && DisplayedProgress >= 0.994f)
	{
		DisplayedProgress = 1.0f;
	}

	if (ProgressFillClipBox.IsValid())
	{
		ProgressFillClipBox->SetWidthOverride(FMath::Clamp(DisplayedProgress, 0.0f, 1.0f) * LoadingBarWidth);
	}

	if (ShimmerBox.IsValid())
	{
		const float ShimmerT = FMath::Fmod(ElapsedSec * 0.85f, 1.0f);
		const float ShimmerX = FMath::Lerp(-120.0f, LoadingBarWidth, ShimmerT);
		ShimmerBox->SetRenderTransform(FSlateRenderTransform(FVector2D(ShimmerX, 0.0f)));
	}

	if (PercentTextBlock.IsValid())
	{
		const int32 Pct = FMath::Clamp(FMath::RoundToInt(DisplayedProgress * 100.0f), 0, 100);
		PercentTextBlock->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), Pct)));
	}

	if (StatusTextBlock.IsValid())
	{
		const TCHAR* Msg = TEXT("Preparing the arena...");
		if (DisplayedProgress >= 0.96f)
		{
			Msg = TEXT("Ready");
		}
		else if (DisplayedProgress >= 0.65f)
		{
			Msg = TEXT("Freezing the ice...");
		}
		else if (DisplayedProgress >= 0.30f)
		{
			Msg = TEXT("Summoning the fighters...");
		}
		StatusTextBlock->SetText(FText::FromString(Msg));
	}

	// Rotating gameplay tips every 2.4s
	static const TCHAR* Tips[] = {
		TEXT("Sprint into rivals to shove them toward the edge."),
		TEXT("Guard (Q) blunts incoming strikes."),
		TEXT("Dodge (E) to slip away from the ice edge."),
		TEXT("Stamina recovers when you stop sprinting.")
	};
	const int32 TipIdx = static_cast<int32>(ElapsedSec / 2.4f) % UE_ARRAY_COUNT(Tips);
	if (TipIdx != LastTipIdx && TipTextBlock.IsValid())
	{
		LastTipIdx = TipIdx;
		TipTextBlock->SetText(FText::FromString(Tips[TipIdx]));
	}

	if (DisplayedProgress >= 0.999f)
	{
		FinishHoldSec += Dt;
		if (FinishHoldSec >= 0.35f && !bFinishedFired)
		{
			bFinishedFired = true;
			OnFinishedDelegate.ExecuteIfBound();
		}
	}
}

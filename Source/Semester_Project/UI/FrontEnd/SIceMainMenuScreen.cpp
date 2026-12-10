#include "UI/FrontEnd/SIceMainMenuScreen.h"
#include "Styling/CoreStyle.h"
#include "UI/FrontEnd/IceFrontEndWidgets.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SIceMainMenuScreen::Construct(const FArguments& InArgs)
{
	Theme = InArgs._Theme;
	SelectedIndexAttr = InArgs._SelectedIndex;

	SetCanTick(true);

	TArray<FSlateGradientStop> LeftScrimStops;
	LeftScrimStops.Add(FSlateGradientStop(FVector2D(0.0f, 0.0f), FLinearColor(0.010f, 0.026f, 0.058f, 0.85f)));
	LeftScrimStops.Add(FSlateGradientStop(FVector2D(0.32f, 0.0f), FLinearColor(0.010f, 0.026f, 0.058f, 0.56f)));
	LeftScrimStops.Add(FSlateGradientStop(FVector2D(0.55f, 0.0f), FLinearColor(0.010f, 0.026f, 0.058f, 0.00f)));

	FSlateFontInfo IcebergFont = Theme ? Theme->FontDisplay(78.0f, 80) : FCoreStyle::GetDefaultFontStyle("Bold", 78.0f);
	IcebergFont.OutlineSettings.OutlineSize = 2;
	IcebergFont.OutlineSettings.OutlineColor = FLinearColor(0.010f, 0.026f, 0.058f, 0.90f);

	FSlateFontInfo BrawlerFont = Theme ? Theme->FontDisplay(78.0f, 80) : FCoreStyle::GetDefaultFontStyle("Bold", 78.0f);
	BrawlerFont.OutlineSettings.OutlineSize = 2;
	BrawlerFont.OutlineSettings.OutlineColor = FLinearColor(0.010f, 0.026f, 0.058f, 0.90f);

	auto MakePrimaryBtn = [&](int32 Idx, const TCHAR* Label, EIceIcon Icon, FSimpleDelegate Action)
	{
		return SAssignNew(ButtonSlideWrappers[Idx], SBox)
		[
			SAssignNew(MenuButtons[Idx], SIceMenuButton)
			.Theme(Theme)
			.Label(FText::FromString(Label))
			.Icon(Icon)
			.Style(SIceMenuButton::EStyle::Primary)
			.Index(Idx)
			.IsSelected_Lambda([this, Idx]() { return SelectedIndexAttr.Get(0) == Idx; })
			.OnHovered(InArgs._OnHoverIndex)
			.OnClicked_Lambda([Action]()
			{
				Action.ExecuteIfBound();
				return FReply::Handled();
			})
		];
	};

	ChildSlot
	[
		SNew(SOverlay)

		// Directional left gradient (left-to-right is Orient_Vertical in Slate)
		+ SOverlay::Slot()
		[
			SNew(SIceGradient)
			.Stops(LeftScrimStops)
			.Orientation(Orient_Vertical)
		]

		// Primary Menu Content
		+ SOverlay::Slot()
		[
			SNew(SBox)
			.Padding(FMargin(110.0f, 52.0f, 56.0f, 44.0f))
			[
				SNew(SVerticalBox)

				+ SVerticalBox::Slot()
				.FillHeight(1.0f)
				.HAlign(HAlign_Left)
				.VAlign(VAlign_Center)
				[
					SNew(SScaleBox)
					.Stretch(EStretch::ScaleToFit)
					.StretchDirection(EStretchDirection::DownOnly)
					[
						SNew(SVerticalBox)

						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Font(IcebergFont)
							.Text(FText::FromString(TEXT("ICEBERG")))
							.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
							.ShadowOffset(FVector2D(0.0f, 4.0f))
							.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f))
						]

						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, -12.0f, 0.0f, 16.0f)
						[
							SNew(STextBlock)
							.Font(BrawlerFont)
							.Text(FText::FromString(TEXT("BRAWLER")))
							.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
							.ShadowOffset(FVector2D(0.0f, 4.0f))
							.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f))
						]

						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.0f, 0.0f, 0.0f, 12.0f)
						[
							SNew(SBox)
							.WidthOverride(96.0f)
							.HeightOverride(2.5f)
							[
								SNew(SBorder)
								.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.BorderBackgroundColor(IceBrawlerUI::Palette::PolarBrass)
							]
						]

						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 40.0f)
						[
							SNew(STextBlock)
							.Font(Theme ? Theme->FontBody(13.5f, true, 320) : FCoreStyle::GetDefaultFontStyle("Bold", 13.5f))
							.Text(FText::FromString(TEXT("LAST ONE STANDING ON THE ICE")))
							.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
						]

						// Three primary options
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
						[
							MakePrimaryBtn(0, TEXT("PLAY GAME"), EIceIcon::Play, InArgs._OnPlayGame)
						]

						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
						[
							MakePrimaryBtn(1, TEXT("SETTINGS"), EIceIcon::Gear, InArgs._OnSettings)
						]

						+ SVerticalBox::Slot().AutoHeight()
						[
							MakePrimaryBtn(2, TEXT("CREDITS"), EIceIcon::Star, InArgs._OnCredits)
						]
					]
				]

				// Bottom utility bar: unobtrusive Exit Game (left)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SHorizontalBox)

					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						SAssignNew(ButtonSlideWrappers[3], SBox)
						[
							SAssignNew(MenuButtons[3], SIceMenuButton)
							.Theme(Theme)
							.Label(FText::FromString(TEXT("EXIT GAME")))
							.Icon(EIceIcon::Exit)
							.Style(SIceMenuButton::EStyle::Ghost)
							.Index(3)
							.IsSelected_Lambda([this]() { return SelectedIndexAttr.Get(-1) == 3; })
							.OnHovered(InArgs._OnHoverIndex)
							.OnClicked_Lambda([Cb = InArgs._OnExitGame]()
							{
								Cb.ExecuteIfBound();
								return FReply::Handled();
							})
						]
					]

					+ SHorizontalBox::Slot().FillWidth(1.0f)[ SNew(SSpacer) ]
				]
			]
		]
	];

	OnEnter();
}

void SIceMainMenuScreen::OnEnter()
{
	EntranceElapsed = 0.0f;
	for (int32 i = 0; i < 4; ++i)
	{
		if (ButtonSlideWrappers[i].IsValid())
		{
			ButtonSlideWrappers[i]->SetRenderOpacity(0.0f);
			ButtonSlideWrappers[i]->SetRenderTransform(FSlateRenderTransform(FVector2D(-30.0f, 0.0f)));
		}
	}
}

void SIceMainMenuScreen::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	EntranceElapsed += FMath::Min(InDeltaTime, 0.05f);

	for (int32 i = 0; i < 4; ++i)
	{
		if (!ButtonSlideWrappers[i].IsValid())
		{
			continue;
		}
		const float Delay = 0.03f * static_cast<float>(i);
		const float Raw = FMath::Clamp((EntranceElapsed - Delay) / 0.16f, 0.0f, 1.0f);
		const float Ease = 1.0f - FMath::Pow(1.0f - Raw, 3.0f);
		ButtonSlideWrappers[i]->SetRenderOpacity(Ease);
		ButtonSlideWrappers[i]->SetRenderTransform(FSlateRenderTransform(FVector2D(-30.0f * (1.0f - Ease), 0.0f)));
	}
}

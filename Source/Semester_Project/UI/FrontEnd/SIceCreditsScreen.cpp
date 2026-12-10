#include "UI/FrontEnd/SIceCreditsScreen.h"
#include "Styling/CoreStyle.h"
#include "UI/FrontEnd/IceFrontEndWidgets.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SIceCreditsScreen::Construct(const FArguments& InArgs)
{
	const IceBrawlerUI::FIceBrawlerUITheme* Theme = InArgs._Theme;

	auto MakeName = [&](const TCHAR* NameText, float BottomPad)
	{
		return SNew(SBox)
			.Padding(0.0f, 0.0f, 0.0f, BottomPad)
			.HAlign(HAlign_Center)
			[
				SNew(STextBlock)
				.Font(Theme ? Theme->FontDisplay(30.0f, 40) : FCoreStyle::GetDefaultFontStyle("Bold", 30.0f))
				.Text(FText::FromString(NameText))
				.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
				.Justification(ETextJustify::Center)
			];
	};

	TSharedRef<SWidget> PanelBody = SNew(SBox)
		.WidthOverride(540.0f)
		[
			SNew(SVerticalBox)

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 0.0f, 0.0f, 28.0f)
			[
				IceBrawlerFrontEndUI::MakePanelHeader(
					Theme,
					EIceIcon::Star,
					FText::FromString(TEXT("CREDITS")))
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.0f, 0.0f, 0.0f, 18.0f)
			[
				SNew(STextBlock)
				.Font(Theme ? Theme->FontBody(13.0f, true, 400) : FCoreStyle::GetDefaultFontStyle("Bold", 13.0f))
				.Text(FText::FromString(TEXT("DEVELOPED BY")))
				.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
			]

			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				MakeName(TEXT("Muhammad Nehan"), 14.0f)
			]

			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				MakeName(TEXT("Sohaib Rafiq"), 14.0f)
			]

			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				MakeName(TEXT("Sannan Sarwar"), 14.0f)
			]

			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				MakeName(TEXT("Talha Ahmad"), 26.0f)
			]

			// Minimal Paw Divider
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.0f, 0.0f, 0.0f, 16.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(110.0f).HeightOverride(1.0f)
					[
						SNew(SBorder)
						.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
						.BorderBackgroundColor(IceBrawlerUI::Palette::IceHairline)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16.0f, 0.0f)
				[
					SNew(SIceIcon)
					.Icon(EIceIcon::Paw)
					.Size(20.0f)
					.Color(FSlateColor(IceBrawlerUI::Palette::IceGlow))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(110.0f).HeightOverride(1.0f)
					[
						SNew(SBorder)
						.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
						.BorderBackgroundColor(IceBrawlerUI::Palette::IceHairline)
					]
				]
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.0f, 0.0f, 0.0f, 28.0f)
			[
				SNew(STextBlock)
				.Font(Theme ? Theme->FontBody(13.0f, true, 280) : FCoreStyle::GetDefaultFontStyle("Bold", 13.0f))
				.Text(FText::FromString(TEXT("ICEBERG BRAWLER")))
				.ColorAndOpacity(IceBrawlerUI::Palette::SlateAsh)
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			[
				SNew(SIceMenuButton)
				.Theme(Theme)
				.Label(FText::FromString(TEXT("BACK")))
				.Icon(EIceIcon::ArrowLeft)
				.Style(SIceMenuButton::EStyle::Compact)
				.IsSelected(false)
				.OnClicked_Lambda([Cb = InArgs._OnBack]()
				{
					Cb.ExecuteIfBound();
					return FReply::Handled();
				})
			]
		];

	ChildSlot
	[
		SNew(SBox)
		.Padding(FMargin(64.0f, 44.0f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFit)
			.StretchDirection(EStretchDirection::DownOnly)
			[
				IceBrawlerFrontEndUI::MakeFrostPanel(Theme, PanelBody, FMargin(42.0f, 36.0f))
			]
		]
	];
}

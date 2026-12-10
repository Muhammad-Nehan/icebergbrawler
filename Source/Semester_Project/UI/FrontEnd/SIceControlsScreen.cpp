#include "UI/FrontEnd/SIceControlsScreen.h"
#include "Styling/CoreStyle.h"
#include "UI/FrontEnd/IceFrontEndWidgets.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SIceControlsScreen::Construct(const FArguments& InArgs)
{
	const IceBrawlerUI::FIceBrawlerUITheme* Theme = InArgs._Theme;

	TArray<TPair<const TCHAR*, const TCHAR*>> MovementBindings = {
		{ TEXT("W A S D"), TEXT("Move") },
		{ TEXT("MOUSE"), TEXT("Look around") },
		{ TEXT("SHIFT"), TEXT("Sprint (uses stamina)") },
		{ TEXT("SPACE"), TEXT("Jump") }
	};

	TArray<TPair<const TCHAR*, const TCHAR*>> CombatBindings = {
		{ TEXT("LMB"), TEXT("Punch") },
		{ TEXT("RMB"), TEXT("Kick") },
		{ TEXT("Q (HOLD)"), TEXT("Guard") },
		{ TEXT("E"), TEXT("Dodge") },
		{ TEXT("ENTER"), TEXT("Skip elimination replay") }
	};

	TArray<TPair<const TCHAR*, const TCHAR*>> LobbyBindings = {
		{ TEXT("LEFT / RIGHT"), TEXT("Browse fighters") },
		{ TEXT("ENTER"), TEXT("Lock fighter / Confirm") },
		{ TEXT("A / D / DRAG"), TEXT("Rotate fighter") },
		{ TEXT("ESC / BACKSPACE"), TEXT("Back") }
	};

	TSharedRef<SWidget> PanelBody = SNew(SVerticalBox)

		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0.0f, 0.0f, 0.0f, 28.0f)
		[
			IceBrawlerFrontEndUI::MakePanelHeader(
				Theme,
				EIceIcon::Keyboard,
				FText::FromString(TEXT("CONTROLS")),
				FText::FromString(TEXT("Master movement, brawler combat, and lobby selection")))
		]

		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0.0f, 0.0f, 0.0f, 28.0f)
		[
			SNew(SHorizontalBox)

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(0.0f, 0.0f, 34.0f, 0.0f)
			[
				BuildColumn(Theme, TEXT("MOVEMENT"), MovementBindings)
			]

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(0.0f, 0.0f, 34.0f, 0.0f)
			[
				BuildColumn(Theme, TEXT("COMBAT"), CombatBindings)
			]

			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				BuildColumn(Theme, TEXT("LOBBY & MENUS"), LobbyBindings)
			]
		]

		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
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
			+ SHorizontalBox::Slot().FillWidth(1.0f)[ SNew(SSpacer) ]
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

TSharedRef<SWidget> SIceControlsScreen::BuildColumn(
	const IceBrawlerUI::FIceBrawlerUITheme* Theme,
	const TCHAR* ColumnTitle,
	const TArray<TPair<const TCHAR*, const TCHAR*>>& Bindings)
{
	TSharedRef<SVerticalBox> Col = SNew(SVerticalBox);

	Col->AddSlot()
	.AutoHeight()
	.Padding(0.0f, 0.0f, 0.0f, 8.0f)
	[
		SNew(STextBlock)
		.Font(Theme ? Theme->FontBody(13.0f, true, 220) : FCoreStyle::GetDefaultFontStyle("Bold", 13.0f))
		.Text(FText::FromString(ColumnTitle))
		.ColorAndOpacity(IceBrawlerUI::Palette::PolarBrass)
	];

	Col->AddSlot()
	.AutoHeight()
	.Padding(0.0f, 0.0f, 0.0f, 16.0f)
	[
		SNew(SBox).HeightOverride(1.0f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(IceBrawlerUI::Palette::IceHairline)
		]
	];

	for (int32 i = 0; i < Bindings.Num(); ++i)
	{
		Col->AddSlot()
		.AutoHeight()
		.Padding(0.0f, 0.0f, 0.0f, i + 1 < Bindings.Num() ? 14.0f : 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 14.0f, 0.0f)
			[
				SNew(SBox)
				.MinDesiredWidth(134.0f)
				.HAlign(HAlign_Left)
				[
					SNew(SIceKeycap)
					.Theme(Theme)
					.KeyText(FText::FromString(Bindings[i].Key))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Font(Theme ? Theme->FontBody(14.0f, false, 15) : FCoreStyle::GetDefaultFontStyle("Regular", 14.0f))
				.Text(FText::FromString(Bindings[i].Value))
				.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
			]
		];
	}

	return SNew(SBox)
		.WidthOverride(330.0f)
		[
			Col
		];
}

#include "UI/FrontEnd/SIcePlayModeScreen.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "UI/FrontEnd/IceFrontEndWidgets.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SIcePlayModeScreen::Construct(const FArguments& InArgs)
{
	Theme = InArgs._Theme;
	SelectedIndexAttr = InArgs._SelectedIndex;
	ErrorMessageAttr = InArgs._ErrorMessage;

	const FEditableTextBoxStyle& InputStyle = Theme ? Theme->InputStyle : FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
	const FSlateBrush* LanBrush = (Theme && Theme->bHasCardLan) ? &Theme->CardLanBrush : nullptr;
	const FSlateBrush* SoloBrush = (Theme && Theme->bHasCardSolo) ? &Theme->CardSoloBrush : nullptr;

	TSharedRef<SWidget> InnerContent = SNew(SVerticalBox)

		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		.Padding(0.0f, 0.0f, 0.0f, 24.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 8.0f)
			[
				SNew(STextBlock)
				.Font(Theme ? Theme->FontDisplay(34.0f, 120) : FCoreStyle::GetDefaultFontStyle("Bold", 34.0f))
				.Text(FText::FromString(TEXT("SELECT PLAY MODE")))
				.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
				.ShadowOffset(FVector2D(0.0f, 3.0f))
				.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 10.0f)
			[
				SNew(SBox).WidthOverride(104.0f).HeightOverride(2.5f)
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor(IceBrawlerUI::Palette::PolarBrass)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock)
				.Font(Theme ? Theme->FontBody(14.5f, false, 30) : FCoreStyle::GetDefaultFontStyle("Regular", 14.5f))
				.Text(FText::FromString(TEXT("Choose how you want to brawl")))
				.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
			]
		]

		// Centered Player Name Input
		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		.Padding(0.0f, 0.0f, 0.0f, 28.0f)
		[
			SNew(SBox)
			.WidthOverride(440.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 8.0f)
				[
					SNew(STextBlock)
					.Font(Theme ? Theme->FontBody(12.0f, true, 180) : FCoreStyle::GetDefaultFontStyle("Bold", 12.0f))
					.Text(FText::FromString(TEXT("PLAYER NAME")))
					.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox)
					.MinDesiredHeight(50.0f)
					[
						SAssignNew(NameTextBox, SEditableTextBox)
						.Style(&InputStyle)
						.Text(FText::GetEmpty())
						.HintText(FText::FromString(TEXT("Enter your name")))
						.OnTextCommitted_Lambda([Cb = InArgs._OnCommitName](const FText&, ETextCommit::Type CommitType)
						{
							if (CommitType == ETextCommit::OnEnter)
							{
								Cb.ExecuteIfBound();
							}
						})
					]
				]
			]
		]

		// Two Mode Cards side by side
		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		[
			SNew(SHorizontalBox)

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(0.0f, 0.0f, 36.0f, 0.0f)
			[
				SNew(SIceModeCard)
				.Theme(Theme)
				.Title(FText::FromString(TEXT("LAN MATCH")))
				.Description(FText::FromString(TEXT("Play with friends on the same local network.")))
				.FooterTag(FText::FromString(TEXT("3 - 5 PLAYERS  |  LAN")))
				.Icon(EIceIcon::Network)
				.ArtBrush(LanBrush)
				.bHasArt(Theme != nullptr && Theme->bHasCardLan)
				.Index(0)
				.IsSelected_Lambda([this]() { return SelectedIndexAttr.Get(0) == 0; })
				.BusyText(InArgs._LanBusyText)
				.OnHovered(InArgs._OnHoverIndex)
				.OnClicked_Lambda([Cb = InArgs._OnSelectLan]()
				{
					Cb.ExecuteIfBound();
					return FReply::Handled();
				})
			]

			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SNew(SIceModeCard)
				.Theme(Theme)
				.Title(FText::FromString(TEXT("SOLO")))
				.Description(FText::FromString(TEXT("Enter the arena alone and sharpen your skills.")))
				.FooterTag(FText::FromString(TEXT("PRACTICE ARENA  |  OFFLINE")))
				.Icon(EIceIcon::Paw)
				.ArtBrush(SoloBrush)
				.bHasArt(Theme != nullptr && Theme->bHasCardSolo)
				.Index(1)
				.IsSelected_Lambda([this]() { return SelectedIndexAttr.Get(0) == 1; })
				.BusyText(InArgs._SoloBusyText)
				.OnHovered(InArgs._OnHoverIndex)
				.OnClicked_Lambda([Cb = InArgs._OnSelectSolo]()
				{
					Cb.ExecuteIfBound();
					return FReply::Handled();
				})
			]
		]

		// Error / Name Validation Banner
		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		.Padding(0.0f, 22.0f, 0.0f, 0.0f)
		[
			SNew(SBox)
			.WidthOverride(640.0f)
			.Visibility_Lambda([this]()
			{
				return !ErrorMessageAttr.Get(FText::GetEmpty()).IsEmpty()
					? EVisibility::Visible
					: EVisibility::Collapsed;
			})
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(IceBrawlerUI::Palette::AlertBg)
				.Padding(FMargin(16.0f, 12.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 2.0f, 12.0f, 0.0f)
					[
						SNew(SBox).WidthOverride(3.0f).HeightOverride(18.0f)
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
						.Font(Theme ? Theme->FontBody(13.0f, false) : FCoreStyle::GetDefaultFontStyle("Regular", 13.0f))
						.Text_Lambda([this]() { return ErrorMessageAttr.Get(FText::GetEmpty()); })
						.ColorAndOpacity(IceBrawlerUI::Palette::StatusDanger)
					]
				]
			]
		];

	ChildSlot
	[
		SNew(SBox)
		.Padding(FMargin(64.0f, 44.0f))
		[
			SNew(SVerticalBox)

			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SScaleBox)
				.Stretch(EStretch::ScaleToFit)
				.StretchDirection(EStretchDirection::DownOnly)
				[
					IceBrawlerFrontEndUI::MakeFrostPanel(Theme, InnerContent, FMargin(44.0f, 34.0f))
				]
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 16.0f, 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)

				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SIceMenuButton)
					.Theme(Theme)
					.Label(FText::FromString(TEXT("BACK")))
					.Icon(EIceIcon::ArrowLeft)
					.Style(SIceMenuButton::EStyle::Compact)
					.Index(2)
					.IsSelected(false)
					.OnClicked_Lambda([Cb = InArgs._OnBack]()
					{
						Cb.ExecuteIfBound();
						return FReply::Handled();
					})
				]

				+ SHorizontalBox::Slot().FillWidth(1.0f)[ SNew(SSpacer) ]
			]
		]
	];
}

void SIcePlayModeScreen::OnEnter()
{
	// Keep NameTextBox contents preserved across screens
}

FString SIcePlayModeScreen::GetEnteredName() const
{
	return NameTextBox.IsValid()
		? NameTextBox->GetText().ToString().TrimStartAndEnd()
		: FString();
}

void SIcePlayModeScreen::SetEnteredName(const FString& InName)
{
	if (NameTextBox.IsValid())
	{
		NameTextBox->SetText(FText::FromString(InName));
	}
}

bool SIcePlayModeScreen::IsTextEntryFocused() const
{
	return NameTextBox.IsValid() && NameTextBox->HasKeyboardFocus();
}

void SIcePlayModeScreen::FocusName()
{
	if (NameTextBox.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetKeyboardFocus(NameTextBox);
	}
}

#include "UI/FrontEnd/SIceSettingsScreen.h"
#include "Settings/IceBrawlerSettingsSubsystem.h"
#include "Styling/CoreStyle.h"
#include "UI/FrontEnd/IceFrontEndWidgets.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SIceSettingsScreen::Construct(const FArguments& InArgs)
{
	Theme = InArgs._Theme;
	Settings = InArgs._Settings;
	SelectedIndexAttr = InArgs._SelectedIndex;
	OnHoverDelegate = InArgs._OnHoverIndex;

	FSlateNoResource EmptyBrush;
	InvisibleBtnStyle = FButtonStyle()
		.SetNormal(EmptyBrush)
		.SetHovered(EmptyBrush)
		.SetPressed(EmptyBrush)
		.SetDisabled(EmptyBrush)
		.SetNormalPadding(FMargin(0.0f))
		.SetPressedPadding(FMargin(0.0f));

	// Data-driven settings rows. Future entries (Master Volume, Graphics Preset,
	// Mouse Sensitivity) can simply be appended here once backed in UIceBrawlerSettingsSubsystem.
	{
		FIceSettingsRowDef MusicRow;
		MusicRow.Label = FText::FromString(TEXT("Music"));
		MusicRow.Description = FText::FromString(TEXT("Background music in menus and matches"));
		MusicRow.Icon = EIceIcon::Music;
		MusicRow.Kind = FIceSettingsRowDef::EKind::Toggle;
		MusicRow.GetValue = [this]()
		{
			return Settings != nullptr ? Settings->IsMusicEnabled() : true;
		};
		MusicRow.SetValue = [this](bool bNewState)
		{
			if (Settings != nullptr)
			{
				Settings->SetMusicEnabled(bNewState);
			}
		};
		Rows.Add(MoveTemp(MusicRow));
	}
	{
		FIceSettingsRowDef ControlsRow;
		ControlsRow.Label = FText::FromString(TEXT("Controls"));
		ControlsRow.Description = FText::FromString(TEXT("View keyboard and mouse bindings"));
		ControlsRow.Icon = EIceIcon::Controls;
		ControlsRow.Kind = FIceSettingsRowDef::EKind::Navigate;
		ControlsRow.OnNavigate = [Cb = InArgs._OnOpenControls]()
		{
			Cb.ExecuteIfBound();
		};
		Rows.Add(MoveTemp(ControlsRow));
	}

	TSharedRef<SVerticalBox> RowsList = SNew(SVerticalBox);
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		RowsList->AddSlot()
		.AutoHeight()
		.Padding(0.0f, 0.0f, 0.0f, i + 1 < Rows.Num() ? 14.0f : 0.0f)
		[
			BuildSettingsRow(i, Rows[i])
		];
	}

	const int32 BackIdx = Rows.Num();

	TSharedRef<SWidget> PanelBody = SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0.0f, 0.0f, 0.0f, 26.0f)
		[
			IceBrawlerFrontEndUI::MakePanelHeader(
				Theme,
				EIceIcon::Gear,
				FText::FromString(TEXT("SETTINGS")),
				FText::FromString(TEXT("Audio and input preferences")))
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0.0f, 0.0f, 0.0f, 26.0f)
		[
			RowsList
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
				.Index(BackIdx)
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

TSharedRef<SWidget> SIceSettingsScreen::BuildSettingsRow(int32 RowIndex, const FIceSettingsRowDef& Def)
{
	TSharedPtr<FSlateRoundedBoxBrush> RowBrush = MakeShared<FSlateRoundedBoxBrush>(
		FLinearColor(0.024f, 0.058f, 0.118f, 0.78f),
		10.0f,
		IceBrawlerUI::Palette::IceEdge,
		1.2f);
	RowBrushes.Add(RowBrush);

	TSharedRef<SWidget> RightAccessory = (Def.Kind == FIceSettingsRowDef::EKind::Toggle)
		? StaticCastSharedRef<SWidget>(
			SNew(SIceToggle)
			.Theme(Theme)
			.IsOn_Lambda([GetFn = Def.GetValue]() { return GetFn ? GetFn() : true; })
			.OnToggled_Lambda([SetFn = Def.SetValue](bool bNewVal)
			{
				if (SetFn)
				{
					SetFn(bNewVal);
				}
			}))
		: StaticCastSharedRef<SWidget>(
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)
			[
				SNew(STextBlock)
				.Font(Theme ? Theme->FontBody(13.0f, true, 100) : FCoreStyle::GetDefaultFontStyle("Bold", 13.0f))
				.Text(FText::FromString(TEXT("OPEN")))
				.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SIceIcon)
				.Icon(EIceIcon::ChevronRight)
				.Size(20.0f)
				.Color_Lambda([this, RowIndex]()
				{
					return FSlateColor(SelectedIndexAttr.Get(-1) == RowIndex
						? IceBrawlerUI::Palette::PolarBrassBright
						: IceBrawlerUI::Palette::FrostIvory);
				})
			]);

	TSharedRef<SButton> RowBtn = SNew(SButton)
		.ButtonStyle(&InvisibleBtnStyle)
		.IsFocusable(false)
		.ContentPadding(0.0f)
		.OnHovered_Lambda([this, RowIndex]()
		{
			OnHoverDelegate.ExecuteIfBound(RowIndex);
		})
		.OnUnhovered_Lambda([this]()
		{
			OnHoverDelegate.ExecuteIfBound(-1);
		})
		.OnClicked_Lambda([this, RowIndex]()
		{
			OnHoverDelegate.ExecuteIfBound(RowIndex);
			ActivateRow(RowIndex);
			return FReply::Handled();
		})
		[
			SNew(SBox)
			.WidthOverride(640.0f)
			.MinDesiredHeight(76.0f)
			[
				SNew(SBorder)
				.BorderImage(RowBrush.Get())
				.BorderBackgroundColor_Lambda([this, RowIndex]() -> FSlateColor
				{
					const bool bSelected = SelectedIndexAttr.Get(-1) == RowIndex;
					return FSlateColor(bSelected
						? FLinearColor(1.25f, 1.35f, 1.55f, 1.0f)
						: FLinearColor(0.84f, 0.88f, 0.94f, 0.90f));
				})
				.Padding(0.0f)
				[
					SNew(SOverlay)

					+ SOverlay::Slot()
					.HAlign(HAlign_Left)
					.VAlign(VAlign_Fill)
					[
						SNew(SBox)
						.WidthOverride(4.0f)
						.Visibility_Lambda([this, RowIndex]()
						{
							return SelectedIndexAttr.Get(-1) == RowIndex ? EVisibility::Visible : EVisibility::Collapsed;
						})
						[
							SNew(SBorder)
							.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
							.BorderBackgroundColor(IceBrawlerUI::Palette::PolarBrass)
						]
					]

					+ SOverlay::Slot()
					.Padding(FMargin(24.0f, 14.0f))
					[
						SNew(SHorizontalBox)

						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						.Padding(0.0f, 0.0f, 18.0f, 0.0f)
						[
							SNew(SIceIcon)
							.Icon(Def.Icon)
							.Size(24.0f)
							.Color_Lambda([this, RowIndex]()
							{
								return FSlateColor(SelectedIndexAttr.Get(-1) == RowIndex
									? IceBrawlerUI::Palette::PolarBrassBright
									: IceBrawlerUI::Palette::IceGlow);
							})
						]

						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						.VAlign(VAlign_Center)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(STextBlock)
								.Font(Theme ? Theme->FontBody(17.5f, true, 40) : FCoreStyle::GetDefaultFontStyle("Bold", 17.5f))
								.Text(Def.Label)
								.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
							[
								SNew(STextBlock)
								.Font(Theme ? Theme->FontBody(12.5f, false, 10) : FCoreStyle::GetDefaultFontStyle("Regular", 12.5f))
								.Text(Def.Description)
								.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
							]
						]

						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						.Padding(16.0f, 0.0f, 0.0f, 0.0f)
						[
							RightAccessory
						]
					]
				]
			]
		];

	return RowBtn;
}

void SIceSettingsScreen::OnEnter()
{
}

void SIceSettingsScreen::ActivateRow(int32 RowIndex)
{
	if (!Rows.IsValidIndex(RowIndex))
	{
		return;
	}
	const FIceSettingsRowDef& Row = Rows[RowIndex];
	if (Row.Kind == FIceSettingsRowDef::EKind::Toggle)
	{
		if (Row.GetValue && Row.SetValue)
		{
			Row.SetValue(!Row.GetValue());
		}
	}
	else if (Row.OnNavigate)
	{
		Row.OnNavigate();
	}
}

void SIceSettingsScreen::AdjustMusicRow(bool bEnabled)
{
	if (Rows.Num() > 0 && Rows[0].SetValue)
	{
		Rows[0].SetValue(bEnabled);
	}
}

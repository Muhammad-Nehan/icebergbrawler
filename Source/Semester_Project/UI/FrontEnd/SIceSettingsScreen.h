#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "UI/FrontEnd/IceFrontEndTypes.h"
#include "UI/IceBrawlerUIStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class UIceBrawlerSettingsSubsystem;

/**
 * Data-driven settings row descriptor.
 * Add new rows (Graphics Quality, Master Volume, Mouse Sensitivity) to
 * SIceSettingsScreen::Construct's Rows array without altering row layout code.
 */
struct FIceSettingsRowDef
{
	enum class EKind : uint8
	{
		Toggle = 0,
		Navigate
	};

	FText Label;
	FText Description;
	EIceIcon Icon = EIceIcon::Gear;
	EKind Kind = EKind::Toggle;
	TFunction<bool()> GetValue;
	TFunction<void(bool)> SetValue;
	TFunction<void()> OnNavigate;
};

class SIceSettingsScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SIceSettingsScreen)
		: _Theme(nullptr)
		, _Settings(nullptr)
		, _SelectedIndex(0)
	{}
		SLATE_ARGUMENT(const IceBrawlerUI::FIceBrawlerUITheme*, Theme)
		SLATE_ARGUMENT(UIceBrawlerSettingsSubsystem*, Settings)
		SLATE_ATTRIBUTE(int32, SelectedIndex)
		SLATE_EVENT(FSimpleDelegate, OnOpenControls)
		SLATE_EVENT(FSimpleDelegate, OnBack)
		SLATE_EVENT(FOnIceHoverIndex, OnHoverIndex)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void OnEnter();
	int32 GetRowCount() const { return Rows.Num(); }
	void ActivateRow(int32 RowIndex);
	void AdjustMusicRow(bool bEnabled);

private:
	TSharedRef<SWidget> BuildSettingsRow(int32 RowIndex, const FIceSettingsRowDef& Def);

	const IceBrawlerUI::FIceBrawlerUITheme* Theme = nullptr;
	UIceBrawlerSettingsSubsystem* Settings = nullptr;
	TAttribute<int32> SelectedIndexAttr;
	FOnIceHoverIndex OnHoverDelegate;

	TArray<FIceSettingsRowDef> Rows;
	TArray<TSharedPtr<FSlateRoundedBoxBrush>> RowBrushes;
	FButtonStyle InvisibleBtnStyle;
};

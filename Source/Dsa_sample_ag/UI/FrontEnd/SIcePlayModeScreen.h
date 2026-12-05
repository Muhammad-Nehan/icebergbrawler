#pragma once

#include "CoreMinimal.h"
#include "UI/FrontEnd/IceFrontEndTypes.h"
#include "UI/IceBrawlerUIStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class SEditableTextBox;

class SIcePlayModeScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SIcePlayModeScreen)
		: _Theme(nullptr)
		, _SelectedIndex(0)
		, _ErrorMessage(FText::GetEmpty())
		, _LanBusyText(FText::GetEmpty())
		, _SoloBusyText(FText::GetEmpty())
	{}
		SLATE_ARGUMENT(const IceBrawlerUI::FIceBrawlerUITheme*, Theme)
		SLATE_ATTRIBUTE(int32, SelectedIndex)
		SLATE_ATTRIBUTE(FText, ErrorMessage)
		SLATE_ATTRIBUTE(FText, LanBusyText)
		SLATE_ATTRIBUTE(FText, SoloBusyText)
		SLATE_EVENT(FSimpleDelegate, OnSelectLan)
		SLATE_EVENT(FSimpleDelegate, OnSelectSolo)
		SLATE_EVENT(FSimpleDelegate, OnBack)
		SLATE_EVENT(FSimpleDelegate, OnCommitName)
		SLATE_EVENT(FOnIceHoverIndex, OnHoverIndex)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void OnEnter();
	FString GetEnteredName() const;
	void SetEnteredName(const FString& InName);
	bool IsTextEntryFocused() const;
	void FocusName();

private:
	const IceBrawlerUI::FIceBrawlerUITheme* Theme = nullptr;
	TAttribute<int32> SelectedIndexAttr;
	TAttribute<FText> ErrorMessageAttr;
	TSharedPtr<SEditableTextBox> NameTextBox;
};

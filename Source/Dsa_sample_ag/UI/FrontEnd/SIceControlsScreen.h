#pragma once

#include "CoreMinimal.h"
#include "UI/IceBrawlerUIStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class SIceControlsScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SIceControlsScreen)
		: _Theme(nullptr)
	{}
		SLATE_ARGUMENT(const IceBrawlerUI::FIceBrawlerUITheme*, Theme)
		SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void OnEnter() {}

private:
	TSharedRef<SWidget> BuildColumn(const IceBrawlerUI::FIceBrawlerUITheme* Theme, const TCHAR* ColumnTitle, const TArray<TPair<const TCHAR*, const TCHAR*>>& Bindings);
};

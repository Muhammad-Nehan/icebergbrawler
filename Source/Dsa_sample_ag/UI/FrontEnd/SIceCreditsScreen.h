#pragma once

#include "CoreMinimal.h"
#include "UI/IceBrawlerUIStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class SIceCreditsScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SIceCreditsScreen)
		: _Theme(nullptr)
	{}
		SLATE_ARGUMENT(const IceBrawlerUI::FIceBrawlerUITheme*, Theme)
		SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void OnEnter() {}
};

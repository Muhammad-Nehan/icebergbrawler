#pragma once

#include "CoreMinimal.h"
#include "UI/FrontEnd/IceFrontEndTypes.h"
#include "UI/IceBrawlerUIStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class SIceMenuButton;

class SIceMainMenuScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SIceMainMenuScreen)
		: _Theme(nullptr)
		, _SelectedIndex(0)
	{}
		SLATE_ARGUMENT(const IceBrawlerUI::FIceBrawlerUITheme*, Theme)
		SLATE_ATTRIBUTE(int32, SelectedIndex)
		SLATE_EVENT(FSimpleDelegate, OnPlayGame)
		SLATE_EVENT(FSimpleDelegate, OnSettings)
		SLATE_EVENT(FSimpleDelegate, OnCredits)
		SLATE_EVENT(FSimpleDelegate, OnExitGame)
		SLATE_EVENT(FOnIceHoverIndex, OnHoverIndex)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void OnEnter();
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	const IceBrawlerUI::FIceBrawlerUITheme* Theme = nullptr;
	TAttribute<int32> SelectedIndexAttr;
	TSharedPtr<SBox> ButtonSlideWrappers[4];
	TSharedPtr<SIceMenuButton> MenuButtons[4];
	float EntranceElapsed = 0.0f;
};

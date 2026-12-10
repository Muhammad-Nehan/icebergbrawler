#pragma once

#include "CoreMinimal.h"
#include "UI/IceBrawlerUIStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class SBox;
class SImage;
class STextBlock;

class SIceLoadingScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SIceLoadingScreen)
		: _Theme(nullptr)
		, _PreloadProgress(1.0f)
	{}
		SLATE_ARGUMENT(const IceBrawlerUI::FIceBrawlerUITheme*, Theme)
		SLATE_ATTRIBUTE(float, PreloadProgress)
		SLATE_EVENT(FSimpleDelegate, OnFinished)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void OnEnter();
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	const IceBrawlerUI::FIceBrawlerUITheme* Theme = nullptr;
	TAttribute<float> PreloadProgressAttr;
	FSimpleDelegate OnFinishedDelegate;

	TSharedPtr<SWidget> BackdropScaleHolder;
	TSharedPtr<SWidget> LogoContainer;
	TSharedPtr<SBox> ProgressFillClipBox;
	TSharedPtr<SBox> ShimmerBox;
	TSharedPtr<STextBlock> StatusTextBlock;
	TSharedPtr<STextBlock> PercentTextBlock;
	TSharedPtr<STextBlock> TipTextBlock;

	float ElapsedSec = 0.0f;
	float DisplayedProgress = 0.0f;
	float FinishHoldSec = 0.0f;
	bool bFinishedFired = false;
	int32 LastTipIdx = -1;
};

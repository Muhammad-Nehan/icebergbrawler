#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"
#include "UI/FrontEnd/IceFrontEndTypes.h"
#include "UI/IceBrawlerUIStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class SButton;
class STextBlock;

class SIceGradient : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SIceGradient)
		: _Orientation(Orient_Vertical)
		, _CornerRadius(FVector4f(0.0f))
	{}
		SLATE_ARGUMENT(TArray<FSlateGradientStop>, Stops)
		SLATE_ARGUMENT(EOrientation, Orientation)
		SLATE_ARGUMENT(FVector4f, CornerRadius)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override { return FVector2D::ZeroVector; }

private:
	TArray<FSlateGradientStop> Stops;
	mutable TArray<FSlateGradientStop> CachedScaledStops;
	mutable FVector2f CachedGradientSize = FVector2f(-1.0f, -1.0f);
	EOrientation Orientation = Orient_Vertical;
	FVector4f CornerRadius = FVector4f(0.0f);
};

class SIceSnowfall : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SIceSnowfall)
		: _FlakeCount(72)
	{}
		SLATE_ARGUMENT(int32, FlakeCount)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override { return FVector2D::ZeroVector; }

private:
	struct FFlake
	{
		float X = 0.0f;
		float Y = 0.0f;
		float Size = 2.0f;
		float Speed = 30.0f;
		float Alpha = 0.5f;
		float Phase = 0.0f;
		float SwayFreq = 1.2f;
		float SwayAmp = 14.0f;
	};

	void EnsureInitialized(const FVector2D& Bounds);

	TArray<FFlake> Flakes;
	FVector2D LastBounds = FVector2D::ZeroVector;
	FSlateRoundedBoxBrush FlakeBrush = FSlateRoundedBoxBrush(FLinearColor::White, 2.0f);
	int32 DesiredCount = 72;
	float ElapsedTime = 0.0f;
	bool bInitializedFlakes = false;
};

class SIceIcon : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SIceIcon)
		: _Icon(EIceIcon::Play)
		, _Color(FSlateColor(IceBrawlerUI::Palette::FrostIvory))
		, _Thickness(2.0f)
		, _Size(22.0f)
	{}
		SLATE_ARGUMENT(EIceIcon, Icon)
		SLATE_ATTRIBUTE(FSlateColor, Color)
		SLATE_ARGUMENT(float, Thickness)
		SLATE_ARGUMENT(float, Size)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override { return FVector2D(DesiredSize, DesiredSize); }

private:
	EIceIcon Icon = EIceIcon::Play;
	TAttribute<FSlateColor> ColorAttr;
	float Thickness = 2.0f;
	float DesiredSize = 22.0f;
	FSlateRoundedBoxBrush DotBrush = FSlateRoundedBoxBrush(FLinearColor::White, 8.0f);
};

class SIceSpinner : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SIceSpinner)
		: _Size(26.0f)
		, _Color(IceBrawlerUI::Palette::IceGlow)
	{}
		SLATE_ARGUMENT(float, Size)
		SLATE_ARGUMENT(FLinearColor, Color)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override { return FVector2D(DesiredSize, DesiredSize); }

private:
	float DesiredSize = 26.0f;
	FLinearColor BaseColor = IceBrawlerUI::Palette::IceGlow;
	FSlateRoundedBoxBrush DotBrush = FSlateRoundedBoxBrush(FLinearColor::White, 4.0f);
	float SpinPhase = 0.0f;
};

class SIceMenuButton : public SCompoundWidget
{
public:
	enum class EStyle : uint8
	{
		Primary = 0,
		Compact,
		Ghost
	};

	SLATE_BEGIN_ARGS(SIceMenuButton)
		: _Theme(nullptr)
		, _Icon(EIceIcon::Play)
		, _Style(EStyle::Primary)
		, _Index(0)
		, _IsSelected(false)
	{}
		SLATE_ARGUMENT(const IceBrawlerUI::FIceBrawlerUITheme*, Theme)
		SLATE_ARGUMENT(FText, Label)
		SLATE_ARGUMENT(EIceIcon, Icon)
		SLATE_ARGUMENT(EStyle, Style)
		SLATE_ARGUMENT(int32, Index)
		SLATE_ATTRIBUTE(bool, IsSelected)
		SLATE_EVENT(FOnClicked, OnClicked)
		SLATE_EVENT(FOnIceHoverIndex, OnHovered)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual void OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override;

private:
	const IceBrawlerUI::FIceBrawlerUITheme* Theme = nullptr;
	EStyle Style = EStyle::Primary;
	int32 Index = 0;
	TAttribute<bool> IsSelectedAttr;
	FOnIceHoverIndex OnHoveredDelegate;

	TSharedPtr<SButton> ButtonWidget;
	TSharedPtr<SBox> ContentShiftBox;
	TSharedPtr<SBox> AccentBarBox;
	TSharedPtr<STextBlock> LabelBlock;

	FButtonStyle InvisibleBtnStyle;
	FSlateRoundedBoxBrush BgBrush = FSlateRoundedBoxBrush(IceBrawlerUI::Palette::GlassFill, 10.0f);
	FSlateRoundedBoxBrush GlowBrush = FSlateRoundedBoxBrush(FLinearColor::Transparent, 13.0f);
	bool bHoveredLocal = false;
	bool bVisualsInitialized = false;
	bool bLastPressed = false;
	float HoverAlpha = 0.0f;
};

class SIceModeCard : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SIceModeCard)
		: _Theme(nullptr)
		, _Icon(EIceIcon::Network)
		, _ArtBrush(nullptr)
		, _bHasArt(false)
		, _Index(0)
		, _IsSelected(false)
		, _BusyText(FText::GetEmpty())
	{}
		SLATE_ARGUMENT(const IceBrawlerUI::FIceBrawlerUITheme*, Theme)
		SLATE_ARGUMENT(FText, Title)
		SLATE_ARGUMENT(FText, Description)
		SLATE_ARGUMENT(FText, FooterTag)
		SLATE_ARGUMENT(EIceIcon, Icon)
		SLATE_ARGUMENT(const FSlateBrush*, ArtBrush)
		SLATE_ARGUMENT(bool, bHasArt)
		SLATE_ARGUMENT(int32, Index)
		SLATE_ATTRIBUTE(bool, IsSelected)
		SLATE_ATTRIBUTE(FText, BusyText)
		SLATE_EVENT(FOnClicked, OnClicked)
		SLATE_EVENT(FOnIceHoverIndex, OnHovered)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual void OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override;

private:
	const IceBrawlerUI::FIceBrawlerUITheme* Theme = nullptr;
	int32 Index = 0;
	TAttribute<bool> IsSelectedAttr;
	TAttribute<FText> BusyTextAttr;
	FOnIceHoverIndex OnHoveredDelegate;

	TSharedPtr<SButton> CardButton;
	FButtonStyle InvisibleBtnStyle;
	FSlateRoundedBoxBrush CardBgBrush = FSlateRoundedBoxBrush(IceBrawlerUI::Palette::GlassFill, 14.0f);
	FSlateRoundedBoxBrush GlowBrush = FSlateRoundedBoxBrush(FLinearColor::Transparent, 17.0f);
	FSlateRoundedBoxBrush BadgeBrush = FSlateRoundedBoxBrush(IceBrawlerUI::Palette::NavyDeep, 26.0f);
	FSlateRoundedBoxBrush OverlayScrimBrush = FSlateRoundedBoxBrush(IceBrawlerUI::Palette::NavyDeep, 14.0f);
	bool bHoveredLocal = false;
	bool bVisualsInitialized = false;
	bool bLastPressed = false;
	float HoverAlpha = 0.0f;
};

class SIceToggle : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SIceToggle)
		: _Theme(nullptr)
		, _IsOn(true)
	{}
		SLATE_ARGUMENT(const IceBrawlerUI::FIceBrawlerUITheme*, Theme)
		SLATE_ATTRIBUTE(bool, IsOn)
		SLATE_EVENT(FOnIceToggleChanged, OnToggled)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	const IceBrawlerUI::FIceBrawlerUITheme* Theme = nullptr;
	TAttribute<bool> IsOnAttr;
	FOnIceToggleChanged OnToggledDelegate;

	FButtonStyle InvisibleBtnStyle;
	FSlateRoundedBoxBrush TrackBrush = FSlateRoundedBoxBrush(IceBrawlerUI::Palette::SlateTrack, 16.0f);
	FSlateRoundedBoxBrush KnobBrush = FSlateRoundedBoxBrush(IceBrawlerUI::Palette::FrostIvory, 12.0f);
	TSharedPtr<SBox> KnobTransformBox;
	bool bVisualsInitialized = false;
	float KnobT = 1.0f;
};

class SIceKeycap : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SIceKeycap)
		: _Theme(nullptr)
	{}
		SLATE_ARGUMENT(const IceBrawlerUI::FIceBrawlerUITheme*, Theme)
		SLATE_ARGUMENT(FText, KeyText)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FSlateRoundedBoxBrush CapBrush = FSlateRoundedBoxBrush(IceBrawlerUI::Palette::SlateRecessed, 6.0f);
};

namespace IceBrawlerFrontEndUI
{
	TSharedRef<SWidget> MakeFrostPanel(
		const IceBrawlerUI::FIceBrawlerUITheme* Theme,
		const TSharedRef<SWidget>& Content,
		const FMargin& Padding = FMargin(36.0f, 32.0f));

	TSharedRef<SWidget> MakePanelHeader(
		const IceBrawlerUI::FIceBrawlerUITheme* Theme,
		EIceIcon Icon,
		const FText& Title,
		const FText& Subtitle = FText::GetEmpty());
}

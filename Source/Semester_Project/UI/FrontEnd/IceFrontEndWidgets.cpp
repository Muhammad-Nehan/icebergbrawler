#include "UI/FrontEnd/IceFrontEndWidgets.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateLayoutTransform.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const IceBrawlerUI::FIceBrawlerUITheme& ResolveTheme(const IceBrawlerUI::FIceBrawlerUITheme* InTheme)
	{
		if (InTheme != nullptr)
		{
			return *InTheme;
		}
		static IceBrawlerUI::FIceBrawlerUITheme FallbackTheme;
		static bool bInitFallback = false;
		if (!bInitFallback)
		{
			FallbackTheme.Initialize();
			bInitFallback = true;
		}
		return FallbackTheme;
	}

	FSlateFontInfo MakeSafeDisplayFont(const IceBrawlerUI::FIceBrawlerUITheme* Theme, float Size, int32 Tracking)
	{
		return ResolveTheme(Theme).FontDisplay(Size, Tracking);
	}

	FSlateFontInfo MakeSafeBodyFont(const IceBrawlerUI::FIceBrawlerUITheme* Theme, float Size, bool bBold = false, int32 Tracking = 0)
	{
		return ResolveTheme(Theme).FontBody(Size, bBold, Tracking);
	}

	FSlateFontInfo MakeSafeNumericFont(const IceBrawlerUI::FIceBrawlerUITheme* Theme, float Size, int32 Tracking)
	{
		return ResolveTheme(Theme).FontNumeric(Size, Tracking);
	}

	FButtonStyle MakeInvisibleButtonStyle()
	{
		FSlateNoResource EmptyBrush;
		return FButtonStyle()
			.SetNormal(EmptyBrush)
			.SetHovered(EmptyBrush)
			.SetPressed(EmptyBrush)
			.SetDisabled(EmptyBrush)
			.SetNormalPadding(FMargin(0.0f))
			.SetPressedPadding(FMargin(0.0f));
	}

	class SIceFrostPanelContainer : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SIceFrostPanelContainer)
			: _Padding(FMargin(36.0f, 32.0f))
		{}
			SLATE_DEFAULT_SLOT(FArguments, Content)
			SLATE_ARGUMENT(FMargin, Padding)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			FLinearColor FrostedFill = IceBrawlerUI::Palette::GlassFill;
			FrostedFill.A = FMath::Max(FrostedFill.A, 0.90f);
			PanelBrush = FSlateRoundedBoxBrush(
				FrostedFill,
				18.0f,
				IceBrawlerUI::Palette::IceEdge,
				1.2f);

			ChildSlot
			[
				SNew(SBorder)
				.BorderImage(&PanelBrush)
				.Padding(InArgs._Padding)
				[
					InArgs._Content.Widget
				]
			];
		}

	private:
		FSlateRoundedBoxBrush PanelBrush = FSlateRoundedBoxBrush(IceBrawlerUI::Palette::GlassFill, 18.0f);
	};
}

// ============================================================================
// SIceGradient
// ============================================================================

void SIceGradient::Construct(const FArguments& InArgs)
{
	Stops = InArgs._Stops;
	Orientation = InArgs._Orientation;
	CornerRadius = InArgs._CornerRadius;
	SetVisibility(EVisibility::HitTestInvisible);
}

int32 SIceGradient::OnPaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	if (Stops.Num() >= 2)
	{
		const FVector2f LocalSize = AllottedGeometry.GetLocalSize();
		if (!LocalSize.Equals(CachedGradientSize, 0.5f) || CachedScaledStops.Num() != Stops.Num())
		{
			CachedGradientSize = LocalSize;
			CachedScaledStops = Stops;
			for (FSlateGradientStop& Stop : CachedScaledStops)
			{
				Stop.Position.X *= LocalSize.X;
				Stop.Position.Y *= LocalSize.Y;
			}
		}
		FSlateDrawElement::MakeGradient(
			OutDrawElements,
			LayerId,
			AllottedGeometry.ToPaintGeometry(),
			CachedScaledStops,
			Orientation,
			ESlateDrawEffect::None,
			CornerRadius);
	}
	return LayerId;
}

// ============================================================================
// SIceSnowfall
// ============================================================================

void SIceSnowfall::Construct(const FArguments& InArgs)
{
	DesiredCount = FMath::Max(16, InArgs._FlakeCount);
	FlakeBrush = FSlateRoundedBoxBrush(FLinearColor::White, 2.0f);
	SetVisibility(EVisibility::HitTestInvisible);
	SetCanTick(true);
}

void SIceSnowfall::EnsureInitialized(const FVector2D& Bounds)
{
	if (Bounds.X < 10.0 || Bounds.Y < 10.0)
	{
		return;
	}
	if (!bInitializedFlakes)
	{
		bInitializedFlakes = true;
		Flakes.SetNum(DesiredCount);
		for (int32 i = 0; i < DesiredCount; ++i)
		{
			FFlake& F = Flakes[i];
			F.X = FMath::FRandRange(0.0f, static_cast<float>(Bounds.X));
			F.Y = FMath::FRandRange(0.0f, static_cast<float>(Bounds.Y));
			F.Size = FMath::FRandRange(1.5f, 4.0f);
			F.Speed = FMath::FRandRange(18.0f, 55.0f);
			F.Alpha = FMath::FRandRange(0.25f, 0.80f);
			F.Phase = FMath::FRandRange(0.0f, 6.283f);
			F.SwayFreq = FMath::FRandRange(0.7f, 1.8f);
			F.SwayAmp = FMath::FRandRange(8.0f, 22.0f);
		}
	}
	LastBounds = Bounds;
}

void SIceSnowfall::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	if (!GetVisibility().IsVisible())
	{
		return;
	}
	const FVector2D Bounds = AllottedGeometry.GetLocalSize();
	EnsureInitialized(Bounds);
	if (!bInitializedFlakes || Bounds.X < 10.0 || Bounds.Y < 10.0)
	{
		return;
	}

	const float Dt = FMath::Min(InDeltaTime, 0.05f);
	ElapsedTime += Dt;
	const float W = static_cast<float>(Bounds.X);
	const float H = static_cast<float>(Bounds.Y);

	for (FFlake& F : Flakes)
	{
		F.Y += F.Speed * Dt;
		F.X += FMath::Sin(ElapsedTime * F.SwayFreq + F.Phase) * F.SwayAmp * Dt;
		if (F.Y > H + 6.0f)
		{
			F.Y = -6.0f;
			F.X = FMath::FRandRange(0.0f, W);
		}
		if (F.X < -8.0f)
		{
			F.X = W + 4.0f;
		}
		else if (F.X > W + 8.0f)
		{
			F.X = -4.0f;
		}
	}
}

int32 SIceSnowfall::OnPaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	if (!bInitializedFlakes)
	{
		return LayerId;
	}

	const float ParentAlpha = InWidgetStyle.GetColorAndOpacityTint().A;
	for (const FFlake& F : Flakes)
	{
		FLinearColor Tint(0.88f, 0.95f, 1.0f, F.Alpha * ParentAlpha);
		FSlateDrawElement::MakeBox(
			OutDrawElements,
			LayerId,
			AllottedGeometry.ToPaintGeometry(FVector2f(F.Size, F.Size), FSlateLayoutTransform(FVector2f(F.X, F.Y))),
			&FlakeBrush,
			ESlateDrawEffect::None,
			Tint);
	}
	return LayerId;
}

// ============================================================================
// SIceIcon
// ============================================================================

void SIceIcon::Construct(const FArguments& InArgs)
{
	Icon = InArgs._Icon;
	ColorAttr = InArgs._Color;
	Thickness = InArgs._Thickness;
	DesiredSize = InArgs._Size;
	DotBrush = FSlateRoundedBoxBrush(FLinearColor::White, 8.0f);
	SetVisibility(EVisibility::HitTestInvisible);
}

int32 SIceIcon::OnPaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	const FVector2f GeomSize = AllottedGeometry.GetLocalSize();
	const float Dim = FMath::Max(4.0f, FMath::Min(GeomSize.X, GeomSize.Y));
	const FVector2f Origin = (GeomSize - FVector2f(Dim, Dim)) * 0.5f;

	const FLinearColor Tint = ColorAttr.Get(FSlateColor(IceBrawlerUI::Palette::FrostIvory)).GetSpecifiedColor()
		* InWidgetStyle.GetColorAndOpacityTint();

	auto P = [&](float NX, float NY) -> FVector2f
	{
		return Origin + FVector2f(NX * Dim, NY * Dim);
	};

	auto Stroke = [&](TArray<FVector2f> Pts, float StrokeMul = 1.0f)
	{
		FSlateDrawElement::MakeLines(
			OutDrawElements,
			LayerId,
			AllottedGeometry.ToPaintGeometry(),
			MoveTemp(Pts),
			ESlateDrawEffect::None,
			Tint,
			true,
			FMath::Max(1.2f, Thickness * StrokeMul));
	};

	auto DrawCircle = [&](float CX, float CY, float R, int32 Segs, float StrokeMul = 1.0f)
	{
		TArray<FVector2f> Pts;
		Pts.Reserve(Segs + 1);
		for (int32 i = 0; i <= Segs; ++i)
		{
			const float Angle = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(Segs);
			Pts.Add(P(CX + FMath::Cos(Angle) * R, CY + FMath::Sin(Angle) * R));
		}
		Stroke(MoveTemp(Pts), StrokeMul);
	};

	auto DrawBoxDot = [&](float CX, float CY, float RX, float RY, float AngleRad = 0.0f)
	{
		const int32 Segs = 12;
		const float CosA = FMath::Cos(AngleRad);
		const float SinA = FMath::Sin(AngleRad);
		TArray<FVector2f> Pts;
		Pts.Reserve(Segs + 1);
		for (int32 i = 0; i <= Segs; ++i)
		{
			const float T = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(Segs);
			const float LX = FMath::Cos(T) * RX;
			const float LY = FMath::Sin(T) * RY;
			Pts.Add(P(CX + LX * CosA - LY * SinA, CY + LX * SinA + LY * CosA));
		}
		Stroke(MoveTemp(Pts), 0.95f);
	};

	switch (Icon)
	{
	case EIceIcon::Play:
		Stroke({ P(0.28f, 0.17f), P(0.84f, 0.50f), P(0.28f, 0.83f), P(0.28f, 0.17f) });
		break;

	case EIceIcon::Gear:
	{
		DrawCircle(0.50f, 0.50f, 0.16f, 16);
		TArray<FVector2f> Teeth;
		const int32 NumTeeth = 8;
		for (int32 i = 0; i < NumTeeth; ++i)
		{
			const float BaseA = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(NumTeeth);
			const float Step = (2.0f * PI) / static_cast<float>(NumTeeth);
			const float A0 = BaseA - Step * 0.22f;
			const float A1 = BaseA - Step * 0.12f;
			const float A2 = BaseA + Step * 0.12f;
			const float A3 = BaseA + Step * 0.22f;
			Teeth.Add(P(0.5f + FMath::Cos(A0) * 0.30f, 0.5f + FMath::Sin(A0) * 0.30f));
			Teeth.Add(P(0.5f + FMath::Cos(A1) * 0.43f, 0.5f + FMath::Sin(A1) * 0.43f));
			Teeth.Add(P(0.5f + FMath::Cos(A2) * 0.43f, 0.5f + FMath::Sin(A2) * 0.43f));
			Teeth.Add(P(0.5f + FMath::Cos(A3) * 0.30f, 0.5f + FMath::Sin(A3) * 0.30f));
		}
		if (Teeth.Num() > 0)
		{
			const FVector2f FirstTooth = Teeth[0];
			Teeth.Add(FirstTooth);
			Stroke(MoveTemp(Teeth), 0.9f);
		}
		break;
	}

	case EIceIcon::Star:
	{
		TArray<FVector2f> StarPts;
		for (int32 i = 0; i <= 10; ++i)
		{
			const float Angle = -PI * 0.5f + (PI * static_cast<float>(i)) / 5.0f;
			const float R = (i % 2 == 0) ? 0.44f : 0.19f;
			StarPts.Add(P(0.5f + FMath::Cos(Angle) * R, 0.52f + FMath::Sin(Angle) * R));
		}
		Stroke(MoveTemp(StarPts));
		break;
	}

	case EIceIcon::ArrowLeft:
		Stroke({ P(0.84f, 0.50f), P(0.20f, 0.50f) });
		Stroke({ P(0.46f, 0.24f), P(0.20f, 0.50f), P(0.46f, 0.76f) });
		break;

	case EIceIcon::ChevronRight:
		Stroke({ P(0.36f, 0.22f), P(0.66f, 0.50f), P(0.36f, 0.78f) });
		break;

	case EIceIcon::Exit:
		Stroke({ P(0.52f, 0.16f), P(0.18f, 0.16f), P(0.18f, 0.84f), P(0.52f, 0.84f) });
		Stroke({ P(0.40f, 0.50f), P(0.86f, 0.50f) });
		Stroke({ P(0.68f, 0.32f), P(0.86f, 0.50f), P(0.68f, 0.68f) });
		break;

	case EIceIcon::Music:
		Stroke({ P(0.36f, 0.72f), P(0.36f, 0.24f), P(0.80f, 0.16f), P(0.80f, 0.64f) });
		Stroke({ P(0.36f, 0.36f), P(0.80f, 0.28f) }, 0.85f);
		DrawBoxDot(0.27f, 0.75f, 0.11f, 0.08f, -0.30f);
		DrawBoxDot(0.71f, 0.67f, 0.11f, 0.08f, -0.30f);
		break;

	case EIceIcon::Controls:
		Stroke({
			P(0.22f, 0.30f), P(0.78f, 0.30f), P(0.88f, 0.42f), P(0.86f, 0.72f),
			P(0.74f, 0.76f), P(0.64f, 0.60f), P(0.36f, 0.60f), P(0.26f, 0.76f),
			P(0.14f, 0.72f), P(0.12f, 0.42f), P(0.22f, 0.30f)
		});
		Stroke({ P(0.26f, 0.46f), P(0.40f, 0.46f) }, 0.9f);
		Stroke({ P(0.33f, 0.39f), P(0.33f, 0.53f) }, 0.9f);
		DrawBoxDot(0.65f, 0.49f, 0.045f, 0.045f);
		DrawBoxDot(0.75f, 0.42f, 0.045f, 0.045f);
		break;

	case EIceIcon::Network:
		Stroke({ P(0.50f, 0.26f), P(0.50f, 0.50f) }, 0.9f);
		Stroke({ P(0.50f, 0.50f), P(0.22f, 0.74f) }, 0.9f);
		Stroke({ P(0.50f, 0.50f), P(0.78f, 0.74f) }, 0.9f);
		Stroke({ P(0.26f, 0.78f), P(0.74f, 0.78f) }, 0.65f);
		DrawCircle(0.50f, 0.20f, 0.10f, 12);
		DrawCircle(0.50f, 0.50f, 0.09f, 12);
		DrawCircle(0.20f, 0.78f, 0.10f, 12);
		DrawCircle(0.80f, 0.78f, 0.10f, 12);
		break;

	case EIceIcon::Paw:
		DrawBoxDot(0.50f, 0.65f, 0.19f, 0.16f);
		DrawBoxDot(0.23f, 0.42f, 0.075f, 0.105f, -0.35f);
		DrawBoxDot(0.40f, 0.27f, 0.075f, 0.110f, -0.12f);
		DrawBoxDot(0.60f, 0.27f, 0.075f, 0.110f, 0.12f);
		DrawBoxDot(0.77f, 0.42f, 0.075f, 0.105f, 0.35f);
		break;

	case EIceIcon::Keyboard:
		Stroke({ P(0.10f, 0.24f), P(0.90f, 0.24f), P(0.90f, 0.76f), P(0.10f, 0.76f), P(0.10f, 0.24f) });
		Stroke({ P(0.20f, 0.38f), P(0.32f, 0.38f) }, 0.9f);
		Stroke({ P(0.40f, 0.38f), P(0.52f, 0.38f) }, 0.9f);
		Stroke({ P(0.60f, 0.38f), P(0.80f, 0.38f) }, 0.9f);
		Stroke({ P(0.20f, 0.51f), P(0.44f, 0.51f) }, 0.9f);
		Stroke({ P(0.52f, 0.51f), P(0.80f, 0.51f) }, 0.9f);
		Stroke({ P(0.28f, 0.64f), P(0.72f, 0.64f) }, 1.0f);
		break;
	}

	return LayerId;
}

// ============================================================================
// SIceSpinner
// ============================================================================

void SIceSpinner::Construct(const FArguments& InArgs)
{
	DesiredSize = InArgs._Size;
	BaseColor = InArgs._Color;
	DotBrush = FSlateRoundedBoxBrush(FLinearColor::White, 4.0f);
	SetVisibility(EVisibility::HitTestInvisible);
	SetCanTick(true);
}

void SIceSpinner::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SpinPhase = FMath::Fmod(SpinPhase + InDeltaTime * 5.2f, 8.0f);
}

int32 SIceSpinner::OnPaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	const FVector2f Sz = AllottedGeometry.GetLocalSize();
	const float Dim = FMath::Min(Sz.X, Sz.Y);
	const FVector2f Center = Sz * 0.5f;
	const float Radius = Dim * 0.36f;
	const float DotSize = FMath::Max(3.0f, Dim * 0.16f);
	const float ParentAlpha = InWidgetStyle.GetColorAndOpacityTint().A;

	for (int32 i = 0; i < 8; ++i)
	{
		const float Angle = (2.0f * PI * static_cast<float>(i)) / 8.0f - PI * 0.5f;
		float Dist = SpinPhase - static_cast<float>(i);
		if (Dist < 0.0f)
		{
			Dist += 8.0f;
		}
		const float Alpha = FMath::Clamp(1.0f - (Dist / 7.0f), 0.14f, 1.0f) * ParentAlpha;
		const FVector2f Pos = Center + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius - FVector2f(DotSize * 0.5f, DotSize * 0.5f);
		FLinearColor Tint = BaseColor;
		Tint.A *= Alpha;
		FSlateDrawElement::MakeBox(
			OutDrawElements,
			LayerId,
			AllottedGeometry.ToPaintGeometry(FVector2f(DotSize, DotSize), FSlateLayoutTransform(Pos)),
			&DotBrush,
			ESlateDrawEffect::None,
			Tint);
	}
	return LayerId;
}

// ============================================================================
// SIceMenuButton
// ============================================================================

void SIceMenuButton::Construct(const FArguments& InArgs)
{
	Theme = InArgs._Theme;
	Style = InArgs._Style;
	Index = InArgs._Index;
	IsSelectedAttr = InArgs._IsSelected;
	OnHoveredDelegate = InArgs._OnHovered;

	InvisibleBtnStyle = MakeInvisibleButtonStyle();
	const float Radius = (Style == EStyle::Ghost) ? 8.0f : 10.0f;
	BgBrush = FSlateRoundedBoxBrush(IceBrawlerUI::Palette::GlassFill, Radius, IceBrawlerUI::Palette::IceEdge, 1.4f);
	GlowBrush = FSlateRoundedBoxBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), Radius + 3.0f, FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), 5.0f);

	const bool bPrimary = (Style == EStyle::Primary);
	const bool bCompact = (Style == EStyle::Compact);
	const float MinW = bPrimary ? 400.0f : (bCompact ? 170.0f : 190.0f);
	const float MinH = bPrimary ? 66.0f : (bCompact ? 48.0f : 44.0f);
	const float IconSz = bPrimary ? 22.0f : 18.0f;
	const FSlateFontInfo FontInfo = bPrimary
		? MakeSafeBodyFont(Theme, 18.0f, true, 140)
		: (bCompact ? MakeSafeBodyFont(Theme, 14.5f, true, 110) : MakeSafeBodyFont(Theme, 13.5f, true, 120));

	SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	SetCanTick(true);

	TSharedRef<SWidget> Inner = SAssignNew(ButtonWidget, SButton)
		.ButtonStyle(&InvisibleBtnStyle)
		.IsFocusable(false)
		.ContentPadding(0.0f)
		.OnClicked(InArgs._OnClicked)
		[
			SNew(SBorder)
			.BorderImage(&GlowBrush)
			.Padding(0.0f)
			[
				SNew(SBorder)
				.BorderImage(&BgBrush)
				.Padding(0.0f)
				[
					SNew(SOverlay)

					+ SOverlay::Slot()
					.HAlign(HAlign_Left)
					.VAlign(VAlign_Fill)
					[
						SAssignNew(AccentBarBox, SBox)
						.WidthOverride(bPrimary ? 4.5f : 3.5f)
						.RenderTransformPivot(FVector2D(0.5f, 0.5f))
						[
							SNew(SBorder)
							.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
							.BorderBackgroundColor(IceBrawlerUI::Palette::PolarBrass)
						]
					]

					+ SOverlay::Slot()
					.HAlign(bCompact ? HAlign_Center : HAlign_Left)
					.VAlign(VAlign_Center)
					.Padding(bCompact ? FMargin(20.0f, 0.0f) : FMargin(24.0f, 0.0f, 20.0f, 0.0f))
					[
						SAssignNew(ContentShiftBox, SBox)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot()
							.AutoWidth()
							.VAlign(VAlign_Center)
							.Padding(0.0f, 0.0f, 14.0f, 0.0f)
							[
								SNew(SIceIcon)
								.Icon(InArgs._Icon)
								.Size(IconSz)
								.Thickness(2.1f)
								.Color_Lambda([this]()
								{
									const bool bSelected = IsSelectedAttr.Get(false);
									if (bSelected || bHoveredLocal)
									{
										return FSlateColor(IceBrawlerUI::Palette::PolarBrassBright);
									}
									return FSlateColor(FMath::Lerp(IceBrawlerUI::Palette::CoolMist, IceBrawlerUI::Palette::FrostIvory, HoverAlpha));
								})
							]
							+ SHorizontalBox::Slot()
							.AutoWidth()
							.VAlign(VAlign_Center)
							[
								SAssignNew(LabelBlock, STextBlock)
								.Font(FontInfo)
								.Text(InArgs._Label)
								.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
							]
						]
					]
				]
			]
		];

	ChildSlot
	[
		SNew(SBox)
		.MinDesiredWidth(MinW)
		.MinDesiredHeight(MinH)
		[
			Inner
		]
	];
}

void SIceMenuButton::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	const bool bSelected = IsSelectedAttr.Get(false);
	const bool bHot = bHoveredLocal || bSelected;
	const float TargetAlpha = bHot ? 1.0f : 0.0f;
	const float NewHover = FMath::FInterpTo(HoverAlpha, TargetAlpha, FMath::Min(InDeltaTime, 0.05f), 18.0f);
	const bool bPressed = ButtonWidget.IsValid() && ButtonWidget->IsPressed();
	if (bVisualsInitialized && bPressed == bLastPressed && FMath::IsNearlyEqual(NewHover, HoverAlpha, 0.0005f) && FMath::IsNearlyEqual(NewHover, TargetAlpha, 0.0005f))
	{
		return;
	}
	HoverAlpha = NewHover;
	bLastPressed = bPressed;
	bVisualsInitialized = true;

	const FLinearColor BaseFill = (Style == EStyle::Ghost)
		? FLinearColor(0.015f, 0.038f, 0.082f, 0.42f)
		: IceBrawlerUI::Palette::GlassFill;
	const FLinearColor HotFill(0.075f, 0.165f, 0.295f, 0.92f);
	BgBrush.TintColor = FSlateColor(FMath::Lerp(BaseFill, HotFill, HoverAlpha));

	const FLinearColor RestEdge = (Style == EStyle::Ghost)
		? FLinearColor(0.55f, 0.80f, 1.00f, 0.18f)
		: IceBrawlerUI::Palette::IceEdge;
	BgBrush.OutlineSettings.Color = FSlateColor(FMath::Lerp(RestEdge, IceBrawlerUI::Palette::PolarBrass, HoverAlpha));

	FLinearColor GlowTint = IceBrawlerUI::Palette::PolarBrass;
	GlowTint.A = 0.26f * HoverAlpha;
	GlowBrush.OutlineSettings.Color = FSlateColor(GlowTint);

	if (AccentBarBox.IsValid())
	{
		AccentBarBox->SetRenderTransform(FSlateRenderTransform(FScale2D(1.0f, FMath::Clamp(HoverAlpha, 0.0f, 1.0f))));
		AccentBarBox->SetRenderOpacity(HoverAlpha);
	}

	if (ContentShiftBox.IsValid() && Style != EStyle::Compact)
	{
		ContentShiftBox->SetRenderTransform(FSlateRenderTransform(FVector2D(6.0f * HoverAlpha, 0.0f)));
	}

	if (LabelBlock.IsValid())
	{
		const FLinearColor TextCol = FMath::Lerp(IceBrawlerUI::Palette::CoolMist, IceBrawlerUI::Palette::FrostIvory, HoverAlpha);
		LabelBlock->SetColorAndOpacity(FSlateColor(TextCol));
	}

	const float Scale = bPressed ? 0.97f : FMath::Lerp(1.0f, 1.025f, HoverAlpha);
	SetRenderTransform(FSlateRenderTransform(FScale2D(Scale, Scale)));
}

void SIceMenuButton::OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	SCompoundWidget::OnMouseEnter(MyGeometry, MouseEvent);
	bHoveredLocal = true;
	OnHoveredDelegate.ExecuteIfBound(Index);
}

void SIceMenuButton::OnMouseLeave(const FPointerEvent& MouseEvent)
{
	SCompoundWidget::OnMouseLeave(MouseEvent);
	bHoveredLocal = false;
}

// ============================================================================
// SIceModeCard
// ============================================================================

void SIceModeCard::Construct(const FArguments& InArgs)
{
	Theme = InArgs._Theme;
	Index = InArgs._Index;
	IsSelectedAttr = InArgs._IsSelected;
	BusyTextAttr = InArgs._BusyText;
	OnHoveredDelegate = InArgs._OnHovered;

	InvisibleBtnStyle = MakeInvisibleButtonStyle();
	CardBgBrush = FSlateRoundedBoxBrush(IceBrawlerUI::Palette::GlassFill, 14.0f, IceBrawlerUI::Palette::IceEdge, 1.6f);
	GlowBrush = FSlateRoundedBoxBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), 17.0f, FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), 6.0f);
	BadgeBrush = FSlateRoundedBoxBrush(FLinearColor(0.020f, 0.055f, 0.115f, 0.96f), 26.0f, IceBrawlerUI::Palette::PolarBrass, 1.8f);
	OverlayScrimBrush = FSlateRoundedBoxBrush(FLinearColor(0.008f, 0.020f, 0.048f, 0.86f), 14.0f);

	const FLinearColor FillBottom = IceBrawlerUI::Palette::GlassFill;

	TArray<FSlateGradientStop> ArtFadeStops;
	ArtFadeStops.Add(FSlateGradientStop(FVector2D(0.0f, 0.0f), FLinearColor(0.010f, 0.026f, 0.058f, 0.05f)));
	ArtFadeStops.Add(FSlateGradientStop(FVector2D(0.0f, 0.62f), FLinearColor(0.014f, 0.036f, 0.078f, 0.35f)));
	ArtFadeStops.Add(FSlateGradientStop(FVector2D(0.0f, 1.0f), FLinearColor(FillBottom.R, FillBottom.G, FillBottom.B, 0.96f)));

	TArray<FSlateGradientStop> FallbackBgStops;
	FallbackBgStops.Add(FSlateGradientStop(FVector2D(0.0f, 0.0f), FLinearColor(0.035f, 0.110f, 0.220f, 0.95f)));
	FallbackBgStops.Add(FSlateGradientStop(FVector2D(0.5f, 0.55f), FLinearColor(0.018f, 0.062f, 0.135f, 0.95f)));
	FallbackBgStops.Add(FSlateGradientStop(FVector2D(1.0f, 1.0f), IceBrawlerUI::Palette::NavyDeep));

	TSharedRef<SWidget> ArtWidget = (InArgs._bHasArt && InArgs._ArtBrush != nullptr)
		? StaticCastSharedRef<SWidget>(
			SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFill)
			[
				SNew(SImage)
				.Image(InArgs._ArtBrush)
			])
		: StaticCastSharedRef<SWidget>(
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SIceGradient)
				.Stops(FallbackBgStops)
				.Orientation(Orient_Horizontal)
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SIceIcon)
				.Icon(InArgs._Icon)
				.Size(96.0f)
				.Thickness(2.6f)
				.Color(FSlateColor(FLinearColor(0.58f, 0.84f, 1.0f, 0.38f)))
			]);

	SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	SetCanTick(true);

	ChildSlot
	[
		SNew(SBox)
		.WidthOverride(400.0f)
		[
			SAssignNew(CardButton, SButton)
			.ButtonStyle(&InvisibleBtnStyle)
			.IsFocusable(false)
			.ContentPadding(0.0f)
			.OnClicked(InArgs._OnClicked)
			[
				SNew(SBorder)
				.BorderImage(&GlowBrush)
				.Padding(0.0f)
				[
					SNew(SBorder)
					.BorderImage(&CardBgBrush)
					.Clipping(EWidgetClipping::ClipToBounds)
					.Padding(0.0f)
					[
						SNew(SOverlay)

						+ SOverlay::Slot()
						[
							SNew(SVerticalBox)

							+ SVerticalBox::Slot()
							.AutoHeight()
							[
								SNew(SBox)
								.HeightOverride(236.0f)
								.Clipping(EWidgetClipping::ClipToBounds)
								[
									SNew(SOverlay)
									+ SOverlay::Slot()
									[
										ArtWidget
									]
									+ SOverlay::Slot()
									[
										SNew(SIceGradient)
										.Stops(ArtFadeStops)
										.Orientation(Orient_Horizontal)
									]
								]
							]

							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(FMargin(26.0f, 32.0f, 26.0f, 24.0f))
							[
								SNew(SVerticalBox)

								+ SVerticalBox::Slot()
								.AutoHeight()
								.Padding(0.0f, 0.0f, 0.0f, 8.0f)
								[
									SNew(STextBlock)
									.Font(MakeSafeDisplayFont(Theme, 28.0f, 80))
									.Text(InArgs._Title)
									.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
								]

								+ SVerticalBox::Slot()
								.AutoHeight()
								.Padding(0.0f, 0.0f, 0.0f, 18.0f)
								[
									SNew(SBox)
									.MinDesiredHeight(44.0f)
									[
										SNew(STextBlock)
										.AutoWrapText(true)
										.Font(MakeSafeBodyFont(Theme, 13.5f, false, 10))
										.Text(InArgs._Description)
										.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
									]
								]

								+ SVerticalBox::Slot()
								.AutoHeight()
								.Padding(0.0f, 0.0f, 0.0f, 12.0f)
								[
									SNew(SBox)
									.HeightOverride(1.0f)
									[
										SNew(SBorder)
										.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
										.BorderBackgroundColor(IceBrawlerUI::Palette::IceHairline)
									]
								]

								+ SVerticalBox::Slot()
								.AutoHeight()
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
									[
										SNew(STextBlock)
										.Font(MakeSafeNumericFont(Theme, 14.5f, 70))
										.Text(InArgs._FooterTag)
										.ColorAndOpacity_Lambda([this]()
										{
											const bool bHot = bHoveredLocal || IsSelectedAttr.Get(false);
											return FSlateColor(bHot ? IceBrawlerUI::Palette::PolarBrass : IceBrawlerUI::Palette::SlateAsh);
										})
									]
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
									[
										SNew(SIceIcon)
										.Icon(EIceIcon::ChevronRight)
										.Size(16.0f)
										.Color_Lambda([this]()
										{
											const bool bHot = bHoveredLocal || IsSelectedAttr.Get(false);
											return FSlateColor(bHot ? IceBrawlerUI::Palette::PolarBrassBright : IceBrawlerUI::Palette::CoolMist);
										})
									]
								]
							]
						]

						// Overlapping circular emblem badge straddling image bottom
						+ SOverlay::Slot()
						.HAlign(HAlign_Left)
						.VAlign(VAlign_Top)
						.Padding(FMargin(24.0f, 208.0f, 0.0f, 0.0f))
						[
							SNew(SBox)
							.WidthOverride(52.0f)
							.HeightOverride(52.0f)
							[
								SNew(SBorder)
								.BorderImage(&BadgeBrush)
								.HAlign(HAlign_Center)
								.VAlign(VAlign_Center)
								[
									SNew(SIceIcon)
									.Icon(InArgs._Icon)
									.Size(24.0f)
									.Thickness(2.1f)
									.Color(FSlateColor(IceBrawlerUI::Palette::PolarBrassBright))
								]
							]
						]

						// Busy overlay while connecting / launching Solo
						+ SOverlay::Slot()
						[
							SNew(SBorder)
							.Visibility_Lambda([this]()
							{
								return !BusyTextAttr.Get(FText::GetEmpty()).IsEmpty()
									? EVisibility::Visible
									: EVisibility::Collapsed;
							})
							.BorderImage(&OverlayScrimBrush)
							.HAlign(HAlign_Center)
							.VAlign(VAlign_Center)
							.Padding(24.0f)
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 14.0f)
								[
									SNew(SIceSpinner)
									.Size(34.0f)
									.Color(IceBrawlerUI::Palette::PolarBrass)
								]
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
								[
									SNew(STextBlock)
									.Font(MakeSafeBodyFont(Theme, 14.0f, true, 120))
									.Text_Lambda([this]() { return BusyTextAttr.Get(FText::GetEmpty()); })
									.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
									.Justification(ETextJustify::Center)
								]
							]
						]
					]
				]
			]
		]
	];
}

void SIceModeCard::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	const bool bHot = bHoveredLocal || IsSelectedAttr.Get(false);
	const float TargetAlpha = bHot ? 1.0f : 0.0f;
	const float NewHover = FMath::FInterpTo(HoverAlpha, TargetAlpha, FMath::Min(InDeltaTime, 0.05f), 12.0f);
	const bool bPressed = CardButton.IsValid() && CardButton->IsPressed();
	if (bVisualsInitialized && bPressed == bLastPressed && FMath::IsNearlyEqual(NewHover, HoverAlpha, 0.0005f) && FMath::IsNearlyEqual(NewHover, TargetAlpha, 0.0005f))
	{
		return;
	}
	HoverAlpha = NewHover;
	bLastPressed = bPressed;
	bVisualsInitialized = true;

	CardBgBrush.TintColor = FSlateColor(FMath::Lerp(IceBrawlerUI::Palette::GlassFill, IceBrawlerUI::Palette::GlassFillHot, HoverAlpha * 0.65f));
	CardBgBrush.OutlineSettings.Color = FSlateColor(FMath::Lerp(IceBrawlerUI::Palette::IceEdge, IceBrawlerUI::Palette::PolarBrass, HoverAlpha));

	FLinearColor GlowTint = IceBrawlerUI::Palette::PolarBrass;
	GlowTint.A = 0.28f * HoverAlpha;
	GlowBrush.OutlineSettings.Color = FSlateColor(GlowTint);

	const float LiftY = -8.0f * HoverAlpha;
	const float Scale = bPressed ? 0.985f : FMath::Lerp(1.0f, 1.03f, HoverAlpha);
	SetRenderTransform(FSlateRenderTransform(FScale2D(Scale, Scale), FVector2D(0.0f, LiftY)));
}

void SIceModeCard::OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	SCompoundWidget::OnMouseEnter(MyGeometry, MouseEvent);
	bHoveredLocal = true;
	OnHoveredDelegate.ExecuteIfBound(Index);
}

void SIceModeCard::OnMouseLeave(const FPointerEvent& MouseEvent)
{
	SCompoundWidget::OnMouseLeave(MouseEvent);
	bHoveredLocal = false;
}

// ============================================================================
// SIceToggle
// ============================================================================

void SIceToggle::Construct(const FArguments& InArgs)
{
	Theme = InArgs._Theme;
	IsOnAttr = InArgs._IsOn;
	OnToggledDelegate = InArgs._OnToggled;

	InvisibleBtnStyle = MakeInvisibleButtonStyle();
	TrackBrush = FSlateRoundedBoxBrush(IceBrawlerUI::Palette::SlateTrack, 16.0f, IceBrawlerUI::Palette::IceEdge, 1.2f);
	KnobBrush = FSlateRoundedBoxBrush(IceBrawlerUI::Palette::FrostIvory, 12.0f);
	KnobT = IsOnAttr.Get(true) ? 1.0f : 0.0f;

	SetCanTick(true);

	ChildSlot
	[
		SNew(SButton)
		.ButtonStyle(&InvisibleBtnStyle)
		.IsFocusable(false)
		.ContentPadding(0.0f)
		.OnClicked_Lambda([this]()
		{
			const bool bNext = !IsOnAttr.Get(true);
			OnToggledDelegate.ExecuteIfBound(bNext);
			return FReply::Handled();
		})
		[
			SNew(SHorizontalBox)

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(0.0f, 0.0f, 14.0f, 0.0f)
			[
				SNew(STextBlock)
				.Font(MakeSafeBodyFont(Theme, 13.5f, true, 120))
				.Text_Lambda([this]()
				{
					return IsOnAttr.Get(true) ? FText::FromString(TEXT("ON")) : FText::FromString(TEXT("OFF"));
				})
				.ColorAndOpacity_Lambda([this]()
				{
					return FSlateColor(IsOnAttr.Get(true) ? IceBrawlerUI::Palette::ToggleOn : IceBrawlerUI::Palette::CoolMist);
				})
			]

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(66.0f)
				.HeightOverride(32.0f)
				[
					SNew(SBorder)
					.BorderImage(&TrackBrush)
					.Padding(FMargin(4.0f))
					.VAlign(VAlign_Center)
					[
						SNew(SBox)
						.HAlign(HAlign_Left)
						[
							SAssignNew(KnobTransformBox, SBox)
							.WidthOverride(24.0f)
							.HeightOverride(24.0f)
							[
								SNew(SBorder)
								.BorderImage(&KnobBrush)
							]
						]
					]
				]
			]
		]
	];
}

void SIceToggle::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	const bool bOn = IsOnAttr.Get(true);
	const float TargetT = bOn ? 1.0f : 0.0f;
	const float NewKnobT = FMath::FInterpTo(KnobT, TargetT, FMath::Min(InDeltaTime, 0.05f), 14.0f);
	if (bVisualsInitialized && FMath::IsNearlyEqual(NewKnobT, KnobT, 0.0005f) && FMath::IsNearlyEqual(NewKnobT, TargetT, 0.0005f))
	{
		return;
	}
	KnobT = NewKnobT;
	bVisualsInitialized = true;

	const FLinearColor OffFill(0.055f, 0.095f, 0.165f, 0.95f);
	TrackBrush.TintColor = FSlateColor(FMath::Lerp(OffFill, IceBrawlerUI::Palette::ToggleOn, KnobT));
	TrackBrush.OutlineSettings.Color = FSlateColor(FMath::Lerp(IceBrawlerUI::Palette::IceEdge, IceBrawlerUI::Palette::IceGlow, KnobT));

	if (KnobTransformBox.IsValid())
	{
		KnobTransformBox->SetRenderTransform(FSlateRenderTransform(FVector2D(34.0f * KnobT, 0.0f)));
	}
}

// ============================================================================
// SIceKeycap
// ============================================================================

void SIceKeycap::Construct(const FArguments& InArgs)
{
	CapBrush = FSlateRoundedBoxBrush(
		FLinearColor(0.032f, 0.072f, 0.140f, 0.92f),
		6.0f,
		IceBrawlerUI::Palette::IceEdge,
		1.0f);

	ChildSlot
	[
		SNew(SBox)
		.MinDesiredWidth(44.0f)
		.MinDesiredHeight(32.0f)
		[
			SNew(SBorder)
			.BorderImage(&CapBrush)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.Padding(FMargin(10.0f, 4.0f))
			[
				SNew(STextBlock)
				.Font(MakeSafeNumericFont(InArgs._Theme, 15.0f, 40))
				.Text(InArgs._KeyText)
				.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
			]
		]
	];
}

// ============================================================================
// Helpers
// ============================================================================

namespace IceBrawlerFrontEndUI
{
	TSharedRef<SWidget> MakeFrostPanel(
		const IceBrawlerUI::FIceBrawlerUITheme* Theme,
		const TSharedRef<SWidget>& Content,
		const FMargin& Padding)
	{
		return SNew(SIceFrostPanelContainer)
			.Padding(Padding)
			[
				Content
			];
	}

	TSharedRef<SWidget> MakePanelHeader(
		const IceBrawlerUI::FIceBrawlerUITheme* Theme,
		EIceIcon Icon,
		const FText& Title,
		const FText& Subtitle)
	{
		TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

		Box->AddSlot()
		.AutoHeight()
		.Padding(0.0f, 0.0f, 0.0f, 10.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 16.0f, 0.0f)
			[
				SNew(SIceIcon)
				.Icon(Icon)
				.Size(28.0f)
				.Thickness(2.2f)
				.Color(FSlateColor(IceBrawlerUI::Palette::PolarBrass))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Font(MakeSafeDisplayFont(Theme, 30.0f, 120))
				.Text(Title)
				.ColorAndOpacity(IceBrawlerUI::Palette::FrostIvory)
			]
		];

		Box->AddSlot()
		.AutoHeight()
		.HAlign(HAlign_Left)
		.Padding(0.0f, 0.0f, 0.0f, Subtitle.IsEmpty() ? 0.0f : 12.0f)
		[
			SNew(SBox)
			.WidthOverride(90.0f)
			.HeightOverride(2.5f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(IceBrawlerUI::Palette::PolarBrass)
			]
		];

		if (!Subtitle.IsEmpty())
		{
			Box->AddSlot()
			.AutoHeight()
			[
				SNew(STextBlock)
				.Font(MakeSafeBodyFont(Theme, 14.0f, false, 20))
				.Text(Subtitle)
				.ColorAndOpacity(IceBrawlerUI::Palette::CoolMist)
			];
		}

		return Box;
	}
}

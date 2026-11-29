#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "UObject/StrongObjectPtr.h"

namespace IceBrawlerUI
{
	namespace Palette
	{
		inline const FLinearColor AbyssBg(0.016f, 0.035f, 0.078f, 1.0f);
		inline const FLinearColor FrostedPanel(0.024f, 0.055f, 0.118f, 0.86f);
		inline const FLinearColor FrostedCardSub(0.036f, 0.082f, 0.165f, 0.78f);
		inline const FLinearColor FrostedPill(0.022f, 0.052f, 0.108f, 0.82f);

		inline const FLinearColor IceRim(0.45f, 0.82f, 1.0f, 0.24f);
		inline const FLinearColor IceRimBright(0.45f, 0.86f, 1.0f, 0.58f);
		inline const FLinearColor GoldRim(0.96f, 0.76f, 0.36f, 0.62f);
		inline const FLinearColor GoldAccent(0.98f, 0.80f, 0.42f, 1.0f);
		inline const FLinearColor GlacierCyan(0.32f, 0.86f, 1.0f, 1.0f);

		inline const FLinearColor FrostWhite(0.96f, 0.98f, 1.0f, 1.0f);
		inline const FLinearColor IceMuted(0.68f, 0.80f, 0.92f, 0.92f);
		inline const FLinearColor IceSubtle(0.50f, 0.64f, 0.78f, 0.80f);
		inline const FLinearColor HairlineDivider(0.46f, 0.80f, 1.0f, 0.18f);

		inline const FLinearColor OnlineEmerald(0.24f, 0.92f, 0.64f, 1.0f);
		inline const FLinearColor OfflineAmber(0.88f, 0.68f, 0.36f, 1.0f);
		inline const FLinearColor AlertCrimsonBg(0.28f, 0.05f, 0.08f, 0.86f);
		inline const FLinearColor AlertCrimsonRim(0.95f, 0.34f, 0.38f, 0.65f);
		inline const FLinearColor AlertCrimsonText(1.0f, 0.72f, 0.72f, 1.0f);
	}

	inline FSlateFontInfo MakeFont(const FName& Typeface, float Size, int32 LetterSpacing = 0)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Typeface, Size);
		Font.LetterSpacing = LetterSpacing;
		return Font;
	}

	struct FIceBrawlerUITheme
	{
		TStrongObjectPtr<UTexture2D> MenuBackdropTex;
		TStrongObjectPtr<UTexture2D> MenuVignetteTex;

		FSlateBrush MenuBackdropBrush;
		FSlateBrush MenuVignetteBrush;
		bool bHasBackdropTexture = false;
		bool bHasVignetteTexture = false;

		TUniquePtr<FSlateRoundedBoxBrush> GlassCardBrush;
		TUniquePtr<FSlateRoundedBoxBrush> TopPillBrush;
		TUniquePtr<FSlateRoundedBoxBrush> AccentPillGoldBrush;
		TUniquePtr<FSlateRoundedBoxBrush> StatusDotOfflineBrush;
		TUniquePtr<FSlateRoundedBoxBrush> StatusDotOnlineBrush;
		TUniquePtr<FSlateRoundedBoxBrush> DividerBrush;
		TUniquePtr<FSlateRoundedBoxBrush> ErrorBannerBrush;

		TUniquePtr<FSlateRoundedBoxBrush> InputNormalBrush;
		TUniquePtr<FSlateRoundedBoxBrush> InputHoverBrush;
		TUniquePtr<FSlateRoundedBoxBrush> InputFocusBrush;
		FEditableTextBoxStyle InputStyle;

		TUniquePtr<FSlateRoundedBoxBrush> PrimaryNormalBrush;
		TUniquePtr<FSlateRoundedBoxBrush> PrimaryHoverBrush;
		TUniquePtr<FSlateRoundedBoxBrush> PrimaryPressBrush;
		FButtonStyle PrimaryButtonStyle;

		TUniquePtr<FSlateRoundedBoxBrush> GoldNormalBrush;
		TUniquePtr<FSlateRoundedBoxBrush> GoldHoverBrush;
		TUniquePtr<FSlateRoundedBoxBrush> GoldPressBrush;
		FButtonStyle GoldButtonStyle;

		TUniquePtr<FSlateRoundedBoxBrush> GhostNormalBrush;
		TUniquePtr<FSlateRoundedBoxBrush> GhostHoverBrush;
		TUniquePtr<FSlateRoundedBoxBrush> GhostPressBrush;
		FButtonStyle GhostButtonStyle;

		TUniquePtr<FSlateRoundedBoxBrush> DangerGhostNormalBrush;
		TUniquePtr<FSlateRoundedBoxBrush> DangerGhostHoverBrush;
		TUniquePtr<FSlateRoundedBoxBrush> DangerGhostPressBrush;
		FButtonStyle DangerGhostButtonStyle;

		void Initialize()
		{
			if (UTexture2D* Backdrop = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Textures/T_UI_MenuBackdrop.T_UI_MenuBackdrop")))
			{
				MenuBackdropTex.Reset(Backdrop);
				MenuBackdropBrush = FSlateBrush();
				MenuBackdropBrush.SetResourceObject(Backdrop);
				MenuBackdropBrush.ImageSize = FVector2D(Backdrop->GetSizeX(), Backdrop->GetSizeY());
				MenuBackdropBrush.DrawAs = ESlateBrushDrawType::Image;
				bHasBackdropTexture = true;
			}

			if (UTexture2D* Vignette = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Textures/T_UI_MenuVignette.T_UI_MenuVignette")))
			{
				MenuVignetteTex.Reset(Vignette);
				MenuVignetteBrush = FSlateBrush();
				MenuVignetteBrush.SetResourceObject(Vignette);
				MenuVignetteBrush.ImageSize = FVector2D(Vignette->GetSizeX(), Vignette->GetSizeY());
				MenuVignetteBrush.DrawAs = ESlateBrushDrawType::Image;
				bHasVignetteTexture = true;
			}

			GlassCardBrush = MakeUnique<FSlateRoundedBoxBrush>(
				Palette::FrostedPanel, 18.0f, Palette::IceRim, 1.25f);
			TopPillBrush = MakeUnique<FSlateRoundedBoxBrush>(
				Palette::FrostedPill, 14.0f, Palette::IceRim, 1.0f);
			AccentPillGoldBrush = MakeUnique<FSlateRoundedBoxBrush>(
				Palette::GoldAccent, 2.0f);
			StatusDotOfflineBrush = MakeUnique<FSlateRoundedBoxBrush>(
				Palette::OfflineAmber, 4.0f);
			StatusDotOnlineBrush = MakeUnique<FSlateRoundedBoxBrush>(
				Palette::OnlineEmerald, 4.0f);
			DividerBrush = MakeUnique<FSlateRoundedBoxBrush>(
				Palette::HairlineDivider, 1.0f);
			ErrorBannerBrush = MakeUnique<FSlateRoundedBoxBrush>(
				Palette::AlertCrimsonBg, 10.0f, Palette::AlertCrimsonRim, 1.0f);

			InputNormalBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.035f, 0.075f, 0.155f, 0.88f), 10.0f, FLinearColor(0.40f, 0.72f, 0.95f, 0.25f), 1.0f);
			InputHoverBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.048f, 0.098f, 0.195f, 0.94f), 10.0f, FLinearColor(0.45f, 0.82f, 1.0f, 0.50f), 1.2f);
			InputFocusBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.055f, 0.115f, 0.225f, 0.98f), 10.0f, Palette::GlacierCyan, 1.5f);

			FTextBlockStyle InputTextStyle = FCoreStyle::Get().GetWidgetStyle<FTextBlockStyle>("NormalText");
			InputTextStyle.SetFont(MakeFont("Medium", 13.0f));
			InputTextStyle.SetColorAndOpacity(FSlateColor(Palette::FrostWhite));

			InputStyle = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
			InputStyle
				.SetBackgroundImageNormal(*InputNormalBrush)
				.SetBackgroundImageHovered(*InputHoverBrush)
				.SetBackgroundImageFocused(*InputFocusBrush)
				.SetBackgroundImageReadOnly(*InputNormalBrush)
				.SetPadding(FMargin(14.0f, 10.0f))
				.SetTextStyle(InputTextStyle)
				.SetForegroundColor(FSlateColor(Palette::FrostWhite))
				.SetFocusedForegroundColor(FSlateColor(Palette::FrostWhite));

			// Primary Glacier Cyan CTA
			PrimaryNormalBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.065f, 0.36f, 0.56f, 0.95f), 12.0f, FLinearColor(0.42f, 0.88f, 1.0f, 0.72f), 1.25f);
			PrimaryHoverBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.095f, 0.48f, 0.72f, 1.0f), 12.0f, FLinearColor(0.68f, 0.94f, 1.0f, 0.95f), 1.5f);
			PrimaryPressBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.045f, 0.28f, 0.44f, 1.0f), 12.0f, Palette::GlacierCyan, 1.25f);

			PrimaryButtonStyle = FButtonStyle()
				.SetNormal(*PrimaryNormalBrush)
				.SetHovered(*PrimaryHoverBrush)
				.SetPressed(*PrimaryPressBrush)
				.SetNormalPadding(FMargin(18.0f, 13.0f))
				.SetPressedPadding(FMargin(18.0f, 14.0f, 18.0f, 12.0f));

			// Secondary Champagne Polar Gold CTA (Solo Auto-Host)
			GoldNormalBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.082f, 0.125f, 0.205f, 0.92f), 12.0f, FLinearColor(0.96f, 0.76f, 0.36f, 0.62f), 1.25f);
			GoldHoverBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.145f, 0.195f, 0.275f, 0.98f), 12.0f, FLinearColor(1.0f, 0.84f, 0.48f, 0.95f), 1.5f);
			GoldPressBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.060f, 0.095f, 0.160f, 1.0f), 12.0f, Palette::GoldAccent, 1.25f);

			GoldButtonStyle = FButtonStyle()
				.SetNormal(*GoldNormalBrush)
				.SetHovered(*GoldHoverBrush)
				.SetPressed(*GoldPressBrush)
				.SetNormalPadding(FMargin(18.0f, 13.0f))
				.SetPressedPadding(FMargin(18.0f, 14.0f, 18.0f, 12.0f));

			// Neutral Frosted Ghost Button
			GhostNormalBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.05f, 0.10f, 0.18f, 0.55f), 10.0f, FLinearColor(0.55f, 0.80f, 1.0f, 0.22f), 1.0f);
			GhostHoverBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.10f, 0.18f, 0.30f, 0.82f), 10.0f, FLinearColor(0.55f, 0.85f, 1.0f, 0.55f), 1.2f);
			GhostPressBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.04f, 0.08f, 0.15f, 0.90f), 10.0f, Palette::IceRimBright, 1.0f);

			GhostButtonStyle = FButtonStyle()
				.SetNormal(*GhostNormalBrush)
				.SetHovered(*GhostHoverBrush)
				.SetPressed(*GhostPressBrush)
				.SetNormalPadding(FMargin(14.0f, 9.0f))
				.SetPressedPadding(FMargin(14.0f, 10.0f, 14.0f, 8.0f));

			// Subtle Exit Ghost Button
			DangerGhostNormalBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.05f, 0.08f, 0.14f, 0.40f), 9.0f, FLinearColor(0.50f, 0.65f, 0.80f, 0.18f), 1.0f);
			DangerGhostHoverBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.28f, 0.06f, 0.10f, 0.78f), 9.0f, FLinearColor(0.95f, 0.38f, 0.42f, 0.65f), 1.1f);
			DangerGhostPressBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.20f, 0.04f, 0.07f, 0.90f), 9.0f, FLinearColor(0.95f, 0.38f, 0.42f, 0.80f), 1.0f);

			DangerGhostButtonStyle = FButtonStyle()
				.SetNormal(*DangerGhostNormalBrush)
				.SetHovered(*DangerGhostHoverBrush)
				.SetPressed(*DangerGhostPressBrush)
				.SetNormalPadding(FMargin(14.0f, 8.0f))
				.SetPressedPadding(FMargin(14.0f, 9.0f, 14.0f, 7.0f));
		}

		void Reset()
		{
			MenuBackdropTex.Reset();
			MenuVignetteTex.Reset();
			bHasBackdropTexture = false;
			bHasVignetteTexture = false;
		}
	};
}

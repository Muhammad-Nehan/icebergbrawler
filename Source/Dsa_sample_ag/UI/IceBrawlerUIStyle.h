#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "Networking/CustomNetSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "UObject/StrongObjectPtr.h"

namespace IceBrawlerUI
{
	namespace Palette
	{
		inline const FLinearColor AbyssBg(0.016f, 0.035f, 0.078f, 1.0f);
		inline const FLinearColor FrostedPanel(0.024f, 0.055f, 0.118f, 0.88f);
		inline const FLinearColor FrostedSubCard(0.016f, 0.038f, 0.085f, 0.86f);
		inline const FLinearColor FrostedCardRow(0.032f, 0.072f, 0.148f, 0.72f);
		inline const FLinearColor FrostedPill(0.022f, 0.052f, 0.108f, 0.84f);

		inline const FLinearColor IceRim(0.45f, 0.82f, 1.0f, 0.24f);
		inline const FLinearColor IceRimBright(0.45f, 0.86f, 1.0f, 0.62f);
		inline const FLinearColor GoldRim(0.96f, 0.76f, 0.36f, 0.72f);
		inline const FLinearColor GoldAccent(0.98f, 0.80f, 0.42f, 1.0f);
		inline const FLinearColor GlacierCyan(0.32f, 0.86f, 1.0f, 1.0f);

		inline const FLinearColor FrostWhite(0.96f, 0.98f, 1.0f, 1.0f);
		inline const FLinearColor IceMuted(0.68f, 0.80f, 0.92f, 0.92f);
		inline const FLinearColor IceSubtle(0.50f, 0.64f, 0.78f, 0.82f);
		inline const FLinearColor HairlineDivider(0.46f, 0.80f, 1.0f, 0.18f);

		inline const FLinearColor OnlineEmerald(0.24f, 0.92f, 0.64f, 1.0f);
		inline const FLinearColor OfflineAmber(0.88f, 0.68f, 0.36f, 1.0f);
		inline const FLinearColor AlertCrimsonBg(0.28f, 0.05f, 0.08f, 0.86f);
		inline const FLinearColor AlertCrimsonRim(0.95f, 0.34f, 0.38f, 0.65f);
		inline const FLinearColor AlertCrimsonText(1.0f, 0.72f, 0.72f, 1.0f);
	}

	struct FAnimalRosterInfo
	{
		EAnimalChoice Choice;
		const TCHAR* AssetKey;
		const TCHAR* Name;
		const TCHAR* Role;
		const TCHAR* TacticalNote;
		FLinearColor Accent;
		float PowerRatio;  // Derived from ServerConfig::PowerScale [0.88..1.24]
		float WeightRatio; // Derived from ServerConfig::Mass [0.80..1.34]
		float SpeedRatio;  // Derived from ServerConfig::SpeedScale [0.92..1.15]
		float PowerMul;
		float WeightMul;
		float SpeedMul;
	};

	inline const TArray<FAnimalRosterInfo>& GetAnimalRoster()
	{
		static const TArray<FAnimalRosterInfo> Roster = {
			{
				EAnimalChoice::PolarBear, TEXT("PolarBear"), TEXT("POLAR BEAR"), TEXT("ARCTIC JUGGERNAUT"),
				TEXT("Frontline heavyweight: 1.18x mass resists ring-outs while +12 cm reach & 1.12x power control the center deck."),
				FLinearColor(0.32f, 0.86f, 1.00f, 1.0f), 0.80f, 0.84f, 0.62f, 1.12f, 1.18f, 0.99f
			},
			{
				EAnimalChoice::GrizzlyBear, TEXT("GrizzlyBear"), TEXT("GRIZZLY BEAR"), TEXT("TITAN BRAWLER"),
				TEXT("Maximum knockout force (1.24x power, +16 cm reach) and 1.34x tank mass. Built to launch rivals clear off the shelf."),
				FLinearColor(0.96f, 0.62f, 0.26f, 1.0f), 1.00f, 1.00f, 0.48f, 1.24f, 1.34f, 0.92f
			},
			{
				EAnimalChoice::ArcticWolf, TEXT("ArcticWolf"), TEXT("ARCTIC WOLF"), TEXT("PACK STRIKER"),
				TEXT("Balanced pack duelist: 1.07x sprint speed and 1.02x punch power with steady +8 cm cleave reach."),
				FLinearColor(0.46f, 0.80f, 1.00f, 1.0f), 0.68f, 0.60f, 0.78f, 1.02f, 0.96f, 1.07f
			},
			{
				EAnimalChoice::ArcticFox, TEXT("ArcticFox"), TEXT("ARCTIC FOX"), TEXT("FROST RUSHER"),
				TEXT("Fastest runner on ice (1.15x speed, 1.22x accel). Ideal for darting angles and snapping safety ropes cleanly."),
				FLinearColor(0.98f, 0.78f, 0.36f, 1.0f), 0.48f, 0.42f, 1.00f, 0.88f, 0.80f, 1.15f
			},
			{
				EAnimalChoice::SnowLeopard, TEXT("SnowLeopard"), TEXT("SNOW LEOPARD"), TEXT("ACROBAT STALKER"),
				TEXT("Highest vertical leap (1.14x jump) with 1.12x speed and 1.15x carve grip for clutch rim dodges and aerial kicks."),
				FLinearColor(0.76f, 0.56f, 0.98f, 1.0f), 0.60f, 0.52f, 0.92f, 0.96f, 0.88f, 1.12f
			},
		};
		return Roster;
	}

	inline const FAnimalRosterInfo* FindAnimalInfo(EAnimalChoice Choice)
	{
		for (const FAnimalRosterInfo& Info : GetAnimalRoster())
		{
			if (Info.Choice == Choice)
			{
				return &Info;
			}
		}
		return nullptr;
	}

	inline FLinearColor GetHealthColor(int32 Health)
	{
		if (Health > 60) return FLinearColor(0.22f, 0.88f, 0.94f, 1.0f);
		if (Health > 30) return FLinearColor(0.98f, 0.78f, 0.34f, 1.0f);
		return FLinearColor(0.96f, 0.32f, 0.36f, 1.0f);
	}

	inline const TCHAR* GetActionStateDisplay(uint8 ActionState, bool bEliminated)
	{
		if (bEliminated) return TEXT("ELIMINATED");
		switch (static_cast<IceBrawlerNet::EActionState>(ActionState))
		{
		case IceBrawlerNet::EActionState::Sprint:    return TEXT("SPRINTING");
		case IceBrawlerNet::EActionState::Jump:      return TEXT("AIRBORNE");
		case IceBrawlerNet::EActionState::Punch:     return TEXT("PUNCH STRIKE");
		case IceBrawlerNet::EActionState::Kick:      return TEXT("HEAVY KICK");
		case IceBrawlerNet::EActionState::Defend:    return TEXT("GUARD / PARRY");
		case IceBrawlerNet::EActionState::Dodge:     return TEXT("DODGE DASH");
		case IceBrawlerNet::EActionState::Fall:      return TEXT("FALLING!");
		case IceBrawlerNet::EActionState::Knockdown: return TEXT("KNOCKED DOWN!");
		case IceBrawlerNet::EActionState::Recovery:  return TEXT("RECOVERING");
		case IceBrawlerNet::EActionState::Run:       return TEXT("RUNNING");
		case IceBrawlerNet::EActionState::Walk:      return TEXT("MOVING");
		default:                                     return TEXT("READY");
		}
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
		TStrongObjectPtr<UTexture2D> PortraitTextures[5];

		FSlateBrush MenuBackdropBrush;
		FSlateBrush MenuVignetteBrush;
		FSlateBrush PortraitBrushes[5];
		bool bHasBackdropTexture = false;
		bool bHasVignetteTexture = false;
		bool bHasPortrait[5]{};

		TUniquePtr<FSlateRoundedBoxBrush> GlassCardBrush;
		TUniquePtr<FSlateRoundedBoxBrush> SubCardBrush;
		TUniquePtr<FSlateRoundedBoxBrush> TopPillBrush;
		TUniquePtr<FSlateRoundedBoxBrush> AccentPillGoldBrush;
		TUniquePtr<FSlateRoundedBoxBrush> StatusDotOfflineBrush;
		TUniquePtr<FSlateRoundedBoxBrush> StatusDotOnlineBrush;
		TUniquePtr<FSlateRoundedBoxBrush> DividerBrush;
		TUniquePtr<FSlateRoundedBoxBrush> ErrorBannerBrush;
		TUniquePtr<FSlateRoundedBoxBrush> WhiteRounded6Brush;
		TUniquePtr<FSlateRoundedBoxBrush> WhiteRounded10Brush;
		TUniquePtr<FSlateRoundedBoxBrush> WhiteRounded14Brush;
		TUniquePtr<FSlateRoundedBoxBrush> StatTrackBrush;
		TUniquePtr<FSlateRoundedBoxBrush> KeycapBrush;
		TUniquePtr<FSlateRoundedBoxBrush> BannerGoldBrush;
		TUniquePtr<FSlateRoundedBoxBrush> BannerCrimsonBrush;
		TUniquePtr<FSlateRoundedBoxBrush> CardFrameNormalBrush;
		TUniquePtr<FSlateRoundedBoxBrush> CardFrameSelectedBrush;
		TUniquePtr<FSlateRoundedBoxBrush> CardFrameTakenBrush;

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

		TUniquePtr<FSlateRoundedBoxBrush> CardBtnNormalBrush;
		TUniquePtr<FSlateRoundedBoxBrush> CardBtnHoverBrush;
		TUniquePtr<FSlateRoundedBoxBrush> CardBtnPressBrush;
		FButtonStyle CardButtonStyle;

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

			const TArray<FAnimalRosterInfo>& Roster = GetAnimalRoster();
			for (int32 i = 0; i < Roster.Num() && i < 5; ++i)
			{
				const FString Path = FString::Printf(TEXT("/Game/UI/Textures/T_Portrait_%s.T_Portrait_%s"), Roster[i].AssetKey, Roster[i].AssetKey);
				if (UTexture2D* Portrait = LoadObject<UTexture2D>(nullptr, *Path))
				{
					PortraitTextures[i].Reset(Portrait);
					PortraitBrushes[i] = FSlateBrush();
					PortraitBrushes[i].SetResourceObject(Portrait);
					PortraitBrushes[i].ImageSize = FVector2D(Portrait->GetSizeX(), Portrait->GetSizeY());
					PortraitBrushes[i].DrawAs = ESlateBrushDrawType::Image;
					bHasPortrait[i] = true;
				}
			}

			GlassCardBrush = MakeUnique<FSlateRoundedBoxBrush>(Palette::FrostedPanel, 18.0f, Palette::IceRim, 1.25f);
			SubCardBrush = MakeUnique<FSlateRoundedBoxBrush>(Palette::FrostedSubCard, 12.0f, FLinearColor(0.45f, 0.80f, 1.0f, 0.16f), 1.0f);
			TopPillBrush = MakeUnique<FSlateRoundedBoxBrush>(Palette::FrostedPill, 14.0f, Palette::IceRim, 1.0f);
			AccentPillGoldBrush = MakeUnique<FSlateRoundedBoxBrush>(Palette::GoldAccent, 2.0f);
			StatusDotOfflineBrush = MakeUnique<FSlateRoundedBoxBrush>(Palette::OfflineAmber, 4.0f);
			StatusDotOnlineBrush = MakeUnique<FSlateRoundedBoxBrush>(Palette::OnlineEmerald, 4.0f);
			DividerBrush = MakeUnique<FSlateRoundedBoxBrush>(Palette::HairlineDivider, 1.0f);
			ErrorBannerBrush = MakeUnique<FSlateRoundedBoxBrush>(Palette::AlertCrimsonBg, 10.0f, Palette::AlertCrimsonRim, 1.0f);

			WhiteRounded6Brush = MakeUnique<FSlateRoundedBoxBrush>(FLinearColor::White, 6.0f);
			WhiteRounded10Brush = MakeUnique<FSlateRoundedBoxBrush>(FLinearColor::White, 10.0f);
			WhiteRounded14Brush = MakeUnique<FSlateRoundedBoxBrush>(FLinearColor::White, 14.0f);
			StatTrackBrush = MakeUnique<FSlateRoundedBoxBrush>(FLinearColor(0.06f, 0.12f, 0.22f, 0.90f), 4.0f);
			KeycapBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.06f, 0.14f, 0.25f, 0.92f), 5.0f, FLinearColor(0.45f, 0.82f, 1.0f, 0.35f), 1.0f);
			BannerGoldBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.032f, 0.065f, 0.130f, 0.90f), 14.0f, FLinearColor(0.98f, 0.80f, 0.42f, 0.85f), 1.6f);
			BannerCrimsonBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.14f, 0.03f, 0.06f, 0.90f), 14.0f, FLinearColor(0.96f, 0.34f, 0.38f, 0.85f), 1.6f);

			CardFrameNormalBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.025f, 0.058f, 0.122f, 0.90f), 14.0f, FLinearColor(0.45f, 0.80f, 1.0f, 0.22f), 1.15f);
			CardFrameSelectedBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.045f, 0.115f, 0.225f, 0.98f), 14.0f, FLinearColor(0.98f, 0.80f, 0.42f, 0.96f), 2.10f);
			CardFrameTakenBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.018f, 0.036f, 0.075f, 0.72f), 14.0f, FLinearColor(0.32f, 0.44f, 0.58f, 0.18f), 1.0f);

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
				.SetNormalPadding(FMargin(18.0f, 12.0f))
				.SetPressedPadding(FMargin(18.0f, 13.0f, 18.0f, 11.0f));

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
				.SetNormalPadding(FMargin(18.0f, 12.0f))
				.SetPressedPadding(FMargin(18.0f, 13.0f, 18.0f, 11.0f));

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

			// Transparent overlay button for fighter cards so outer SBorder drives selected/taken/hover states cleanly
			CardBtnNormalBrush = MakeUnique<FSlateRoundedBoxBrush>(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), 14.0f);
			CardBtnHoverBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.32f, 0.78f, 1.0f, 0.08f), 14.0f, FLinearColor(0.45f, 0.88f, 1.0f, 0.55f), 1.5f);
			CardBtnPressBrush = MakeUnique<FSlateRoundedBoxBrush>(
				FLinearColor(0.22f, 0.65f, 0.92f, 0.14f), 14.0f, Palette::GoldAccent, 1.5f);

			CardButtonStyle = FButtonStyle()
				.SetNormal(*CardBtnNormalBrush)
				.SetHovered(*CardBtnHoverBrush)
				.SetPressed(*CardBtnPressBrush)
				.SetNormalPadding(FMargin(0.0f))
				.SetPressedPadding(FMargin(0.0f, 1.0f, 0.0f, 0.0f));
		}

		const FSlateBrush* GetPortraitBrush(EAnimalChoice Choice) const
		{
			const int32 Idx = static_cast<int32>(Choice) - 1;
			if (Idx >= 0 && Idx < 5 && bHasPortrait[Idx])
			{
				return &PortraitBrushes[Idx];
			}
			return nullptr;
		}

		void Reset()
		{
			MenuBackdropTex.Reset();
			MenuVignetteTex.Reset();
			bHasBackdropTexture = false;
			bHasVignetteTexture = false;
			for (int32 i = 0; i < 5; ++i)
			{
				PortraitTextures[i].Reset();
				bHasPortrait[i] = false;
			}
		}
	};
}

#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Networking/CustomNetSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "UObject/StrongObjectPtr.h"

namespace IceBrawlerUI
{
	namespace Palette
	{
		// Single Cohesive Color Story: Deep Glacial Slate + Warm Polar Brass + Restraint Neutrals
		inline const FLinearColor AbyssBg(0.020f, 0.042f, 0.078f, 1.0f);
		inline const FLinearColor SlateSurface(0.035f, 0.070f, 0.125f, 0.88f);
		inline const FLinearColor SlateRecessed(0.020f, 0.045f, 0.088f, 0.86f);
		inline const FLinearColor SlateTrack(0.065f, 0.115f, 0.190f, 0.90f);

		// Single Interactive & Prestige Accent: Polar Brass
		inline const FLinearColor PolarBrass(0.894f, 0.706f, 0.361f, 1.0f);
		inline const FLinearColor PolarBrassBright(0.976f, 0.840f, 0.540f, 1.0f);
		inline const FLinearColor BrassInk(0.030f, 0.050f, 0.085f, 1.0f);

		// Neutrals
		inline const FLinearColor FrostIvory(0.957f, 0.969f, 0.980f, 1.0f);
		inline const FLinearColor CoolMist(0.640f, 0.710f, 0.785f, 1.0f);
		inline const FLinearColor SlateAsh(0.395f, 0.480f, 0.565f, 1.0f);
		inline const FLinearColor IceHairline(0.490f, 0.745f, 0.900f, 0.22f);

		// Semantic Status ONLY (Health, Stamina, Ping, Eliminated, Alert)
		inline const FLinearColor StaminaCyan(0.280f, 0.785f, 0.960f, 1.0f);
		inline const FLinearColor StatusHealthy(0.240f, 0.855f, 0.625f, 1.0f);
		inline const FLinearColor StatusWarn(0.940f, 0.720f, 0.280f, 1.0f);
		inline const FLinearColor StatusDanger(0.933f, 0.322f, 0.345f, 1.0f);
		inline const FLinearColor AlertBg(0.240f, 0.050f, 0.075f, 0.90f);

		// Frosted Arctic Front-End Tokens
		inline const FLinearColor NavyDeep(0.010f, 0.026f, 0.058f, 1.0f);
		inline const FLinearColor GlassFill(0.018f, 0.045f, 0.095f, 0.70f);
		inline const FLinearColor GlassFillHot(0.045f, 0.140f, 0.280f, 0.90f);
		inline const FLinearColor IceGlow(0.450f, 0.780f, 1.000f, 1.0f);
		inline const FLinearColor IceEdge(0.550f, 0.800f, 1.000f, 0.30f);
		inline const FLinearColor ToggleOn(0.160f, 0.600f, 0.950f, 1.0f);
	}

	struct FAnimalRosterInfo
	{
		EAnimalChoice Choice;
		const TCHAR* AssetKey;
		const TCHAR* Name;
		const TCHAR* Role;
		const TCHAR* TacticalNote;
		float PowerRatio;  // From ServerConfig::PowerScale
		float WeightRatio; // From ServerConfig::Mass
		float SpeedRatio;  // From ServerConfig::SpeedScale
		float PowerMul;
		float WeightMul;
		float SpeedMul;
	};

	inline const TArray<FAnimalRosterInfo>& GetAnimalRoster()
	{
		static const TArray<FAnimalRosterInfo> Roster = {
			{
				EAnimalChoice::PolarBear, TEXT("PolarBear"), TEXT("Polar Bear"), TEXT("Arctic Juggernaut"),
				TEXT("1.18x mass anchors center ice while +12 cm reach controls melee trades."),
				0.80f, 0.84f, 0.62f, 1.12f, 1.18f, 0.99f
			},
			{
				EAnimalChoice::GrizzlyBear, TEXT("GrizzlyBear"), TEXT("Grizzly Bear"), TEXT("Titan Brawler"),
				TEXT("Peak knockback force (1.24x power, +16 cm reach) and highest ring-out resistance (1.34x mass)."),
				1.00f, 1.00f, 0.48f, 1.24f, 1.34f, 0.92f
			},
			{
				EAnimalChoice::ArcticWolf, TEXT("ArcticWolf"), TEXT("Arctic Wolf"), TEXT("Pack Striker"),
				TEXT("1.07x sprint speed and 1.02x power with disciplined +8 cm strike reach."),
				0.68f, 0.60f, 0.78f, 1.02f, 0.96f, 1.07f
			},
			{
				EAnimalChoice::ArcticFox, TEXT("ArcticFox"), TEXT("Arctic Fox"), TEXT("Frost Rusher"),
				TEXT("1.15x sprint speed and 1.22x ice carving grip. Built for rapid flanks and swift edge ring-outs."),
				0.48f, 0.42f, 1.00f, 0.88f, 0.80f, 1.15f
			},
			{
				EAnimalChoice::SnowLeopard, TEXT("SnowLeopard"), TEXT("Snow Leopard"), TEXT("Acrobat Stalker"),
				TEXT("Highest vertical leap (1.14x jump) paired with 1.12x speed for clutch edge recoveries."),
				0.60f, 0.52f, 0.92f, 0.96f, 0.88f, 1.12f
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
		if (Health > 60) return Palette::StatusHealthy;
		if (Health > 30) return Palette::StatusWarn;
		return Palette::StatusDanger;
	}

	inline FLinearColor GetStaminaColor(int32 Stamina, bool bExhausted)
	{
		if (bExhausted) return Palette::StatusDanger;
		if (Stamina < 30) return Palette::StatusWarn;
		return Palette::StaminaCyan;
	}

	inline const TCHAR* GetActionStateDisplay(uint8 ActionState, bool bEliminated)
	{
		if (bEliminated) return TEXT("Eliminated");
		switch (static_cast<IceBrawlerNet::EActionState>(ActionState))
		{
		case IceBrawlerNet::EActionState::Sprint:    return TEXT("Sprinting");
		case IceBrawlerNet::EActionState::Jump:      return TEXT("Airborne");
		case IceBrawlerNet::EActionState::Punch:     return TEXT("Punch Strike");
		case IceBrawlerNet::EActionState::Kick:      return TEXT("Heavy Kick");
		case IceBrawlerNet::EActionState::Defend:    return TEXT("Guarding");
		case IceBrawlerNet::EActionState::Dodge:     return TEXT("Dodge Dash");
		case IceBrawlerNet::EActionState::Fall:      return TEXT("Falling");
		case IceBrawlerNet::EActionState::Knockdown: return TEXT("Knocked Down");
		case IceBrawlerNet::EActionState::Recovery:  return TEXT("Recovering");
		case IceBrawlerNet::EActionState::Run:       return TEXT("Running");
		case IceBrawlerNet::EActionState::Walk:      return TEXT("Moving");
		default:                                     return TEXT("Ready");
		}
	}

	struct FIceBrawlerUITheme
	{
		// Bundled Custom Fonts (Zero Roboto/Inter!)
		TSharedPtr<const FCompositeFont> DisplaySerifFont;
		TSharedPtr<const FCompositeFont> BodyRegularFont;
		TSharedPtr<const FCompositeFont> BodyMediumFont;
		TSharedPtr<const FCompositeFont> BodyBoldFont;
		TSharedPtr<const FCompositeFont> CondensedNumericFont;

		TArray<TStrongObjectPtr<UTexture2D>> OwnedTextures;

		FSlateBrush MenuBackdropBrush;
		FSlateBrush MenuVignetteBrush;
		FSlateBrush LoadingBackdropBrush;
		FSlateBrush CardLanBrush;
		FSlateBrush CardSoloBrush;
		bool bHasBackdropTexture = false;
		bool bHasVignetteTexture = false;
		bool bHasLoadingBackdrop = false;
		bool bHasCardLan = false;
		bool bHasCardSolo = false;

		FSlateBrush PortraitBrushes[5];
		bool bHasPortrait[5]{};

		// Sculpted 9-Slice Chamfered Glacial Plates
		FSlateBrush PlateGlassBrush;
		FSlateBrush PlateSubBrush;
		FSlateBrush PlateGoldActiveBrush;
		FSlateBrush BtnBrassBrush;
		FSlateBrush BtnBrassHoverBrush;
		FSlateBrush BtnSlateBrush;
		FSlateBrush BtnSlateHoverBrush;
		FSlateBrush InputNormalBrush;
		FSlateBrush InputFocusBrush;

		// Minimal Icons
		FSlateBrush IconCrownBrush;
		FSlateBrush IconSkullBrush;
		FSlateBrush IconStrikeBrush;
		FSlateBrush IconRopeBrush;
		bool bHasIconCrown = false;
		bool bHasIconSkull = false;
		bool bHasIconStrike = false;
		bool bHasIconRope = false;

		FEditableTextBoxStyle InputStyle;
		FButtonStyle BrassButtonStyle;
		FButtonStyle SlateButtonStyle;
		FButtonStyle GhostButtonStyle;
		FButtonStyle DangerGhostButtonStyle;
		FButtonStyle CardButtonStyle;
		FSlateBrush CardHoverOverlayBrush;

		TSharedPtr<const FCompositeFont> LoadFontFile(const TCHAR* Filename, const FName& StyleName)
		{
			const FString FontPath = FPaths::ProjectContentDir() / TEXT("UI/Fonts") / Filename;
			if (FPaths::FileExists(FontPath))
			{
				return MakeShared<FStandaloneCompositeFont>(StyleName, FontPath, EFontHinting::Auto, EFontLoadingPolicy::LazyLoad);
			}
			return nullptr;
		}

		bool LoadUITexture(const TCHAR* AssetName, FSlateBrush& OutBrush, bool bAsNineSlice = false, float MarginRatio = 0.17f)
		{
			const FString Path = FString::Printf(TEXT("/Game/UI/Textures/%s.%s"), AssetName, AssetName);
			if (UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path))
			{
				OwnedTextures.Emplace(Tex);
				OutBrush = FSlateBrush();
				OutBrush.SetResourceObject(Tex);
				OutBrush.ImageSize = FVector2D(Tex->GetSizeX(), Tex->GetSizeY());
				if (bAsNineSlice)
				{
					OutBrush.DrawAs = ESlateBrushDrawType::Box;
					OutBrush.Margin = FMargin(MarginRatio);
				}
				else
				{
					OutBrush.DrawAs = ESlateBrushDrawType::Image;
				}
				return true;
			}
			return false;
		}

		bool LoadRawUITexture(const TCHAR* FileName, FSlateBrush& OutBrush)
		{
			const FString FilePath = FPaths::ProjectContentDir() / TEXT("UI/Raw") / FileName;
			if (!FPaths::FileExists(FilePath))
			{
				return false;
			}
			if (UTexture2D* Tex = FImageUtils::ImportFileAsTexture2D(FilePath))
			{
				OwnedTextures.Emplace(Tex);
				OutBrush = FSlateBrush();
				OutBrush.SetResourceObject(Tex);
				OutBrush.ImageSize = FVector2D(Tex->GetSizeX(), Tex->GetSizeY());
				OutBrush.DrawAs = ESlateBrushDrawType::Image;
				return true;
			}
			return false;
		}

		FSlateFontInfo FontDisplay(float Size, int32 Tracking = 20) const
		{
			FSlateFontInfo Info = DisplaySerifFont.IsValid()
				? FSlateFontInfo(DisplaySerifFont, Size)
				: FCoreStyle::GetDefaultFontStyle("Bold", Size);
			Info.LetterSpacing = Tracking;
			return Info;
		}

		FSlateFontInfo FontNumeric(float Size, int32 Tracking = 20) const
		{
			FSlateFontInfo Info = CondensedNumericFont.IsValid()
				? FSlateFontInfo(CondensedNumericFont, Size)
				: FCoreStyle::GetDefaultFontStyle("Black", Size);
			Info.LetterSpacing = Tracking;
			return Info;
		}

		FSlateFontInfo FontBody(float Size, bool bBold = false, int32 Tracking = 0) const
		{
			const TSharedPtr<const FCompositeFont>& Chosen = bBold ? BodyBoldFont : BodyMediumFont;
			FSlateFontInfo Info = Chosen.IsValid()
				? FSlateFontInfo(Chosen, Size)
				: FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
			Info.LetterSpacing = Tracking;
			return Info;
		}

		FSlateFontInfo FontLight(float Size, int32 Tracking = 0) const
		{
			FSlateFontInfo Info = BodyRegularFont.IsValid()
				? FSlateFontInfo(BodyRegularFont, Size)
				: FCoreStyle::GetDefaultFontStyle("Regular", Size);
			Info.LetterSpacing = Tracking;
			return Info;
		}

		void Initialize()
		{
			DisplaySerifFont     = LoadFontFile(TEXT("constanb.ttf"), TEXT("ConstantiaBold"));
			BodyRegularFont      = LoadFontFile(TEXT("DUBAI-REGULAR.TTF"), TEXT("DubaiRegular"));
			BodyMediumFont       = LoadFontFile(TEXT("DUBAI-MEDIUM.TTF"), TEXT("DubaiMedium"));
			BodyBoldFont         = LoadFontFile(TEXT("DUBAI-BOLD.TTF"), TEXT("DubaiBold"));
			CondensedNumericFont = LoadFontFile(TEXT("TCCEB.TTF"), TEXT("TwCenCondensedBold"));

			bHasBackdropTexture = LoadUITexture(TEXT("T_UI_MenuBackdrop"), MenuBackdropBrush, false);
			bHasVignetteTexture = LoadUITexture(TEXT("T_UI_MenuVignette"), MenuVignetteBrush, false);
			bHasLoadingBackdrop = LoadRawUITexture(TEXT("IB_LoadingBackdrop.png"), LoadingBackdropBrush);
			if (!bHasLoadingBackdrop && bHasBackdropTexture)
			{
				LoadingBackdropBrush = MenuBackdropBrush;
				bHasLoadingBackdrop = true;
			}
			bHasCardLan = LoadRawUITexture(TEXT("IB_Card_LanMatch.png"), CardLanBrush);
			bHasCardSolo = LoadRawUITexture(TEXT("IB_Card_Solo.png"), CardSoloBrush);

			const TArray<FAnimalRosterInfo>& Roster = GetAnimalRoster();
			for (int32 i = 0; i < Roster.Num() && i < 5; ++i)
			{
				const FString Name = FString::Printf(TEXT("T_Portrait_%s"), Roster[i].AssetKey);
				bHasPortrait[i] = LoadUITexture(*Name, PortraitBrushes[i], false);
			}

			auto MakeFallback = [](const FLinearColor& C) -> FSlateBrush
			{
				FSlateBrush B = *FCoreStyle::Get().GetBrush("WhiteBrush");
				B.TintColor = FSlateColor(C);
				return B;
			};

			if (!LoadUITexture(TEXT("T_UI_Plate_Glass"), PlateGlassBrush, true, 0.16f))      PlateGlassBrush = MakeFallback(Palette::SlateSurface);
			if (!LoadUITexture(TEXT("T_UI_Plate_Sub"), PlateSubBrush, true, 0.14f))          PlateSubBrush = MakeFallback(Palette::SlateRecessed);
			if (!LoadUITexture(TEXT("T_UI_Plate_GoldActive"), PlateGoldActiveBrush, true, 0.16f)) PlateGoldActiveBrush = MakeFallback(Palette::SlateSurface);
			if (!LoadUITexture(TEXT("T_UI_Btn_Brass"), BtnBrassBrush, true, 0.16f))          BtnBrassBrush = MakeFallback(Palette::PolarBrass);
			if (!LoadUITexture(TEXT("T_UI_Btn_BrassHover"), BtnBrassHoverBrush, true, 0.16f)) BtnBrassHoverBrush = MakeFallback(Palette::PolarBrassBright);
			if (!LoadUITexture(TEXT("T_UI_Btn_Slate"), BtnSlateBrush, true, 0.16f))          BtnSlateBrush = MakeFallback(Palette::SlateSurface);
			if (!LoadUITexture(TEXT("T_UI_Btn_SlateHover"), BtnSlateHoverBrush, true, 0.16f)) BtnSlateHoverBrush = MakeFallback(Palette::SlateTrack);
			if (!LoadUITexture(TEXT("T_UI_Input_Normal"), InputNormalBrush, true, 0.14f))    InputNormalBrush = MakeFallback(Palette::SlateRecessed);
			if (!LoadUITexture(TEXT("T_UI_Input_Focus"), InputFocusBrush, true, 0.14f))      InputFocusBrush = MakeFallback(Palette::SlateSurface);

			bHasIconCrown  = LoadUITexture(TEXT("T_Icon_Crown"), IconCrownBrush, false);
			bHasIconSkull  = LoadUITexture(TEXT("T_Icon_Skull"), IconSkullBrush, false);
			bHasIconStrike = LoadUITexture(TEXT("T_Icon_Strike"), IconStrikeBrush, false);
			bHasIconRope   = LoadUITexture(TEXT("T_Icon_Rope"), IconRopeBrush, false);

			FTextBlockStyle InputTextStyle = FCoreStyle::Get().GetWidgetStyle<FTextBlockStyle>("NormalText");
			InputTextStyle.SetFont(FontBody(15.5f, false));
			InputTextStyle.SetColorAndOpacity(FSlateColor(Palette::FrostIvory));

			InputStyle = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
			InputStyle
				.SetBackgroundImageNormal(InputNormalBrush)
				.SetBackgroundImageHovered(InputFocusBrush)
				.SetBackgroundImageFocused(InputFocusBrush)
				.SetBackgroundImageReadOnly(InputNormalBrush)
				.SetPadding(FMargin(16.0f, 13.0f))
				.SetTextStyle(InputTextStyle)
				.SetForegroundColor(FSlateColor(Palette::FrostIvory))
				.SetFocusedForegroundColor(FSlateColor(Palette::FrostIvory));

			BrassButtonStyle = FButtonStyle()
				.SetNormal(BtnBrassBrush)
				.SetHovered(BtnBrassHoverBrush)
				.SetPressed(BtnBrassBrush)
				.SetNormalPadding(FMargin(18.0f, 12.0f))
				.SetPressedPadding(FMargin(18.0f, 13.0f, 18.0f, 11.0f));

			SlateButtonStyle = FButtonStyle()
				.SetNormal(BtnSlateBrush)
				.SetHovered(BtnSlateHoverBrush)
				.SetPressed(BtnSlateBrush)
				.SetNormalPadding(FMargin(18.0f, 12.0f))
				.SetPressedPadding(FMargin(18.0f, 13.0f, 18.0f, 11.0f));

			FSlateBrush GhostNorm = *FCoreStyle::Get().GetBrush("WhiteBrush");
			GhostNorm.TintColor = FSlateColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
			FSlateBrush GhostHover = *FCoreStyle::Get().GetBrush("WhiteBrush");
			GhostHover.TintColor = FSlateColor(FLinearColor(0.90f, 0.71f, 0.36f, 0.14f));
			FSlateBrush DangerHover = *FCoreStyle::Get().GetBrush("WhiteBrush");
			DangerHover.TintColor = FSlateColor(FLinearColor(0.85f, 0.22f, 0.28f, 0.25f));

			GhostButtonStyle = FButtonStyle()
				.SetNormal(GhostNorm)
				.SetHovered(GhostHover)
				.SetPressed(GhostHover)
				.SetNormalPadding(FMargin(12.0f, 7.0f))
				.SetPressedPadding(FMargin(12.0f, 8.0f, 12.0f, 6.0f));

			DangerGhostButtonStyle = FButtonStyle()
				.SetNormal(GhostNorm)
				.SetHovered(DangerHover)
				.SetPressed(DangerHover)
				.SetNormalPadding(FMargin(12.0f, 7.0f))
				.SetPressedPadding(FMargin(12.0f, 8.0f, 12.0f, 6.0f));

			CardHoverOverlayBrush = *FCoreStyle::Get().GetBrush("WhiteBrush");
			CardHoverOverlayBrush.TintColor = FSlateColor(FLinearColor(0.95f, 0.80f, 0.45f, 0.08f));
			CardButtonStyle = FButtonStyle()
				.SetNormal(GhostNorm)
				.SetHovered(CardHoverOverlayBrush)
				.SetPressed(CardHoverOverlayBrush)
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
			OwnedTextures.Reset();
			bHasBackdropTexture = false;
			bHasVignetteTexture = false;
			bHasLoadingBackdrop = false;
			bHasCardLan = false;
			bHasCardSolo = false;
			for (int32 i = 0; i < 5; ++i)
			{
				bHasPortrait[i] = false;
			}
		}
	};
}

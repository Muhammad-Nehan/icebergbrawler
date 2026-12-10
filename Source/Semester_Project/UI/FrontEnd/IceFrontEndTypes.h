#pragma once

#include "CoreMinimal.h"

DECLARE_DELEGATE_OneParam(FOnIcePlayRequested, const FString&);
DECLARE_DELEGATE_OneParam(FOnIceHoverIndex, int32);
DECLARE_DELEGATE_OneParam(FOnIceToggleChanged, bool);

enum class EFrontEndScreen : uint8
{
	Loading = 0,
	MainMenu,
	PlayMode,
	Settings,
	Controls,
	Credits
};

enum class EIceIcon : uint8
{
	Play = 0,
	Gear,
	Star,
	ArrowLeft,
	ChevronRight,
	Exit,
	Music,
	Controls,
	Network,
	Paw,
	Keyboard
};

// Copyright Epic Games, Inc. All Rights Reserved.

#include "Dsa_sample_agGameMode.h"
#include "Dsa_sample_agCharacter.h"
#include "UObject/ConstructorHelpers.h"

ADsa_sample_agGameMode::ADsa_sample_agGameMode()
{
	// set default pawn class to our Blueprinted character
	static ConstructorHelpers::FClassFinder<APawn> PlayerPawnBPClass(TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter"));
	if (PlayerPawnBPClass.Class != NULL)
	{
		DefaultPawnClass = PlayerPawnBPClass.Class;
	}
}

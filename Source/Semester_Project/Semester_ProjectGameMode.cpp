// Copyright Epic Games, Inc. All Rights Reserved.

#include "Semester_ProjectGameMode.h"
#include "Semester_ProjectCharacter.h"
#include "UObject/ConstructorHelpers.h"

ASemester_ProjectGameMode::ASemester_ProjectGameMode()
{
	// set default pawn class to our Blueprinted character
	static ConstructorHelpers::FClassFinder<APawn> PlayerPawnBPClass(TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter"));
	if (PlayerPawnBPClass.Class != NULL)
	{
		DefaultPawnClass = PlayerPawnBPClass.Class;
	}
}

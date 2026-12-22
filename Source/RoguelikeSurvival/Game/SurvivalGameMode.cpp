#include "Game/SurvivalGameMode.h"

#include "Game/SurvivalHUD.h"
#include "Game/SurvivalPawn.h"
#include "Game/SurvivalPlayerController.h"

ASurvivalGameMode::ASurvivalGameMode()
{
	DefaultPawnClass = ASurvivalPawn::StaticClass();
	PlayerControllerClass = ASurvivalPlayerController::StaticClass();
	HUDClass = ASurvivalHUD::StaticClass();
}

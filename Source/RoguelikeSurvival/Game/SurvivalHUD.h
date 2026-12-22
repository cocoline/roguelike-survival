#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SurvivalHUD.generated.h"

/** Éléments accrochés au monde 3D : barres de vie des ennemis et dégâts flottants. */
UCLASS()
class ROGUELIKESURVIVAL_API ASurvivalHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};

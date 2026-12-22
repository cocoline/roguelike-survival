#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "SurvivalPawn.generated.h"

class UCameraComponent;

/** Simple porteur de caméra : le héros lui-même est dessiné par ALowPolyStage. */
UCLASS()
class ROGUELIKESURVIVAL_API ASurvivalPawn : public APawn
{
	GENERATED_BODY()

public:
	ASurvivalPawn();

	void SetView(const FVector& Location, const FRotator& Rotation, float FieldOfView);

private:
	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;
};

#include "Game/SurvivalPawn.h"

#include "Camera/CameraComponent.h"

ASurvivalPawn::ASurvivalPawn()
{
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	RootComponent = Camera;
	Camera->bUsePawnControlRotation = false;

	// Exposition fixe : les couleurs restent celles des données, quel que soit le monde.
	FPostProcessSettings& Post = Camera->PostProcessSettings;
	Post.bOverride_AutoExposureMethod = true;
	Post.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post.AutoExposureApplyPhysicalCameraExposure = false;
	Post.bOverride_AutoExposureBias = true;
	Post.AutoExposureBias = 0.f;
	Post.bOverride_MotionBlurAmount = true;
	Post.MotionBlurAmount = 0.f;
	Post.bOverride_ColorSaturation = true;
	Post.ColorSaturation = FVector4(1.12, 1.12, 1.12, 1.0);
}

void ASurvivalPawn::SetView(const FVector& Location, const FRotator& Rotation, float FieldOfView)
{
	SetActorLocationAndRotation(Location, Rotation);
	Camera->SetFieldOfView(FieldOfView);
}

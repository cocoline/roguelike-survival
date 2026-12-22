#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Rules/RsScene.h"
#include "LowPolyStage.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;

/** Affiche les rs::SceneItem avec des composants procéduraux recyclés, ainsi que le décor et la lumière. */
UCLASS()
class ROGUELIKESURVIVAL_API ALowPolyStage : public AActor
{
	GENERATED_BODY()

public:
	ALowPolyStage();

	void ShowWorld(const rs::World& World);
	void Sync(const std::vector<rs::SceneItem>& Items);

private:
	struct FPart
	{
		UProceduralMeshComponent* Component = nullptr;
		const rs::Mesh* Mesh = nullptr;
		bool bFlash = false;
		uint32 Frame = 0;
	};

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Ground;
	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Fill;
	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Front;
	/** Estompe les lointains et remplit le ciel avec la couleur du monde. */
	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;
	/** Un matériau par couleur, partagé par tous les modèles. */
	UPROPERTY()
	TMap<int32, TObjectPtr<UMaterialInstanceDynamic>> Materials;
	/** Garde les composants en vie vis-à-vis du ramasse-miettes. */
	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> Parts;

	TMap<uint64, FPart> Active;
	TMap<const rs::Mesh*, TArray<UProceduralMeshComponent*>> Free;
	uint32 Frame = 0;

	UMaterialInterface* MaterialFor(uint32 Color);
	void BuildSections(UProceduralMeshComponent* Component, const rs::Mesh& Mesh);
	UProceduralMeshComponent* Acquire(const rs::Mesh& Mesh);
	void Paint(UProceduralMeshComponent* Component, const rs::Mesh& Mesh, bool bFlash);
};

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
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Affiche les rs::SceneItem avec des composants recyclés, ainsi que le décor et la lumière. Chaque modèle devient un
 * vrai maillage statique partagé : le moteur dessine alors tous ses exemplaires en un seul appel par couleur.
 */
UCLASS()
class ROGUELIKESURVIVAL_API ALowPolyStage : public AActor
{
	GENERATED_BODY()

public:
	ALowPolyStage();

	void ShowWorld(const rs::World& World);
	void Sync(const std::vector<rs::SceneItem>& Items);
	/** Construit ces modèles petit à petit, un par image. */
	void Prepare(const std::vector<const rs::Mesh*>& Meshes);

private:
	struct FPart
	{
		UStaticMeshComponent* Component = nullptr;
		const rs::Mesh* Mesh = nullptr;
		rs::Vec3 Pos, Scale;
		float Yaw = 0.f;
		float Pitch = 0.f;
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
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> Meshes;

	TMap<uint64, FPart> Active;
	struct FModel
	{
		UStaticMesh* Normal = nullptr;
		/** Version toute blanche, montrée un instant quand la créature est touchée. */
		UStaticMesh* White = nullptr;
		TArray<UStaticMeshComponent*> Free;
	};
	TMap<const rs::Mesh*, FModel> Models;
	std::vector<const rs::Mesh*> Queue;
	uint32 Frame = 0;

	UMaterialInterface* MaterialFor(uint32 Color);
	void BuildGround(const rs::Mesh& Mesh);
	UStaticMesh* BuildMesh(const rs::Mesh& Mesh, bool bWhite);
	UStaticMesh* MeshFor(const rs::Mesh& Mesh, bool bWhite);
	UStaticMeshComponent* Acquire(const rs::Mesh& Mesh);
	void Release(const FPart& Part);
};

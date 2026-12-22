#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "GameFramework/PlayerController.h"
#include "Rules/RsGame.h"
#include "Styling/SlateBrush.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "SurvivalPlayerController.generated.h"

class ALowPolyStage;
class SSurvivalUI;
class USurvivalGameInstance;
class UTexture2D;

/**
 * Relie rs::Game au moteur : lit manette, clavier et souris, avance le jeu, affiche sa scène 3D et transforme
 * ses icônes (rendues en tâche de fond à partir des modèles 3D) en textures.
 */
UCLASS()
class ROGUELIKESURVIVAL_API ASurvivalPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASurvivalPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PlayerTick(float DeltaTime) override;

	const rs::Game* GetCore() const { return Core.Get(); }
	/** Image prête à dessiner, ou nullptr tant qu'elle n'est pas rendue. */
	const FSlateBrush* FindIcon(const std::string& Key) const;

private:
	using FIconRequest = std::pair<std::string, int>;
	struct FIcon
	{
		FSlateBrush Brush;
		int Size = 0;
	};

	UPROPERTY()
	TObjectPtr<ALowPolyStage> Stage;
	UPROPERTY()
	TObjectPtr<USurvivalGameInstance> Instance;
	/** Garde les textures des icônes en vie vis-à-vis du ramasse-miettes. */
	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> IconTextures;

	TSharedPtr<SSurvivalUI> UI;
	TUniquePtr<rs::Game> Core;
	/** Utilisé par une seule tâche de fond à la fois. */
	TUniquePtr<rs::IconMaker> IconMaker;
	TFuture<std::vector<rs::Image>> IconTask;
	std::vector<FIconRequest> IconBatch;
	std::map<std::string, FIcon> Icons;
	int32 ShownRevision = -1;
	rs::ui::Device Device = rs::ui::Device::Mouse;
	rs::Vec2 LastMouse;

	void ReadInput(rs::GameInput& Input, float Scale);
	bool AnyDown(std::initializer_list<FKey> Keys) const;
	bool AnyPressed(std::initializer_list<FKey> Keys) const;
	void ReceiveIcons();
	void RequestIcons(float Scale);
};

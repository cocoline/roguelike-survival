#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Rules/RsScene.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "SurvivalPlayerController.generated.h"

class ALowPolyStage;
class SSurvivalUI;
class USurvivalGameInstance;

enum class ESurvivalScreen : uint8
{
	Home, Play, Heroes, Skills, Forge, Shop, Resources, Creative, WorldEditor, CreatureEditor, Battle, Results
};

struct FSurvivalToast
{
	FText Text;
	double Until = 0;
};

/** Chef d'orchestre : écrans, entrées clavier/manette, avancée de la partie et synchronisation de la scène 3D. */
UCLASS()
class ROGUELIKESURVIVAL_API ASurvivalPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASurvivalPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PlayerTick(float DeltaTime) override;

	// Lecture par l'interface
	ESurvivalScreen GetScreen() const { return Screen; }
	rs::Battle* GetBattle() const { return Battle.Get(); }
	const rs::Content& GetContent() const;
	rs::Profile& GetProfile() const;
	bool IsBattlePaused() const { return bBattlePaused; }
	FText GetToasts() const;
	const rs::Hero& ShownHero() const;
	rs::World* EditedWorld() const;
	rs::Monster* EditedCreature() const;

	// Actions de l'interface
	void Open(ESurvivalScreen NewScreen);
	/** Reconstruit l'écran au prochain tick (jamais pendant un clic). */
	void Refresh() { bRefresh = true; }
	void Save();
	void Toast(const FText& Text);
	void ShowHero(const std::string& HeroId);
	void StartBattle();
	void ChooseCard(int32 Index);
	void LeaveMerchant();
	void SetBattlePaused(bool bPause);
	void AbandonBattle();
	void EvolveWeapon(const rs::Weapon& Weapon);
	void EditWorld(const std::string& WorldId);
	void EditCreature(bool bBoss, int32 Index);
	void RebuildEditedWorld();

	// État de l'éditeur de mondes
	std::string Brush;
	float BrushScale = 1.f;
	bool bEraser = false;
	bool bEditedIsBoss = false;
	int32 EditedIndex = 0;

private:
	UPROPERTY()
	TObjectPtr<ALowPolyStage> Stage;
	UPROPERTY()
	TObjectPtr<USurvivalGameInstance> Game;

	TSharedPtr<SSurvivalUI> UI;
	TUniquePtr<rs::Battle> Battle;
	rs::SceneBuilder Scene;
	std::vector<rs::SceneItem> Items;
	std::string ShownHeroId, EditedWorldId;
	TArray<FSurvivalToast> Toasts;
	ESurvivalScreen Screen = ESurvivalScreen::Home;
	rs::Phase LastPhase = rs::Phase::Over;
	rs::Vec2 EditorCenter;
	bool bRefresh = false;
	bool bBattlePaused = false;
	bool bNearMerchant = false;
	float Clock = 0.f;

	rs::Vec2 ReadMove() const;
	void TickBattle(float DeltaTime);
	void TickEditor(float DeltaTime);
	void TickHub();
	void HandleEvents();
	void ShowHubWorld();
	void SetView(const FVector& Location, const FRotator& Rotation, float FieldOfView);
};

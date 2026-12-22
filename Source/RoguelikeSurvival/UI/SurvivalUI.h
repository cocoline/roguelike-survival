#pragma once

#include "CoreMinimal.h"
#include "Rules/RsProfile.h"
#include "Widgets/SCompoundWidget.h"

class ASurvivalPlayerController;
class SHorizontalBox;
class SScrollBox;
class SVerticalBox;
enum class ESurvivalScreen : uint8;

/** Toute l'interface du jeu, en Slate : aucun asset UMG. Rebuild() reconstruit l'écran courant. */
class SSurvivalUI : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSurvivalUI) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, ASurvivalPlayerController* InOwner);
	void Rebuild();

private:
	TWeakObjectPtr<ASurvivalPlayerController> Owner;
	/** Conserve la position de défilement d'une reconstruction à l'autre. */
	TArray<TSharedPtr<SScrollBox>> Scrolls;
	TArray<float> OldOffsets;
	ESurvivalScreen LastScreen;
	int32 CreatureRarity = 0;

	const rs::Content& Content() const;
	rs::Profile& Profile() const;

	TSharedRef<SWidget> Scroll(const TSharedRef<SWidget>& Inner);
	TSharedRef<SWidget> Page(const FText& Title, const TSharedRef<SWidget>& Body, ESurvivalScreen Back, float Width);
	TSharedRef<SWidget> BuildHome();
	TSharedRef<SWidget> BuildPlay();
	TSharedRef<SWidget> BuildHeroes();
	TSharedRef<SWidget> BuildSkills();
	TSharedRef<SWidget> BuildForge(ESurvivalScreen Back);
	TSharedRef<SWidget> BuildShop();
	TSharedRef<SWidget> BuildResources();
	TSharedRef<SWidget> BuildCreative();
	TSharedRef<SWidget> BuildWorldEditor();
	TSharedRef<SWidget> BuildCreatureEditor();
	TSharedRef<SWidget> BuildBattle();
	TSharedRef<SWidget> BuildHud();
	TSharedRef<SWidget> BuildCards();
	TSharedRef<SWidget> BuildResults();
	TSharedRef<SWidget> WeaponCard(const rs::Weapon& Weapon);
	TSharedRef<SWidget> CreatureList(bool bBoss);
	TSharedRef<SWidget> Wallet();
	TSharedRef<SWidget> UnlockLine(const rs::Condition& Condition);
};

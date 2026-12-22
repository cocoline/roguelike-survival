#include "UI/SurvivalUI.h"

#include "Brushes/SlateColorBrush.h"
#include "Game/SurvivalGameInstance.h"
#include "Game/SurvivalPlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace SurvivalStyle
{
	const FLinearColor Ink(0.012f, 0.014f, 0.028f, 0.92f);
	const FLinearColor CardTint(0.035f, 0.04f, 0.07f, 0.95f);
	const FLinearColor Blue(0.10f, 0.28f, 0.62f);
	const FLinearColor Green(0.08f, 0.42f, 0.16f);
	const FLinearColor Red(0.50f, 0.07f, 0.07f);
	const FLinearColor Grey(0.14f, 0.15f, 0.20f);
	const FLinearColor Gold(1.f, 0.72f, 0.18f);
	const FLinearColor Soft(0.62f, 0.66f, 0.76f);
	const FLinearColor Rarity[3] = {FLinearColor(0.75f, 0.78f, 0.82f), FLinearColor(0.25f, 0.6f, 1.f), FLinearColor(1.f, 0.65f, 0.1f)};
	const TCHAR* const RarityName[3] = {TEXT("Commun (75 %)"), TEXT("Rare (20 %)"), TEXT("Ultra rare (5 %)")};
	const uint32 Swatches[24] = {
		0xe0483a, 0xf08a3a, 0xf0d04a, 0x9ad03a, 0x4aa84a, 0x2a6a4a, 0x3ad0c0, 0x4ab0f0, 0x3a5ad0, 0x6a3ad0, 0xb05ae0, 0xf07ac0,
		0xa02a45, 0x7a4a2a, 0xc8a070, 0xf0e0c0, 0xffffff, 0xb8c0c8, 0x7a828c, 0x3f4652, 0x1c1c26, 0x8affd8, 0xff5a2a, 0x5a1020};
	const FSlateColorBrush White(FLinearColor::White);

	FText Txt(const std::string& Text) { return FText::FromString(ToFString(Text)); }
	FText Txt(const FString& Text) { return FText::FromString(Text); }
	FLinearColor Color(uint32 Hex) { return FLinearColor(FColor(static_cast<uint8>(Hex >> 16), static_cast<uint8>(Hex >> 8), static_cast<uint8>(Hex))); }
	FText Number(double Value) { return FText::AsNumber(FMath::FloorToInt64(Value)); }

	TSharedRef<SWidget> Label(const TAttribute<FText>& Text, int32 Size = 13, const FLinearColor& Tint = FLinearColor::White, bool bBold = false, bool bWrap = true)
	{
		return SNew(STextBlock)
			.Text(Text)
			.Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size))
			.ColorAndOpacity(FSlateColor(Tint))
			.AutoWrapText(bWrap);
	}

	TSharedRef<SWidget> Button(const FText& Text, TFunction<void()> Action, const FLinearColor& Tint = Blue, bool bEnabled = true, int32 Size = 13)
	{
		return SNew(SButton)
			.IsFocusable(false)
			.IsEnabled(bEnabled)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.ContentPadding(FMargin(12.f, 6.f))
			.ButtonColorAndOpacity(FSlateColor(Tint * 2.2f))
			.OnClicked_Lambda([Action]() { Action(); return FReply::Handled(); })
			[
				SNew(STextBlock)
				.Text(Text)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", Size))
				.ColorAndOpacity(FSlateColor(bEnabled ? FLinearColor::White : Soft))
			];
	}

	TSharedRef<SWidget> Panel(const TSharedRef<SWidget>& Inner, const FLinearColor& Tint = CardTint, float Padding = 10.f)
	{
		return SNew(SBorder)
			.BorderImage(&White)
			.BorderBackgroundColor(FSlateColor(Tint))
			.Padding(FMargin(Padding))
			// Sans cela, un clic sur un panneau remonterait jusqu'à la scène et poserait un décor derrière.
			.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
			[
				Inner
			];
	}

	TSharedRef<SWidget> Bar(const TAttribute<TOptional<float>>& Percent, const FLinearColor& Tint, float Height)
	{
		return SNew(SBox)
			.HeightOverride(Height)
			[
				SNew(SProgressBar)
				.Percent(Percent)
				.FillColorAndOpacity(FSlateColor(Tint))
			];
	}

	TSharedRef<SWidget> Square(uint32 Hex, float Size)
	{
		return SNew(SBox)
			.WidthOverride(Size)
			.HeightOverride(Size)
			[
				SNew(SBorder)
				.BorderImage(&White)
				.BorderBackgroundColor(FSlateColor(Color(Hex)))
			];
	}

	void Row(const TSharedRef<SVerticalBox>& Box, const TSharedRef<SWidget>& Widget, float Padding = 3.f)
	{
		Box->AddSlot()
			.AutoHeight()
			.Padding(FMargin(0.f, Padding))
			[
				Widget
			];
	}

	void Cell(const TSharedRef<SHorizontalBox>& Box, const TSharedRef<SWidget>& Widget, float Fill = 0.f, float Padding = 4.f)
	{
		if (Fill > 0.f)
		{
			Box->AddSlot().FillWidth(Fill).Padding(FMargin(Padding, 0.f))[Widget];
		}
		else
		{
			Box->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(Padding, 0.f))[Widget];
		}
	}

	void Tile(const TSharedRef<SWrapBox>& Box, const TSharedRef<SWidget>& Widget, float Width = 0.f)
	{
		TSharedRef<SWidget> Content = Widget;
		if (Width > 0.f)
		{
			Content = SNew(SBox).WidthOverride(Width)[Widget];
		}
		Box->AddSlot().Padding(FMargin(4.f))[Content];
	}

	/** Curseur lié à une valeur ; l'étiquette suit en direct sans reconstruire l'écran. */
	TSharedRef<SWidget> Slider(const FString& Name, float Value, float Min, float Max, TFunction<void(float)> Changed)
	{
		const TSharedRef<float> Live = MakeShared<float>(Value);
		const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
		Row(Box, Label(TAttribute<FText>::CreateLambda([Name, Live, Max]()
		{
			return Txt(Name + TEXT(" : ") + (Max < 10.f ? FString::Printf(TEXT("%.2f"), *Live) : FString::FromInt(FMath::RoundToInt(*Live))));
		}), 12, Soft), 1.f);
		Row(Box, SNew(SSlider)
			.IsFocusable(false)
			.Value(FMath::Clamp((Value - Min) / (Max - Min), 0.f, 1.f))
			.OnValueChanged_Lambda([Live, Min, Max, Changed](float Alpha)
			{
				*Live = Min + (Max - Min) * Alpha;
				Changed(*Live);
			}), 1.f);
		return Box;
	}

	FString BodyName(const std::string& Id)
	{
		static const TMap<FString, FString> Names = {
			{TEXT("slime"), TEXT("Gelée")}, {TEXT("wolf"), TEXT("Loup")}, {TEXT("spider"), TEXT("Araignée")}, {TEXT("scorpion"), TEXT("Scorpion")},
			{TEXT("crab"), TEXT("Crabe")}, {TEXT("beetle"), TEXT("Scarabée")}, {TEXT("bat"), TEXT("Chauve-souris")}, {TEXT("golem"), TEXT("Golem")},
			{TEXT("humanoid"), TEXT("Humanoïde")}, {TEXT("mushroom"), TEXT("Champignon")}, {TEXT("ghost"), TEXT("Fantôme")}, {TEXT("serpent"), TEXT("Serpent")},
			{TEXT("plant"), TEXT("Plante")}, {TEXT("crystal"), TEXT("Cristal")}, {TEXT("fish"), TEXT("Poisson")}, {TEXT("eye"), TEXT("Œil")},
			{TEXT("robot"), TEXT("Robot")}, {TEXT("dragon"), TEXT("Dragon")}};
		const FString* Found = Names.Find(ToFString(Id));
		return Found ? *Found : ToFString(Id);
	}

	FString PropName(const std::string& Id)
	{
		static const TMap<FString, FString> Names = {
			{TEXT("pine"), TEXT("Sapin")}, {TEXT("oak"), TEXT("Chêne")}, {TEXT("bush"), TEXT("Buisson")}, {TEXT("rock"), TEXT("Rocher")}, {TEXT("stump"), TEXT("Souche")},
			{TEXT("cactus"), TEXT("Cactus")}, {TEXT("sandstone"), TEXT("Grès")}, {TEXT("bones"), TEXT("Ossements")}, {TEXT("obelisk"), TEXT("Obélisque")},
			{TEXT("snowpine"), TEXT("Sapin enneigé")}, {TEXT("icecrystal"), TEXT("Glace")}, {TEXT("snowman"), TEXT("Bonhomme de neige")}, {TEXT("deadtree"), TEXT("Arbre mort")},
			{TEXT("reed"), TEXT("Roseaux")}, {TEXT("giantmushroom"), TEXT("Champignon géant")}, {TEXT("lavarock"), TEXT("Roche de lave")}, {TEXT("vent"), TEXT("Cheminée de lave")},
			{TEXT("obsidian"), TEXT("Obsidienne")}, {TEXT("tombstone"), TEXT("Tombe")}, {TEXT("pillar"), TEXT("Colonne")}, {TEXT("lantern"), TEXT("Lanterne")},
			{TEXT("coral"), TEXT("Corail")}, {TEXT("seaweed"), TEXT("Algues")}, {TEXT("shell"), TEXT("Coquillage")}, {TEXT("gear"), TEXT("Engrenage")}, {TEXT("pipe"), TEXT("Tuyau")},
			{TEXT("crate"), TEXT("Caisses")}, {TEXT("chimney"), TEXT("Cheminée")}, {TEXT("crystal"), TEXT("Cristal")}, {TEXT("stalagmite"), TEXT("Stalagmite")},
			{TEXT("asteroid"), TEXT("Astéroïde")}, {TEXT("portal"), TEXT("Portail")}};
		const FString* Found = Names.Find(ToFString(Id));
		return Found ? *Found : ToFString(Id);
	}

	const TCHAR* const BehaviorNames[] = {TEXT("Poursuivant"), TEXT("Essaim"), TEXT("Colosse"), TEXT("Tireur"), TEXT("Chargeur"), TEXT("Explosif"), TEXT("Téléporteur")};
	const TCHAR* const AttackNames[] = {TEXT("Impact"), TEXT("Tir en cercle"), TEXT("Charge"), TEXT("Invocation"), TEXT("Spirale"), TEXT("Pluie")};
}

using namespace SurvivalStyle;

void SSurvivalUI::Construct(const FArguments& InArgs, ASurvivalPlayerController* InOwner)
{
	Owner = InOwner;
	LastScreen = ESurvivalScreen::Home;
	// Laisse passer les clics vers la scène 3D là où il n'y a pas de panneau.
	SetVisibility(EVisibility::SelfHitTestInvisible);
}

const rs::Content& SSurvivalUI::Content() const { return Owner->GetContent(); }
rs::Profile& SSurvivalUI::Profile() const { return Owner->GetProfile(); }

void SSurvivalUI::Rebuild()
{
	if (!Owner.IsValid())
	{
		return;
	}
	const ESurvivalScreen Screen = Owner->GetScreen();
	OldOffsets.Reset();
	if (Screen == LastScreen)
	{
		for (const TSharedPtr<SScrollBox>& Box : Scrolls)
		{
			OldOffsets.Add(Box->GetScrollOffset());
		}
	}
	Scrolls.Reset();
	LastScreen = Screen;

	TSharedRef<SWidget> Body = SNullWidget::NullWidget;
	switch (Screen)
	{
	case ESurvivalScreen::Home: Body = BuildHome(); break;
	case ESurvivalScreen::Play: Body = BuildPlay(); break;
	case ESurvivalScreen::Heroes: Body = BuildHeroes(); break;
	case ESurvivalScreen::Skills: Body = BuildSkills(); break;
	case ESurvivalScreen::Forge: Body = BuildForge(ESurvivalScreen::Home); break;
	case ESurvivalScreen::Shop: Body = BuildShop(); break;
	case ESurvivalScreen::Resources: Body = BuildResources(); break;
	case ESurvivalScreen::Creative: Body = BuildCreative(); break;
	case ESurvivalScreen::WorldEditor: Body = BuildWorldEditor(); break;
	case ESurvivalScreen::CreatureEditor: Body = BuildCreatureEditor(); break;
	case ESurvivalScreen::Battle: Body = BuildBattle(); break;
	case ESurvivalScreen::Results: Body = BuildResults(); break;
	}
	ChildSlot
	[
		SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot()
		[
			Body
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(20.f, 20.f, 24.f, 110.f))
		[
			SNew(STextBlock)
			.Visibility(EVisibility::HitTestInvisible)
			.Text_Lambda([this]() { return Owner.IsValid() ? Owner->GetToasts() : FText::GetEmpty(); })
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
			.ColorAndOpacity(FSlateColor(Gold))
			.ShadowOffset(FVector2D(1.0, 1.0))
			.Justification(ETextJustify::Right)
		]
	];
}

TSharedRef<SWidget> SSurvivalUI::Scroll(const TSharedRef<SWidget>& Inner)
{
	const TSharedRef<SScrollBox> Box = SNew(SScrollBox);
	Box->AddSlot()
	[
		Inner
	];
	if (OldOffsets.IsValidIndex(Scrolls.Num()))
	{
		Box->SetScrollOffset(OldOffsets[Scrolls.Num()]);
	}
	Scrolls.Add(Box);
	return Box;
}

TSharedRef<SWidget> SSurvivalUI::Page(const FText& Title, const TSharedRef<SWidget>& Body, ESurvivalScreen Back, float Width)
{
	const TSharedRef<SHorizontalBox> Header = SNew(SHorizontalBox);
	Cell(Header, Button(INVTEXT("Retour"), [this, Back]() { Owner->Open(Back); }, Grey));
	Cell(Header, Label(Title, 24, Gold, true), 1.f, 12.f);
	Cell(Header, Wallet());
	return SNew(SHorizontalBox)
		.Visibility(EVisibility::SelfHitTestInvisible)
		+ SHorizontalBox::Slot()
		.FillWidth(Width)
		[
			Panel(SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(0.f, 0.f, 0.f, 10.f))
				[
					Header
				]
				+ SVerticalBox::Slot()
				.FillHeight(1.f)
				[
					Body
				], Ink, 18.f)
		]
		+ SHorizontalBox::Slot()
		.FillWidth(FMath::Max(0.001f, 1.f - Width))
		[
			SNullWidget::NullWidget
		];
}

TSharedRef<SWidget> SSurvivalUI::Wallet()
{
	return Label(TAttribute<FText>::CreateLambda([this]() { return Owner.IsValid() ? FText::Format(INVTEXT("{0} or"), Number(Profile().gold)) : FText::GetEmpty(); }), 16, Gold, true, false);
}

TSharedRef<SWidget> SSurvivalUI::UnlockLine(const rs::Condition& Condition)
{
	const double Now = FMath::Min(Profile().Progress(Condition, Content()), static_cast<double>(Condition.value));
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	Row(Box, Label(FText::Format(INVTEXT("Verrouillé — {0} ({1}/{2})"), Txt(Content().Describe(Condition)), Number(Now), Condition.value), 11, Soft), 1.f);
	Row(Box, Bar(TOptional<float>(static_cast<float>(Now / FMath::Max(1, Condition.value))), Blue, 6.f), 1.f);
	return Box;
}

TSharedRef<SWidget> SSurvivalUI::BuildHome()
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	Row(Box, Label(INVTEXT("ROGUELIKE SURVIVAL"), 34, Gold, true), 6.f);
	Row(Box, Wallet(), 8.f);
	const auto Entry = [&](const TCHAR* Name, ESurvivalScreen Target, const FLinearColor& Tint)
	{
		Row(Box, Button(Txt(FString(Name)), [this, Target]() { Owner->Open(Target); }, Tint, true, 18), 5.f);
	};
	Entry(TEXT("Jouer"), ESurvivalScreen::Play, Green);
	Entry(TEXT("Héros, skins et accessoires"), ESurvivalScreen::Heroes, Blue);
	Entry(TEXT("Forgeron (évolution des armes et sorts)"), ESurvivalScreen::Forge, Blue);
	Entry(TEXT("Boutique d'accessoires"), ESurvivalScreen::Shop, Blue);
	Entry(TEXT("Ressources"), ESurvivalScreen::Resources, Blue);
	Entry(TEXT("Mode créatif"), ESurvivalScreen::Creative, Blue);
	Row(Box, Button(INVTEXT("Quitter"), [this]() { Owner->Save(); UKismetSystemLibrary::QuitGame(Owner.Get(), Owner.Get(), EQuitPreference::Quit, false); }, Grey, true, 18), 5.f);
	Row(Box, Label(INVTEXT("Déplacement : ZQSD / WASD / flèches / stick — Ruée : Espace — Pause : P ou Échap. Les attaques sont automatiques."), 12, Soft), 14.f);
	return SNew(SHorizontalBox)
		.Visibility(EVisibility::SelfHitTestInvisible)
		+ SHorizontalBox::Slot()
		.FillWidth(0.4f)
		[
			Panel(Box, Ink, 30.f)
		]
		+ SHorizontalBox::Slot()
		.FillWidth(0.6f)
		[
			SNullWidget::NullWidget
		];
}

TSharedRef<SWidget> SSurvivalUI::BuildPlay()
{
	const TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	Row(Body, Label(INVTEXT("1. Votre héros"), 17, FLinearColor::White, true));
	const TSharedRef<SWrapBox> Heroes = SNew(SWrapBox).UseAllottedSize(true);
	for (const rs::Hero& Hero : Content().heroes)
	{
		if (Profile().IsUnlocked(Hero.id))
		{
			const bool bChosen = Profile().selectedHero == Hero.id;
			Tile(Heroes, Button(FText::Format(INVTEXT("{0} (niv. {1})"), Txt(Hero.name), Profile().heroes[Hero.id].level), [this, Id = Hero.id]() { Owner->ShowHero(Id); }, bChosen ? Green : Grey));
		}
	}
	Row(Body, Heroes);
	Row(Body, Label(INVTEXT("2. Le monde"), 17, FLinearColor::White, true));
	const auto Select = [this](const std::string& Id) { Profile().selectedWorld = Id; Owner->Refresh(); };
	for (const rs::World& World : Content().worlds)
	{
		const bool bOpen = Profile().IsUnlocked(World.id);
		const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
		Cell(Line, Square(World.ground[0], 34.f));
		const TSharedRef<SVerticalBox> Info = SNew(SVerticalBox);
		Row(Info, Label(Txt(World.name), 15, bOpen ? FLinearColor::White : Soft, true), 0.f);
		if (bOpen)
		{
			Row(Info, Label(FText::Format(INVTEXT("{0}  Record : vague {1}"), Txt(World.description), Number(Profile().Counter("world_wave:" + World.id))), 11, Soft), 0.f);
		}
		else
		{
			Row(Info, UnlockLine(World.unlock), 0.f);
		}
		Cell(Line, Info, 1.f);
		const bool bChosen = Profile().selectedWorld == World.id;
		Cell(Line, Button(bChosen ? INVTEXT("Choisi") : INVTEXT("Choisir"), [Select, Id = World.id]() { Select(Id); }, bChosen ? Green : Blue, bOpen));
		Row(Body, Panel(Line));
	}
	if (!Profile().customWorlds.empty())
	{
		Row(Body, Label(INVTEXT("Mes mondes créatifs"), 17, FLinearColor::White, true));
	}
	for (const rs::World& World : Profile().customWorlds)
	{
		const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
		Cell(Line, Square(World.ground[0], 34.f));
		Cell(Line, Label(Txt(World.name), 15, FLinearColor::White, true), 1.f);
		const bool bChosen = Profile().selectedWorld == World.id;
		Cell(Line, Button(bChosen ? INVTEXT("Choisi") : INVTEXT("Choisir"), [Select, Id = World.id]() { Select(Id); }, bChosen ? Green : Blue, rs::Battle::Playable(World)));
		Row(Body, Panel(Line));
	}
	const TSharedRef<SVerticalBox> All = SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.FillHeight(1.f)
		[
			Scroll(Body)
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(0.f, 10.f))
		[
			Button(INVTEXT("LANCER LA PARTIE"), [this]() { Owner->StartBattle(); }, Green, true, 22)
		];
	return Page(INVTEXT("Nouvelle partie"), All, ESurvivalScreen::Home, 0.56f);
}

TSharedRef<SWidget> SSurvivalUI::BuildHeroes()
{
	const rs::Hero& Hero = Owner->ShownHero();
	const rs::HeroProgress& Progress = Profile().heroes[Hero.id];
	const bool bOpen = Profile().IsUnlocked(Hero.id);
	const TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);

	const TSharedRef<SWrapBox> Names = SNew(SWrapBox).UseAllottedSize(true);
	for (const rs::Hero& Other : Content().heroes)
	{
		const bool bOther = Profile().IsUnlocked(Other.id);
		Tile(Names, Button(Txt(Other.name), [this, Id = Other.id]() { Owner->ShowHero(Id); }, &Other == &Hero ? Green : (bOther ? Blue : Grey)));
	}
	Row(Body, Names);
	Row(Body, Label(Txt(Hero.name + " " + Hero.title), 22, FLinearColor::White, true));
	Row(Body, Label(Txt(Hero.description), 13, Soft));
	if (!bOpen)
	{
		Row(Body, UnlockLine(Hero.unlock));
	}
	const int32 Evolution = Progress.Evolution();
	Row(Body, Label(FText::Format(INVTEXT("Niveau {0}/100 — Évolution {1}/5 : {2}"), Progress.level, Evolution + 1, Txt(Hero.evolutions[static_cast<size_t>(Evolution)].name)), 15, Gold, true));
	Row(Body, Bar(TOptional<float>(Progress.level >= rs::kMaxLevel ? 1.f : static_cast<float>(Progress.xp / rs::HeroXpToNext(Progress.level))), Blue, 10.f));
	for (size_t Index = 0; Index < Hero.evolutions.size(); ++Index)
	{
		const std::string Bonus = Content().Describe(Hero.evolutions[Index].stats);
		Row(Body, Label(FText::Format(INVTEXT("  {0}. {1} (niv. {2}) {3}"), static_cast<int32>(Index) + 1, Txt(Hero.evolutions[Index].name), static_cast<int32>(Index) * rs::kLevelsPerEvolution + 1, Txt(Bonus)), 12, static_cast<int32>(Index) <= Evolution ? FLinearColor::White : Soft), 0.f);
	}
	Row(Body, Label(FText::Format(INVTEXT("Arme unique : {0} — {1}"), Txt(Hero.weapon.name), Txt(Hero.weapon.description)), 13));
	Row(Body, Button(FText::Format(INVTEXT("Arbre de compétences ({0} points)"), Profile().SkillPointsLeft(Hero)), [this]() { Owner->Open(ESurvivalScreen::Skills); }, Blue, bOpen, 15), 6.f);

	Row(Body, Label(INVTEXT("Skins"), 17, FLinearColor::White, true));
	const TSharedRef<SWrapBox> Skins = SNew(SWrapBox).UseAllottedSize(true);
	for (const rs::Skin& Skin : Hero.skins)
	{
		const bool bHas = Profile().IsUnlocked(Skin.id);
		const TSharedRef<SVerticalBox> Card = SNew(SVerticalBox);
		const TSharedRef<SHorizontalBox> Colors = SNew(SHorizontalBox);
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Cell(Colors, Square(Skin.colors[static_cast<size_t>(Index)], 18.f), 0.f, 1.f);
		}
		Row(Card, Colors);
		Row(Card, Label(Txt(Skin.name), 13, bHas ? FLinearColor::White : Soft, true));
		if (bHas)
		{
			const bool bWorn = Progress.skin == Skin.id;
			Row(Card, Button(bWorn ? INVTEXT("Porté") : INVTEXT("Porter"), [this, &Hero, &Skin]() { Profile().SetSkin(Hero, Skin); Owner->Save(); Owner->Refresh(); }, bWorn ? Green : Blue, bOpen, 11));
		}
		else
		{
			Row(Card, UnlockLine(Skin.unlock));
		}
		Tile(Skins, Panel(Card), 205.f);
	}
	Row(Body, Skins);

	Row(Body, Label(INVTEXT("Accessoires (un par emplacement : tête, dos, bijou)"), 17, FLinearColor::White, true));
	if (Profile().accessories.empty())
	{
		Row(Body, Label(INVTEXT("Aucun accessoire : passez à la boutique."), 12, Soft));
	}
	const TSharedRef<SWrapBox> Owned = SNew(SWrapBox).UseAllottedSize(true);
	for (const rs::Accessory& Item : Content().accessories)
	{
		if (!Profile().accessories.count(Item.id))
		{
			continue;
		}
		const auto Worn = Progress.equipment.find(Item.slot);
		const bool bWorn = Worn != Progress.equipment.end() && Worn->second == Item.id;
		Tile(Owned, Button(FText::Format(INVTEXT("{0} ({1})"), Txt(Item.name), Txt(Content().Describe(Item.stats))), [this, &Hero, &Item]() { Profile().ToggleEquip(Hero.id, Item); Owner->Save(); Owner->Refresh(); }, bWorn ? Green : Grey, bOpen, 11));
	}
	Row(Body, Owned);
	return Page(INVTEXT("Héros"), Scroll(Body), ESurvivalScreen::Home, 0.6f);
}

TSharedRef<SWidget> SSurvivalUI::BuildSkills()
{
	const rs::Hero& Hero = Owner->ShownHero();
	const TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	const TSharedRef<SHorizontalBox> Top = SNew(SHorizontalBox);
	Cell(Top, Label(FText::Format(INVTEXT("Points disponibles : {0}  (1 par niveau). Un palier s'ouvre quand le précédent est à moitié rempli."), Profile().SkillPointsLeft(Hero)), 14, Gold), 1.f);
	Cell(Top, Button(INVTEXT("Tout réinitialiser (gratuit)"), [this, &Hero]() { Profile().ResetSkills(Hero); Owner->Save(); Owner->Refresh(); }, Red));
	Row(Body, Top, 8.f);

	const auto NodeCard = [this, &Hero](const rs::SkillNode& Node) -> TSharedRef<SWidget>
	{
		const int32 Rank = Profile().SkillRank(Hero.id, Node.id);
		const bool bCan = Profile().CanLearn(Hero, Node);
		std::string Effect = Content().Describe(Node.stats);
		const std::string OnWeapon = Content().Describe(Node.weapon);
		if (!OnWeapon.empty())
		{
			Effect += (Effect.empty() ? "" : ", ") + OnWeapon + " (" + Hero.weapon.name + ")";
		}
		const TSharedRef<SVerticalBox> Card = SNew(SVerticalBox);
		Row(Card, Label(FText::Format(INVTEXT("{0}  {1}/{2}"), Txt(Node.name), Rank, Node.maxRank), 14, Rank >= Node.maxRank ? Gold : FLinearColor::White, true));
		Row(Card, Label(Txt(Effect + (Node.maxRank > 1 ? " / rang" : "")), 11, Soft));
		Row(Card, Button(Rank >= Node.maxRank ? INVTEXT("Maximum") : FText::Format(INVTEXT("Apprendre ({0} pt)"), Node.cost), [this, &Hero, &Node]() { Profile().Learn(Hero, Node); Owner->Save(); Owner->Refresh(); }, Green, bCan, 11));
		return Panel(Card, Rank > 0 ? FLinearColor(0.05f, 0.09f, 0.18f) : CardTint);
	};
	const TSharedRef<SHorizontalBox> Branches = SNew(SHorizontalBox);
	for (int32 Branch = 0; Branch < static_cast<int32>(Hero.branches.size()); ++Branch)
	{
		const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
		Row(Column, Label(Txt(Hero.branches[static_cast<size_t>(Branch)]), 18, FLinearColor::White, true), 6.f);
		for (const rs::SkillNode& Node : Hero.tree)
		{
			if (Node.branch == Branch && Node.tier < 4)
			{
				Row(Column, NodeCard(Node), 6.f);
			}
		}
		Cell(Branches, Column, 1.f, 8.f);
	}
	Row(Body, Branches);
	for (const rs::SkillNode& Node : Hero.tree)
	{
		if (Node.tier == 4)
		{
			Row(Body, Label(INVTEXT("Compétence ultime (une branche doit atteindre son 4e palier)"), 13, Gold), 6.f);
			Row(Body, NodeCard(Node));
		}
	}
	return Page(FText::Format(INVTEXT("Arbre de compétences — {0}"), Txt(Hero.name)), Scroll(Body), ESurvivalScreen::Heroes, 0.999f);
}

TSharedRef<SWidget> SSurvivalUI::WeaponCard(const rs::Weapon& Weapon)
{
	const rs::WeaponProgress& Progress = Profile().weapons[Weapon.id];
	const size_t Current = static_cast<size_t>(Progress.evolution);
	const TSharedRef<SVerticalBox> Card = SNew(SVerticalBox);
	const TSharedRef<SHorizontalBox> Title = SNew(SHorizontalBox);
	Cell(Title, Square(Weapon.evolutions[Current].color, 26.f));
	Cell(Title, Label(FText::Format(INVTEXT("{0} — {1}"), Txt(Weapon.name), Txt(Weapon.evolutions[Current].name)), 15, FLinearColor::White, true), 1.f);
	Row(Card, Title);
	Row(Card, Label(Txt(Weapon.description), 11, Soft));
	const bool bMax = Progress.level >= rs::kMaxLevel;
	Row(Card, Label(FText::Format(INVTEXT("Niveau {0}/100 — Évolution {1}/5"), Progress.level, Progress.evolution + 1), 12, Gold));
	Row(Card, Bar(TOptional<float>(Progress.Blocked() ? 1.f : static_cast<float>(Progress.xp / rs::WeaponXpToNext(Progress.level))), Progress.Blocked() && !bMax ? Red : Blue, 8.f));
	for (size_t Index = 1; Index < Weapon.evolutions.size(); ++Index)
	{
		Row(Card, Label(FText::Format(INVTEXT("{0}. {1} : {2}"), static_cast<int32>(Index) + 1, Txt(Weapon.evolutions[Index].name), Txt(Content().Describe(Weapon.evolutions[Index].mods))), 11, Index <= Current ? FLinearColor::White : Soft), 0.f);
	}
	if (Current + 1 < Weapon.evolutions.size())
	{
		const rs::WeaponEvolution& Next = Weapon.evolutions[Current + 1];
		Row(Card, Label(FText::Format(INVTEXT("Échange : {0} or"), Next.gold), 12, Profile().gold >= Next.gold ? FLinearColor(0.4f, 1.f, 0.5f) : FLinearColor(1.f, 0.45f, 0.4f)), 2.f);
		for (const rs::ResourceCost& Cost : Next.cost)
		{
			const rs::Resource* Resource = Content().FindResource(Cost.id);
			if (!Resource)
			{
				continue;
			}
			const auto Have = Profile().resources.find(Cost.id);
			const int32 Count = Have == Profile().resources.end() ? 0 : Have->second;
			const rs::Monster* Source = Content().FindMonster(Resource->source);
			const rs::World* World = Content().FindWorld(Resource->world);
			const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
			Cell(Line, Square(Resource->color, 14.f));
			Cell(Line, Label(FText::Format(INVTEXT("{0} {1}/{2}  ({3}, {4})"), Txt(Resource->name), Count, Cost.count, Txt(Source ? Source->name : std::string()), Txt(World ? World->name : std::string())), 11, Count >= Cost.count ? FLinearColor(0.4f, 1.f, 0.5f) : FLinearColor(1.f, 0.45f, 0.4f)), 1.f);
			Row(Card, Line, 0.f);
		}
		const FText Action = Progress.Blocked() ? FText::Format(INVTEXT("Faire évoluer en « {0} »"), Txt(Next.name)) : FText::Format(INVTEXT("Niveau {0} requis"), Progress.Cap());
		Row(Card, Button(Action, [this, &Weapon]() { Owner->EvolveWeapon(Weapon); }, Green, Profile().CanEvolve(Weapon)), 6.f);
	}
	return Panel(Card);
}

TSharedRef<SWidget> SSurvivalUI::BuildForge(ESurvivalScreen Back)
{
	const TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	Row(Body, Label(INVTEXT("« Apporte-moi de l'or et des ressources, et je ferai évoluer ton équipement. Sans évolution, il ne progressera plus. »"), 14, Soft), 8.f);
	for (const TCHAR* Type : {TEXT("arme"), TEXT("sort")})
	{
		Row(Body, Label(FCString::Strcmp(Type, TEXT("arme")) == 0 ? INVTEXT("Armes") : INVTEXT("Sorts"), 18, FLinearColor::White, true));
		const TSharedRef<SWrapBox> Cards = SNew(SWrapBox).UseAllottedSize(true);
		for (const rs::Weapon& Weapon : Content().weapons)
		{
			if (ToFString(Weapon.type) == Type)
			{
				Tile(Cards, WeaponCard(Weapon), 420.f);
			}
		}
		Row(Body, Cards);
	}
	return Page(INVTEXT("Brom, le forgeron"), Scroll(Body), Back, 0.999f);
}

TSharedRef<SWidget> SSurvivalUI::BuildShop()
{
	const TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	const std::pair<const char*, FText> Slots[] = {{"tete", INVTEXT("Tête")}, {"dos", INVTEXT("Dos")}, {"bijou", INVTEXT("Bijoux et compagnons")}};
	for (const auto& Slot : Slots)
	{
		Row(Body, Label(Slot.second, 18, FLinearColor::White, true));
		const TSharedRef<SWrapBox> Cards = SNew(SWrapBox).UseAllottedSize(true);
		for (const rs::Accessory& Item : Content().accessories)
		{
			if (Item.slot != Slot.first)
			{
				continue;
			}
			const bool bOwned = Profile().accessories.count(Item.id) > 0;
			const TSharedRef<SVerticalBox> Card = SNew(SVerticalBox);
			const TSharedRef<SHorizontalBox> Title = SNew(SHorizontalBox);
			Cell(Title, Square(Item.color, 20.f));
			Cell(Title, Label(Txt(Item.name), 14, FLinearColor::White, true), 1.f);
			Row(Card, Title);
			Row(Card, Label(Txt(Content().Describe(Item.stats)), 12, Soft));
			Row(Card, Button(bOwned ? INVTEXT("Possédé") : FText::Format(INVTEXT("Acheter : {0} or"), Item.price), [this, &Item]()
			{
				if (Profile().Buy(Item))
				{
					// Essayage immédiat sur le héros affiché.
					Profile().ToggleEquip(Owner->ShownHero().id, Item);
					Owner->Save();
				}
				Owner->Refresh();
			}, Green, !bOwned && Profile().gold >= Item.price, 12));
			Tile(Cards, Panel(Card), 235.f);
		}
		Row(Body, Cards);
	}
	return Page(INVTEXT("Boutique"), Scroll(Body), ESurvivalScreen::Home, 0.62f);
}

TSharedRef<SWidget> SSurvivalUI::BuildResources()
{
	const TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	for (const rs::World& World : Content().worlds)
	{
		Row(Body, Label(Txt(World.name), 17, FLinearColor::White, true), 6.f);
		const TSharedRef<SWrapBox> Cards = SNew(SWrapBox).UseAllottedSize(true);
		const auto Add = [&](const rs::Monster& Monster)
		{
			const TSharedRef<SVerticalBox> Card = SNew(SVerticalBox);
			Row(Card, Label(Txt(Monster.name), 13, Monster.IsBoss() ? Gold : FLinearColor::White, true));
			for (int32 Index = 0; Index < 3; ++Index)
			{
				const rs::Resource* Resource = Content().FindResource(Monster.resources[static_cast<size_t>(Index)]);
				if (!Resource)
				{
					continue;
				}
				const auto Have = Profile().resources.find(Resource->id);
				Row(Card, Label(FText::Format(INVTEXT("{0} × {1}"), Have == Profile().resources.end() ? 0 : Have->second, Txt(Resource->name)), 11, Rarity[Index]), 0.f);
			}
			Tile(Cards, Panel(Card), 235.f);
		};
		for (const rs::Monster& Monster : World.monsters)
		{
			Add(Monster);
		}
		for (const rs::Monster& Monster : World.bosses)
		{
			Add(Monster);
		}
		Row(Body, Cards);
	}
	return Page(INVTEXT("Ressources — commun 75 %, rare 20 %, ultra rare 5 %"), Scroll(Body), ESurvivalScreen::Home, 0.999f);
}

TSharedRef<SWidget> SSurvivalUI::BuildCreative()
{
	const TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	Row(Body, Label(INVTEXT("Créez autant de mondes que vous voulez : choisissez une ambiance pour commencer."), 14, Soft), 6.f);
	const TSharedRef<SWrapBox> Themes = SNew(SWrapBox).UseAllottedSize(true);
	for (const rs::World& Theme : Content().worlds)
	{
		Tile(Themes, Button(FText::Format(INVTEXT("+ {0}"), Txt(Theme.name)), [this, &Theme]()
		{
			const std::string Id = Profile().CreateWorld(Theme, Content()).id;
			Owner->EditWorld(Id);
		}, Color(rs::Shade(Theme.ground[0], 0.6f))));
	}
	Row(Body, Themes);
	Row(Body, Label(FText::Format(INVTEXT("Mes mondes ({0})"), static_cast<int32>(Profile().customWorlds.size())), 17, FLinearColor::White, true), 8.f);
	for (const rs::World& World : Profile().customWorlds)
	{
		const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
		Cell(Line, Square(World.ground[0], 34.f));
		Cell(Line, Label(FText::Format(INVTEXT("{0} — {1} décors, {2} monstres, {3} boss"), Txt(World.name), static_cast<int32>(World.placed.size()), static_cast<int32>(World.monsters.size()), static_cast<int32>(World.bosses.size())), 14), 1.f);
		Cell(Line, Button(INVTEXT("Jouer"), [this, Id = World.id]() { Profile().selectedWorld = Id; Owner->Open(ESurvivalScreen::Play); }, Green, rs::Battle::Playable(World)));
		Cell(Line, Button(INVTEXT("Modifier"), [this, Id = World.id]() { Owner->EditWorld(Id); }));
		Row(Body, Panel(Line));
	}
	Row(Body, Label(INVTEXT("Les parties dans vos mondes rapportent expérience, or et ressources, mais ne comptent pas pour les déblocages."), 12, Soft), 8.f);
	return Page(INVTEXT("Mode créatif"), Scroll(Body), ESurvivalScreen::Home, 0.7f);
}

TSharedRef<SWidget> SSurvivalUI::CreatureList(bool bBoss)
{
	rs::World* World = Owner->EditedWorld();
	const std::vector<rs::Monster>& List = bBoss ? World->bosses : World->monsters;
	const int32 Limit = bBoss ? rs::kMaxBosses : rs::kMaxMonsters;
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	Row(Box, Label(FText::Format(bBoss ? INVTEXT("Boss {0}/{1}") : INVTEXT("Monstres {0}/{1}"), static_cast<int32>(List.size()), Limit), 15, FLinearColor::White, true));
	for (int32 Index = 0; Index < static_cast<int32>(List.size()); ++Index)
	{
		const rs::Monster& Monster = List[static_cast<size_t>(Index)];
		const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
		Cell(Line, Square(Monster.color1, 18.f));
		Cell(Line, Label(Txt(Monster.name), 13), 1.f);
		Cell(Line, Button(INVTEXT("Modifier"), [this, bBoss, Index]() { Owner->EditCreature(bBoss, Index); }, Blue, true, 11), 0.f, 2.f);
		Cell(Line, Button(INVTEXT("X"), [this, bBoss, Index]()
		{
			if (rs::World* Edited = Owner->EditedWorld())
			{
				std::vector<rs::Monster>& Creatures = bBoss ? Edited->bosses : Edited->monsters;
				if (Index < static_cast<int32>(Creatures.size()))
				{
					Creatures.erase(Creatures.begin() + Index);
				}
			}
			Owner->Refresh();
		}, Red, true, 11), 0.f, 2.f);
		Row(Box, Line, 2.f);
	}
	Row(Box, Button(bBoss ? INVTEXT("+ Ajouter un boss") : INVTEXT("+ Ajouter un monstre"), [this, bBoss]()
	{
		if (rs::World* Edited = Owner->EditedWorld())
		{
			std::vector<rs::Monster>& Creatures = bBoss ? Edited->bosses : Edited->monsters;
			const size_t Max = bBoss ? rs::kMaxBosses : rs::kMaxMonsters;
			if (Creatures.size() < Max)
			{
				// Modèle de départ différent à chaque ajout.
				const rs::World& Source = Content().worlds[static_cast<size_t>(FMath::RandHelper(static_cast<int32>(Content().worlds.size())))];
				const std::vector<rs::Monster>& Models = bBoss ? Source.bosses : Source.monsters;
				Creatures.push_back(rs::MakeCustomMonster(Models[static_cast<size_t>(FMath::RandHelper(static_cast<int32>(Models.size())))], static_cast<int>(Creatures.size()) + 1));
				rs::SanitizeCustomWorld(*Edited, Content());
			}
		}
		Owner->Refresh();
	}, Green, static_cast<int32>(List.size()) < Limit, 12));
	return Box;
}

TSharedRef<SWidget> SSurvivalUI::BuildWorldEditor()
{
	rs::World* World = Owner->EditedWorld();
	if (!World)
	{
		return SNullWidget::NullWidget;
	}
	const TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	Row(Body, Label(INVTEXT("Nom du monde"), 12, Soft));
	Row(Body, SNew(SEditableTextBox)
		.Text(Txt(World->name))
		.OnTextChanged_Lambda([this](const FText& Text)
		{
			if (rs::World* Edited = Owner->EditedWorld())
			{
				Edited->name = ToStd(Text.ToString().Left(40));
			}
		}));
	Row(Body, Label(INVTEXT("Clic gauche dans la scène : poser ou effacer. ZQSD / flèches : déplacer la vue."), 12, Gold), 6.f);
	Row(Body, Slider(TEXT("Taille du décor"), Owner->BrushScale, 0.5f, 2.5f, [this](float Value) { Owner->BrushScale = Value; }));
	const TSharedRef<SWrapBox> Props = SNew(SWrapBox).UseAllottedSize(true);
	Tile(Props, Button(INVTEXT("Gomme"), [this]() { Owner->bEraser = true; Owner->Refresh(); }, Owner->bEraser ? Green : Red, true, 11));
	for (const std::string& Kind : Content().PropKinds())
	{
		const bool bChosen = !Owner->bEraser && Owner->Brush == Kind;
		Tile(Props, Button(Txt(PropName(Kind)), [this, Kind]() { Owner->Brush = Kind; Owner->bEraser = false; Owner->Refresh(); }, bChosen ? Green : Grey, true, 11));
	}
	Row(Body, Props);
	const TSharedRef<SHorizontalBox> Tools = SNew(SHorizontalBox);
	Cell(Tools, Button(INVTEXT("Remplir au hasard"), [this]()
	{
		if (rs::World* Edited = Owner->EditedWorld())
		{
			// Réutilise le générateur des mondes du jeu avec le décor du thème d'origine.
			for (const rs::World& Theme : Content().worlds)
			{
				if (Theme.ground == Edited->ground)
				{
					rs::World Random = Theme;
					Random.seed = static_cast<uint64>(FMath::Rand()) + 1;
					Edited->placed = Random.Layout();
				}
			}
			Owner->RebuildEditedWorld();
		}
	}, Blue, true, 12));
	Cell(Tools, Button(INVTEXT("Tout effacer"), [this]()
	{
		if (rs::World* Edited = Owner->EditedWorld())
		{
			Edited->placed.clear();
			Owner->RebuildEditedWorld();
		}
	}, Red, true, 12));
	Row(Body, Tools, 6.f);
	Row(Body, Label(INVTEXT("Ambiance"), 15, FLinearColor::White, true));
	const TSharedRef<SWrapBox> Themes = SNew(SWrapBox).UseAllottedSize(true);
	for (const rs::World& Theme : Content().worlds)
	{
		Tile(Themes, Button(Txt(Theme.name), [this, &Theme]()
		{
			if (rs::World* Edited = Owner->EditedWorld())
			{
				Edited->ground = Theme.ground;
				Edited->fog = Theme.fog;
				Edited->light = Theme.light;
				Edited->description = Theme.name;
				Owner->RebuildEditedWorld();
			}
			Owner->Refresh();
		}, Theme.ground == World->ground ? Green : Grey, true, 11));
	}
	Row(Body, Themes);
	Row(Body, Panel(CreatureList(false)), 6.f);
	Row(Body, Panel(CreatureList(true)), 6.f);
	const TSharedRef<SHorizontalBox> End = SNew(SHorizontalBox);
	Cell(End, Button(INVTEXT("Jouer ce monde"), [this]()
	{
		if (const rs::World* Edited = Owner->EditedWorld())
		{
			Profile().selectedWorld = Edited->id;
			Owner->StartBattle();
		}
	}, Green, rs::Battle::Playable(*World), 15));
	Cell(End, Button(INVTEXT("Supprimer le monde"), [this]()
	{
		if (const rs::World* Edited = Owner->EditedWorld())
		{
			const std::string Id = Edited->id;
			Profile().DeleteWorld(Id);
			Profile().Prepare(Content());
			Owner->Open(ESurvivalScreen::Creative);
		}
	}, Red, true, 12));
	Row(Body, End, 8.f);
	return Page(INVTEXT("Éditeur de monde"), Scroll(Body), ESurvivalScreen::Creative, 0.36f);
}

TSharedRef<SWidget> SSurvivalUI::BuildCreatureEditor()
{
	const rs::Monster* Monster = Owner->EditedCreature();
	if (!Monster)
	{
		return SNullWidget::NullWidget;
	}
	const bool bBoss = Owner->bEditedIsBoss;
	// Toute modification passe par ici : la créature peut avoir disparu entre l'affichage et le clic.
	const auto Edit = [this](bool bRebuild, TFunction<void(rs::Monster&)> Change)
	{
		if (rs::Monster* Edited = Owner->EditedCreature())
		{
			Change(*Edited);
		}
		if (bRebuild)
		{
			Owner->Refresh();
		}
	};
	const TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	Row(Body, Label(INVTEXT("Nom"), 12, Soft));
	Row(Body, SNew(SEditableTextBox)
		.Text(Txt(Monster->name))
		.OnTextChanged_Lambda([Edit](const FText& Text) { Edit(false, [&Text](rs::Monster& M) { M.name = ToStd(Text.ToString().Left(40)); }); }));

	Row(Body, Label(INVTEXT("Apparence"), 15, FLinearColor::White, true));
	const TSharedRef<SWrapBox> Bodies = SNew(SWrapBox).UseAllottedSize(true);
	for (const std::string& Kind : rs::models::CreatureBodies())
	{
		Tile(Bodies, Button(Txt(BodyName(Kind)), [Edit, Kind]() { Edit(true, [&Kind](rs::Monster& M) { M.body = Kind; }); }, Monster->body == Kind ? Green : Grey, true, 11));
	}
	Row(Body, Bodies);
	for (int32 Which = 0; Which < 2; ++Which)
	{
		Row(Body, Label(Which == 0 ? INVTEXT("Couleur principale") : INVTEXT("Couleur secondaire"), 12, Soft), 1.f);
		const TSharedRef<SWrapBox> Palette = SNew(SWrapBox).UseAllottedSize(true);
		for (const uint32 Hex : Swatches)
		{
			const bool bChosen = (Which == 0 ? Monster->color1 : Monster->color2) == Hex;
			Palette->AddSlot().Padding(FMargin(2.f))
			[
				SNew(SButton)
				.IsFocusable(false)
				.ContentPadding(FMargin(bChosen ? 1.f : 3.f))
				.OnClicked_Lambda([Edit, Which, Hex]()
				{
					Edit(true, [Which, Hex](rs::Monster& M) { (Which == 0 ? M.color1 : M.color2) = Hex; });
					return FReply::Handled();
				})
				[
					Square(Hex, bChosen ? 26.f : 20.f)
				]
			];
		}
		Row(Body, Palette, 1.f);
	}

	Row(Body, Label(INVTEXT("Caractéristiques (vague 1)"), 15, FLinearColor::White, true));
	Row(Body, Slider(TEXT("Taille"), Monster->size, bBoss ? 1.5f : 0.5f, bBoss ? 5.f : 2.5f, [Edit](float Value) { Edit(false, [Value](rs::Monster& M) { M.size = Value; }); }));
	Row(Body, Slider(TEXT("Points de vie"), Monster->hp, bBoss ? 300.f : 5.f, bBoss ? 20000.f : 1500.f, [Edit](float Value) { Edit(false, [Value](rs::Monster& M) { M.hp = FMath::RoundToFloat(Value); }); }));
	Row(Body, Slider(TEXT("Dégâts"), Monster->damage, 3.f, 200.f, [Edit](float Value) { Edit(false, [Value](rs::Monster& M) { M.damage = FMath::RoundToFloat(Value); }); }));
	Row(Body, Slider(TEXT("Vitesse"), Monster->speed, 80.f, 500.f, [Edit](float Value) { Edit(false, [Value](rs::Monster& M) { M.speed = FMath::RoundToFloat(Value); }); }));

	const TSharedRef<SWrapBox> Tactics = SNew(SWrapBox).UseAllottedSize(true);
	if (bBoss)
	{
		Row(Body, Label(INVTEXT("Attaques (enchaînées dans l'ordre choisi)"), 15, FLinearColor::White, true));
		for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(AttackNames)); ++Index)
		{
			const rs::Attack Attack = static_cast<rs::Attack>(Index);
			const bool bHas = std::find(Monster->attacks.begin(), Monster->attacks.end(), Attack) != Monster->attacks.end();
			Tile(Tactics, Button(Txt(FString(AttackNames[Index])), [Edit, Attack]()
			{
				Edit(true, [Attack](rs::Monster& M)
				{
					const auto Found = std::find(M.attacks.begin(), M.attacks.end(), Attack);
					if (Found == M.attacks.end())
					{
						M.attacks.push_back(Attack);
					}
					else if (M.attacks.size() > 1)
					{
						M.attacks.erase(Found);
					}
				});
			}, bHas ? Green : Grey, true, 11));
		}
	}
	else
	{
		Row(Body, Label(INVTEXT("Comportement"), 15, FLinearColor::White, true));
		for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(BehaviorNames)); ++Index)
		{
			const rs::Behavior Behavior = static_cast<rs::Behavior>(Index);
			Tile(Tactics, Button(Txt(FString(BehaviorNames[Index])), [Edit, Behavior]() { Edit(true, [Behavior](rs::Monster& M) { M.behavior = Behavior; }); }, Monster->behavior == Behavior ? Green : Grey, true, 11));
		}
	}
	Row(Body, Tactics);

	Row(Body, Label(INVTEXT("Ressources à récolter (taux fixes)"), 15, FLinearColor::White, true));
	const TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const rs::Resource* Current = Content().FindResource(Monster->resources[static_cast<size_t>(Index)]);
		const TSharedRef<SVerticalBox> Tab = SNew(SVerticalBox);
		Row(Tab, Button(Txt(FString(RarityName[Index])), [this, Index]() { CreatureRarity = Index; Owner->Refresh(); }, CreatureRarity == Index ? Green : Grey, true, 11), 1.f);
		Row(Tab, Label(Txt(Current ? Current->name : std::string()), 12, Rarity[Index]), 1.f);
		Cell(Tabs, Tab, 1.f, 2.f);
	}
	Row(Body, Tabs);
	const TSharedRef<SWrapBox> Choices = SNew(SWrapBox).UseAllottedSize(true);
	for (const rs::Resource& Resource : Content().resources)
	{
		if (Resource.rarity != CreatureRarity)
		{
			continue;
		}
		const bool bChosen = Monster->resources[static_cast<size_t>(CreatureRarity)] == Resource.id;
		Tile(Choices, Button(Txt(Resource.name), [Edit, &Resource]() { Edit(true, [&Resource](rs::Monster& M) { M.resources[static_cast<size_t>(Resource.rarity)] = Resource.id; }); }, bChosen ? Green : Grey, true, 10));
	}
	Row(Body, Choices);
	return Page(bBoss ? INVTEXT("Éditeur de boss") : INVTEXT("Éditeur de monstre"), Scroll(Body), ESurvivalScreen::WorldEditor, 0.45f);
}

TSharedRef<SWidget> SSurvivalUI::BuildHud()
{
	const auto Live = [this](TFunction<FText(const rs::Battle&)> Read)
	{
		return TAttribute<FText>::CreateLambda([this, Read]() { return Owner.IsValid() && Owner->GetBattle() ? Read(*Owner->GetBattle()) : FText::GetEmpty(); });
	};
	const auto Ratio = [this](TFunction<float(const rs::Battle&)> Read)
	{
		return TAttribute<TOptional<float>>::CreateLambda([this, Read]() { return TOptional<float>(Owner.IsValid() && Owner->GetBattle() ? Read(*Owner->GetBattle()) : 0.f); });
	};

	const TSharedRef<SVerticalBox> Hero = SNew(SVerticalBox);
	Row(Hero, Label(Live([](const rs::Battle& B)
	{
		const rs::HeroProgress& P = B.profile.heroes[B.heroDef.id];
		return FText::Format(INVTEXT("{0}  niv. {1} — {2}"), Txt(B.heroDef.name), P.level, Txt(B.heroDef.evolutions[static_cast<size_t>(P.Evolution())].name));
	}), 14, FLinearColor::White, true), 1.f);
	Row(Hero, Bar(Ratio([](const rs::Battle& B) { return B.hero.hp / B.hero.maxHp; }), FLinearColor(0.8f, 0.08f, 0.08f), 18.f), 1.f);
	Row(Hero, Label(Live([](const rs::Battle& B) { return FText::Format(INVTEXT("PV {0} / {1}    Ruée {2}"), FMath::CeilToInt(B.hero.hp), FMath::CeilToInt(B.hero.maxHp), B.hero.dashCooldown <= 0.f ? INVTEXT("prête") : INVTEXT("...")); }), 11), 1.f);
	Row(Hero, Bar(Ratio([](const rs::Battle& B)
	{
		const rs::HeroProgress& P = B.profile.heroes[B.heroDef.id];
		return P.level >= rs::kMaxLevel ? 1.f : static_cast<float>(P.xp / rs::HeroXpToNext(P.level));
	}), Blue, 7.f), 1.f);

	const TSharedRef<SVerticalBox> Wave = SNew(SVerticalBox);
	Row(Wave, Label(Live([](const rs::Battle& B) { return FText::Format(B.IsBossWave() ? INVTEXT("VAGUE {0} — BOSS") : INVTEXT("VAGUE {0}"), B.wave); }), 22, Gold, true), 0.f);
	Row(Wave, Label(Live([](const rs::Battle& B) { return B.phase == rs::Phase::Fighting ? FText::Format(INVTEXT("Ennemis restants : {0}"), B.EnemiesLeft()) : FText::GetEmpty(); }), 13), 0.f);
	Row(Wave, Label(Live([](const rs::Battle& B)
	{
		FString Names;
		for (const rs::Enemy& Enemy : B.enemies)
		{
			if (Enemy.def->IsBoss())
			{
				Names += (Names.IsEmpty() ? TEXT("") : TEXT("   ")) + FString::Printf(TEXT("%s : %d PV"), *ToFString(Enemy.def->name), FMath::CeilToInt(Enemy.hp));
			}
		}
		return Txt(Names);
	}), 14, FLinearColor(1.f, 0.4f, 0.3f), true), 0.f);
	const auto BossRatio = [](const rs::Battle& B)
	{
		float Health = 0.f, Max = 0.f;
		for (const rs::Enemy& Enemy : B.enemies)
		{
			if (Enemy.def->IsBoss())
			{
				Health += FMath::Max(0.f, Enemy.hp);
				Max += Enemy.maxHp;
			}
		}
		return Max > 0.f ? Health / Max : 0.f;
	};
	Row(Wave, Bar(Ratio(BossRatio), FLinearColor(0.75f, 0.1f, 0.4f), 10.f), 0.f);

	const TSharedRef<SVerticalBox> Loot = SNew(SVerticalBox);
	Row(Loot, Label(Live([](const rs::Battle& B) { return FText::Format(INVTEXT("+{0} or\n{1} éliminations"), Number(B.summary.gold), B.summary.kills); }), 15, Gold, true, false), 0.f);

	const TSharedRef<SHorizontalBox> Weapons = SNew(SHorizontalBox);
	if (const rs::Battle* Battle = Owner->GetBattle())
	{
		for (size_t Index = 0; Index < Battle->weapons.size(); ++Index)
		{
			const TSharedRef<SVerticalBox> Card = SNew(SVerticalBox);
			const rs::RunWeapon& Weapon = Battle->weapons[Index];
			Row(Card, Label(Txt(Weapon.def->name), 12, Color(Weapon.Color()), true), 0.f);
			Row(Card, Label(Live([Index](const rs::Battle& B)
			{
				if (Index >= B.weapons.size())
				{
					return FText::GetEmpty();
				}
				const rs::RunWeapon& W = B.weapons[Index];
				const int32 Level = B.profile.WeaponLevel(*W.def, B.heroDef);
				const bool bBlocked = !W.unique && Level < rs::kMaxLevel && B.profile.weapons[W.def->id].Blocked();
				return FText::Format(bBlocked ? INVTEXT("Niv. {0} (à faire évoluer)") : INVTEXT("Niv. {0} — évo. {1}"), Level, W.evolution + 1);
			}), 11), 0.f);
			Cell(Weapons, SNew(SBox).WidthOverride(190.f)[Panel(Card, FLinearColor(0.02f, 0.02f, 0.05f, 0.75f), 8.f)]);
		}
		for (size_t Index = Battle->weapons.size(); Index < static_cast<size_t>(rs::kCommonSlots) + 1; ++Index)
		{
			Cell(Weapons, SNew(SBox).WidthOverride(190.f)[Panel(Label(INVTEXT("Emplacement libre"), 11, Soft), FLinearColor(0.02f, 0.02f, 0.05f, 0.45f), 8.f)]);
		}
	}
	const FLinearColor Shade(0.02f, 0.02f, 0.05f, 0.7f);
	return SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(FMargin(20.f))
		[
			SNew(SBox).WidthOverride(340.f)[Panel(Hero, Shade)]
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(20.f))
		[
			SNew(SBox).WidthOverride(420.f)[Panel(Wave, Shade)]
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(FMargin(20.f))
		[
			Panel(Loot, Shade)
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(20.f))
		[
			Weapons
		];
}

TSharedRef<SWidget> SSurvivalUI::BuildCards()
{
	const rs::Battle* Battle = Owner->GetBattle();
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	Row(Box, Label(Battle->wave == 0 ? INVTEXT("Choisissez votre première arme ou sort") : FText::Format(INVTEXT("Vague {0} terminée ! Choisissez une récompense"), Battle->wave), 22, Gold, true), 8.f);
	Row(Box, Label(FText::Format(INVTEXT("Armes et sorts communs : {0}/{1}"), static_cast<int32>(Battle->weapons.size()) - 1, rs::kCommonSlots), 13, Soft));
	const TSharedRef<SHorizontalBox> Cards = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < static_cast<int32>(Battle->choices.size()); ++Index)
	{
		const rs::Choice& Choice = Battle->choices[static_cast<size_t>(Index)];
		const TSharedRef<SVerticalBox> Card = SNew(SVerticalBox);
		if (Choice.weapon)
		{
			const rs::WeaponProgress& Progress = Profile().weapons[Choice.weapon->id];
			const rs::WeaponEvolution& Evolution = Choice.weapon->evolutions[static_cast<size_t>(Progress.evolution)];
			Row(Card, Square(Evolution.color, 46.f));
			Row(Card, Label(Txt(Choice.weapon->name), 17, FLinearColor::White, true));
			Row(Card, Label(FText::Format(INVTEXT("{0} — niveau {1}\n{2}"), Choice.weapon->type == "arme" ? INVTEXT("Arme") : INVTEXT("Sort"), Progress.level, Txt(Evolution.name)), 12, Gold));
			Row(Card, Label(Txt(Choice.weapon->description), 12, Soft));
		}
		else if (Choice.boon)
		{
			Row(Card, Square(0x4a7ad0, 46.f));
			Row(Card, Label(Txt(Choice.boon->name), 17, FLinearColor::White, true));
			Row(Card, Label(INVTEXT("Bénédiction (cette partie)"), 12, Gold));
			Row(Card, Label(Txt(Content().Describe(Choice.boon->stats)), 13));
		}
		Row(Card, Button(INVTEXT("Prendre"), [this, Index]() { Owner->ChooseCard(Index); }, Green, true, 15), 8.f);
		Cell(Cards, SNew(SBox).WidthOverride(270.f).MinDesiredHeight(250.f)[Panel(Card, CardTint, 16.f)], 0.f, 8.f);
	}
	Row(Box, Cards, 8.f);
	Row(Box, Button(INVTEXT("Passer (+25 % PV)"), [this]() { Owner->ChooseCard(-1); }, Grey), 6.f);
	return Panel(Box, Ink, 24.f);
}

TSharedRef<SWidget> SSurvivalUI::BuildBattle()
{
	const rs::Battle* Battle = Owner->GetBattle();
	const TSharedRef<SOverlay> Root = SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible);
	if (!Battle)
	{
		return Root;
	}
	Root->AddSlot()[BuildHud()];
	if (Owner->IsBattlePaused())
	{
		const TSharedRef<SVerticalBox> Menu = SNew(SVerticalBox);
		Row(Menu, Label(INVTEXT("Pause"), 26, Gold, true));
		Row(Menu, Button(INVTEXT("Reprendre"), [this]() { Owner->SetBattlePaused(false); }, Green, true, 17), 5.f);
		Row(Menu, Button(INVTEXT("Abandonner la partie"), [this]() { Owner->AbandonBattle(); }, Red, true, 14), 5.f);
		Root->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(340.f)[Panel(Menu, Ink, 24.f)]];
	}
	else if (Battle->phase == rs::Phase::Choosing)
	{
		Root->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center)[BuildCards()];
	}
	else if (Battle->phase == rs::Phase::Merchant)
	{
		const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
		if (Battle->NearMerchant())
		{
			Row(Box, Label(INVTEXT("Brom, le forgeron"), 20, Gold, true));
			const TSharedRef<SWrapBox> Cards = SNew(SWrapBox).UseAllottedSize(true);
			for (const rs::RunWeapon& Weapon : Battle->weapons)
			{
				if (!Weapon.unique)
				{
					Tile(Cards, WeaponCard(*Weapon.def), 380.f);
				}
			}
			Row(Box, Cards);
			if (Battle->weapons.size() < 2)
			{
				Row(Box, Label(INVTEXT("Aucune arme ou sort commun à faire évoluer."), 13, Soft));
			}
		}
		else
		{
			Row(Box, Label(INVTEXT("Le forgeron est arrivé ! Approchez-vous de son étal pour faire évoluer vos armes et sorts."), 15, Gold, true));
		}
		Row(Box, Button(INVTEXT("Vague suivante"), [this]() { Owner->LeaveMerchant(); }, Green, true, 16), 6.f);
		Root->AddSlot()
			.HAlign(HAlign_Center)
			.VAlign(Battle->NearMerchant() ? VAlign_Center : VAlign_Bottom)
			.Padding(FMargin(0.f, 0.f, 0.f, Battle->NearMerchant() ? 0.f : 110.f))
			[
				SNew(SBox)
				.WidthOverride(Battle->NearMerchant() ? 840.f : 560.f)
				.MaxDesiredHeight(760.f)
				[
					Panel(Scroll(Box), Ink, 18.f)
				]
			];
	}
	return Root;
}

TSharedRef<SWidget> SSurvivalUI::BuildResults()
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	if (const rs::Battle* Battle = Owner->GetBattle())
	{
		const rs::RunSummary& Summary = Battle->summary;
		Row(Box, Label(INVTEXT("Partie terminée"), 28, Gold, true), 6.f);
		Row(Box, Label(FText::Format(INVTEXT("Vague atteinte : {0}\nÉliminations : {1} (dont {2} boss)\nOr gagné : {3}\nNiveaux de héros gagnés : {4}\nDurée : {5} min {6} s"),
			Battle->wave, Summary.kills, Summary.bosses, Number(Summary.gold), Summary.heroLevels, FMath::FloorToInt(Summary.time / 60.f), FMath::FloorToInt(FMath::Fmod(Summary.time, 60.f))), 15), 6.f);
		Row(Box, Label(INVTEXT("Dégâts par arme"), 16, FLinearColor::White, true));
		for (const rs::RunWeapon& Weapon : Battle->weapons)
		{
			Row(Box, Label(FText::Format(INVTEXT("{0} : {1} dégâts, {2} éliminations"), Txt(Weapon.def->name), Number(Weapon.damage), Weapon.kills), 12, Color(Weapon.Color())), 0.f);
		}
		Row(Box, Label(INVTEXT("Ressources"), 16, FLinearColor::White, true));
		const TSharedRef<SWrapBox> Loot = SNew(SWrapBox).UseAllottedSize(true);
		for (const auto& Entry : Summary.resources)
		{
			if (const rs::Resource* Resource = Content().FindResource(Entry.first))
			{
				Tile(Loot, Label(FText::Format(INVTEXT("{0} × {1}"), Entry.second, Txt(Resource->name)), 12, Rarity[FMath::Clamp(Resource->rarity, 0, 2)]), 200.f);
			}
		}
		Row(Box, Loot);
	}
	const TSharedRef<SHorizontalBox> End = SNew(SHorizontalBox);
	Cell(End, Button(INVTEXT("Rejouer"), [this]() { Owner->StartBattle(); }, Green, true, 17));
	Cell(End, Button(INVTEXT("Menu principal"), [this]() { Owner->Open(ESurvivalScreen::Home); }, Blue, true, 17));
	Row(Box, End, 10.f);
	return SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(700.f).MaxDesiredHeight(860.f)[Panel(Scroll(Box), Ink, 26.f)]
		];
}

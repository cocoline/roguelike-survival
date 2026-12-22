#include "Game/SurvivalPlayerController.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/LowPolyStage.h"
#include "Game/SurvivalGameInstance.h"
#include "Game/SurvivalPawn.h"
#include "InputCoreTypes.h"
#include "UI/SurvivalUI.h"

namespace SurvivalView
{
	const FRotator BattleRotation(-57.f, 0.f, 0.f);
	constexpr int32 MaxPlacedProps = 400;
}

ASurvivalPlayerController::ASurvivalPlayerController()
{
	bShowMouseCursor = true;
	PrimaryActorTick.bCanEverTick = true;
}

const rs::Content& ASurvivalPlayerController::GetContent() const { return Game->GameContent; }
rs::Profile& ASurvivalPlayerController::GetProfile() const { return Game->PlayerProfile; }

void ASurvivalPlayerController::BeginPlay()
{
	Super::BeginPlay();

	Game = CastChecked<USurvivalGameInstance>(GetGameInstance());
	if (Game->GameContent.heroes.empty() || Game->GameContent.worlds.empty())
	{
		// Données absentes ou illisibles : l'erreur détaillée est déjà dans le journal.
		Game = nullptr;
		return;
	}
	Stage = GetWorld()->SpawnActor<ALowPolyStage>();
	ShownHeroId = GetProfile().selectedHero;
	Brush = GetContent().PropKinds().front();

	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);

	UI = SNew(SSurvivalUI, this);
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Viewport->AddViewportWidgetContent(UI.ToSharedRef(), 10);
	}
	ShowHubWorld();
	Refresh();
}

void ASurvivalPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Battle)
	{
		Battle->Abandon();
	}
	Save();
	if (UI)
	{
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(UI.ToSharedRef());
		}
		UI.Reset();
	}
	Super::EndPlay(Reason);
}

void ASurvivalPlayerController::Save()
{
	if (Game)
	{
		Game->SaveProfile();
	}
}

void ASurvivalPlayerController::Toast(const FText& Text)
{
	Toasts.Add({Text, Clock + 5.0});
	if (Toasts.Num() > 7)
	{
		Toasts.RemoveAt(0);
	}
}

FText ASurvivalPlayerController::GetToasts() const
{
	FString All;
	for (const FSurvivalToast& Entry : Toasts)
	{
		All += Entry.Text.ToString() + TEXT("\n");
	}
	return FText::FromString(All);
}

const rs::Hero& ASurvivalPlayerController::ShownHero() const
{
	const rs::Hero* Hero = GetContent().FindHero(ShownHeroId);
	return Hero ? *Hero : GetContent().heroes.front();
}

void ASurvivalPlayerController::ShowHero(const std::string& HeroId)
{
	ShownHeroId = HeroId;
	if (GetProfile().IsUnlocked(HeroId))
	{
		GetProfile().selectedHero = HeroId;
	}
	Refresh();
}

rs::World* ASurvivalPlayerController::EditedWorld() const { return GetProfile().FindCustomWorld(EditedWorldId); }

rs::Monster* ASurvivalPlayerController::EditedCreature() const
{
	rs::World* World = EditedWorld();
	if (!World)
	{
		return nullptr;
	}
	std::vector<rs::Monster>& List = bEditedIsBoss ? World->bosses : World->monsters;
	return EditedIndex >= 0 && EditedIndex < static_cast<int32>(List.size()) ? &List[static_cast<size_t>(EditedIndex)] : nullptr;
}

void ASurvivalPlayerController::Open(ESurvivalScreen NewScreen)
{
	const bool bWasOnField = Screen == ESurvivalScreen::WorldEditor || Screen == ESurvivalScreen::CreatureEditor || Screen == ESurvivalScreen::Results;
	const bool bStaysOnField = NewScreen == ESurvivalScreen::WorldEditor || NewScreen == ESurvivalScreen::CreatureEditor || NewScreen == ESurvivalScreen::Battle;
	if (rs::World* World = EditedWorld(); World && bWasOnField)
	{
		rs::SanitizeCustomWorld(*World, GetContent());
	}
	if (Screen == ESurvivalScreen::Results && NewScreen != ESurvivalScreen::Results)
	{
		Battle.Reset();
	}
	Screen = NewScreen;
	if (bWasOnField && !bStaysOnField)
	{
		ShowHubWorld();
	}
	if (Screen != ESurvivalScreen::Battle)
	{
		// Accessoires ou succès obtenus dans les menus : ils peuvent débloquer des skins.
		for (const std::string& Name : GetProfile().RefreshUnlocks(GetContent()))
		{
			Toast(FText::Format(INVTEXT("Débloqué : {0}"), FText::FromString(ToFString(Name))));
		}
		Save();
	}
	Refresh();
}

void ASurvivalPlayerController::ShowHubWorld()
{
	const rs::World* World = GetContent().FindWorld(GetProfile().selectedWorld);
	Stage->ShowWorld(World ? *World : GetContent().worlds.front());
}

void ASurvivalPlayerController::StartBattle()
{
	rs::Profile& Profile = GetProfile();
	const rs::Hero* Hero = GetContent().FindHero(Profile.selectedHero);
	rs::World* Custom = Profile.FindCustomWorld(Profile.selectedWorld);
	if (Custom)
	{
		rs::SanitizeCustomWorld(*Custom, GetContent());
	}
	const rs::World* World = Custom ? Custom : GetContent().FindWorld(Profile.selectedWorld);
	if (!Hero || !World || !rs::Battle::Playable(*World) || !(Custom || Profile.IsUnlocked(World->id)))
	{
		Toast(INVTEXT("Ce monde a besoin d'au moins un monstre."));
		return;
	}
	Battle = MakeUnique<rs::Battle>(GetContent(), Profile, *Hero, *World, static_cast<uint64>(FDateTime::UtcNow().GetTicks()));
	Stage->ShowWorld(Battle->world);
	LastPhase = Battle->phase;
	bBattlePaused = false;
	Screen = ESurvivalScreen::Battle;
	Refresh();
}

void ASurvivalPlayerController::ChooseCard(int32 Index)
{
	if (Battle)
	{
		Battle->Choose(Index);
		Refresh();
	}
}

void ASurvivalPlayerController::LeaveMerchant()
{
	if (Battle)
	{
		Battle->LeaveMerchant();
		Refresh();
	}
}

void ASurvivalPlayerController::SetBattlePaused(bool bPause)
{
	bBattlePaused = bPause;
	Refresh();
}

void ASurvivalPlayerController::AbandonBattle()
{
	if (Battle)
	{
		Battle->Abandon();
	}
}

void ASurvivalPlayerController::EvolveWeapon(const rs::Weapon& Weapon)
{
	if (GetProfile().Evolve(Weapon))
	{
		const int32 Evolution = GetProfile().weapons[Weapon.id].evolution;
		Toast(FText::Format(INVTEXT("Évolution : {0}"), FText::FromString(ToFString(Weapon.evolutions[static_cast<size_t>(Evolution)].name))));
		if (Battle)
		{
			Battle->RefreshStats();
		}
		Save();
	}
	Refresh();
}

void ASurvivalPlayerController::EditWorld(const std::string& WorldId)
{
	EditedWorldId = WorldId;
	EditorCenter = rs::Vec2();
	RebuildEditedWorld();
	Open(ESurvivalScreen::WorldEditor);
}

void ASurvivalPlayerController::EditCreature(bool bBoss, int32 Index)
{
	bEditedIsBoss = bBoss;
	EditedIndex = Index;
	Open(ESurvivalScreen::CreatureEditor);
}

void ASurvivalPlayerController::RebuildEditedWorld()
{
	if (const rs::World* World = EditedWorld())
	{
		Stage->ShowWorld(*World);
	}
}

rs::Vec2 ASurvivalPlayerController::ReadMove() const
{
	// ZQSD, WASD, flèches et stick gauche. X = haut de l'écran, Y = droite.
	const auto Down = [this](std::initializer_list<FKey> Keys)
	{
		for (const FKey& Key : Keys)
		{
			if (IsInputKeyDown(Key))
			{
				return 1.f;
			}
		}
		return 0.f;
	};
	rs::Vec2 Move;
	Move.x = Down({EKeys::Z, EKeys::W, EKeys::Up}) - Down({EKeys::S, EKeys::Down});
	Move.y = Down({EKeys::D, EKeys::Right}) - Down({EKeys::Q, EKeys::A, EKeys::Left});
	const rs::Vec2 Stick{GetInputAnalogKeyState(EKeys::Gamepad_LeftY), GetInputAnalogKeyState(EKeys::Gamepad_LeftX)};
	return Stick.Len() > 0.25f ? Stick : Move;
}

void ASurvivalPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (!Game || !Stage)
	{
		return;
	}
	Clock += DeltaTime;
	Toasts.RemoveAll([this](const FSurvivalToast& Entry) { return Entry.Until < Clock; });

	Items.clear();
	if (Screen == ESurvivalScreen::Battle || Screen == ESurvivalScreen::Results)
	{
		TickBattle(DeltaTime);
	}
	else if (Screen == ESurvivalScreen::WorldEditor || Screen == ESurvivalScreen::CreatureEditor)
	{
		TickEditor(DeltaTime);
	}
	else
	{
		TickHub();
	}
	Stage->Sync(Items);

	if (bRefresh && UI)
	{
		bRefresh = false;
		UI->Rebuild();
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
}

void ASurvivalPlayerController::SetView(const FVector& Location, const FRotator& Rotation, float FieldOfView)
{
	if (ASurvivalPawn* View = GetPawn<ASurvivalPawn>())
	{
		View->SetView(Location, Rotation, FieldOfView);
	}
}

void ASurvivalPlayerController::TickHub()
{
	// Le héros affiché pose à droite de l'écran, le menu occupe la gauche.
	const float Yaw = rs::kPi + 0.35f * FMath::Sin(Clock * 0.6f);
	Scene.Hero(GetContent(), GetProfile(), ShownHero(), rs::Vec2(), Yaw, Clock, Items);
	SetView(FVector(-430.f, -130.f, 175.f), FRotator(-10.f, 0.f, 0.f), 60.f);
}

void ASurvivalPlayerController::TickEditor(float DeltaTime)
{
	rs::World* World = EditedWorld();
	if (!World)
	{
		Open(ESurvivalScreen::Creative);
		return;
	}
	if (Screen == ESurvivalScreen::CreatureEditor)
	{
		if (const rs::Monster* Creature = EditedCreature())
		{
			rs::World Only;
			Only.bosses.push_back(*Creature);
			Scene.Lineup(Only, rs::Vec2{-250.f, 480.f}, Clock, Items);
			const float Distance = 260.f + 210.f * Creature->size;
			SetView(FVector(-Distance, -0.32f * Distance, 0.75f * Distance), FRotator(-28.f, 0.f, 0.f), 60.f);
		}
		return;
	}
	EditorCenter += ReadMove() * (1400.f * DeltaTime);
	if (EditorCenter.Len() > rs::kArenaRadius)
	{
		EditorCenter = EditorCenter.Norm() * rs::kArenaRadius;
	}
	SetView(FVector(EditorCenter.x - 1250.f, EditorCenter.y - 350.f, 2100.f), FRotator(-59.f, 0.f, 0.f), 70.f);
	Scene.Lineup(*World, rs::Vec2(), Clock, Items);

	if (!WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		return;
	}
	FVector Origin, Direction;
	if (!DeprojectMousePositionToWorld(Origin, Direction) || Direction.Z > -0.01)
	{
		return;
	}
	const FVector Hit = Origin - Direction * (Origin.Z / Direction.Z);
	const rs::Vec2 At{static_cast<float>(Hit.X), static_cast<float>(Hit.Y)};
	std::vector<rs::PlacedProp>& Placed = World->placed;
	if (bEraser)
	{
		size_t Best = Placed.size();
		float BestDistance = 200.f;
		for (size_t Index = 0; Index < Placed.size(); ++Index)
		{
			const float Distance = (Placed[Index].pos - At).Len();
			if (Distance < BestDistance)
			{
				BestDistance = Distance;
				Best = Index;
			}
		}
		if (Best == Placed.size())
		{
			return;
		}
		Placed.erase(Placed.begin() + static_cast<std::ptrdiff_t>(Best));
	}
	else
	{
		if (At.Len() > rs::kArenaRadius - 100.f || At.Len() < 250.f)
		{
			Toast(INVTEXT("Impossible ici : le centre et les bords doivent rester libres."));
			return;
		}
		if (Placed.size() >= SurvivalView::MaxPlacedProps)
		{
			Toast(INVTEXT("Limite de 400 décors atteinte."));
			return;
		}
		Placed.push_back({Brush, At, FMath::FRandRange(0.f, 2.f * rs::kPi), BrushScale});
	}
	RebuildEditedWorld();
}

void ASurvivalPlayerController::TickBattle(float DeltaTime)
{
	if (!Battle)
	{
		return;
	}
	if (Screen == ESurvivalScreen::Battle)
	{
		if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::P) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
		{
			SetBattlePaused(!bBattlePaused);
		}
		if (!bBattlePaused)
		{
			rs::BattleInput Input;
			Input.move = ReadMove();
			Input.dash = IsInputKeyDown(EKeys::SpaceBar) || IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
			Battle->Tick(DeltaTime, Input);
			HandleEvents();
		}
		if (Battle->phase != LastPhase || Battle->NearMerchant() != bNearMerchant)
		{
			LastPhase = Battle->phase;
			bNearMerchant = Battle->NearMerchant();
			Refresh();
		}
		if (Battle->phase == rs::Phase::Over)
		{
			Screen = ESurvivalScreen::Results;
			bBattlePaused = false;
			Save();
			Refresh();
		}
	}
	Scene.Battle(*Battle, Items);
	SetView(FVector(Battle->hero.pos.x - 980.f, Battle->hero.pos.y, 1560.f), SurvivalView::BattleRotation, 68.f);
}

void ASurvivalPlayerController::HandleEvents()
{
	for (const rs::BattleEvent& Event : Battle->TakeEvents())
	{
		const FText Name = FText::FromString(ToFString(Event.name));
		switch (Event.kind)
		{
		case rs::EventKind::HeroLevel: Toast(FText::Format(INVTEXT("{0} passe niveau {1} (+1 point de compétence)"), Name, Event.value)); break;
		case rs::EventKind::HeroEvolved: Toast(FText::Format(INVTEXT("ÉVOLUTION {1} : {0} !"), Name, Event.value)); break;
		case rs::EventKind::WeaponLevel: Toast(FText::Format(INVTEXT("{0} : niveau {1}"), Name, Event.value)); break;
		case rs::EventKind::WeaponBlocked: Toast(FText::Format(INVTEXT("{0} bloqué au niveau {1} : voyez le forgeron !"), Name, Event.value)); break;
		case rs::EventKind::Unlocked: Toast(FText::Format(INVTEXT("Débloqué : {0}"), Name)); break;
		case rs::EventKind::BossSpawn: Toast(FText::Format(INVTEXT("BOSS : {0}"), Name)); break;
		case rs::EventKind::Loot:
			if (const rs::Resource* Resource = GetContent().FindResource(Event.name); Resource && Resource->rarity == 2)
			{
				Toast(FText::Format(INVTEXT("Ultra rare ! {0} ×{1}"), FText::FromString(ToFString(Resource->name)), Event.value));
			}
			break;
		case rs::EventKind::WaveCleared: Save(); break;
		case rs::EventKind::Revived: Toast(INVTEXT("Résurrection !")); break;
		case rs::EventKind::WaveStart:
		case rs::EventKind::HeroHit:
		case rs::EventKind::Died:
			break;
		}
	}
}

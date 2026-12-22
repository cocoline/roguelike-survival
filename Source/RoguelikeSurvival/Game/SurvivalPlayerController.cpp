#include "Game/SurvivalPlayerController.h"

#include "Async/Async.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/LowPolyStage.h"
#include "Game/SurvivalGameInstance.h"
#include "Game/SurvivalPawn.h"
#include "GameFramework/GameUserSettings.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundWaveProcedural.h"
#include "TextureResource.h"
#include "UI/SurvivalUI.h"

namespace SurvivalInput
{
	constexpr float StickDeadZone = 0.25f;
	constexpr size_t IconsPerBatch = 12;
	/** Un morceau occupe une quinzaine de mégaoctets. */
	constexpr size_t TracksKept = 4;

	UTexture2D* MakeTexture(const rs::Image& Image)
	{
		UTexture2D* Texture = UTexture2D::CreateTransient(Image.size, Image.size, PF_B8G8R8A8);
		if (!Texture)
		{
			return nullptr;
		}
		Texture->SRGB = true;
		Texture->NeverStream = true;
		FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
		void* Pixels = Mip.BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Pixels, Image.bgra.data(), Image.bgra.size());
		Mip.BulkData.Unlock();
		Texture->UpdateResource();
		return Texture;
	}
}

ASurvivalPlayerController::ASurvivalPlayerController()
{
	bShowMouseCursor = true;
	PrimaryActorTick.bCanEverTick = true;
}

void ASurvivalPlayerController::BeginPlay()
{
	Super::BeginPlay();

	Instance = CastChecked<USurvivalGameInstance>(GetGameInstance());
	if (Instance->GameContent.heroes.empty() || Instance->GameContent.worlds.empty())
	{
		// Données absentes ou illisibles : l'erreur détaillée est déjà dans le journal.
		Instance = nullptr;
		return;
	}
	Stage = GetWorld()->SpawnActor<ALowPolyStage>();
	IconMaker = MakeUnique<rs::IconMaker>(Instance->GameContent);
	Core = MakeUnique<rs::Game>(Instance->GameContent, Instance->PlayerProfile, static_cast<uint64_t>(FDateTime::UtcNow().GetTicks()));
	Core->save = [this] { Instance->SaveProfile(); };
	Core->ui.measure = &SSurvivalUI::Measure;

	StartAudio();

	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);

	UI = SNew(SSurvivalUI, this);
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Viewport->AddViewportWidgetContent(UI.ToSharedRef(), 10);
	}
	// La manette doit répondre dès l'ouverture, sans clic préalable dans la fenêtre.
	FSlateApplication::Get().SetAllUserFocusToGameViewport();
}

void ASurvivalPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Speaker)
	{
		Speaker->Stop();
	}
	if (IconTask.IsValid())
	{
		IconTask.Wait();
	}
	if (UI)
	{
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(UI.ToSharedRef());
		}
		UI.Reset();
	}
	// Détruire la partie en cours enregistre ses gains dans le profil.
	Core.Reset();
	if (Instance)
	{
		Instance->SaveProfile();
	}
	Super::EndPlay(Reason);
}

bool ASurvivalPlayerController::AnyDown(std::initializer_list<FKey> Keys) const
{
	for (const FKey& Key : Keys)
	{
		if (IsInputKeyDown(Key))
		{
			return true;
		}
	}
	return false;
}

bool ASurvivalPlayerController::AnyPressed(std::initializer_list<FKey> Keys) const
{
	for (const FKey& Key : Keys)
	{
		if (WasInputKeyJustPressed(Key))
		{
			return true;
		}
	}
	return false;
}

void ASurvivalPlayerController::ReadInput(rs::GameInput& Input, float Scale)
{
	using rs::ui::Button;
	const bool bTyping = Core->Typing();
	const auto Axis = [](bool bPositive, bool bNegative) { return (bPositive ? 1.f : 0.f) - (bNegative ? 1.f : 0.f); };

	// Manette
	const rs::Vec2 Stick{GetInputAnalogKeyState(EKeys::Gamepad_LeftX), GetInputAnalogKeyState(EKeys::Gamepad_LeftY)};
	const float RightStick = GetInputAnalogKeyState(EKeys::Gamepad_RightY);
	const rs::Vec2 Pad{
		Axis(AnyDown({EKeys::Gamepad_DPad_Right}), AnyDown({EKeys::Gamepad_DPad_Left})),
		Axis(AnyDown({EKeys::Gamepad_DPad_Up}), AnyDown({EKeys::Gamepad_DPad_Down}))};
	const std::pair<Button, FKey> PadButtons[] = {
		{Button::A, EKeys::Gamepad_FaceButton_Bottom}, {Button::B, EKeys::Gamepad_FaceButton_Right},
		{Button::X, EKeys::Gamepad_FaceButton_Left}, {Button::Y, EKeys::Gamepad_FaceButton_Top},
		{Button::LB, EKeys::Gamepad_LeftShoulder}, {Button::RB, EKeys::Gamepad_RightShoulder},
		{Button::Start, EKeys::Gamepad_Special_Right}};
	bool bPadUsed = Stick.Len() > SurvivalInput::StickDeadZone || FMath::Abs(RightStick) > SurvivalInput::StickDeadZone || Pad.Len() > 0.f;
	for (const auto& Entry : PadButtons)
	{
		if (WasInputKeyJustPressed(Entry.second))
		{
			bPadUsed = true;
			Input.ui.pressed[static_cast<size_t>(Entry.first)] = true;
		}
	}

	// Clavier : ZQSD, WASD et flèches. Pendant la saisie d'un nom, seules Entrée et Échap commandent.
	const rs::Vec2 Arrows{Axis(AnyDown({EKeys::Right}), AnyDown({EKeys::Left})), Axis(AnyDown({EKeys::Up}), AnyDown({EKeys::Down}))};
	rs::Vec2 Letters;
	if (!bTyping)
	{
		Letters = rs::Vec2{Axis(AnyDown({EKeys::D}), AnyDown({EKeys::Q, EKeys::A})), Axis(AnyDown({EKeys::Z, EKeys::W}), AnyDown({EKeys::S}))};
	}
	const std::pair<Button, FKey> KeyButtons[] = {
		{Button::A, EKeys::Enter}, {Button::B, EKeys::Escape}, {Button::X, EKeys::F}, {Button::Y, EKeys::R},
		{Button::LB, EKeys::C}, {Button::RB, EKeys::V}, {Button::Start, EKeys::P}};
	bool bKeysUsed = Arrows.Len() > 0.f || Letters.Len() > 0.f || (!bTyping && IsInputKeyDown(EKeys::SpaceBar));
	for (const auto& Entry : KeyButtons)
	{
		if ((!bTyping || Entry.first == Button::A || Entry.first == Button::B) && WasInputKeyJustPressed(Entry.second))
		{
			bKeysUsed = true;
			Input.ui.pressed[static_cast<size_t>(Entry.first)] = true;
		}
	}
	if (UI)
	{
		Input.ui.typed = UI->TakeTyped(Input.ui.erase);
		bKeysUsed |= !Input.ui.typed.empty() || Input.ui.erase;
	}

	// Souris
	float MouseX = 0.f, MouseY = 0.f;
	const bool bMouse = GetMousePosition(MouseX, MouseY);
	const rs::Vec2 Mouse = bMouse ? rs::Vec2{MouseX / Scale, MouseY / Scale} : rs::Vec2{-1.f, -1.f};
	Input.ui.mouse = Mouse;
	Input.ui.mouseDown = IsInputKeyDown(EKeys::LeftMouseButton);
	Input.ui.mousePressed = WasInputKeyJustPressed(EKeys::LeftMouseButton);
	Input.ui.wheel = Axis(AnyPressed({EKeys::MouseScrollUp}), AnyPressed({EKeys::MouseScrollDown}));
	const bool bMouseUsed = bMouse && ((Mouse - LastMouse).Len() > 3.f || Input.ui.mousePressed || Input.ui.wheel != 0.f);
	LastMouse = Mouse;

	// Le dernier appareil utilisé décide des aides affichées et du curseur.
	const rs::ui::Device Before = Device;
	Device = bPadUsed ? rs::ui::Device::Pad : (bKeysUsed ? rs::ui::Device::Keys : (bMouseUsed ? rs::ui::Device::Mouse : Device));
	if (Device != Before)
	{
		SetShowMouseCursor(Device != rs::ui::Device::Pad);
	}
	Input.ui.device = Device;

	// Dans l'éditeur de mondes, les lettres déplacent la vue ; ailleurs elles parcourent aussi les menus.
	rs::Vec2 Nav = Arrows + Pad;
	if (Core->Current() != rs::Screen::WorldEditor)
	{
		Nav += Letters;
	}
	if (Stick.Len() > 0.5f)
	{
		Nav = Stick;
	}
	Input.ui.nav = rs::Vec2{Nav.x, -Nav.y};
	Input.ui.scroll = FMath::Abs(RightStick) > SurvivalInput::StickDeadZone ? -RightStick : 0.f;

	const rs::Vec2 Move = Stick.Len() > SurvivalInput::StickDeadZone ? Stick : Pad + Arrows + Letters;
	Input.move = rs::Vec2{Move.y, Move.x};
	if (Input.move.Len() > 1.f)
	{
		Input.move = Input.move.Norm();
	}
	Input.dash = AnyDown({EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom});

	FVector Origin, Direction;
	if (Core->Current() == rs::Screen::WorldEditor && DeprojectMousePositionToWorld(Origin, Direction) && Direction.Z < -0.01)
	{
		const FVector Hit = Origin - Direction * (Origin.Z / Direction.Z);
		Input.aiming = true;
		Input.ground = rs::Vec2{static_cast<float>(Hit.X), static_cast<float>(Hit.Y)};
	}
}

void ASurvivalPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	int32 Width = 0, Height = 0;
	GetViewportSize(Width, Height);
	if (!Core || !Stage || Width <= 0 || Height <= 0)
	{
		return;
	}
	const float Scale = SSurvivalUI::ScaleFor(static_cast<float>(Width), static_cast<float>(Height));

	rs::GameInput Input;
	ReadInput(Input, Scale);
	Core->Frame(Input, DeltaTime, static_cast<float>(Width) / Scale, static_cast<float>(Height) / Scale);

	if (ShownRevision != Core->stageRevision)
	{
		ShownRevision = Core->stageRevision;
		Stage->ShowWorld(Core->stage);
	}
	if (!Core->upcoming.empty())
	{
		Stage->Prepare(Core->upcoming);
		Core->upcoming.clear();
	}
	Stage->Sync(Core->items);
	ApplyQuality();
	if (ASurvivalPawn* View = GetPawn<ASurvivalPawn>())
	{
		const rs::Camera& Camera = Core->camera;
		View->SetView(FVector(Camera.at.x, Camera.at.y, Camera.at.z), FRotator(FMath::RadiansToDegrees(Camera.pitch), FMath::RadiansToDegrees(Camera.yaw), 0.f), Camera.fov);
	}
	if (UI)
	{
		UI->SetTyping(Core->Typing());
	}
	ReceiveIcons();
	RequestIcons(Scale);
	UpdateAudio();

	if (Core->quit)
	{
		Core->quit = false;
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
	}
}

const FSlateBrush* ASurvivalPlayerController::FindIcon(const std::string& Key) const
{
	const auto Found = Icons.find(Key);
	return Found != Icons.end() && Found->second.Brush.GetResourceObject() ? &Found->second.Brush : nullptr;
}

void ASurvivalPlayerController::ReceiveIcons()
{
	if (!IconTask.IsValid() || !IconTask.IsReady())
	{
		return;
	}
	const std::vector<rs::Image> Images = IconTask.Get();
	IconTask = TFuture<std::vector<rs::Image>>();
	for (size_t Index = 0; Index < Images.size(); ++Index)
	{
		FIcon& Icon = Icons[IconBatch[Index].first];
		// Une image vide est mémorisée aussi, pour ne pas la redemander à chaque image.
		Icon.Size = IconBatch[Index].second;
		UTexture2D* Texture = Images[Index].size > 0 ? SurvivalInput::MakeTexture(Images[Index]) : nullptr;
		if (Texture)
		{
			if (UObject* Old = Icon.Brush.GetResourceObject())
			{
				IconTextures.Remove(CastChecked<UTexture2D>(Old));
			}
			IconTextures.Add(Texture);
			Icon.Brush.SetResourceObject(Texture);
			Icon.Brush.DrawAs = ESlateBrushDrawType::Image;
		}
	}
	IconBatch.clear();
}

void ASurvivalPlayerController::RequestIcons(float Scale)
{
	if (IconTask.IsValid())
	{
		return;
	}
	for (const rs::ui::Cmd& Cmd : Core->ui.cmds)
	{
		if (Cmd.kind != rs::ui::CmdKind::Image)
		{
			continue;
		}
		// Trois tailles suffisent : la carte graphique réduit ensuite au plus d'un facteur deux.
		const float Pixels = FMath::Min(Cmd.r.w, Cmd.r.h) * Scale;
		const int Size = Cmd.text.rfind("fx:", 0) == 0 || Pixels > 128.f ? 256 : (Pixels > 64.f ? 128 : 64);
		const auto Found = Icons.find(Cmd.text);
		if (Found != Icons.end() && Found->second.Size >= Size)
		{
			continue;
		}
		const auto Same = std::find_if(IconBatch.begin(), IconBatch.end(), [&Cmd](const FIconRequest& Request) { return Request.first == Cmd.text; });
		if (Same != IconBatch.end())
		{
			Same->second = FMath::Max(Same->second, Size);
		}
		else if (IconBatch.size() < SurvivalInput::IconsPerBatch)
		{
			IconBatch.emplace_back(Cmd.text, Size);
		}
	}
	if (IconBatch.empty())
	{
		return;
	}
	IconTask = Async(EAsyncExecution::ThreadPool, [Maker = IconMaker.Get(), Batch = IconBatch]
	{
		std::vector<rs::Image> Images;
		for (const FIconRequest& Request : Batch)
		{
			Images.push_back(Maker->Draw(Request.first, Request.second));
		}
		return Images;
	});
}

void ASurvivalPlayerController::ApplyQuality()
{
	const int32 Quality = Instance->PlayerProfile.quality;
	if (ShownQuality == Quality)
	{
		return;
	}
	ShownQuality = Quality;
	// Dans l'éditeur, ces réglages déborderaient sur ceux de l'éditeur lui-même.
	UGameUserSettings* Settings = GIsEditor || !GEngine ? nullptr : GEngine->GetGameUserSettings();
	if (!Settings)
	{
		return;
	}
	const int32 Levels[] = {0, 2, 3};
	Settings->SetOverallScalabilityLevel(Levels[Quality]);
	// L'interface reste toujours à la résolution de l'écran ; seule la scène 3D est réduite.
	Settings->SetResolutionScaleValueEx(Quality == 0 ? 70.f : 100.f);
	Settings->ApplyNonResolutionSettings();
}

void ASurvivalPlayerController::StartAudio()
{
	Mixer = std::make_shared<rs::Mixer>();
	SoundStream = NewObject<USoundWaveProcedural>(this);
	SoundStream->SetSampleRate(rs::kSampleRate);
	SoundStream->NumChannels = 2;
	SoundStream->Duration = INDEFINITELY_LOOPING_DURATION;
	SoundStream->bLooping = false;
	SoundStream->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
	// Appelé par le fil audio dès qu'il manque des échantillons ; seul le mélangeur, protégé, est touché.
	SoundStream->OnSoundWaveProceduralUnderflow.BindLambda([Source = Mixer, Samples = std::vector<int16_t>()](USoundWaveProcedural* Wave, int32 SamplesNeeded) mutable
	{
		const size_t Frames = static_cast<size_t>(FMath::Max(SamplesNeeded, 512) + 1) / 2;
		Samples.resize(Frames * 2); // tampon réutilisé : pas d'allocation sur le fil audio
		Source->Mix(Samples.data(), Frames);
		Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.data()), static_cast<int32>(Samples.size() * sizeof(int16_t)));
	});
	// Peut rester nul sur une machine sans sortie audio : le jeu continue alors en silence.
	Speaker = UGameplayStatics::CreateSound2D(this, SoundStream, 1.f, 1.f, 0.f, nullptr, false, false);
	if (Speaker)
	{
		Speaker->bIsUISound = true;
		Speaker->Play();
		BankTask = Async(EAsyncExecution::ThreadPool, [] { return rs::MakeSoundBank(); });
	}
}

void ASurvivalPlayerController::UpdateAudio()
{
	if (!Speaker)
	{
		return;
	}
	if (BankTask.IsValid() && BankTask.IsReady())
	{
		Mixer->SetBank(BankTask.Get());
		BankTask = TFuture<std::shared_ptr<const rs::SoundBank>>();
	}
	if (TrackTask.IsValid() && TrackTask.IsReady())
	{
		const std::shared_ptr<const rs::Track> Track = TrackTask.Get();
		TrackTask = TFuture<std::shared_ptr<const rs::Track>>();
		Tracks[Track->key] = Track;
	}

	// Tant que le morceau voulu n'est pas prêt, le précédent continue.
	const std::array<std::string, 2> Wanted = Core->Music();
	const auto Ready = Tracks.find(Wanted[0]);
	if (PlayingTrack != Wanted[0] && Ready != Tracks.end())
	{
		PlayingTrack = Wanted[0];
		Mixer->SetTrack(Ready->second);
	}
	for (const std::string& Key : Wanted)
	{
		if (TrackTask.IsValid() || Tracks.count(Key) > 0)
		{
			continue;
		}
		for (auto It = Tracks.begin(); It != Tracks.end() && Tracks.size() >= SurvivalInput::TracksKept;)
		{
			const bool bNeeded = It->first == PlayingTrack || It->first == Wanted[0] || It->first == Wanted[1];
			It = bNeeded ? std::next(It) : Tracks.erase(It);
		}
		TrackTask = Async(EAsyncExecution::ThreadPool, [Key] { return rs::Compose(Key); });
	}

	Mixer->SetVolumes(Instance->PlayerProfile.musicVolume, Instance->PlayerProfile.soundVolume, Core->MusicLevel());
	for (const rs::SoundCue& Cue : Core->sounds)
	{
		Mixer->Play(Cue);
	}
}

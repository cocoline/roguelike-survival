#include "Game/SurvivalGameInstance.h"

#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurvival, Log, All);

namespace SurvivalSave
{
	const TCHAR* const Slot = TEXT("Profil");
	const TCHAR* const CorruptSlot = TEXT("Profil_illisible");
}

void USurvivalGameInstance::Init()
{
	Super::Init();

	const bool bValid = GameContent.Load([](const char* Name)
	{
		TArray<uint8> Bytes;
		const FString Path = FPaths::ProjectContentDir() / TEXT("Data") / (FString(ANSI_TO_TCHAR(Name)) + TEXT(".json"));
		if (!FFileHelper::LoadFileToArray(Bytes, *Path))
		{
			UE_LOG(LogSurvival, Error, TEXT("Fichier de donnees introuvable : %s"), *Path);
			return std::string();
		}
		return std::string(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num()));
	});
	if (!bValid)
	{
		for (const std::string& Error : GameContent.errors)
		{
			UE_LOG(LogSurvival, Error, TEXT("%s"), *ToFString(Error));
		}
	}

	TArray<uint8> Saved;
	if (UGameplayStatics::LoadDataFromSlot(Saved, SurvivalSave::Slot, 0))
	{
		const std::string Text(reinterpret_cast<const char*>(Saved.GetData()), static_cast<size_t>(Saved.Num()));
		if (PlayerProfile.Load(Text, GameContent))
		{
			return;
		}
		// Ne jamais écraser une sauvegarde illisible sans en garder une copie.
		UE_LOG(LogSurvival, Error, TEXT("Sauvegarde illisible, copiee dans %s"), SurvivalSave::CorruptSlot);
		UGameplayStatics::SaveDataToSlot(Saved, SurvivalSave::CorruptSlot, 0);
	}
	PlayerProfile.Prepare(GameContent);
}

void USurvivalGameInstance::Shutdown()
{
	SaveProfile();
	Super::Shutdown();
}

void USurvivalGameInstance::SaveProfile()
{
	const std::string Text = PlayerProfile.Save();
	TArray<uint8> Bytes;
	Bytes.Append(reinterpret_cast<const uint8*>(Text.data()), static_cast<int32>(Text.size()));
	if (!UGameplayStatics::SaveDataToSlot(Bytes, SurvivalSave::Slot, 0))
	{
		UE_LOG(LogSurvival, Error, TEXT("Echec de la sauvegarde"));
	}
}
